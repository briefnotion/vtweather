// How the rain's contour lines look (see rain_pen.h): each band is a solid line, in its own colour or (on a monochrome screen) white,
// round an area filled with its own pattern; in colour the rain's cells are also tinted.
#pragma once

#include <cstdint>

namespace vtw {

enum class LineStyle { Dotted, Dashed, Solid, Doubled };      // (every band's line is solid now; the others are not used)

// What fills a band's area: dots, horizontal lines, lines slanting up to the right, lines slanting down to the right.
enum class FillPattern { Dots, Horizontal, Rising, Falling };

struct RainStyle {
    LineStyle line = LineStyle::Solid;
    FillPattern fill = FillPattern::Dots;
    uint8_t r = 255, g = 255, b = 255;
};

// How a band looks: a solid line and the band's fill, coloured, or white without colour.
RainStyle rain_style(int band, bool white);

// The dim colour a band tints the cells under it (colour only).
struct RainTint {
    int r, g, b;
};
RainTint rain_tint(int band);

}  // namespace vtw
