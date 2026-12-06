// CellGrid: the earth under every cell of the screen, worked out once a frame. Several layers
// (the graticule, the rain, later the map) need to know where each cell is; they share this
// instead of each asking the View for every corner again.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view.h"

namespace vtw {

class CellGrid {
public:
    explicit CellGrid(const View& view);

    int cols() const { return cols_; }
    int rows() const { return rows_; }
    GeoPoint corner(int col, int row) const { return corners_[(size_t)row * (cols_ + 1) + col]; }   // 0..cols, 0..rows
    GeoBox box(int col, int row) const;       // the area of a cell: the box round its four corners

    // So that a grid can be kept from frame to frame: is it the grid of this view as it is now? And a number that is
    // different for every grid made, for what is worked out from a grid (the rain's tints, the graticule) to tell if it is
    // still the one it was worked out from.
    bool built_for(const View& view) const;
    uint64_t id() const { return id_; }

private:
    int cols_, rows_;
    GeoPoint centre_;
    double zoom_km_, aspect_, heading_;
    uint64_t id_;
    std::vector<GeoPoint> corners_;
};

}  // namespace vtw
