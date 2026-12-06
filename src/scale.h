// The scale: a bar along the bottom of the map, in the middle with the distance it stands for in miles ("├────────┤ 10 mi"), so the
// map can be measured by eye. The bar's length is a round number of miles (1, 2 or 5 times a power of ten), the longest
// that fits in a part of the screen's width. Without the pen it is letters, a whole number of cells long (so as near as
// the cells allow); with the pen it is a drawn line with a tick at each end, as long as the miles really are. The
// distance is the ground distance along a row (the map is turned or not, a column is the same width on the ground).
#pragma once

#include <memory>
#include <string>

#include "view.h"
#include "vtpen_drawing.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

constexpr double KM_PER_MILE = 1.609344;
constexpr double MILES_PER_KM = 1.0 / KM_PER_MILE;

constexpr int SCALE_MAX_COLS = 24;                // the bar is never longer than this many cells, nor a quarter of the screen's width
constexpr int SCALE_MIN_COLS = 4;                 // and not shorter than this (with less room there is no scale)
// The scale's row is the one above the last (the grid's numbers use the last).

struct ScaleBar {
    double miles = 0;                             // 0 = no scale (the screen is too small, or the view is nothing)
    double cols = 0;                              // how many columns of the screen the miles take, not a whole number
    std::string label;                            // "10 mi", "0.5 mi"
};

ScaleBar scale_bar(const View& view);

// The bar's row, or -1 if the picture is too small for it.
int scale_row(const vtscreen::Picture& picture);

// Where the bar starts: its cells and the space and label after it (total_cells in all) centred on picture_cols columns, but
// ending before column limit (the left edge of the card in the way), and not before column 1.
int scale_col(int total_cells, int picture_cols, int limit);

// The label, and with as_letters the bar as letters too. With the pen (as_letters false) the label alone is a letter, after
// the room the drawn bar takes (cell_w is the terminal's cell width in pixels, used to find that room). limit is the first
// column the scale must stay clear of (the picture's width if nothing is in the way).
void draw_scale(const View& view, vtscreen::Picture& picture, bool as_letters, int cell_w = 0, int limit = 1 << 30);

// The drawn bar: a line the exact length of the miles, with a tick at each end, width * height pixels.
std::shared_ptr<const vtpen::Drawing> make_scale_bar(double bar_pixels, int width, int height, bool white);

// How many cells wide the drawn bar's drawing is for a bar of this many pixels (a little more than the bar, for its ticks).
int scale_pen_cells(double bar_pixels, int cell_w);

class ScalePen {
public:
    // Call once a frame, after the map's drawing is on the picture. Puts the drawn bar on the picture (or nothing when there
    // is no scale).
    void update(const View& view, vtscreen::Picture& picture, int cell_w, int cell_h, bool white, int limit = 1 << 30);

private:
    double pixels_ = 0;
    int cell_w_ = 0, cell_h_ = 0, row_ = -1, cells_ = 0, col_ = 0;
    bool white_ = false;
    std::shared_ptr<const vtpen::Drawing> drawing_;
};

}  // namespace vtw
