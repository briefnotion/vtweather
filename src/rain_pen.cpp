#include "rain_pen.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace vtw {

DashSizes dash_sizes(int cell_w) {
    const double s = std::max(0.5, std::min(3.0, cell_w / 13.0));
    return {2.0 * s, 6.0 * s, 12.0 * s, 6.0 * s, std::max(2.2, 2.4 * s)};
}

FillSizes fill_sizes(int cell_w) {
    const double s = std::max(0.5, std::min(3.0, cell_w / 13.0));
    return {12.0 * s, 12.0 * s, 16.0 * s};
}

namespace {

// Where the lines across a set of rings, at 0, spacing, 2 * spacing ... along the normal of the direction (dx, dy), are inside them
// (even-odd): for each such line, its number, and the pairs of places along the direction where it goes in and out.
struct Crossings {
    std::map<long, std::vector<double>> by_line;
};

Crossings cross_rings(const std::vector<std::vector<CellPoint>>& rings, double dx, double dy, double spacing) {
    Crossings found;
    if (!(spacing > 0)) return found;
    for (const std::vector<CellPoint>& ring : rings) {
        const size_t n = ring.size();
        if (n < 3) continue;
        for (size_t i = 0; i < n; i++) {
            const CellPoint& a = ring[i];
            const CellPoint& b = ring[(i + 1) % n];
            const double ta = a.col * dx + a.row * dy, sa = -a.col * dy + a.row * dx;
            const double tb = b.col * dx + b.row * dy, sb = -b.col * dy + b.row * dx;
            if (sa == sb) continue;
            const double lo = std::min(sa, sb), hi = std::max(sa, sb);
            for (long k = (long)std::ceil(lo / spacing); k * spacing < hi; k++) {       // a line at lo is in, one at hi is not: no crossing is counted twice
                const double s = k * spacing;
                found.by_line[k].push_back(ta + (s - sa) / (sb - sa) * (tb - ta));
            }
        }
    }
    for (auto& line : found.by_line) std::sort(line.second.begin(), line.second.end());
    return found;
}

}  // namespace

std::vector<std::pair<CellPoint, CellPoint>> hatch_rings(const std::vector<std::vector<CellPoint>>& rings, double dx, double dy, double spacing) {
    std::vector<std::pair<CellPoint, CellPoint>> pieces;
    const Crossings found = cross_rings(rings, dx, dy, spacing);
    for (const auto& line : found.by_line) {
        const double s = line.first * spacing;
        for (size_t i = 0; i + 1 < line.second.size(); i += 2) {
            const double t0 = line.second[i], t1 = line.second[i + 1];
            if (!(t1 > t0)) continue;
            pieces.push_back({{t0 * dx - s * dy, t0 * dy + s * dx}, {t1 * dx - s * dy, t1 * dy + s * dx}});
        }
    }
    return pieces;
}

std::vector<CellPoint> dot_rings(const std::vector<std::vector<CellPoint>>& rings, double spacing) {
    std::vector<CellPoint> dots;
    const Crossings found = cross_rings(rings, 1, 0, spacing);
    for (const auto& line : found.by_line) {
        const double row = line.first * spacing;
        for (size_t i = 0; i + 1 < line.second.size(); i += 2)
            for (long m = (long)std::ceil(line.second[i] / spacing); m * spacing < line.second[i + 1]; m++) dots.push_back({m * spacing, row});
    }
    return dots;
}

std::vector<std::vector<CellPoint>> dash_line(const std::vector<CellPoint>& line, double on, double off) {
    std::vector<std::vector<CellPoint>> pieces;
    if (line.size() < 2 || !(on > 0) || !(off >= 0)) return pieces;
    if (off == 0) { pieces.push_back(line); return pieces; }                // no gaps: the line itself
    std::vector<CellPoint> current;
    bool drawing = true;
    double left = on;                                         // what is left of this dash, or of this gap
    current.push_back(line[0]);
    for (size_t i = 1; i < line.size(); i++) {
        CellPoint a = line[i - 1];
        const CellPoint b = line[i];
        double length = std::hypot(b.col - a.col, b.row - a.row);
        while (length > 0) {
            if (length <= left) {                              // the segment ends inside this dash or gap
                if (drawing) current.push_back(b);
                left -= length;
                length = 0;
                break;
            }
            const double t = left / length;
            const CellPoint cut{a.col + t * (b.col - a.col), a.row + t * (b.row - a.row)};
            if (drawing) {
                current.push_back(cut);
                if (current.size() >= 2) pieces.push_back(current);
                current.clear();
            } else {
                current.push_back(cut);
            }
            length -= left;
            a = cut;
            drawing = !drawing;
            left = drawing ? on : off;
        }
    }
    if (drawing && current.size() >= 2) pieces.push_back(current);
    return pieces;
}

