// Drawing the rain's contour lines (see rain_contours.h) with the pen, like the lines of a topo map: one set of lines for each
// band of strength, light first and severe last, so the heavier lines are on top.
//
// Each band is a solid line round its area, and its area is filled with a pattern of thin lines or dots, far enough apart that the
// map shows through: dots for light rain, horizontal lines for moderate, lines slanting up to the right for heavy and down to the
// right for severe. The bands are drawn light first, and the heavier ones are on top, so the area of heavy rain has the dots and the
// horizontal lines and the slanting ones, and severe rain is hatched both ways. In colour each band has its own colour (green,
// yellow, orange, magenta; the cells under the rain also get a dim tint, see draw_rain_tints), and without colour all are
// white. The map's own lines are drawn after the rain, on top of it.
//
// Like the map's lines they are kept out of every cell that has text in it, and cut where they would cross one.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "cell_grid.h"
#include "cell_point.h"
#include "pen_map.h"
#include "radar_frame.h"
#include "rain_contours.h"
#include "rain_style.h"
#include "vtpen_drawing.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

// Cut a line (any units) into dashes: on for `on`, off for `off`, starting with a dash. Each piece has at least two points.
std::vector<std::vector<CellPoint>> dash_line(const std::vector<CellPoint>& line, double on, double off);

// A line beside this one, `distance` away to the left of the way it goes (to the right if negative). A bend is followed by a mitre
// that is never more than twice as far out as the distance.
std::vector<CellPoint> offset_line(const std::vector<CellPoint>& line, double distance);

// The lengths the styles use, in pixels, for cells this wide.
struct DashSizes {
    double dot_on, dot_off, dash_on, dash_off, double_gap;
};
DashSizes dash_sizes(int cell_w);

// How far apart the fill's lines and dots are, in pixels, for cells this wide (wide apart: the map shows through).
struct FillSizes {
    double dots, lines, diagonals;
};
FillSizes fill_sizes(int cell_w);

// The inside of closed lines (any units; the even-odd rule, so a loop inside a loop is a hole), hatched. A line that runs in the
// direction (dx, dy) (a unit vector) is drawn every `spacing` along the way across it; the lines are at the same places for
// every set of rings, so one band's lines carry on into another's. Each piece comes back as two points.
std::vector<std::pair<CellPoint, CellPoint>> hatch_rings(const std::vector<std::vector<CellPoint>>& rings, double dx, double dy, double spacing);

// The inside of closed lines with dots on a square lattice `spacing` apart, whose points are at multiples of the spacing.
std::vector<CellPoint> dot_rings(const std::vector<std::vector<CellPoint>>& rings, double spacing);

// Draw the bands onto a drawing the size of the map in pixels (cols * cell_w by rows * cell_h).
void draw_rain_lines(vtpen::Drawing& drawing, const RainContours& contours, int cols, int rows, int cell_w, int cell_h,
                     const Blocked& blocked, bool white);

// Colour only: the background of each cell with rain in it is tinted by the strength of its strongest echo (rain_tint). Letters and colours
// already on the cell stay. Not drawn without colour.
void draw_rain_tints(const CellGrid& grid, const RadarFrame& frame, vtscreen::Picture& picture);

// The same, kept from frame to frame: which cells have rain and the tint of each are worked out again only when the grid or the
// radar picture is another one (revision changes with every new picture), not every frame.
class RainTints {
public:
    void draw(const CellGrid& grid, const RadarFrame& frame, uint64_t revision, vtscreen::Picture& picture);

private:
    struct Tint {
        bool on = false;
        uint8_t r = 0, g = 0, b = 0;
    };
    bool have_ = false;
    uint64_t grid_id_ = 0, revision_ = 0;
    int cols_ = 0, rows_ = 0;
    std::vector<Tint> tints_;
};

}  // namespace vtw
