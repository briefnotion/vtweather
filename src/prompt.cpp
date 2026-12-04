#include "prompt.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "coords.h"

namespace vtw {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string trimmed(const std::string& s) {
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos) return "";
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

std::string degrees_text(double value, char positive, char negative) {
    char text[24];
    std::snprintf(text, sizeof text, "%.1f%c", std::fabs(value), value >= 0 ? positive : negative);
    return text;
}

}  // namespace

std::vector<const MapPlace*> match_places(const BaseMap& map, const std::string& typed, size_t max) {
    const std::string wanted = lower(trimmed(typed));
    std::vector<const MapPlace*> starts, contains;
    if (wanted.empty()) return {};
    for (const MapPlace& place : map.places) {
        const size_t at = lower(place.name).find(wanted);
        if (at == 0) starts.push_back(&place);
        else if (at != std::string::npos) contains.push_back(&place);
    }
    auto bigger = [](const MapPlace* a, const MapPlace* b) { return a->population > b->population; };
    std::stable_sort(starts.begin(), starts.end(), bigger);
    std::stable_sort(contains.begin(), contains.end(), bigger);
    starts.insert(starts.end(), contains.begin(), contains.end());
    if (starts.size() > max) starts.resize(max);
    return starts;
}

std::vector<Suggestion> suggestions(const BaseMap& map, const std::vector<MyPlace>* mine, const std::string& typed) {
    std::vector<Suggestion> out;
    if (looks_like_coordinates(typed)) return out;
    const std::string wanted = lower(trimmed(typed));
    if (mine) {
        std::vector<Suggestion> starts, contains;
        for (size_t i = 0; i < mine->size(); i++) {
            const MyPlace& place = (*mine)[i];
            const size_t at = lower(place.name).find(wanted);                // (nothing typed is found at 0 in every name)
            if (at == std::string::npos) continue;
            (at == 0 ? starts : contains).push_back({place.name, place.at, (int)i, place.zoom_km});
        }
        auto by_name = [](const Suggestion& a, const Suggestion& b) { return lower(a.name) < lower(b.name); };
        std::stable_sort(starts.begin(), starts.end(), by_name);
        std::stable_sort(contains.begin(), contains.end(), by_name);
        out = std::move(starts);
        out.insert(out.end(), contains.begin(), contains.end());
    }
    if (out.size() < MAX_SUGGESTIONS)
        for (const MapPlace* city : match_places(map, typed, MAX_SUGGESTIONS - out.size()))
            out.push_back({city->name, GeoPoint{city->lat / MAP_UNITS_PER_DEGREE, city->lon / MAP_UNITS_PER_DEGREE}, -1, 0});
    return out;
}

