// Local baked ambient fallback for underlit world-space characters.
// This approximates the missing v66 ambient table using nearby static
// lightmap data. It does not modify the world lightmaps or game logic.
#ifndef __LT_MODEL_LIGHT_FILL_H__
#define __LT_MODEL_LIGHT_FILL_H__

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include "../render/ltlightcalibration.h"

namespace LTModelLightFill
{
    // 0 disables the fallback altogether. The default 0.80 fills underlit characters while leaving room for
    // directional and dynamic lighting. Treat invalid input as the default.
    inline float Strength()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELBAKEDAMBIENT");
            if (!p || !*p) return 0.80f;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return 0.80f;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELBAKEDAMBIENT=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    // Same X1R5G5B5 values and texel centres as the world's lightmap atlas.
    // Fractional coordinates interpolate; edges clamp to the polygon's map.
    inline bool SampleRGB555(const unsigned short* data, std::size_t count,
                             unsigned int w, unsigned int h, float x, float y, float* rgb)
    {
        if (!data || !rgb || !w || !h || w > count / h ||
            !std::isfinite(x) || !std::isfinite(y)) return false;
        x = std::clamp(x, 0.0f, (float)(w - 1));
        y = std::clamp(y, 0.0f, (float)(h - 1));
        const auto x0 = (unsigned int)x, y0 = (unsigned int)y;
        const auto x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
        const float fx = x - x0, fy = y - y0;
        const unsigned short samples[4] = {
            data[(std::size_t)y0 * w + x0], data[(std::size_t)y0 * w + x1],
            data[(std::size_t)y1 * w + x0], data[(std::size_t)y1 * w + x1]};
        for (int k = 0; k < 3; ++k)
        {
            float s[4];
            for (int j = 0; j < 4; ++j)
            {
                const unsigned int u = (samples[j] >> (10 - 5*k)) & 31;
                s[j] = (float)((u << 3) | (u >> 2)) / 255.0f;
            }
            const float top = s[0] + (s[1] - s[0]) * fx;
            const float bottom = s[2] + (s[3] - s[2]) * fx;
            rgb[k] = top + (bottom - top) * fy;
        }
        return true;
    }

    // Scale only the difference between the base and composited lightmap.
    // The ordinary direct model lights are still evaluated separately.
    // 0 selects the old baked-only path; 1 uses the full live sample.
    inline float LiveAmbientBlend()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELLIVEAMBIENT");
            if (!p || !*p) return 0.35f;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return 0.35f;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELLIVEAMBIENT=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    // Sample one polygon's interior in the CPU RGBA8 atlas, never its
    // neighbours or packing border. x/y are the same texel-centre coordinates
    // as SampleRGB555; row stride is the full atlas width.
    inline bool SampleAtlasRGBA(const unsigned char* data, std::size_t count,
                                unsigned int atlasW, unsigned int atlasH,
                                unsigned int startX, unsigned int startY,
                                unsigned int w, unsigned int h,
                                float x, float y, float* rgb)
    {
        if (!data || !rgb || !atlasW || !atlasH || !w || !h ||
            atlasW > count / 4 / atlasH ||
            startX >= atlasW || startY >= atlasH ||
            w > atlasW - startX || h > atlasH - startY ||
            !std::isfinite(x) || !std::isfinite(y)) return false;
        x = std::clamp(x, 0.0f, (float)(w - 1));
        y = std::clamp(y, 0.0f, (float)(h - 1));
        const auto x0 = (unsigned int)x, y0 = (unsigned int)y;
        const auto x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
        const float fx = x - x0, fy = y - y0;
        const std::size_t row0 = (std::size_t)(startY + y0) * atlasW + startX;
        const std::size_t row1 = (std::size_t)(startY + y1) * atlasW + startX;
        for (int k = 0; k < 3; ++k)
        {
            const float a = data[(row0 + x0)*4 + k] / 255.0f;
            const float b = data[(row0 + x1)*4 + k] / 255.0f;
            const float c = data[(row1 + x0)*4 + k] / 255.0f;
            const float d = data[(row1 + x1)*4 + k] / 255.0f;
            const float top = a + (b - a) * fx;
            const float bottom = c + (d - c) * fx;
            rgb[k] = top + (bottom - top) * fy;
        }
        return true;
    }

