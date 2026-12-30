#ifndef LT_ANIM_TIMELINE_H
#define LT_ANIM_TIMELINE_H

#include <algorithm>
#include <cmath>

namespace LTAnimTimeline
{
    // All callers use unwrapped elapsed time. Sampling wraps only at the
    // last authored key, while event cursors retain their cycle number.
    inline double SampleMs(double elapsed, double length, bool looping)
    {
        if (!std::isfinite(elapsed) || elapsed <= 0.0 ||
            !std::isfinite(length) || length <= 0.0) return 0.0;
        return looping ? std::fmod(elapsed, length) : std::min(elapsed, length);
    }

    inline bool Done(double elapsed, int length, bool looping)
    {
        return !looping && length >= 0 && std::isfinite(elapsed) && elapsed >= length;
    }

    // Visit keys in (previous, now], including the closing key followed by
    // the opening key at an exact loop boundary. -1 starts a fresh play.
    // Bound catch-up after a stall: retain at most the last four cycles
    // rather than emitting minutes of stale effects/commands in one tick.
    // A caller which seeks or suspends explicitly advances its cursor.
    template<class Keys, class Emit>
    void CrossedKeys(const Keys& keys, double previous, double now,
                     bool looping, Emit emit)
    {
        if (keys.empty() || !std::isfinite(previous) ||
            !std::isfinite(now) || now < 0.0 || now <= previous) return;
        const double length = keys.back().m_nTime;
        if (!looping || length <= 0.0)
        {
            for (const auto& k : keys)
                if (k.m_nTime > previous && k.m_nTime <= now &&
                    !k.m_sCommand.empty()) emit(k);
            return;
        }
        const double last = std::floor(now / length);
        const double first = std::max({0.0, std::floor(previous / length), last - 3.0});
        for (int i = 0; i < 4 && first + i <= last; ++i)
        {
            const double base = (first + i) * length;
            for (const auto& k : keys)
            {
                const double at = base + k.m_nTime;
                if (at > previous && at <= now && !k.m_sCommand.empty()) emit(k);
            }
        }
    }

    // Used for main and secondary tracker reads. Preserve negative time
    // during an authored blend so frame zero and PLAYDONE are not early.
    inline double ClockMs(double now, double start)
    {
        return (now - start) * 1000.0;
    }
}

#endif
