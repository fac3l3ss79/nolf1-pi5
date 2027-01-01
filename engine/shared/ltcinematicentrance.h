#pragma once

// A4b/A3: presentation and skeletal pose policy only. No script/clock changes.
#include "ltcinematiccue.h"
#include <algorithm>
#include <cmath>

namespace LTCinematicEntrance
{
    constexpr double HoldSeconds = 0.240;
    inline bool FirstShotCandidate(const LTCinematicCue::Vec3& oldPos,
                                   const LTCinematicCue::Vec3& newPos,
                                   const LTCinematicCue::Vec3& camera,
                                   const LTCinematicCue::Vec3& forward,
                                   double height, bool looping,
                                   int lengthMs, double elapsedMs)
    {
        using namespace LTCinematicCue;
        if (looping || lengthMs <= 0 ||
            !Parked(false, lengthMs, elapsedMs - 100.0)) return false;
        Shot shot;
        shot.origin = oldPos; shot.destination = newPos; shot.height = height;
        const double distance = Distance(newPos, camera);
        return shot.Relocation() && shot.Safe(camera) &&
            std::abs(Distance(forward, Vec3{})-1.0) < 0.01 &&
            Depth(newPos, camera, forward) >= std::max(height*0.25, distance*0.5);
    }

    // The old displayed pose and new first key are not neighbouring poses.
    inline bool StalePose(double height, double offset, double node)
    {
        return std::isfinite(height) && height >= 32 && height <= 256 &&
            std::isfinite(offset) && std::isfinite(node) &&
            offset > 0.45*height && node >= 0.80*height;
    }

    struct Gate
    {
        bool active = false;
        bool held = false;
        double start = 0, wallStart = 0;
        void Arm(double now, double wall)
        {
            active = std::isfinite(now) && std::isfinite(wall);
            held = false; start = now; wallStart = wall;
        }
        void Clear() { *this = {}; }
        bool Within(double now, double wall) const
        {
            return active && std::isfinite(now) && std::isfinite(wall) &&
                now >= start && wall >= wallStart &&
                now-start < HoldSeconds && wall-wallStart < HoldSeconds;
        }
        bool Hold(bool previous3D, bool current3D, double now, double wall)
        {
            if (!previous3D || !current3D || !Within(now, wall))
            { Clear(); return false; }
            held = true;
            return true;
        }
        bool CanDiscardStale(bool sameActor, bool stable, bool mismatch,
                             double now, double wall) const
        {
            return held && sameActor && stable && mismatch && Within(now, wall);
        }
    };

    // A3: moderate binding changes, with a large endpoint displacement, on a
    // stable actor. Keep A2's small-offset policy separate. Never extend a
    // huge relocation or mostly consume a short action; preserve authored time.
    inline float LargeOriginFade(float base, float height, float offset,
                                 float node, float clip)
    {
        if (!StalePose(height, offset, node) ||
            !std::isfinite(base) || base <= 0.0f ||
            !std::isfinite(clip) || clip <= 0.0f ||
            offset > height || node > 2.0f*height) return base;
        const float ideal = std::min(0.45f, node/height * 0.32f);
        const float extended = std::min({ideal, base + 0.20f, clip * 0.30f});
        // Easing has a 1.5x peak derivative. Require enough extra time that
        // the peak progress rate cannot exceed the original linear fade.
        return extended >= base * 1.5f ? extended : base;
    }

    inline float Ease(float weight)
    {
        const float w = std::clamp(weight, 0.0f, 1.0f);
        return w*w*(3.0f-2.0f*w);
    }
}