    inline void BlendLiveAmbient(float* base, const float* live, float blend)
    {
        for (int k = 0; k < 3; ++k)
            base[k] += blend * (live[k] - base[k]);
    }

    // Stage 3: a small spatial footprint around the established centre
    // floor probe. 0 keeps the exact Stage 2 single-ray path. The default
    // favours the centre so neighbouring rooms cannot dominate the sample.
    inline float SpatialAmbientBlend()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELSPATIALAMBIENT");
            if (!p || !*p) return 0.30f;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return 0.30f;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELSPATIALAMBIENT=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    struct SpatialAmbientStats
    {
        unsigned int tested = 0, accepted = 0;
        float weight = 0.0f;
        float radius = 0.0f;
    };

    // The sample callback casts one ray from the SAME actor-side origin;
    // it returns true only for the first eligible floor hit, with its RGB.
    // Aim through the centre floor plane at four neighbouring positions.
    // Unlike independent vertical rays this cannot just sample through a
    // collision wall or solid door into another room. Limit the depth to
    // the original centre ray's reach; do not guess if the centre is absent.
    // Missing neighbours keep their centre contribution, and height
    // weighting fades out samples on another level instead of normalising
    // the remaining probes into a potentially abrupt change.
    template<class RaySample>
    inline SpatialAmbientStats SampleSpatialAmbient(const float* from,
        const float* centreHit, float grid, float blend, float* rgb,
        RaySample sample)
    {
        SpatialAmbientStats stats;
        if (!(blend > 0.0f) || !std::isfinite(blend) ||
            !(grid > 0.0f) || !std::isfinite(grid)) return stats;
        for (int k = 0; k < 3; ++k)
            if (!std::isfinite(from[k]) || !std::isfinite(centreHit[k]) ||
                !std::isfinite(rgb[k])) return stats;
        const float drop = from[1] - centreHit[1];
        const float endY = std::max(from[1] - 164.0f, centreHit[1] - 16.0f);
        if (drop < 8.0f || endY >= centreHit[1] - 0.01f) return stats;
        const float radius = std::clamp(grid, 12.0f, 24.0f);
        const float reach = radius * std::min(2.0f, (from[1] - endY) / drop);
        const float maxStep = std::clamp(grid * 0.75f, 10.0f, 18.0f);
        stats.radius = radius;
        float sum[3] = {};
        for (int i = 0; i < 4; ++i)
        {
            float to[3] = {centreHit[0], endY, centreHit[2]};
            to[i < 2 ? 0 : 2] += (i % 2 == 0 ? reach : -reach);
            float hit[3], local[3];
            ++stats.tested;
            if (!sample(from, to, hit, local)) continue;
            bool valid = true;
            for (int k = 0; k < 3; ++k)
                valid = valid && std::isfinite(hit[k]) && std::isfinite(local[k]) &&
                        local[k] >= 0.0f && local[k] <= 1.0f;
            if (!valid) continue;
            const float dx = hit[0] - centreHit[0], dz = hit[2] - centreHit[2];
            if (dx*dx + dz*dz > 2.25f * radius * radius) continue;
            const float weight = std::max(0.0f, 1.0f -
                std::fabs(hit[1] - centreHit[1]) / maxStep);
            if (!(weight > 0.0f)) continue;
            ++stats.accepted;
            stats.weight += weight;
            for (int k = 0; k < 3; ++k)
                sum[k] += weight * std::clamp(local[k] - rgb[k], -0.25f, 0.25f);
        }
        // Fixed four-probe denominator: rejection never amplifies the
        // survivors. The per-probe contrast bound limits the default
        // spatial RGB adjustment to +/-0.075 before the usual fill rule.
        const float amount = std::min(blend, 1.0f) * 0.25f;
        for (int k = 0; k < 3; ++k)
            rgb[k] += amount * sum[k];
        return stats;
    }