std::vector<CellPoint> offset_line(const std::vector<CellPoint>& line, double distance) {
    std::vector<CellPoint> out;
    const size_t n = line.size();
    if (n < 2) return line;
    auto normal = [&](size_t i) {                              // the left-hand normal of segment i to i+1
        const double dx = line[i + 1].col - line[i].col, dy = line[i + 1].row - line[i].row, len = std::hypot(dx, dy);
        return len > 0 ? CellPoint{dy / len, -dx / len} : CellPoint{0, 0};
    };
    for (size_t i = 0; i < n; i++) {
        CellPoint m;
        if (i == 0) m = normal(0);
        else if (i + 1 == n) m = normal(n - 2);
        else {
            const CellPoint a = normal(i - 1), b = normal(i);
            m = {a.col + b.col, a.row + b.row};
            const double len = std::hypot(m.col, m.row);
            if (len > 1e-9) {
                m = {m.col / len, m.row / len};
                const double dot = m.col * a.col + m.row * a.row;       // how far round the bend: the mitre is 1 / dot out
                const double scale = 1.0 / std::max(0.5, dot);
                m = {m.col * scale, m.row * scale};
            } else {
                m = a;                                          // doubled back on itself: no sensible mitre
            }
        }
        out.push_back({line[i].col + m.col * distance, line[i].row + m.row * distance});
    }
    return out;
}

void draw_rain_lines(vtpen::Drawing& drawing, const RainContours& contours, int cols, int rows, int cell_w, int cell_h,
                     const Blocked& blocked, bool white) {
    const DashSizes sizes = dash_sizes(cell_w);
    const FillSizes fills = fill_sizes(cell_w);
    const bool have_cells = blocked.size() == (size_t)cols * (size_t)rows;
    auto is_blocked = [&](double x, double y) {                          // a place (in pixels) outside the map or in a cell with text
        const int col = (int)std::floor(x / cell_w), row = (int)std::floor(y / cell_h);
        return col < 0 || row < 0 || col >= cols || row >= rows || (have_cells && blocked[(size_t)row * cols + col]);
    };
    std::vector<std::vector<CellPoint>> pieces;
    for (int band = 0; band < RAIN_BANDS; band++) {                      // light first: the heavier ones go on top
        if (contours.band[band].empty()) continue;
        const RainStyle style = rain_style(band, white);
        drawing.set_colour({style.r, style.g, style.b});
        drawing.set_thickness(1);

        // the fill: the inside of the band's loops (in pixels), as dots or lines, minus the cells with text
        std::vector<std::vector<CellPoint>> rings;
        for (const ContourLine& line : contours.band[band]) {
            if (!line.closed || line.points.size() < 3) continue;
            std::vector<CellPoint> ring;
            ring.reserve(line.points.size());
            for (const CellPoint& p : line.points) ring.push_back({p.col * cell_w, p.row * cell_h});
            rings.push_back(std::move(ring));
        }
        if (style.fill == FillPattern::Dots) {
            for (const CellPoint& dot : dot_rings(rings, fills.dots))
                if (!is_blocked(dot.col, dot.row)) drawing.line({dot.col, dot.row}, {dot.col + 1, dot.row});
        } else {
            const double spacing = style.fill == FillPattern::Horizontal ? fills.lines : fills.diagonals;
            const double dx = style.fill == FillPattern::Horizontal ? 1 : std::sqrt(0.5);
            const double dy = style.fill == FillPattern::Horizontal ? 0 : (style.fill == FillPattern::Rising ? -std::sqrt(0.5) : std::sqrt(0.5));
            for (const auto& piece : hatch_rings(rings, dx, dy, spacing)) {
                pieces.clear();
                clip_to_cells({{piece.first.col / cell_w, piece.first.row / cell_h}, {piece.second.col / cell_w, piece.second.row / cell_h}},
                              cols, rows, blocked, pieces);
                for (const auto& part : pieces)
                    if (part.size() >= 2) drawing.line({part.front().col * cell_w, part.front().row * cell_h}, {part.back().col * cell_w, part.back().row * cell_h});
            }
        }

        // the outline
        for (const ContourLine& line : contours.band[band]) {
            std::vector<CellPoint> cells = line.points;
            if (line.closed && !cells.empty()) cells.push_back(cells.front());
            pieces.clear();
            clip_to_cells(cells, cols, rows, blocked, pieces);
            for (const std::vector<CellPoint>& piece : pieces) {
                std::vector<CellPoint> px;
                px.reserve(piece.size());
                for (const CellPoint& p : piece) px.push_back({p.col * cell_w, p.row * cell_h});
                auto emit = [&](const std::vector<CellPoint>& l) {
                    std::vector<vtpen::Point> pts;
                    pts.reserve(l.size());
                    for (const CellPoint& p : l) pts.push_back({p.col, p.row});
                    if (pts.size() >= 2) drawing.polyline(pts);
                };
                switch (style.line) {
                    case LineStyle::Solid: emit(px); break;
                    case LineStyle::Dotted: for (const auto& d : dash_line(px, sizes.dot_on, sizes.dot_off)) emit(d); break;
                    case LineStyle::Dashed: for (const auto& d : dash_line(px, sizes.dash_on, sizes.dash_off)) emit(d); break;
                    case LineStyle::Doubled:
                        emit(offset_line(px, sizes.double_gap / 2));
                        emit(offset_line(px, -sizes.double_gap / 2));
                        break;
                }
            }
        }
    }
}

