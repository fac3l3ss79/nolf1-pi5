#ifndef NOLF_AI_COVER_MATH_H
#define NOLF_AI_COVER_MATH_H

#include <cmath>

namespace AICoverMath
{
    // The curve has count+1 samples (including both endpoints).
    // Sampling the terminal animation frame must never read sample count+1.
    inline float Sample(const float* curve, unsigned count, float t)
    {
        if (!curve || !std::isfinite(t)) return 0.0f;
        if (count == 0 || t <= 0.0f) return curve[0];
        if (t >= 1.0f) return curve[count];
        const float at = t * count;
        const unsigned i = static_cast<unsigned>(at);
        if (i >= count) return curve[count];
        return curve[i] + (at - i) * (curve[i+1] - curve[i]);
    }

    inline float Delta(const float* curve, unsigned count, float prev, float now)
    {
        if (!std::isfinite(prev) || !std::isfinite(now) || now <= prev) return 0.0f;
        return std::fabs(Sample(curve, count, now) - Sample(curve, count, prev));
    }

    // Keep progress monotonic until the strategy explicitly starts a new move.
    inline float Progress(float previous, unsigned ms, unsigned length)
    {
        if (!(previous >= 0.0f && previous <= 1.0f)) previous = 0.0f;
        if (!length) return previous;
        const float now = ms >= length ? 1.0f : float(ms) / float(length);
        return now > previous ? now : previous;
    }

    // Expand a broad-phase slab to enclose a posed hit sphere.
    inline void IncludeSphere(float center, float radius, float& lo, float& hi)
    {
        if (center - radius < lo) lo = center - radius;
        if (center + radius > hi) hi = center + radius;
    }

    // Intersection with a finite ray segment. Direction must be normalized.
    // Return the distance to the first point inside the original hit sphere.
    inline bool SphereEntry(float along, float perpendicularSquared,
                            float radius, float length, float& entry)
    {
        if (!std::isfinite(along) || !std::isfinite(radius) || !std::isfinite(length)) return false;
        if (!(radius > 0.0f && length >= 0.0f &&
              perpendicularSquared >= 0.0f && perpendicularSquared < radius*radius))
            return false;
        const float half = std::sqrt(radius*radius - perpendicularSquared);
        if (along + half < 0.0f || along - half > length) return false;
        entry = along > half ? along - half : 0.0f;
        return std::isfinite(entry);
    }
}
#endif
