// The graticule: lines of latitude and longitude, shown with g. (It began as a stand-in for the map, to show
// that the View puts things in the right place.)
#pragma once

#include <vector>

#include "cell_grid.h"
#include "cell_point.h"
#include "layers.h"
#include "settings.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

// lines = false draws only the labels (the numbers down the left and along the bottom), for when the pen draws the lines
// (graticule_lines).
void draw_graticule(const View& view, const CellGrid& grid, vtscreen::Picture& picture, LayerBlend& blend, bool lines = true);

// The same lines as drawn by draw_graticule, as lines of positions in cells (for the pen): one for each line of latitude and
// of longitude that crosses the view, a few cells apart at the least. Straight on the ground, so they are followed in
// short steps and still bend with the map when it is turned.
std::vector<std::vector<CellPoint>> graticule_lines(const View& view);

}  // namespace vtw