namespace {

// Put a cell's tint on it: the background, and the water's faint letters blanked so that they do not show on it.
void apply_tint(vtscreen::PicCell& cell, int r, int g, int b) {
    cell.alt_lum = 1.0;
    cell.alt_r = r; cell.alt_g = g; cell.alt_b = b;
    if (!cell.text && cell.lum <= 0.1) cell.lum = 0;
}

}  // namespace

void draw_rain_tints(const CellGrid& grid, const RadarFrame& frame, vtscreen::Picture& picture) {
    if (frame.width <= 0) return;
    for (int row = 0; row < grid.rows() && row < picture.rows; row++)
        for (int col = 0; col < grid.cols() && col < picture.cols; col++) {
            const int dbz = frame.strongest_in(grid.box(col, row));
            if (dbz == 0) continue;                                       // any echo, also one too faint for a contour line
            const RainTint tint = rain_tint(dbz);
            apply_tint(picture.at(row, col), tint.r, tint.g, tint.b);
        }
}

void RainTints::draw(const CellGrid& grid, const RadarFrame& frame, uint64_t revision, vtscreen::Picture& picture) {
    if (frame.width <= 0) { have_ = false; return; }
    if (!have_ || grid_id_ != grid.id() || revision_ != revision) {
        cols_ = grid.cols(); rows_ = grid.rows();
        tints_.assign((size_t)cols_ * (size_t)rows_, Tint());
        for (int row = 0; row < rows_; row++)
            for (int col = 0; col < cols_; col++) {
                const int dbz = frame.strongest_in(grid.box(col, row));
                if (dbz == 0) continue;
                const RainTint tint = rain_tint(dbz);
                tints_[(size_t)row * cols_ + col] = Tint{true, (uint8_t)tint.r, (uint8_t)tint.g, (uint8_t)tint.b};
            }
        grid_id_ = grid.id(); revision_ = revision; have_ = true;
    }
    for (int row = 0; row < rows_ && row < picture.rows; row++)
        for (int col = 0; col < cols_ && col < picture.cols; col++) {
            const Tint& t = tints_[(size_t)row * cols_ + col];
            if (t.on) apply_tint(picture.at(row, col), t.r, t.g, t.b);
        }
}

}  // namespace vtw
