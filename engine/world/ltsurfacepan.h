#ifndef LT_SURFACE_PAN_H
#define LT_SURFACE_PAN_H

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

// v66 "pan" surface effect: two signed texture-axis speeds. The BSP texture
// vectors use editor texels, not normalized UVs. Treat the pan rates as editor
// texels per second, then normalize by the same editor dimensions as the UVs.
// The old repeats/sec interpretation made small authored rates (e.g. 8 12)
// scroll many complete textures each second. Keep an explicit legacy A/B
// mode until the exact original renderer's scale has been measured.
struct LTSurfacePan
{
    double u = 0.0, v = 0.0;

    static bool IsPan(const std::string& name)
    {
        return name.size() == 3 &&
            std::tolower((unsigned char)name[0]) == 'p' &&
            std::tolower((unsigned char)name[1]) == 'a' &&
            std::tolower((unsigned char)name[2]) == 'n';
    }

    bool Read(const std::string& name, const std::string& value)
    {
        if (!IsPan(name)) return false;
        const char* text = value.c_str();
        char* end = nullptr;
        const double a = std::strtod(text, &end);
        if (end == text || !std::isfinite(a) ||
            !std::isspace((unsigned char)*end)) return false;
        text = end;
        const double b = std::strtod(text, &end);
        if (end == text || !std::isfinite(b)) return false;
        while (std::isspace((unsigned char)*end)) ++end;
        if (end != value.c_str() + value.size()) return false;
        u = a; v = b;
        return true;
    }

    bool Active(double scale) const { return scale != 0.0 && (u != 0.0 || v != 0.0); }

    static double Scale(const char* setting)
    {
        if (!setting || !*setting) return 1.0;
        char* end = nullptr;
        const double n = std::strtod(setting, &end);
        if (end == setting || !std::isfinite(n)) return 1.0;
        while (std::isspace((unsigned char)*end)) ++end;
        return *end == '\0' ? n : 1.0;
    }

    void Offset(double seconds, double scale, bool mirrorWorld,
                unsigned editorWidth, unsigned editorHeight, float& du, float& dv,
                bool legacyRepeats = false) const
    {
        du = dv = 0.0f;
        if (!Active(scale) || !(seconds > 0.0) || !std::isfinite(seconds) ||
            !editorWidth || !editorHeight || !std::isfinite(scale)) return;
        // Authored pan moves the texture origin O, while the renderer
        // samples UV = dot(position - O, axis) / editorDimension. Moving
        // O therefore subtracts from sampled UVs. The reversed direction
        // was confirmed in the Morocco scene 3 driving cutscene.
        // Normalize before wrapping; preserve the exact old interpretation
        // only in the explicit legacy repeats/sec comparison mode.
        const double rateU = legacyRepeats ? u : -u / editorWidth;
        const double rateV = legacyRepeats ? v : -v / editorHeight;
        // Keep the offset bounded (not the individual vertex UVs). Whole
        // polygons share the same offset, so interpolation and tiling survive
        // wrapping. Use the same U handedness as the authored BSP UVs.
        const double x = seconds * scale * rateU, y = seconds * scale * rateV;
        if (std::isfinite(x)) du = (float)std::fmod(mirrorWorld ? x : -x, 1.0);
        if (std::isfinite(y)) dv = (float)std::fmod(y, 1.0);
    }
};
#endif
