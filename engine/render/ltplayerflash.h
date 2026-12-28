#pragma once
#include <cmath>
#include <cstdlib>

// Radius of the endpoint light grows in proportion to aim distance, rather
// than only approaching FLMaxRadius at the 10,000-unit gameplay ray limit.
// Keep the existing near-field radius and the configured maximum.
inline float LTPlayerFlashRadius(float distance, float oldRadius, float maxRadius, float spread)
{
    if (!std::isfinite(distance) || distance <= 0 ||
        !std::isfinite(oldRadius) || !std::isfinite(maxRadius) ||
        !std::isfinite(spread) || spread <= 0) return oldRadius;
    const float wanted = distance * spread;
    const float bounded = wanted < maxRadius ? wanted : maxRadius;
    return bounded > oldRadius ? bounded : oldRadius;
}
inline float LTPlayerFlashSpread(const char* value)
{
    if (value) {
        char* end = nullptr;
        const float s = std::strtof(value, &end);
        if (end != value && *end == '\0' && std::isfinite(s) && s >= 0.0f && s <= 1.0f)
            return s;
    }
    return 0.32f;
}

// Visible shaft as a fraction of the endpoint light's diameter. Preserve
// the authored beam width as a minimum, including when a cast misses.
inline float LTFlashBeamFill(const char* value)
{
    if (value) {
        char* end = nullptr;
        const float f = std::strtof(value, &end);
        if (end != value && *end == '\0' && std::isfinite(f) && f >= 0.0f && f <= 1.0f)
            return f;
    }
    return 0.65f;
}
inline float LTFlashBeamEndWidth(float oldWidth, float litRadius, float fill)
{
    if (!std::isfinite(litRadius) || litRadius <= 0.0f ||
        !std::isfinite(fill) || fill <= 0.0f) return oldWidth;
    const float wanted = 2.0f*litRadius*fill;
    return wanted > oldWidth ? wanted : oldWidth;
}

// The ribbon's width on screen is proportional to halfWidth / viewDepth.
// A 10-unit lens only 12 units from the camera can otherwise look much
// wider than even a larger distal end. For visible endpoints, keep the
// projected start at most 18% as wide as the projected end. As both width
// and depth interpolate linearly along the segment, this makes their ratio
// monotonically nondecreasing. Preserve the world taper if the clip plane
// intersects the segment; the renderer will clip those vertices itself.
inline float LTFlashTaperStartHalfWidth(float start, float end, float startDepth, float endDepth)
{
    if (!(start > 0.0f && end > 0.0f && startDepth > 0.001f && endDepth > 0.001f) ||
        !std::isfinite(start) || !std::isfinite(end) ||
        !std::isfinite(startDepth) || !std::isfinite(endDepth))
        return start;
    const float cap = 0.18f * end * (startDepth/endDepth);
    return cap < start ? cap : start;
}

#if defined(__linux__)
// Internal client-renderer hook; no SDK ABI or network flag changes.
void LTScene_SetPlayerFlashSoftFalloff(void* light, bool enabled);
#endif

// First-person visual profile; all distances are LithTech world units.
// Keep the original guard helpers above untouched.
inline float LTFlashProfileValue(const char* value, float fallback, float lo, float hi)
{
    if (value) {
        char* end = nullptr;
        const float v = std::strtof(value, &end);
        if (end != value && *end == '\0' && std::isfinite(v) && v >= lo && v <= hi)
            return v;
    }
    return fallback;
}

inline float LTFlashProfileSpotRadius(float distance, float minRadius, float maxRadius, float spread)
{
    if (!std::isfinite(distance) || distance <= 0.0f ||
        !std::isfinite(minRadius) || !std::isfinite(maxRadius) ||
        !std::isfinite(spread) || maxRadius <= 0.0f || spread <= 0.0f)
        return 0.0f;
    const float minimum = minRadius > 0.0f ? 0.48f*minRadius : 0.0f;
    const float wanted = distance*spread;
    const float radius = wanted > minimum ? wanted : minimum;
    return radius < maxRadius ? radius : maxRadius;
}

inline float LTFlashProfileEndWidth(float lensWidth, float distance, float spread, float maxWidth)
{
    if (!std::isfinite(lensWidth) || !std::isfinite(distance) ||
        !std::isfinite(spread) || !std::isfinite(maxWidth))
        return 0.0f;
    const float lens = lensWidth > 0.0f ? lensWidth : 0.0f;
    const float wanted = 2.0f*distance*spread;
    const float limit = maxWidth > lens ? maxWidth : lens;
    return wanted < lens ? lens : (wanted > limit ? limit : wanted);
}

// First-person scattering has a wider, diffuse foreground than the
// physical lens. Choose its width from view depth, but keep the world-space
// cross-section expanding toward the hit. No change to remote guard beams.
inline float LTFlashProfileNearHalf(float start, float end, float depth, float foreground)
{
    if (!std::isfinite(start) || !std::isfinite(end) ||
        !std::isfinite(depth) || !std::isfinite(foreground) ||
        start <= 0.0f || end <= 0.0f || foreground <= 0.0f)
        return 0.0f;
    const float wanted = depth > 0.001f ? depth*foreground : start;
    const float cap = 0.8f*end;
    return wanted < cap ? wanted : cap;
}

// Feathered radial profile with zero value and slope at the edge.
inline float LTFlashProfileWeight(float x)
{
    const float t = std::fabs(x);
    if (!std::isfinite(t) || t >= 1.0f) return 0.0f;
    const float x2 = 1.0f - t*t;
    return x2*x2*x2;
}

// Private canvas colour operation passed through the existing recorder.
// The GLES fragment shader uses the same value (4097). No SDK ABI change.
// UV carries cross-section half-width and signed lateral distance, NOT
// normalized UV. Perspective-correct interpolation of both physical
// distances gives a continuous, symmetric gradient across a tapered quad.
constexpr int kLTFlashGradientColorOp = 4097;
inline float LTFlashGradientWeight(float halfWidth, float lateral)
{
    if (!(halfWidth > 0.00001f)) return 0.0f;
    return LTFlashProfileWeight(lateral / halfWidth);
}

// Stable interleaved gradient noise for stochastic rounding on RGBA8.
// One threshold per pixel for all RGB channels, without temporal flicker.
inline float LTFlashGradientNoise(float x, float y)
{
    const float a = x * 0.06711056f + y * 0.00583715f;
    const float b = 52.9829189f * (a - std::floor(a));
    return b - std::floor(b);
}

// Camera-space direction perpendicular to the actual *projected* line.
// Homogeneous form works when an endpoint is on the eye/near plane, without
// a divide by z. A camera-space delta alone is not perpendicular on screen.
inline void LTPlayerFlashRibbonNormal(float ax, float ay, float az,
                                      float bx, float by, float bz,
                                      float& nx, float& ny)
{
    nx = by*az - ay*bz;
    ny = ax*bz - bx*az;
    const float len = std::hypot(nx, ny);
    if (!std::isfinite(len) || len < 0.00001f) { nx = 1.0f; ny = 0.0f; }
    else { nx /= len; ny /= len; }
}

// Visual-only remote flashlight ray limit. Do not change server visibility
// or AI behavior. A bounded cast avoids the old artificial short endpoint.
inline float LTNPCFlashRange(const char* value)
{
    if (value) {
        char* end = nullptr;
        const float range = std::strtof(value, &end);
        if (end != value && *end == '\0' && std::isfinite(range) &&
            range >= 200.0f && range <= 2000.0f)
            return range;
    }
    return 600.0f;
}
