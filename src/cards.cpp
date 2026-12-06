#include "cards.h"

#include "rain_contours.h"
#include "rain_style.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vtw {

namespace {

std::string degrees_text(double value, char positive, char negative) {
    char text[32];
    std::snprintf(text, sizeof text, "%.3f%c", std::fabs(value), value >= 0 ? positive : negative);
    return text;
}

const Rgb KEY_COLOUR{235, 235, 235};

CardLine plain(const std::string& text, Rgb colour) { return {"", text, KEY_COLOUR, colour}; }
CardLine keyed(const std::string& key, const std::string& text, Rgb colour) { return {key, text, KEY_COLOUR, colour}; }

// The radar's one line cut into two, so the card can be narrow: a failed update has its own line (after "; "), else the line is
// cut at its last ", " that is not inside brackets ("radar: scan 02:58 (08:58Z), 5 min old" -> the scan, and how old it is). A
// line with neither stays whole.
std::vector<std::string> status_lines(const std::string& status) {
    const size_t failure = status.find("; ");
    if (failure != std::string::npos) return {status.substr(0, failure), status.substr(failure + 2)};
    size_t cut = std::string::npos;
    int depth = 0;
    for (size_t i = 0; i < status.size(); i++) {
        if (status[i] == '(') depth++;
        else if (status[i] == ')') depth = std::max(0, depth - 1);
        else if (depth == 0 && status[i] == ',' && i + 1 < status.size() && status[i + 1] == ' ') cut = i;
    }
    if (cut == std::string::npos) return {status};
    return {status.substr(0, cut), status.substr(cut + 2)};
}

}  // namespace

Card view_card(const View& view, const Settings& /*settings*/, const std::string& radar_status, bool heading_up) {
    Card card;
    card.title = "vtweather";
    char text[160];
    const GeoPoint centre = view.centre();
    std::snprintf(text, sizeof text, "centre %s %s", degrees_text(centre.lat, 'N', 'S').c_str(),
                  degrees_text(centre.lon, 'E', 'W').c_str());
    card.lines.push_back(plain(text, {170, 170, 170}));
    for (const std::string& line : status_lines(radar_status)) card.lines.push_back(plain(line, {150, 200, 150}));
    const bool turned = view.heading() > 0.5 && view.heading() < 359.5;
    if (turned) card.lines.push_back(plain(std::string("heading up, north ") + arrow_glyph(0, view.heading()), {170, 170, 170}));
    else card.lines.push_back(plain(heading_up ? "heading up (north up while slow)" : "north up", {170, 170, 170}));
    return card;
}

Card help_card() {
    Card card;
    card.title = "keys";
    const Rgb text{150, 150, 160};
    card.lines = {
        keyed("+ -", "zoom", text),
        keyed("arrows", "move", text),
        keyed("/", "go to", text),
        keyed("m", "save place", text),
        keyed("f", "follow", text),
        keyed("h", "heading up", text),
        keyed("g n", "grid, names", text),
        keyed("k", "key", text),
        keyed("p", "pen map", text),
        keyed("q", "quit", text),
    };
    return card;
}

Card notes_card(const std::string& notes) {
    Card card;
    card.title = "notes";
    card.border_colour = {200, 150, 60};
    card.title_colour = {255, 190, 80};
    size_t start = 0;
    while (start < notes.size()) {                           // one line per note, in amber
        size_t end = notes.find('\n', start);
        if (end == std::string::npos) end = notes.size();
        if (end > start) card.lines.push_back(plain(notes.substr(start, end - start), {255, 190, 80}));
        start = end + 1;
    }
    return card;
}

Card legend_card() {
    Card card;
    card.title = "rain";
    std::string words((size_t)LEGEND_WIDTH, ' ');                  // "light rain" at one end, "heavy" at the other
    const std::string light = "light rain", heavy = "heavy";
    words.replace(0, light.size(), light);
    words.replace((size_t)LEGEND_WIDTH - heavy.size(), heavy.size(), heavy);
    card.lines.push_back(plain(words, {190, 190, 190}));
    for (const RainLook& look : legend_looks()) card.strip.push_back({look.brightness, {look.r, look.g, look.b}});
    return card;
}

