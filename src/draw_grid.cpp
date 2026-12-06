#include "draw_grid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vtw {

namespace {

constexpr double KM_PER_DEGREE = 111.32;           // of latitude, or of longitude at the equator
constexpr double PI = 3.14159265358979323846;
constexpr double LINE_BRIGHTNESS = 0.18;
constexpr double CROSSING_BRIGHTNESS = 0.26;
constexpr int MIN_CELLS_BETWEEN_LINES = 12;

// 1, 2 or 5 times a power of ten, the smallest that is at least x.
double nice_step(double x) {
    const double power = std::pow(10.0, std::floor(std::log10(x)));
    for (double m : {1.0, 2.0, 5.0, 10.0})
        if (m * power >= x) return m * power;
    return 10 * power;
}

std::string degrees_text(double value, char positive, char negative, int decimals) {
    char text[32];
    std::snprintf(text, sizeof text, "%.*f%c", decimals, std::fabs(value),
                  value >= 0 ? positive : negative);
    return text;
}

// Does a line of this grid (multiples of step) pass through [low, high]?
bool line_between(double low, double high, double step) {
    if (high - low > 180) return false;                      // wrapped round the date line
    return std::floor(low / step) != std::floor(high / step);
}

// Degrees between the lines. From the ground distance at the centre, not from two points on the screen, so that it does
// not change when the map is turned.
double graticule_step(const View& view) {
    const double lon_per_col = view.km_per_col() / (KM_PER_DEGREE * std::cos(view.centre().lat * PI / 180.0));
    return nice_step(MIN_CELLS_BETWEEN_LINES * lon_per_col);
}

constexpr int LINE_SEGMENTS = 64;                  // each line is followed in this many steps
constexpr int MOST_LINES = 200;                    // of each kind (far more than a screen can hold)

}  // namespace

std::vector<std::vector<CellPoint>> graticule_lines(const View& view) {
    std::vector<std::vector<CellPoint>> lines;
    const double step = graticule_step(view);
    const GeoBox box = view.box(0.05);
    if (!(step > 0) || !std::isfinite(step) || !(box.east - box.west <= 180) || !(box.east > box.west) || !(box.north > box.south)) return lines;
    auto follow = [&](bool along_lat, double fixed) {      // along_lat: a line of latitude (fixed), going east
        std::vector<CellPoint> line;
        for (int i = 0; i <= LINE_SEGMENTS; i++) {
            const double t = (double)i / LINE_SEGMENTS;
            const GeoPoint place = along_lat ? GeoPoint{fixed, box.west + t * (box.east - box.west)}
                                             : GeoPoint{box.south + t * (box.north - box.south), fixed};
            CellPoint p;
            view.to_cell(place, p.col, p.row);
            line.push_back(p);
        }
        lines.push_back(std::move(line));
    };
    const long first_lat = (long)std::ceil(box.south / step), last_lat = (long)std::floor(box.north / step);
    for (long k = first_lat, n = 0; k <= last_lat && n < MOST_LINES; k++, n++) follow(true, k * step);
    const long first_lon = (long)std::ceil(box.west / step), last_lon = (long)std::floor(box.east / step);
    for (long k = first_lon, n = 0; k <= last_lon && n < MOST_LINES; k++, n++) follow(false, k * step);
    return lines;
}

void draw_graticule(const View& view, const CellGrid& grid, vtscreen::Picture& picture, LayerBlend& blend, bool lines) {
    GraticuleCache cache;
    cache.draw(view, grid, picture, blend, lines);
}

void GraticuleCache::draw(const View& view, const CellGrid& grid, vtscreen::Picture& picture, LayerBlend& blend, bool lines) {
    if (!have_ || grid_id_ != grid.id()) {
        have_ = true;
        grid_id_ = grid.id();
        cells_.clear();
        labels_.clear();
        const int cols = grid.cols(), rows = grid.rows();
        const double step = graticule_step(view);
        const int decimals = std::max(0, -(int)std::floor(std::log10(step) + 1e-9));
        std::vector<long> labelled_lat, labelled_lon;         // which lines have their label already
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                const GeoBox cell = grid.box(c, r);
                const bool lat_line = line_between(cell.south, cell.north, step);
                const bool lon_line = line_between(cell.west, cell.east, step);
                if (!lat_line && !lon_line) continue;
                cells_.push_back({r, c, lat_line && lon_line});

                // labels: latitudes down the left edge, longitudes along the bottom. A line that is slanted (the map turned) passes
                // through several cells of the edge, and is labelled once, at the first.
                if (lat_line && c == 0) {
                    const long index = (long)std::floor(cell.north / step);
                    if (std::find(labelled_lat.begin(), labelled_lat.end(), index) == labelled_lat.end()) {
                        labelled_lat.push_back(index);
                        labels_.push_back({r, 0, degrees_text(index * step, 'N', 'S', decimals)});
                    }
                }
                if (lon_line && r == rows - 1) {
                    const long index = (long)std::floor(cell.east / step);
                    if (std::find(labelled_lon.begin(), labelled_lon.end(), index) == labelled_lon.end()) {
                        labelled_lon.push_back(index);
                        labels_.push_back({r, c + 1, degrees_text(index * step, 'E', 'W', decimals)});
                    }
                }
            }
        }
    }
    if (lines)
        for (const Cell& cell : cells_)
            blend.add(cell.row, cell.col, Layer::Grid, cell.crossing ? CROSSING_BRIGHTNESS : LINE_BRIGHTNESS, 90, 135, 175);
    for (const Label& label : labels_) picture.text(label.row, label.col, label.text, 110, 160, 205);
}

// Retired: the + for the home place in the settings. Saved places (draw_places.h) took its place.
#if 0
void draw_marker(const View& view, GeoPoint place, vtscreen::Picture& picture) {
    double col, row;
    view.to_cell(place, col, row);
    if (col < 0 || row < 0 || col >= view.cols() || row >= view.rows()) return;
    picture.text((int)row, (int)col, "+", 255, 220, 90);
}
#endif

// Retired: the readout in the top left is now the cards (cards.h).
#if 0
void draw_readout(const View& view, const Settings& settings, const std::string& notes,
                  const std::string& radar_status, vtscreen::Picture& picture) {
    char line[160];
    int row = 0;
    picture.text(row++, 1, settings.place_name);
    const GeoPoint c = view.centre();
    std::snprintf(line, sizeof line, "centre %s %s", degrees_text(c.lat, 'N', 'S', 3).c_str(),
                  degrees_text(c.lon, 'E', 'W', 3).c_str());
    picture.text(row++, 1, line);
    std::snprintf(line, sizeof line, "%.0f km across, %.2f km per column", view.zoom_km(),
                  view.km_per_col());
    picture.text(row++, 1, line);
    picture.text(row++, 1, "settings: " + settings.source);
    picture.text(row++, 1, radar_status, 150, 200, 150);
    picture.text(row++, 1, "+ - zoom  arrows move  / go to  r reset  g grid  n names  k key  q quit", 120, 120, 130);

    size_t start = 0;
    while (start < notes.size()) {                           // one amber line per note
        size_t end = notes.find('\n', start);
        if (end == std::string::npos) end = notes.size();
        picture.text(row++, 1, notes.substr(start, end - start), 255, 190, 80);
        start = end + 1;
    }
}

#endif

}  // namespace vtw