PromptResult prompt_key(PromptState& prompt, const Key& key, const BaseMap& map, View& view, const std::vector<MyPlace>* mine) {
    const std::vector<Suggestion> found = suggestions(map, mine, prompt.typed);
    const int count = (int)found.size();
    const Suggestion* chosen = count > 0 ? &found[(size_t)std::max(0, std::min(prompt.selected, count - 1))] : nullptr;

    if (prompt.confirming) {                                     // "delete it?": y does, anything else does not
        prompt.confirming = false;
        if (key.kind == KeyKind::Char && (key.ch == 'y' || key.ch == 'Y') && chosen && chosen->mine >= 0) {
            prompt.target = chosen->mine;
            prompt.selected = std::max(0, std::min(prompt.selected, count - 2));
            return PromptResult::DeletePlace;
        }
        return PromptResult::Stay;
    }

    switch (key.kind) {
        case KeyKind::Escape:
            prompt = PromptState();
            return PromptResult::Cancelled;
        case KeyKind::Backspace:
            if (!prompt.typed.empty()) prompt.typed.pop_back();
            prompt.selected = 0;
            return PromptResult::Stay;
        case KeyKind::Char:
            if (key.ch >= 32 && key.ch < 127 && prompt.typed.size() < MAX_TYPED) {
                prompt.typed += key.ch;
                prompt.selected = 0;
            }
            return PromptResult::Stay;
        case KeyKind::Up:
        case KeyKind::Down:
            if (count > 0)
                prompt.selected = (prompt.selected + (key.kind == KeyKind::Down ? 1 : count - 1)) % count;
            return PromptResult::Stay;
        case KeyKind::Tab:
            if (!chosen || chosen->mine < 0) return PromptResult::Stay;
            {
                const int target = chosen->mine;
                prompt = PromptState();
                prompt.target = target;
            }
            return PromptResult::EditPlace;
        case KeyKind::Delete:
            if (chosen && chosen->mine >= 0) prompt.confirming = true;
            return PromptResult::Stay;
        case KeyKind::Enter: {
            GeoPoint to;
            double zoom = 0;                                     // 0: keep the zoom, unless it is far out
            if (looks_like_coordinates(prompt.typed)) {
                std::string why;
                if (!parse_lat_lon(prompt.typed, to, why)) return PromptResult::Stay;
            } else {
                if (!chosen) return PromptResult::Stay;
                to = chosen->at;
                if (chosen->mine >= 0) zoom = chosen->zoom_km;
            }
            view.set_centre(to);
            if (zoom > 0) view.set_zoom_km(zoom);
            else if (view.zoom_km() > JUMP_ZOOM_LIMIT_KM) view.set_zoom_km(ZOOM_ON_JUMP_KM);
            prompt = PromptState();
            return PromptResult::Jumped;
        }
        default:
            return PromptResult::Stay;
    }
}

void draw_prompt(const PromptState& prompt, const BaseMap& map, vtscreen::Picture& picture, const std::vector<MyPlace>* mine) {
    if (!prompt.active) return;
    const int width = std::min(48, picture.cols);
    const int bottom = picture.rows - 1;                             // the typing line is the bottom row
    auto line = [&](int row, std::string text, int r, int g, int b, bool inverse) {
        if (row < 0) return;
        if ((int)text.size() > width) text.resize((size_t)width);
        text.resize((size_t)width, ' ');                             // a solid block, so it reads over the map
        picture.text(row, 0, text, r, g, b, inverse);
    };
    auto where = [](GeoPoint p) { return "  " + degrees_text(p.lat, 'N', 'S') + " " + degrees_text(p.lon, 'E', 'W'); };

    line(bottom, " go to: " + prompt.typed + "_", 255, 235, 150, false);
    int row = bottom - 1;
    if (looks_like_coordinates(prompt.typed)) {
        GeoPoint to;
        std::string why;
        if (!parse_lat_lon(prompt.typed, to, why)) {
            line(row, " " + why, 255, 190, 80, false);
            return;
        }
        std::string note = " Enter to go to" + where(to);
        if (std::fabs(to.lat) > MAX_CENTRE_LATITUDE) note = " the map only reaches 80 degrees";
        line(row, note, 225, 225, 225, false);
        return;
    }
    const std::vector<Suggestion> found = suggestions(map, mine, prompt.typed);
    if (found.empty()) {
        line(row, prompt.typed.empty() ? " type a name or lat, lon. Esc cancels" : " no place like that", 170, 170, 170, false);
        return;
    }
    const int count = (int)found.size();
    const int selected = std::max(0, std::min(prompt.selected, count - 1));
    const Suggestion& chosen = found[(size_t)selected];
    if (prompt.confirming) {
        line(row, " delete " + chosen.name + "?  y / n", 255, 190, 80, false);
        return;
    }
    if (chosen.mine >= 0) line(row--, " Tab change, Delete remove", 150, 150, 160, false);
    // the best match nearest the typing line, the rest above it; a long list scrolls with the choice
    const int first = std::max(0, selected - (int)MAX_SUGGESTIONS + 1);
    for (int i = first; i < count && i < first + (int)MAX_SUGGESTIONS; i++, row--) {
        const Suggestion& s = found[(size_t)i];
        const bool own = s.mine >= 0;
        line(row, (own ? " * " : "   ") + s.name + where(s.at), own ? 120 : 225, own ? 235 : 225, own ? 235 : 225, i == selected);
    }
}

}  // namespace vtw
