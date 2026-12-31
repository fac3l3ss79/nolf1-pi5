// Independent runtime static ambient table for the observed v66 lighting rules.
#ifndef LT_MODEL_AMBIENT_GRID_H
#define LT_MODEL_AMBIENT_GRID_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace LTModelAmbientGrid
{
    // Stage 5C is the default; explicitly setting 0 restores Stage 4.
    // Unset, empty or unrecognised values keep the tested default.
    inline bool Enabled()
    {
        const char* p = std::getenv("LT_MODELAMBIENTGRID");
        return !p || std::strcmp(p, "0") != 0;
    }
    // By default a successful grid sample can still receive the existing
    // deficit-only local lightmap fill. Raw mode isolates the static table
    // for comparison and must not affect the non-grid rendering path.
    inline bool AllowLocalFill(bool useGrid)
    {
        if (!useGrid) return true;
        static const bool raw = []() {
            const char* p = std::getenv("LT_MODELAMBIENTGRID_RAW");
            return p && std::strcmp(p, "1") == 0;
        }();
        return !raw;
    }
    inline float Spacing(const char* info)
    {
        const char* key = info ? std::strstr(info, "LightTableRes") : nullptr;
        if (!key) return 250.f;
        char* end = nullptr;
        const char* start = key + std::strlen("LightTableRes");
        const float spacing = std::strtof(start, &end);
        return end != start && std::isfinite(spacing) && spacing > 0.f ? spacing : 0.f;
    }
    class Grid
    {
        using Cell = std::array<std::uint8_t, 3>;
        std::vector<Cell> m_cells;
        std::array<int, 3> m_size{};
        std::array<double, 3> m_origin{};
        double m_step = 0;
        std::size_t m_work = 0;
        static constexpr std::size_t kMaxCells = 4u * 1024u * 1024u;
        static constexpr std::size_t kMaxWork = 32u * 1024u * 1024u;
        std::size_t Index(int x, int y, int z) const
        { return (std::size_t(z) * m_size[1] + y) * m_size[0] + x; }
    public:
        void Clear() { m_cells.clear(); m_size = {}; m_step = 0; m_work = 0; }
        bool Valid() const { return !m_cells.empty(); }
        std::size_t Count() const { return m_cells.size(); }
        const std::array<int, 3>& Size() const { return m_size; }
        std::size_t Work() const { return m_work; }

        bool Init(const float* lo, const float* hi, float step, const float* ambient)
        {
            Clear();
            if (!(step > 0.f) || !std::isfinite(step)) return false;
            std::size_t total = 1;
            for (int k = 0; k < 3; ++k)
            {
                const double span = double(hi[k]) - lo[k];
                const double n = std::floor(span / step) + 1;
                if (!std::isfinite(lo[k]) || !std::isfinite(hi[k]) ||
                    !std::isfinite(ambient[k]) || span < 0 || !std::isfinite(n) ||
                    n < 1 || n > double(kMaxCells / total)) return false;
                m_size[k] = int(n);
                m_origin[k] = lo[k];
                total *= std::size_t(n);
            }
            Cell base{};
            for (int k = 0; k < 3; ++k)
                base[k] = std::uint8_t(std::clamp(ambient[k], 0.f, 255.f));
            try { m_cells.assign(total, base); }
            catch (const std::bad_alloc&) { Clear(); return false; }
            m_step = step;
            return true;
        }

        // Fast lights deposit RGB with squared linear distance falloff and
        // byte saturation per light. Direction and BrightScale are not used
        // in this fast path. Bound total map startup work.
        bool Add(const float* pos, float radius, const float* color)
        {
            if (!Valid() || !(radius > 0.f) || !std::isfinite(radius)) return false;
            int lo[3], hi[3];
            for (int k = 0; k < 3; ++k)
            {
                if (!std::isfinite(pos[k]) || !std::isfinite(color[k])) return false;
                const double low = (double(pos[k]) - radius - m_origin[k]) / m_step;
                const double high = (double(pos[k]) + radius - m_origin[k]) / m_step;
                if (high < 0 || low > m_size[k]-1) return true;
                lo[k] = int(std::max(0.0, std::floor(low)));
                hi[k] = int(std::min(double(m_size[k]-1), std::ceil(high)));
            }
            const std::size_t visits = std::size_t(hi[0]-lo[0]+1) *
                (hi[1]-lo[1]+1) * (hi[2]-lo[2]+1);
            if (visits > kMaxWork - m_work) return false;
            m_work += visits;
            const double r2 = double(radius)*radius;
            for (int z = lo[2]; z <= hi[2]; ++z)
                for (int y = lo[1]; y <= hi[1]; ++y)
                    for (int x = lo[0]; x <= hi[0]; ++x)
                    {
                        const double dx = m_origin[0] + x*m_step - pos[0];
                        const double dy = m_origin[1] + y*m_step - pos[1];
                        const double dz = m_origin[2] + z*m_step - pos[2];
                        const double d2 = dx*dx + dy*dy + dz*dz;
                        if (d2 >= r2) continue;
                        const double a = 1.0 - std::sqrt(d2)/radius;
                        Cell& c = m_cells[Index(x,y,z)];
                        for (int k = 0; k < 3; ++k)
                            c[k] = std::uint8_t(std::clamp(c[k] + color[k]*a*a, 0.0, 255.0));
                    }
            return true;
        }

        // Trilinear interpolation, safely clamp every axis at map edges.
        bool Sample(const float* p, float* rgb) const
        {
            if (!Valid()) return false;
            int lo[3], hi[3];
            double f[3];
            for (int k = 0; k < 3; ++k)
            {
                if (!std::isfinite(p[k])) return false;
                const double q = std::clamp((double(p[k])-m_origin[k])/m_step,
                    0.0, double(m_size[k]-1));
                lo[k] = int(q);
                hi[k] = std::min(lo[k]+1, m_size[k]-1);
                f[k] = q-lo[k];
            }
            for (int k = 0; k < 3; ++k) rgb[k] = 0.f;
            for (int z = 0; z < 2; ++z)
                for (int y = 0; y < 2; ++y)
                    for (int x = 0; x < 2; ++x)
                    {
                        const double weight = (x ? f[0] : 1-f[0]) *
                            (y ? f[1] : 1-f[1]) * (z ? f[2] : 1-f[2]);
                        const Cell& c = m_cells[Index(x ? hi[0] : lo[0],
                            y ? hi[1] : lo[1], z ? hi[2] : lo[2])];
                        for (int k = 0; k < 3; ++k) rgb[k] += float(c[k] * weight);
                    }
            return true;
        }
    };
}
#endif