    // Stage 4: blend calibrated per-model and true per-vertex falloff for
    // ordinary posed dynamic point lights. Keep a conservative default.
    inline float VertexAttenuationBlend()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELVERTEXATTEN");
            if (!p || !*p) return 0.25f;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return 0.25f;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELVERTEXATTEN=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    // Stage 2: redistribute a fraction of the existing converted ambient
    // energy to directional shading. Do not invent a new light or increase
    // the total RGB budget. Static non-spot lights retain the reference fit;
    // soft/flash effects retain their calibrated balance too.
    enum class DirectionalSource { Legacy, Point, Spot };

    inline float DirectionalStrength()
    {
        static const float value = []() {
            const char* p = std::getenv("LT_MODELDIRECTIONAL");
            // An explicit legacy global ambient setting keeps its historical
            // meaning unless the new control is explicitly requested too.
            const float fallback = std::getenv("LT_MODELLIGHT_AMBIENT") ? 0.0f : 0.30f;
            if (!p || !*p) return fallback;
            char* end = nullptr;
            const float v = std::strtof(p, &end);
            if (end == p || *end != '\0' || !std::isfinite(v)) return fallback;
            const float f = std::clamp(v, 0.0f, 1.0f);
            std::printf("[MODELLIGHT] LT_MODELDIRECTIONAL=%.2f\n", f);
            std::fflush(stdout);
            return f;
        }();
        return value;
    }

    inline float DirectionalAmbientFraction(float legacy, float strength,
                                            DirectionalSource source)
    {
        if (strength <= 0.0f || source == DirectionalSource::Legacy) return legacy;
        // The fit was measured with static lighting, so start with half
        // the redistribution for authored static cones.
        const float weight = source == DirectionalSource::Spot ? 0.5f : 1.0f;
        return legacy * (1.0f - strength * weight);
    }

    // A point light is bounded by its authored radius, including when a
    // character is sampled at its posed mesh rather than its object origin.
    inline float RadialAttenuation(float d2, float radius, bool quartic)
    {
        if (!(radius > 0.0f) || !std::isfinite(radius) ||
            !(d2 >= 0.0f) || !std::isfinite(d2)) return 0.0f;
        const float r2 = radius * radius;
        if (!(d2 < r2)) return 0.0f;
        if (!quartic) return 1.0f - std::sqrt(d2) / radius;
        const float a = 1.0f - d2 / r2;
        return a * a;
    }

    // The ordinary OT_LIGHT radial profile used by the world renderer.
    // It falls to zero at the same authored radius, without the additional
    // square used for soft effects and the static-model approximation.
    inline float WorldPointAttenuation(float d2, float radius)
    {
        if (!(radius > 0.0f) || !std::isfinite(radius) ||
            !(d2 >= 0.0f) || !std::isfinite(d2)) return 0.0f;
        const float r2 = radius * radius;
        if (!(d2 < r2)) return 0.0f;
        return 1.0f - d2 / r2;
    }

    inline float DistanceSquared(const float* a, const float* b)
    {
        const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
        return x*x + y*y + z*z;
    }

    inline float BoxDistanceSquared(const float* point, const float* lo, const float* hi)
    {
        const float nearest[3] = {std::clamp(point[0], lo[0], hi[0]),
                                  std::clamp(point[1], lo[1], hi[1]),
                                  std::clamp(point[2], lo[2], hi[2])};
        return DistanceSquared(point, nearest);
    }

    inline void FillDeficit(const float* current, const float* baked,
                            float lightmapScale, float strength, float* added,
                            float invCap = 0.0f)
    {
        float scale = std::isfinite(lightmapScale) ?
                      std::max(0.0f, lightmapScale) : 1.0f;
        // Model ambient targets are bounded to 1 even if the world permits
        // a higher cap to modulate dark textures. Preserve hue in that range.
        if (invCap > 0.0f)
            scale = LTLightCalibration::EffectiveBakedScale(
                baked, scale, std::max(1.0f, invCap));
        for (int k = 0; k < 3; ++k)
        {
            const float target = strength * std::clamp(baked[k] * scale, 0.0f, 1.0f);
            added[k] = std::max(0.0f, target - current[k]);
        }
    }
}

#endif
