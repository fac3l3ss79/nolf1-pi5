// Stage 5a: read-only discovery of the original ambient grid in v66 data.
// The later LithTech grid layout is a hypothesis, NOT a v66 format contract.
// No sample payload is retained or used for lighting by this probe.
#ifndef LT_LIGHT_GRID_PROBE_H
#define LT_LIGHT_GRID_PROBE_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>

namespace LTLightGridProbe
{
    inline uint32_t Word(const uint8_t* p)
    {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
               (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    }

    inline float Float(const uint8_t* p)
    {
        const uint32_t bits = Word(p);
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        return f;
    }

    struct GridHeader
    {
        float origin[3], step[3];
        uint32_t dims[3], bytes;
        size_t cells;
    };

    // Later-engine layout: start (3 floats), spacing (3 floats), dimensions
    // (3 u32s); a length word may follow. Check only for plausible metadata.
    inline bool Header(const uint8_t* p, size_t size, GridHeader& h)
    {
        if (!p || size < 36) return false;
        h = {};
        h.cells = 1;
        constexpr size_t maxCells = 8u * 1024u * 1024u;
        for (int i = 0; i < 3; ++i)
        {
            h.origin[i] = Float(p + 4*i);
            h.step[i] = Float(p + 12 + 4*i);
            h.dims[i] = Word(p + 24 + 4*i);
            if (!std::isfinite(h.origin[i]) || std::fabs(h.origin[i]) > 1e7f ||
                !std::isfinite(h.step[i]) || h.step[i] < 1.0f || h.step[i] > 1e6f ||
                h.dims[i] == 0 || h.dims[i] > 8192 ||
                h.cells > maxCells / h.dims[i]) return false;
            h.cells *= h.dims[i];
        }
        h.bytes = size >= 40 ? Word(p + 36) : 0;
        return true;
    }

    // Test the newer RGB8 run/literal encoding only for structural fit:
    // exact input consumption, exact expanded count, no crossing X rows.
    // No allocation, no color decoding. A match is evidence, not proof.
    inline bool MatchesRGBRuns(const uint8_t* p, size_t bytes,
                               size_t cells, size_t row)
    {
        if (!p || !row || !cells || cells % row || bytes > 32u*1024u*1024u)
            return false;
        size_t at = 0, count = 0;
        while (at < bytes)
        {
            const uint8_t tag = p[at++];
            const size_t span = (tag & 127u) + 1u;
            const size_t stored = (tag & 128u) ? 3u : 3u * span;
            if (span > cells - count || span > row - count % row ||
                stored > bytes - at) return false;
            at += stored;
            count += span;
        }
        return count == cells;
    }

    inline bool ExactRaw(const GridHeader& h, size_t size, size_t stride)
    {
        return size >= 36 && stride >= 2 && stride <= 4 &&
               (size - 36) % stride == 0 && (size - 36) / stride == h.cells;
    }
}
#endif
