#ifndef LT_SURFACE_PAN_H
#define LT_SURFACE_PAN_H

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

// v66 "pan" surface effect: two signed texture-axis speeds. Treat them as
// repeats per second (the rate is independent of the DTX pixel dimensions).
// The original renderer's exact scale has not yet been measured; a process
// setting provides a comparison without modifying any level or texture.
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

    void Offset(double seconds, double scale, bool mirrorWorld, float& du, float& dv) const
    {
        du = dv = 0.0f;
        if (!Active(scale) || !(seconds > 0.0) || !std::isfinite(seconds)) return;
        // Keep the offset bounded (not the individual vertex UVs). Whole
        // polygons share the same offset, so interpolation and tiling survive
        // wrapping. Use the same U handedness as the authored BSP UVs.
        const double x = seconds * scale * u, y = seconds * scale * v;
        if (std::isfinite(x)) du = (float)std::fmod(mirrorWorld ? x : -x, 1.0);
        if (std::isfinite(y)) dv = (float)std::fmod(y, 1.0);
    }
};
#endif
