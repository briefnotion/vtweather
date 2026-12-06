// The car as a drawn mark, for when the map's lines are drawn with the pen (vtpen): an arrow while it is moving, a round
// dot while it is slow or stopped. A small drawing of its own, on top of the map's, with its middle exactly where the car
// is, and the arrow pointing exactly the way it is going (not in eight steps, and not in whole cells, as the letter arrow
// is). Without the pen the car stays a letter, an arrow or a + (see draw_car in car.h).
//
// It is a drawing apart from the map's so that a moving car does not make the map's lines again: the map's drawing only
// changes when the view or the text on the map does. A drawing is made again only when the car has moved or turned.
#pragma once

#include <memory>

#include "car.h"
#include "view.h"
#include "vtpen_drawing.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

constexpr double CAR_ARROW_ROWS = 1.0;             // how far the tip is from the middle, in text rows (the tail is a little less)
constexpr double CAR_STOP_ROWS = 0.45;              // the radius of the dot, in text rows
constexpr double CAR_ARROW_STEP_DEGREES = 5.0;     // the direction is kept to this step, so a little jitter in it does not redraw it

// The part of the screen the arrow's drawing is put over: whole cells, inside the screen.
struct CarArrowSpot {
    int row = 0, col = 0, rows = 0, cols = 0;
};

// The cells that hold a mark with its middle at (x, y) pixels of the map and its tip, or edge, size pixels from it (a few
// more are taken for the line). Clipped to cols * rows cells; an arrow wholly off the screen has no cells (rows and cols 0).
CarArrowSpot car_arrow_spot(double x, double y, double size, int cell_w, int cell_h, int cols, int rows);

// The arrow, as a drawing of width * height pixels: its middle at (x, y) in them, its tip size pixels from the middle,
// pointing angle degrees clockwise from up. White.
std::shared_ptr<const vtpen::Drawing> make_car_arrow(double x, double y, double angle_degrees, double size, int width, int height);

// The dot, as a drawing of width * height pixels: a white disc of radius pixels with its middle at (x, y) in them.
std::shared_ptr<const vtpen::Drawing> make_car_stop(double x, double y, double radius, int width, int height);

class CarPen {
public:
    // Call once a frame, after the map's drawing is on the picture (so the mark is on top of it). cell_w and cell_h are the
    // terminal's character cell in pixels. Puts the arrow on the picture if the car is moving with a direction, the dot if
    // it is slow, when it is on the screen; otherwise nothing.
    void update(const View& view, const Car& car, vtscreen::Picture& picture, int cell_w, int cell_h);

private:
    struct Key {
        double x = 0, y = 0, angle = 0;
        bool stopped = false;
        int cell_w = 0, cell_h = 0, cols = 0, rows = 0;
        bool operator==(const Key& o) const {
            return x == o.x && y == o.y && angle == o.angle && stopped == o.stopped && cell_w == o.cell_w && cell_h == o.cell_h && cols == o.cols && rows == o.rows;
        }
    };

    Key key_;
    CarArrowSpot spot_;
    std::shared_ptr<const vtpen::Drawing> drawing_;
};

}  // namespace vtw
