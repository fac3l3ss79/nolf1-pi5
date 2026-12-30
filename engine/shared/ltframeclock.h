#ifndef LT_FRAME_CLOCK_H
#define LT_FRAME_CLOCK_H

#include <algorithm>
#include <cmath>

namespace LTFrameClock
{
    constexpr double MaxFrame = 0.1;

    // Sample exactly once per frame. Never repay discarded wall time.
    inline double WallDelta(double now, double& previous)
    {
        if (!std::isfinite(now) || now < previous) return 0.0;
        const double delta = now - previous;
        previous = now;
        return delta;
    }

    inline float Clamp(double delta)
    {
        if (!std::isfinite(delta) || delta <= 0.0) return 0.0f;
        return static_cast<float>(std::min(delta, MaxFrame));
    }
}

#endif