Card pen_legend_card(bool white) {
    Card card;
    card.title = "rain";
    const char* names[RAIN_BANDS] = {"light", "moderate", "heavy", "severe"};
    const char* glyphs[RAIN_BANDS] = {"· · · ·", "───────", "╱╱╱╱╱╱╱", "╳╳╳╳╳╳╳"};       // the fills: dots, then lines, then slanting lines, then both ways
    for (int band = 0; band < RAIN_BANDS; band++) {
        const RainStyle style = rain_style(band, white);
        CardLine line;
        line.key = glyphs[band];
        line.text = names[band];
        line.key_colour = {style.r, style.g, style.b};
        line.text_colour = {170, 170, 170};
        card.lines.push_back(line);
    }
    if (!white)
        for (int i = 0; i < PEN_TINT_STRIP; i++) {
            const RainTint tint = rain_tint(5 + (int)std::lround(55.0 * i / (PEN_TINT_STRIP - 1)));       // 5 to 60 dBZ
            card.strip.push_back({0.0, {tint.r, tint.g, tint.b}, true});
        }
    return card;
}

Card driving_card(GpsState state, const GpsFix& fix, const std::string& problem, double age_seconds, const Car& car,
                  bool following) {
    Card card;
    card.title = following ? "driving, following" : "driving";
    if (state == GpsState::Off || state == GpsState::NoFile) return card;       // no lines: nothing to draw

    const Rgb grey{170, 170, 170}, bright{235, 235, 235}, amber{255, 190, 80};
    char text[120];
    std::string position;
    {
        std::snprintf(text, sizeof text, "%s %s", degrees_text(fix.lat, 'N', 'S').c_str(), degrees_text(fix.lon, 'E', 'W').c_str());
        position = text;
    }
    if (state == GpsState::Fix) {
        card.lines.push_back(plain(position, grey));
        std::snprintf(text, sizeof text, "%.0f mph", car.speed_mph());
        std::string speed = text;
        if (car.arrow()) {                                                       // a heading only while moving
            std::snprintf(text, sizeof text, "   heading %.0f° %s", car.heading(), compass_name(car.heading()));
            speed += text;
        }
        card.lines.push_back(plain(speed, bright));
        std::snprintf(text, sizeof text, "%ld ft   %d satellites", std::lround(fix.altitude_m * METERS_TO_FEET), fix.satellites);
        card.lines.push_back(plain(text, grey));
        return card;
    }

    // anything else is a warning, in the amber of the notes card
    card.border_colour = {200, 150, 60};
    card.title_colour = amber;
    if (state == GpsState::NoFix) {
        card.lines.push_back(plain("no fix yet", amber));
        std::snprintf(text, sizeof text, "%d satellites", fix.satellites);
        card.lines.push_back(plain(text, grey));
    } else if (state == GpsState::Stale) {
        std::snprintf(text, sizeof text, "lost, nothing for %d s", (int)std::max(0.0, age_seconds));
        card.lines.push_back(plain(text, amber));
        card.lines.push_back(plain("last known " + position, grey));
    } else {                                                                     // Bad
        card.lines.push_back(plain("unreadable", amber));
        card.lines.push_back(plain(problem, grey));
    }
    return card;
}

int view_card_left(const vtscreen::Picture& picture, const View& view, const Settings& settings, const std::string& radar_status, bool heading_up) {
    return picture.cols - CARD_MARGIN - card_size(view_card(view, settings, radar_status, heading_up), picture.cols).cols;
}

void draw_cards(vtscreen::Picture& picture, const View& view, const Settings& settings, const std::string& notes,
                const std::string& radar_status, bool show_help, bool show_notes, bool show_legend,
                const Card* driving, bool heading_up, int pen_rain) {
    const Card where = view_card(view, settings, radar_status, heading_up);
    const int rows_available = picture.rows - card_size(where, picture.cols).rows;     // the stack keeps clear of the view card
    int offset = 0;
    auto stack = [&](const Card& card) {
        const CardSize size = card_size(card, picture.cols);
        if (size.rows == 0 || offset + size.rows > rows_available) return;
        if (draw_card(picture, card, Corner::TopRight, offset)) offset += size.rows;
    };
    if (driving != nullptr && !driving->lines.empty()) stack(*driving);
    if (show_notes && !notes.empty()) stack(notes_card(notes));      // a warning is never the card left out
    if (show_help) stack(help_card());
    draw_card(picture, where, Corner::BottomRight, 0);
    if (show_legend && picture.cols >= LEGEND_MIN_COLS && picture.rows >= LEGEND_MIN_ROWS)
        draw_card(picture, pen_rain == 0 ? legend_card() : pen_legend_card(pen_rain == 2), Corner::TopLeft, 0);
}

}  // namespace vtw
