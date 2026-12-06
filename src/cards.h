// The cards on screen and where they go. A card is the little framed window from card.h; this is
// what each one says and how they are stacked.
//
//   top right      the driving card (the GPS position, speed and heading), when there is a GPS file; under it
//                  the notes card, the warnings from starting up (a settings file that was not found, say),
//                  which stays until the first key press; under that the keys card, which is shown at the
//                  start and again for HELP_SECONDS after any key press, so it is there while you are moving
//                  about and goes away when you are not
//   bottom right  the view card (where the map is centred, the radar's scan time and how old it is, which way is up),
//                  always shown
//   top left       the rain card, the key to the rain (k shows and hides it): a line of words and a
//                  strip from light to heavy rain in the cells the rain is drawn with
//
// A card that does not fit under the ones above it is left out; the top right stack never reaches the
// view card at the bottom.
#pragma once

#include <string>

#include "car.h"
#include "card.h"
#include "draw_radar.h"
#include "gps_feed.h"
#include "settings.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

namespace vtw {

constexpr double HELP_SECONDS = 5;         // how long the keys card stays after the last key press

// When the cards that come and go are shown.
struct CardsState {
    double last_key_time = 0;              // the keys card shows at the start, as if a key had just been pressed
    bool notes_dismissed = false;

    void key_pressed(double now) { last_key_time = now; notes_dismissed = true; }
    // not while the go-to prompt is open: it has its own box
    bool help_visible(double now, bool prompt_open) const { return !prompt_open && now - last_key_time < HELP_SECONDS; }
    bool notes_visible(const std::string& notes) const { return !notes_dismissed && !notes.empty(); }
};

// The last line says which way is up: "north up", or with the map turned where north has gone ("heading up, north ↗"),
// or "heading up (north up while slow)" when heading up is on but the map is not turned just now.
Card view_card(const View& view, const Settings& settings, const std::string& radar_status, bool heading_up = false);
Card help_card();
Card notes_card(const std::string& notes);       // one line per note (the notes are separated by newlines)
Card legend_card();                              // the key to the rain
// The key to the rain when the pen draws it as contour lines (see rain_pen.h): the four bands, each with a sample of its fill (dots,
// lines, slanting lines, both ways), in the band's colour, or white if white is true. In colour there is also a strip of the
// background tints, faint rain on the left to severe on the right.
Card pen_legend_card(bool white);
constexpr int PEN_LEGEND_ROWS = 6;               // its height with the frame without colour
constexpr int PEN_LEGEND_COLOUR_ROWS = 7;        // and one more in colour, for the strip
constexpr int PEN_TINT_STRIP = 16;               // the cells in the strip

// The driving card: what the GPS says, in miles per hour and feet. With a fix it has the position, the speed (and
// the heading while the car counts as moving) and the height and satellites; with no fix, or when the data is lost
// or unreadable, it says so in amber. It has no lines (so nothing is drawn) when there is no GPS to talk about: no
// file named, or no file at all. age_seconds is how long ago the file was written. While the map follows the car
// the title says so.
Card driving_card(GpsState state, const GpsFix& fix, const std::string& problem, double age_seconds, const Car& car,
                  bool following = false);

// The first column of the view card (the one in the bottom right), which is as far right as the cards go there.
int view_card_left(const vtscreen::Picture& picture, const View& view, const Settings& settings, const std::string& radar_status, bool heading_up = false);

// Draw the cards that are due: the stack in the top right corner (the driving card if it has lines, the notes, the
// keys), the view card in the bottom right, and the rain card in the top left if show_legend is true and the screen is
// big enough for it. pen_rain says which key to the rain: 0 the letters' (the strip), 1 the pen's lines in colour, 2 the pen's lines
// without colour.
void draw_cards(vtscreen::Picture& picture, const View& view, const Settings& settings, const std::string& notes,
                const std::string& radar_status, bool show_help, bool show_notes, bool show_legend,
                const Card* driving = nullptr, bool heading_up = false, int pen_rain = 0);

}  // namespace vtw
