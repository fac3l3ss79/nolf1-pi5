#ifndef LT_LADDER_CULL_H
#define LT_LADDER_CULL_H

#include "ltworld.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace LTLadderCull
{
    inline std::string CanonicalPath(std::string path)
    {
        for (char& ch : path)
        {
            if (ch == '\\') ch = '/';
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return path;
    }

    // Match the material basename, not arbitrary parent directories.
    inline std::string MaterialName(std::string path)
    {
        path = CanonicalPath(path);
        const size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    inline bool NamedMaterial(const std::string& path)
    {
        const std::string name = MaterialName(path);
        return name.find("ladder") != std::string::npos ||
               name.find("fireescape") != std::string::npos ||
               name.find("fire_escape") != std::string::npos ||
               name.find("fire-escape") != std::string::npos;
    }

    // Diagnostic override: comma-separated exact material basenames. No
    // wildcard or substring matches, so ordinary textures remain unaffected.
    inline bool ListedMaterial(const std::string& path, const char* list)
    {
        if (!list || !*list) return false;
        const std::string name = MaterialName(path);
        const std::string entries(list);
        size_t start = 0;
        while (start < entries.size())
        {
            const size_t end = entries.find(',', start);
            const std::string entry = entries.substr(start, end == std::string::npos
                                                     ? end : end-start);
            const size_t first = entry.find_first_not_of(" \t");
            if (first != std::string::npos)
            {
                const size_t last = entry.find_last_not_of(" \t");
                if (name == MaterialName(entry.substr(first,last-first+1))) return true;
            }
            if (end == std::string::npos) break;
            start = end+1;
        }
        return false;
    }

    struct Box { float lo[3], hi[3]; };

    inline bool Valid(const Box& box)
    {
        for (int k = 0; k < 3; ++k)
            if (!std::isfinite(box.lo[k]) || !std::isfinite(box.hi[k]) ||
                box.lo[k] > box.hi[k]) return false;
        return true;
    }

    inline bool PolyBox(const LTWorldModelHeader& model, const LTWorldPoly& poly, Box& box)
    {
        if (poly.m_Verts.size() < 3) return false;
        for (size_t i = 0; i < poly.m_Verts.size(); ++i)
        {
            const unsigned p = poly.m_Verts[i].m_nPoint;
            if (p >= model.m_Points.size()) return false;
            for (int k = 0; k < 3; ++k)
            {
                const float v = model.m_Points[p].m_Pos[k];
                if (!std::isfinite(v)) return false;
                if (!i) box.lo[k] = box.hi[k] = v;
                else
                {
                    box.lo[k] = std::min(box.lo[k], v);
                    box.hi[k] = std::max(box.hi[k], v);
                }
            }
        }
        return true;
    }

    // Only whole polygons in the authored climbing volume's vicinity qualify.
    // The padding covers the visual rails behind the player-trigger brush.
    // An ordinary wall extending past the ladder does not qualify.
    inline bool FitsVolume(const Box& poly, const Box& volume)
    {
        if (!Valid(poly) || !Valid(volume)) return false;
        const float pad[] = {16.0f, 4.0f, 16.0f};
        for (int k = 0; k < 3; ++k)
            if (poly.lo[k] < volume.lo[k] - pad[k] ||
                poly.hi[k] > volume.hi[k] + pad[k]) return false;
        return true;
    }

    // Unnamed opaque materials may still form thin individual ladder rungs.
    // Do not admit surrounding broad floor or wall panels on this evidence.
    inline bool NarrowRung(const Box& box)
    {
        if (!Valid(box)) return false;
        const float x = box.hi[0] - box.lo[0];
        const float y = box.hi[1] - box.lo[1];
        const float z = box.hi[2] - box.lo[2];
        return y <= 12.0f && std::min(x, z) <= 12.0f &&
               std::max(x, z) >= 8.0f;
    }

    inline bool SurfaceEligible(unsigned flags)
    {
        return !(flags & ((1u << 2) | (1u << 4))); // invisible / sky
    }

    // Confirmed by the WORLD-PICK trace and the isolated 129:1 in-game test.
    // Scope the exception to the actual rung card, not all transparent
    // metal materials (the latter would double-render some fence brushes).
    // Use the model name rather than its ordinal, which can vary by build.
    inline bool ConfirmedRungCard(const std::string& world,
                                  const std::string& model, size_t surface,
                                  const std::string& material, unsigned flags)
    {
        if (surface != 1 || !(flags & (1u << 3)) || !SurfaceEligible(flags))
            return false;
        const std::string level = MaterialName(world);
        return (level == "m06s01" || level == "m06s01.dat") &&
               CanonicalPath(model) == "translucentworldmodel28" &&
               CanonicalPath(material) == "tex/trans/transmt01/trmt0049.dtx";
    }

    // WORLD-PICK found the two lattice covers on surface 0 of these
    // translucent brushes. The isolated 111:0,112:0 override was confirmed
    // in gameplay. Both Berlin stages appeared in the trace session, so
    // allow either level only when the exact model/material/surface matches.
    // The same material is used by Door8: never select by texture alone.
    inline bool ConfirmedCoverCard(const std::string& world,
                                   const std::string& model, size_t surface,
                                   const std::string& material, unsigned flags)
    {
        if (surface != 0 || !(flags & (1u << 3)) || !SurfaceEligible(flags))
            return false;
        const std::string level = MaterialName(world);
        if (level != "m06s02" && level != "m06s02.dat" &&
            level != "m06s03" && level != "m06s03.dat") return false;
        const std::string name = CanonicalPath(model);
        return (name == "translucentworldmodel14" ||
                name == "translucentworldmodel15") &&
               CanonicalPath(material) == "tex/trans/transwd01/trwd0017.dtx";
    }
}
#endif
