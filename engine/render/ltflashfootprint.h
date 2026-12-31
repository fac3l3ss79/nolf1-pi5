#pragma once

// Linux flashlight endpoint lighting. A small, hit-local point light remains
// the bounding volume; this mask restricts it to the same tapered ray as the
// visible beam. No additional light, render pass, shadow map or ray cast.
#include <cmath>

struct LTFlashFootprint
{
    float axis[3] = {0, 0, 0}; // normalized ray direction in light's space
    float range = 0;            // lens to actual collision, zero = ordinary light
    float startRadius = 0;
    float endRadius = 0;
    float setback = 0;          // light centre lies this far before the hit
    bool softAxial = false;    // Stage 10D: NPC-only continuous axial limits
    bool active() const { return range > 0.001f; }
};

inline void LTFlashBeamWidths(float distance, float minWidth, float maxWidth,
                              float& startWidth, float& endWidth)
{
    startWidth = std::isfinite(minWidth) && minWidth >= 1 ? minWidth : 1;
    const float cap = std::isfinite(maxWidth) && maxWidth > startWidth ? maxWidth : startWidth;
    const float taper = startWidth + 0.42f * (distance > 0 && std::isfinite(distance) ? distance : 0);
    endWidth = taper < cap ? taper : cap;
}

// The visible textured ribbon represents the bright core of the beam, not
// the full illuminated cone. Widen only the receiving footprint, retaining
// the lens width and direction. Add a close-range minimum and extend the
// existing bounding sphere so it cannot clip the larger spotlight.
inline float LTFlashSpreadWidth(float beamEndWidth, float spread)
{
    if (!std::isfinite(spread)) spread = 2.5f;
    if (spread < 1.0f) spread = 1.0f;
    if (spread > 4.0f) spread = 4.0f;
    const float widened = beamEndWidth * spread;
    const float minimum = 50.0f * (spread - 1.0f);
    return widened > minimum ? widened : minimum;
}

inline float LTFlashSpreadBoundingRadius(float oldRadius, float endWidth)
{
    const float needed = endWidth * 0.75f; // 1.5x the footprint half-width
    return oldRadius > needed ? oldRadius : needed;
}

inline LTFlashFootprint LTMakeFlashFootprint(const float* from, const float* hit,
                                            float startWidth, float endWidth, float setback)
{
    LTFlashFootprint f;
    if (!from || !hit || !std::isfinite(startWidth) || !std::isfinite(endWidth) ||
        !std::isfinite(setback) || startWidth < 1 || endWidth < startWidth || setback < 0)
        return f;
    float d[3];
    for (int k = 0; k < 3; ++k) d[k] = hit[k] - from[k];
    const float len = std::sqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
    if (!std::isfinite(len) || len <= 0.001f || setback >= len) return f;
    f.range = len;
    for (int k = 0; k < 3; ++k) f.axis[k] = d[k] / len;
    f.startRadius = startWidth * 0.5f;
    f.endRadius = endWidth * 0.5f;
    f.setback = setback;
    return f;
}

// d = receiver - light centre, NOT receiver - emitter. The centre was placed
// on the cast ray just before the impact. This also works for moving brushes
// after their rigid inverse rotation is applied to both light centre and axis.
// Leave a little reach past the central hit so a slanted receiver isn't sliced
// in half; the existing point-light sphere still bounds the illuminated patch.
// No per-receiver shadow/occlusion test is implied by this approximation.
inline float LTFlashFootprintWeight(const LTFlashFootprint& f, float dx, float dy, float dz)
{
    if (!f.active()) return 1.0f;
    const float axial = dx*f.axis[0] + dy*f.axis[1] + dz*f.axis[2];
    const float t = axial + f.range - f.setback;
    if (t <= 0.0f || t > f.range + f.endRadius) return 0.0f;
    const float u = t < f.range ? t/f.range : 1.0f;
    const float radius = f.startRadius + (f.endRadius - f.startRadius)*u;
    float radial2 = dx*dx + dy*dy + dz*dz - axial*axial;
    if (radial2 < 0.0f) radial2 = 0.0f;
    const float edge = 1.0f - radial2/(radius*radius);
    if (!(edge > 0.0f)) return 0.0f;
    float weight = edge*edge*(3.0f - 2.0f*edge);
    if (f.softAxial)
    {
        // Fade only the boundaries: preserve the entire impact core and
        // most oblique-receiver reach. Match flashWeight in the GLES shader.
        const float nearSpan = std::fmin(f.startRadius, f.range*0.25f);
        const float a = std::fmin(1.0f, t/nearSpan);
        const float b = std::fmin(1.0f, std::fmax(0.0f,
            (f.range + f.endRadius - t)/(f.endRadius*0.45f)));
        weight *= a*a*(3.0f-2.0f*a)*b*b*(3.0f-2.0f*b);
    }
    return weight;
}

// The Linux client game is linked into the same host as this scene object.
// Explicit opt-in; no SDK virtual-table/flag changes, no texture-name guessing.
void LTScene_SetFlashlightFootprint(void* light, const LTFlashFootprint& footprint);
