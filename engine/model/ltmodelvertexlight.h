// Stage 4: local falloff of an already selected, ordinary posed point light.
// Pure math shared by the CPU model drawer and its regression test.
#ifndef __LT_MODEL_VERTEX_LIGHT_H__
#define __LT_MODEL_VERTEX_LIGHT_H__

#include <algorithm>
#include <cmath>

namespace LTModelVertexLight
{
    struct Point
    {
        float pos[3];
        float invRadius2;       // zero = legacy/model-wide light
        float invReferenceAtt;  // reciprocal of the existing closest-vertex falloff
        float ambient[3];       // this light's converted ambient, already attenuated
    };

    inline bool Configure(Point& out, const float* pos, float radius, float referenceAtt)
    {
        out = {};
        const float r2 = radius * radius;
        if (!(radius > 0.0f) || !(r2 > 0.0f) || !std::isfinite(r2) ||
            !(referenceAtt > 1e-5f && referenceAtt <= 1.0f)) return false;
        for (int k = 0; k < 3; ++k)
            if (!std::isfinite(pos[k])) return false;
        const float inv = 1.0f / r2;
        if (!(inv > 0.0f) || !std::isfinite(inv)) return false;
        for (int k = 0; k < 3; ++k) out.pos[k] = pos[k];
        out.invRadius2 = inv;
        out.invReferenceAtt = 1.0f / referenceAtt;
        return true;
    }

    // Only decrease the old closest-vertex contribution, never amplify it.
    // The blend retains a fraction of that calibrated light everywhere.
    // At 1, an out-of-radius vertex contributes no light from this source.
    // Invalid coordinates fail back to the model-wide value.
    inline float Scale(const Point& point, const float* world, float blend)
    {
        if (!(blend > 0.0f) || !(point.invRadius2 > 0.0f)) return 1.0f;
        const float dx = world[0] - point.pos[0];
        const float dy = world[1] - point.pos[1];
        const float dz = world[2] - point.pos[2];
        const float q = (dx*dx + dy*dy + dz*dz) * point.invRadius2;
        if (!(q >= 0.0f) || !std::isfinite(q)) return 1.0f;
        const float ratio = std::min(1.0f, std::max(0.0f, 1.0f-q) * point.invReferenceAtt);
        return 1.0f - std::min(blend, 1.0f) * (1.0f-ratio);
    }

    // Ambient already includes this source. Replace only its contribution
    // with the local value; scale its directional contribution as well.
    // Do not touch the baked fill, ModelAdd or the other light sources.
    inline void Add(float* rgb, const Point& point, const float* direct,
                    float lambert, float scale)
    {
        const float dd = std::max(0.0f, lambert);
        for (int k = 0; k < 3; ++k)
            rgb[k] += point.ambient[k] * (scale-1.0f) + direct[k] * dd * scale;
    }
}

#endif
