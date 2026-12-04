// The go-to prompt: press / and type the name of a city or of a place you saved, or a latitude and
// longitude (see coords.h). The names that match are listed, your own places first and then the cities (the
// biggest first); Up and Down choose one, Enter moves the view there and Escape gives up. With nothing typed
// your own places are listed. On one of yours, Tab opens its card to change it and Delete removes it, after
// asking. The cities come from the base map's own list, so it all works offline and asks nobody anything.
#pragma once

#include <string>
#include <vector>

#include "basemap.h"
#include "keys.h"
#include "my_places.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

constexpr size_t MAX_SUGGESTIONS = 6;            // cities are only listed up to this many, and this many lines are shown
constexpr size_t MAX_TYPED = 32;
constexpr double ZOOM_ON_JUMP_KM = 150;          // a jump from further out than this zooms in this far
constexpr double JUMP_ZOOM_LIMIT_KM = 400;

struct PromptState {
    bool active = false;
    std::string typed;
    int selected = 0;
    bool confirming = false;                     // "delete it?" is being asked about the selected place
    int target = -1;                             // which saved place EditPlace or DeletePlace is about
};

// The cities whose names match what was typed (ignoring case): those that start with it first, then
// those that contain it, the biggest first within each. At most max are returned.
std::vector<const MapPlace*> match_places(const BaseMap& map, const std::string& typed, size_t max = MAX_SUGGESTIONS);

// One line of the list: a saved place (mine is its number) or a city (mine is -1).
struct Suggestion {
    std::string name;
    GeoPoint at;
    int mine = -1;
    double zoom_km = 0;                          // saved places only
};

// What is listed for what was typed: your own places that match (those that start with it first, in the order of
// the alphabet), then cities up to MAX_SUGGESTIONS lines in all. With nothing typed, all your places. Nothing
// while coordinates are being typed.
std::vector<Suggestion> suggestions(const BaseMap& map, const std::vector<MyPlace>* mine, const std::string& typed);

// EditPlace closes the prompt; DeletePlace leaves it open. Both name the place in prompt.target.
enum class PromptResult { Stay, Cancelled, Jumped, EditPlace, DeletePlace };

// A key pressed while the prompt is open. Enter on a match, or on coordinates, moves the view there (and
// closes the prompt); Escape closes it.
PromptResult prompt_key(PromptState& prompt, const Key& key, const BaseMap& map, View& view,
                        const std::vector<MyPlace>* mine = nullptr);

// Draw the prompt over the lower left of the picture: the matches, and the line being typed.
void draw_prompt(const PromptState& prompt, const BaseMap& map, vtscreen::Picture& picture,
                 const std::vector<MyPlace>* mine = nullptr);

}  // namespace vtw
