// The graticule: lines of latitude and longitude, shown with g. (It began as a stand-in for the map, to show
// that the View puts things in the right place.)
#pragma once

#include "cell_grid.h"
#include "layers.h"
#include "settings.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

void draw_graticule(const View& view, const CellGrid& grid, vtscreen::Picture& picture, LayerBlend& blend);

}  // namespace vtw
