#include "scale.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vtw {

namespace {

constexpr int GREY = 170;

std::string label_for(double miles) {
    char text[32];
    if (miles >= 1) std::snprintf(text, sizeof text, "%.0f mi", miles);
    else std::snprintf(text, sizeof text, "%.1f mi", miles);
    return text;
}

}  // namespace

ScaleBar scale_bar(const View& view) {
    ScaleBar bar;
    if (view.cols() <= 0 || !(view.km_per_col() > 0) || !std::isfinite(view.km_per_col())) return bar;
    const double miles_per_col = view.km_per_col() * MILES_PER_KM;
    const double most = std::min<double>(SCALE_MAX_COLS, view.cols() / 4.0);
    double best = 0;
    for (int power = -1; power <= 4; power++)
        for (double m : {1.0, 2.0, 5.0}) {
            const double miles = m * std::pow(10.0, power);
            if (miles / miles_per_col <= most && miles > best) best = miles;
        }
    if (best <= 0 || best / miles_per_col < SCALE_MIN_COLS) return bar;
    bar.miles = best;
    bar.cols = best / miles_per_col;
    bar.label = label_for(best);
    return bar;
}

int scale_row(const vtscreen::Picture& picture) { return picture.rows >= 4 ? picture.rows - 2 : -1; }

int scale_pen_cells(double bar_pixels, int cell_w) {
    if (cell_w <= 0) return 0;
    return (int)std::ceil((bar_pixels + 2) / cell_w);
}

int scale_col(int total_cells, int picture_cols, int limit) {
    int col = (picture_cols - total_cells) / 2;
    if (col + total_cells > limit - 1) col = limit - 1 - total_cells;
    return std::max(1, col);
}

void draw_scale(const View& view, vtscreen::Picture& picture, bool as_letters, int cell_w, int limit) {
    const ScaleBar bar = scale_bar(view);
    const int row = scale_row(picture);
    if (bar.miles <= 0 || row < 0) return;
    int cells;
    if (as_letters) cells = std::max(2, (int)std::lround(bar.cols));
    else cells = scale_pen_cells(bar.cols * cell_w, cell_w);
    if (cells <= 0) return;
    const int col = scale_col(cells + 1 + (int)bar.label.size(), picture.cols, limit);
    if (as_letters) {
        std::string line = "├";
        for (int i = 0; i < cells - 2; i++) line += "─";
        line += "┤";
        picture.text(row, col, line, GREY, GREY, GREY);
    }
    picture.text(row, col + cells + 1, bar.label, GREY, GREY, GREY);
}

std::shared_ptr<const vtpen::Drawing> make_scale_bar(double bar_pixels, int width, int height, bool white) {
    if (width <= 0 || height <= 0 || !(bar_pixels > 0)) return nullptr;
    auto drawing = std::make_shared<vtpen::Drawing>(width, height);
    const uint8_t level = white ? 255 : 200;
    drawing->set_colour({level, level, level});
    drawing->set_thickness(1);
    const double x0 = 1, x1 = 1 + bar_pixels, y = height / 2.0, tick = height * 0.2;
    drawing->line({x0, y}, {x1, y});
    drawing->line({x0, y - tick}, {x0, y + tick});
    drawing->line({x1, y - tick}, {x1, y + tick});
    return drawing;
}

void ScalePen::update(const View& view, vtscreen::Picture& picture, int cell_w, int cell_h, bool white, int limit) {
    const ScaleBar bar = scale_bar(view);
    const int row = scale_row(picture);
    if (bar.miles <= 0 || row < 0 || cell_w <= 0 || cell_h <= 0) {
        drawing_.reset();
        return;
    }
    const double pixels = bar.cols * cell_w;
    const int col = scale_col(scale_pen_cells(pixels, cell_w) + 1 + (int)bar.label.size(), picture.cols, limit);
    if (!drawing_ || pixels != pixels_ || cell_w != cell_w_ || cell_h != cell_h_ || row != row_ || white != white_ || col != col_) {
        col_ = col;
        pixels_ = pixels; cell_w_ = cell_w; cell_h_ = cell_h; row_ = row; white_ = white;
        cells_ = scale_pen_cells(pixels, cell_w);
        drawing_ = make_scale_bar(pixels, cells_ * cell_w, cell_h, white);
    }
    if (drawing_) picture.place_drawing(drawing_, row, col, 1, cells_);
}

}  // namespace vtw
