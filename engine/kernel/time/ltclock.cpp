// ----------------------------------------------------------------------- //
//
// MODULE  : ltclock.cpp
//
// PURPOSE : The engine clock. See ltclock.h for why it defaults to a fixed
//           timestep rather than the wall clock.
//
// ----------------------------------------------------------------------- //

#include "windows.h"

#include "ltclock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include "../../shared/ltframeclock.h"

static double WallSeconds()
{
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

CLTClock::CLTClock()
    : m_bInited(false), m_bRealTime(false), m_Step(1.0f / 60.0f)
    , m_Time(0.0f), m_FrameTime(0.0f), m_nFrames(0), m_StartWall(0.0), m_LastWall(0.0), m_bLegacyCatchup(false)
{
}

static DWORD ClockTicks(void);

void CLTClock::Init()
{
    if (m_bInited) return;
    m_bInited = true;

    const char* pStep = getenv("LT_TIMESTEP");
    if (pStep && pStep[0])
    {
        float f = (float)atof(pStep);
        // A zero or negative step would freeze time again, which is the exact
        // failure this class exists to fix -- refuse it rather than honour it.
        if (f > 0.0f) m_Step = f;
        else fprintf(stderr, "[LTCLOCK] ⚠️  ignoring LT_TIMESTEP=%s\n", pStep);
    }

    // ⚠️ "LT_REALTIME=0" MEANS OFF. The harness has to be able to pin the
    // fixed step even when the launcher it runs asks for real time, and
    // `getenv() != 0` alone would read the string "0" as yes.
    const char* pReal = getenv("LT_REALTIME");
    m_bRealTime = pReal && pReal[0] && strcmp(pReal, "0") != 0;
    m_StartWall = m_LastWall = WallSeconds();
    const char* legacy = getenv("LT_LEGACYCLOCKCATCHUP");
    m_bLegacyCatchup = legacy && legacy[0] && strcmp(legacy, "0") != 0;

    if (m_bRealTime)
        fprintf(stderr, "[LTCLOCK] real time (%s; cinematic-clock-r2)\n",
                m_bLegacyCatchup ? "legacy catch-up" : "monotonic capped delta");
    else
    {
        // ⚠️ THE SECOND CLOCK. GetTickCount is a separate wall clock that
        // NOLF drives real animation from -- CWinUtil::GetTime() is
        // GetTickCount()/1000 (WinUtil.cpp:128) and CBaseScaleFX phases every
        // interface effect on it (BaseScaleFX.cpp:230, :261). Leaving it on
        // wall time made the main menu's rotating flower land at a different
        // angle every run: three distinct frames out of six, up to 38% of
        // pixels differing, while the renderer itself was perfectly
        // deterministic. Point it at the fixed timestep too.
        LTCompat_SetTickSource(ClockTicks);
    }
}

// Milliseconds of SIMULATED time, for GetTickCount.
static DWORD ClockTicks(void)
{
    return (DWORD)(LTGetClock()->GetTime() * 1000.0f);
}

void CLTClock::Tick()
{
    ++m_nFrames;

    if (m_bRealTime)
    {
        const double wall = WallSeconds();
        const double raw = LTFrameClock::WallDelta(wall, m_LastWall);
        // Consume each wall interval exactly once, including a stall.
        // The previous clock compared wall elapsed against SIMULATED time:
        // after a load it kept repaying discarded seconds in 100 ms bursts
        // even at normal rendering speed. Advancing animation, scripted
        // movement and physics on those inflated deltas makes timing jump.
        const double requested = m_bLegacyCatchup
            ? (wall - m_StartWall) - m_Time : raw;
        m_FrameTime = LTFrameClock::Clamp(requested);
        m_Time += m_FrameTime;

        static const bool trace = getenv("LT_CLOCKTRACE") != nullptr ||
                                  getenv("LT_CINEANIMTRACE") != nullptr;
        if (trace)
        {
            static double reportAt = wall + 1.0;
            static unsigned frames = 0, capped = 0;
            static double totalRaw = 0, totalSim = 0, peak = 0;
            ++frames;
            if (requested > LTFrameClock::MaxFrame) ++capped;
            totalRaw += raw; totalSim += m_FrameTime;
            if (raw > peak) peak = raw;
            if (wall >= reportAt)
            {
                fprintf(stderr, "[CINECLOCK] game=%.3f frame=%u samples=%u wall=%.3fs sim=%.3fs peak=%.0fms capped=%u\n",
                        m_Time, m_nFrames, frames, totalRaw, totalSim, peak*1000.0, capped);
                frames = capped = 0;
                totalRaw = totalSim = peak = 0;
                reportAt = wall + 1.0;
            }
        }
    }
    else
    {
        m_FrameTime = m_Step;
        m_Time += m_Step;
    }
}

static CLTClock g_Clock;
CLTClock* LTGetClock() { return &g_Clock; }

double LTClock_WallElapsed() { return WallSeconds() - g_Clock.StartWall(); }
