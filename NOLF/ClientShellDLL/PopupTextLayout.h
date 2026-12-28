#ifndef NOLF_POPUP_TEXT_LAYOUT_H
#define NOLF_POPUP_TEXT_LAYOUT_H

#include <algorithm>
#include <string>
#include <vector>

// The in-world popup backdrop and item are projected in 3D. Keep the text
// inside a centered 4:3 reading area rather than stretching its original
// 640x480 layout across the entire widescreen framebuffer.
namespace LTPopupLayout
{
struct Rect { int left, top, right, bottom; };
inline Rect ReadingRect(int w, int h, int layoutLeft, int layoutTop, int layoutRight)
{
    const int safeW = std::min(w, h * 4 / 3);
    const int safeX = (w - safeW) / 2;
    const int margin = std::max(2, safeW / 20);
    const int left = std::max(safeX + margin, safeX + layoutLeft * safeW / 640);
    const int right = std::min(safeX + safeW - margin, safeX + layoutRight * safeW / 640);
    // Leave space for the document's existing 3D icon. Long messages can
    // use the lower part of the panel instead of being clipped to a short
    // legacy text rectangle.
    Rect r = { left, std::min(h * 60 / 100, std::max(h * 44 / 100, layoutTop * h / 480)),
               right, h * 92 / 100 };
    if (r.right - r.left < safeW / 4)
    {
        r.left = safeX + margin;
        r.right = safeX + safeW - margin;
    }
    return r;
}

struct Line { std::string text; int width; };

// Measure with the same bitmap font used to draw. Preserve explicit
// paragraph breaks (including CRLF), wrap at words and split long tokens
// only if necessary. No fixed-size line buffer or approximate line count.
template<class Measure>
std::vector<Line> Wrap(const std::string& text, int limit, Measure measure)
{
    std::vector<Line> lines;
    std::string line;
    auto emit = [&]() {
        lines.push_back({line, measure(line)});
        line.clear();
    };
    for (size_t i = 0; i < text.size(); )
    {
        if (text[i] == '\r' || text[i] == '\n')
        {
            if (text[i++] == '\r' && i < text.size() && text[i] == '\n') ++i;
            emit();
            continue;
        }
        if (text[i] == ' ' || text[i] == '\t') { ++i; continue; }

        const size_t start = i;
        while (i < text.size() && text[i] != ' ' && text[i] != '\t' &&
               text[i] != '\r' && text[i] != '\n') ++i;
        const std::string word = text.substr(start, i - start);
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (measure(candidate) <= limit)
        {
            line = candidate;
            continue;
        }
        if (!line.empty()) emit();
        if (measure(word) <= limit)
        {
            line = word;
            continue;
        }
        for (char c : word)
        {
            if (!line.empty() && measure(line + c) > limit) emit();
            line += c;
        }
    }
    if (!line.empty() || lines.empty()) emit();
    return lines;
}

inline int LinesPerPage(int availableHeight, int pitch, int count)
{
    const int fit = std::max(1, availableHeight / std::max(1, pitch));
    // Reserve a row for the navigation hint only when paging is needed.
    return count <= fit ? fit : std::max(1, fit - 1);
}
}

#endif
