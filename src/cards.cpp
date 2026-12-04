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

}  // namespace

Card view_card(const View& view, const Settings& /*settings*/, const std::string& radar_status, bool heading_up) {
    Card card;
    card.title = "vtweather";
    char text[160];
    const GeoPoint centre = view.centre();
    std::snprintf(text, sizeof text, "centre %s %s", degrees_text(centre.lat, 'N', 'S').c_str(),
                  degrees_text(centre.lon, 'E', 'W').c_str());
    card.lines.push_back(plain(text, {170, 170, 170}));
    std::snprintf(text, sizeof text, "%.0f km across, %.2f km per column", view.zoom_km(), view.km_per_col());
    card.lines.push_back(plain(text, {170, 170, 170}));
    card.lines.push_back(plain(radar_status, {150, 200, 150}));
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

void draw_cards(vtscreen::Picture& picture, const View& view, const Settings& settings, const std::string& notes,
                const std::string& radar_status, bool show_help, bool show_notes, bool show_legend,
                const Card* driving, bool heading_up, int pen_rain) {
    const int pen_rows = pen_rain == 1 ? PEN_LEGEND_COLOUR_ROWS : PEN_LEGEND_ROWS;
    const int rows_available = picture.rows - (pen_rain != 0 ? std::max(CARDS_FREE_ROWS_AT_BOTTOM, pen_rows) : CARDS_FREE_ROWS_AT_BOTTOM);
    int offset = 0;
    auto stack = [&](const Card& card) {
        const CardSize size = card_size(card, picture.cols);
        if (size.rows == 0 || offset + size.rows > rows_available) return;
        if (draw_card(picture, card, Corner::TopRight, offset)) offset += size.rows;
    };
    stack(view_card(view, settings, radar_status, heading_up));
    if (show_notes && !notes.empty()) stack(notes_card(notes));      // a warning is never the card left out
    if (show_help) stack(help_card());
    if (show_legend && picture.cols >= LEGEND_MIN_COLS && picture.rows >= LEGEND_MIN_ROWS)
        draw_card(picture, pen_rain == 0 ? legend_card() : pen_legend_card(pen_rain == 2), Corner::BottomRight, 0);
    if (driving != nullptr && !driving->lines.empty()) draw_card(picture, *driving, Corner::BottomLeft, 0);
}

}  // namespace vtw
