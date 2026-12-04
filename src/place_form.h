// The card for saving a place (m) or changing one (Tab on it in the go-to prompt): its name, latitude and
// longitude. A new place starts with the middle of the map, which is the car's position while the map follows
// it. Tab or Down goes to the next field, Up to the one before, Backspace rubs out, Enter saves and Escape
// gives up. The zoom is kept with the place without being asked for: a new one takes the zoom of the moment,
// and a changed one keeps its own.
#pragma once

#include <string>

#include "card.h"
#include "keys.h"
#include "my_places.h"
#include "view.h"

namespace vtw {

constexpr size_t MAX_PLACE_NAME = 24;
constexpr size_t MAX_DEGREES_TYPED = 16;

struct PlaceForm {
    static constexpr int NAME = 0, LAT = 1, LON = 2, FIELDS = 3;

    bool active = false;
    int editing = -1;              // which saved place this changes, or -1 for a new one
    int field = NAME;
    std::string name, lat, lon;
    std::string error;             // why the last Enter did not save
    double zoom_km = 80;
};

PlaceForm new_place_form(const View& view);
PlaceForm edit_place_form(const MyPlace& place, int index);

// Save: the fields make a place, which `place` is now; the caller saves it, and closes the form if that works
// (or puts why not in form.error). Cancelled closes the form.
enum class FormResult { Stay, Cancelled, Save };
FormResult place_form_key(PlaceForm& form, const Key& key, MyPlace& place);

Card place_form_card(const PlaceForm& form);

}  // namespace vtw
