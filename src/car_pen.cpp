#include "car_pen.h"

#include <algorithm>
#include <cmath>

namespace vtw {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double LINE_ALLOWANCE = 3;               // pixels past the tip and corners that the cells cover (the line is wider than a point, and ReGIS rounds)

// The arrow pointing up, in units of its size, middle at (0, 0), y down: the tip, the right and left corners at the back, and
// the notch between them.
struct Local { double x, y; };
constexpr Local TIP{0, -1}, RIGHT{0.55, 0.8}, NOTCH{0, 0.4}, LEFT{-0.55, 0.8};

}  // namespace

CarArrowSpot car_arrow_spot(double x, double y, double size, int cell_w, int cell_h, int cols, int rows) {
    CarArrowSpot spot;
    if (cell_w <= 0 || cell_h <= 0 || cols <= 0 || rows <= 0 || !std::isfinite(x) || !std::isfinite(y)) return spot;
    const double reach = size + LINE_ALLOWANCE;
    const int first_col = std::max(0, (int)std::floor((x - reach) / cell_w));
    const int last_col = std::min(cols - 1, (int)std::floor((x + reach) / cell_w));
    const int first_row = std::max(0, (int)std::floor((y - reach) / cell_h));
    const int last_row = std::min(rows - 1, (int)std::floor((y + reach) / cell_h));
    if (last_col < first_col || last_row < first_row) return spot;
    spot.col = first_col;
    spot.row = first_row;
    spot.cols = last_col - first_col + 1;
    spot.rows = last_row - first_row + 1;
    return spot;
}

std::shared_ptr<const vtpen::Drawing> make_car_arrow(double x, double y, double angle_degrees, double size, int width, int height) {
    if (width <= 0 || height <= 0) return nullptr;
    const double angle = angle_degrees * PI / 180.0;
    const double c = std::cos(angle), s = std::sin(angle);
    auto at = [&](Local p) {                                   // turned clockwise on the screen (y is down), then put in place
        return vtpen::Point{x + size * (p.x * c - p.y * s), y + size * (p.x * s + p.y * c)};
    };
    auto drawing = std::make_shared<vtpen::Drawing>(width, height);
    drawing->set_colour({255, 255, 255});
    drawing->set_thickness(1);
    drawing->fill_polygon({at(TIP), at(RIGHT), at(NOTCH)});        // two triangles, since each is convex
    drawing->fill_polygon({at(TIP), at(NOTCH), at(LEFT)});
    drawing->polygon({at(TIP), at(RIGHT), at(NOTCH), at(LEFT)});   // and the outline, which keeps the points sharp
    return drawing;
}

std::shared_ptr<const vtpen::Drawing> make_car_stop(double x, double y, double radius, int width, int height) {
    if (width <= 0 || height <= 0) return nullptr;
    auto drawing = std::make_shared<vtpen::Drawing>(width, height);
    drawing->set_colour({255, 255, 255});
    drawing->set_thickness(1);
    drawing->fill_circle(x, y, radius);
    drawing->circle(x, y, radius);                             // the outline keeps the edge round
    return drawing;
}

void CarPen::update(const View& view, const Car& car, vtscreen::Picture& picture, int cell_w, int cell_h) {
    if (cell_w <= 0 || cell_h <= 0 || !car.visible()) {
        drawing_.reset();
        return;
    }
    const bool stopped = !car.arrow();                           // slow, or no direction: a dot
    double col, row;
    view.to_cell(car.position(), col, row);
    Key key;
    key.x = col * cell_w;
    key.y = row * cell_h;
    double angle = std::fmod(car.heading() - view.heading(), 360.0);
    if (angle < 0) angle += 360.0;
    key.angle = stopped ? 0.0 : std::fmod(std::round(angle / CAR_ARROW_STEP_DEGREES) * CAR_ARROW_STEP_DEGREES, 360.0);
    key.stopped = stopped;
    key.cell_w = cell_w;
    key.cell_h = cell_h;
    key.cols = view.cols();
    key.rows = view.rows();

    if (!drawing_ || !(key == key_)) {                           // the same drawing is kept while nothing changed: a new one is sent again
        const double size = (stopped ? CAR_STOP_ROWS : CAR_ARROW_ROWS) * cell_h;
        spot_ = car_arrow_spot(key.x, key.y, size, cell_w, cell_h, key.cols, key.rows);
        key_ = key;
        if (spot_.rows <= 0) drawing_ = nullptr;
        else if (stopped) drawing_ = make_car_stop(key.x - spot_.col * cell_w, key.y - spot_.row * cell_h, size, spot_.cols * cell_w, spot_.rows * cell_h);
        else drawing_ = make_car_arrow(key.x - spot_.col * cell_w, key.y - spot_.row * cell_h, key.angle, size, spot_.cols * cell_w, spot_.rows * cell_h);
    }
    if (drawing_) picture.place_drawing(drawing_, spot_.row, spot_.col, spot_.rows, spot_.cols);
}

}  // namespace vtw
