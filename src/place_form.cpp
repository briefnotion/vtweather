#include "place_form.h"

#include <cstdio>

#include "coords.h"

namespace vtw {

namespace {

std::string degrees_field(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.5f", value);
    return text;
}

// Take the last character off, all the bytes of it (a name edited in the file may not be plain ASCII).
void rub_out(std::string& s) {
    while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
    if (!s.empty()) s.pop_back();
}

std::string trimmed(const std::string& s) {
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos) return "";
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

FormResult refuse(PlaceForm& form, int field, const std::string& why) {
    form.field = field;
    form.error = why;
    return FormResult::Stay;
}

}  // namespace

PlaceForm new_place_form(const View& view) {
    PlaceForm form;
    form.active = true;
    form.lat = degrees_field(view.centre().lat);
    form.lon = degrees_field(view.centre().lon);
    form.zoom_km = view.zoom_km();
    return form;
}

PlaceForm edit_place_form(const MyPlace& place, int index) {
    PlaceForm form;
    form.active = true;
    form.editing = index;
    form.name = place.name;
    form.lat = degrees_field(place.at.lat);
    form.lon = degrees_field(place.at.lon);
    form.zoom_km = place.zoom_km;
    return form;
}

FormResult place_form_key(PlaceForm& form, const Key& key, MyPlace& place) {
    std::string& text = form.field == PlaceForm::NAME ? form.name : (form.field == PlaceForm::LAT ? form.lat : form.lon);
    const size_t most = form.field == PlaceForm::NAME ? MAX_PLACE_NAME : MAX_DEGREES_TYPED;
    switch (key.kind) {
        case KeyKind::Escape:
            form = PlaceForm();
            return FormResult::Cancelled;
        case KeyKind::Tab:
        case KeyKind::Down:
            form.field = (form.field + 1) % PlaceForm::FIELDS;
            return FormResult::Stay;
        case KeyKind::Up:
            form.field = (form.field + PlaceForm::FIELDS - 1) % PlaceForm::FIELDS;
            return FormResult::Stay;
        case KeyKind::Backspace:
            rub_out(text);
            form.error.clear();
            return FormResult::Stay;
        case KeyKind::Char:
            if (key.ch >= 32 && key.ch < 127 && text.size() < most) {
                text += key.ch;
                form.error.clear();
            }
            return FormResult::Stay;
        case KeyKind::Enter: {
            MyPlace made;
            made.name = trimmed(form.name);
            made.zoom_km = form.zoom_km;
            std::string why;
            if (made.name.empty()) return refuse(form, PlaceForm::NAME, "give it a name");
            if (!parse_degrees(form.lat, true, made.at.lat, why)) return refuse(form, PlaceForm::LAT, why);
            if (!parse_degrees(form.lon, false, made.at.lon, why)) return refuse(form, PlaceForm::LON, why);
            place = made;
            form.error.clear();
            return FormResult::Save;
        }
        default:
            return FormResult::Stay;
    }
}

Card place_form_card(const PlaceForm& form) {
    Card card;
    card.title = form.editing >= 0 ? "change place" : "save place";
    card.border_colour = {110, 170, 190};
    const Rgb chosen{255, 235, 150}, quiet{150, 150, 160}, text{225, 225, 225};
    const char* names[PlaceForm::FIELDS] = {"name", "lat", "lon"};
    const std::string* values[PlaceForm::FIELDS] = {&form.name, &form.lat, &form.lon};
    for (int i = 0; i < PlaceForm::FIELDS; i++) {
        const bool here = i == form.field;
        CardLine line;
        line.key = std::string(here ? "> " : "  ") + names[i];
        line.text = *values[i] + (here ? "_" : " ");
        line.key_colour = here ? chosen : quiet;
        line.text_colour = here ? chosen : text;
        card.lines.push_back(line);
    }
    card.lines.push_back({"", "Enter save, Esc cancel, Tab next", quiet, quiet});
    if (!form.error.empty()) card.lines.push_back({"", form.error, {255, 190, 80}, {255, 190, 80}});
    return card;
}

}  // namespace vtw
