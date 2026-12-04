// Drawing the names on the map: a dot at a city and its name beside it, in a colour that follows the size of
// the city; and your own saved places, a * and the name, in a colour of their own. Both are text cells, so
// they are always readable, also without colour. Your places are shown at every zoom, and a city whose name
// would run into one of them is left out.
#pragma once

#include <vector>

#include "my_places.h"
#include "place_labels.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

// The cells one label takes: these of one row, from and to included.
struct LabelSpan {
    int row = 0, from = 0, to = 0;
};

// Draw the saved places that are on the screen and return the cells they took. The name is to the right of
// the *, or to the left if there is no room there.
std::vector<LabelSpan> draw_my_places(const View& view, const std::vector<MyPlace>& places, vtscreen::Picture& picture);

// A city whose cells touch or sit next to one of `taken` is not drawn.
void draw_places(const PlaceLabels& places, vtscreen::Picture& picture, const std::vector<LabelSpan>* taken = nullptr);

}  // namespace vtw
