#ifndef NOLF_SMOKE_EMISSION_H
#define NOLF_SMOKE_EMISSION_H

#include <cmath>

// Preserve the authored burst clock instead of rounding every interval up
// to the next frame. Emit recent missed bursts, but never replay a long stall.
inline int NolfSmokeBursts(float now, float delta, float& last)
{
    if (!(delta > 0) || !std::isfinite(delta) || !std::isfinite(now) ||
        !std::isfinite(last) || now < last)
    {
        last = now;
        return 0;
    }
    const double elapsed = double(now) - last;
    const double due = std::floor((elapsed + 0.00001) / delta);
    if (due < 1) return 0;
    last = float(double(last) + due * delta);
    if (last > now) last = now;
    // The effect's usual interval is much longer than a millisecond.
    // Cap the number of catch-up bursts and keep the last 250ms only.
    const double limit = 1.0 + std::floor(0.25 / delta);
    return int(std::fmin(due, std::fmin(16.0, limit)));
}
#endif
