// vtweather - an overhead map of where you are, with the real-time rain on it, drawn as
// letters in a terminal by vtscreen.
//
// The ground (land, water and coast, from data/basemap.bin) is drawn first, dimly; the grid of
// latitude and longitude (g) and your saved places (m) sit on it. On top of it goes the rain, from
// NOAA's radar. The last radar pictures and where you were looking are kept in a cache folder
// between runs (--no-cache turns that off). The loop is the one from the design:
// setup, then gather, output, show and wait, again and again. The radar picture is fetched on
// a thread of its own (RadarFeed), so nothing here ever waits for the network.
//
//   ./build/vtweather [--settings FILE] [--basemap FILE] [--offline] [--no-cache] [--no-color]
//                     [--fps N] [--cols N --rows N]
//
// Keys: + - zoom, w a s d or arrows move, / go to a place or coordinates, m save a place, g grid, n city names, q quit (all
// of them: input.h). --offline asks the radar service for nothing (for trying the keys, or with no network).

#include <chrono>
#include <cstdio>
#include <string>

#include "basemap.h"
#include "cards.h"
#include "draw_grid.h"
#include "draw_ground.h"
#include "pen_map.h"
#include "pen_support.h"
#include "scale.h"
#include "rain_pen.h"
#include "draw_places.h"
#include "draw_radar.h"
#include "car.h"
#include "car_pen.h"
#include "gps_feed.h"
#include "ground_map.h"
#include "input.h"
#include "my_places.h"
#include "place_form.h"
#include "layers.h"
#include "orientation.h"
#include "keys.h"
#include "prompt.h"
#include "place_labels.h"
#include "radar_feed.h"
#include "store.h"
#include "settings.h"
#include "view.h"
#include "vtscreen/vtscreen.h"

int main(int argc, char** argv) {
    // setup
    const std::string settings_path = vtw::take_settings_option(argc, argv);
    const std::string basemap_path = vtw::take_settings_option(argc, argv, "--basemap");
    const bool offline = vtw::take_flag(argc, argv, "--offline");
    const bool no_cache = vtw::take_flag(argc, argv, "--no-cache");
    const bool no_pen = vtw::take_flag(argc, argv, "--no-pen");
    vtscreen::Options options;
    int rc = vtscreen::parse_options(argc, argv, options);
    if (rc >= 0) return rc;
    if (options.still) {
        std::fprintf(stderr, "vtweather: --still is not supported\n");
        return 2;
    }
    int cols, rows;
    if (!vtscreen::resolve_size(options, cols, rows)) return 1;

    // What the terminal can draw the map's lines with (ReGIS, else Sixel, else letters). Asked once, before the screen is
    // taken over; --no-pen skips it. vtscreen is told, and the Display uses it when it is opened. With --no-color the lines are
    // white (a monochrome screen): the Display is told that its pictures suit that, so it shows them anyway.
    vtw::PenSupport pen_support;
    vtw::PenWatcher pen_watcher;                // asks again when the window is resized, so the support follows the window
    if (!no_pen) {
        vtpen::Capabilities found;
        pen_support = vtw::detect_pen_support(cols, rows, &found);
        pen_watcher.start(found);
    }
    vtw::apply_pen_support(pen_support);

    std::string notes;
    const vtw::Settings settings = vtw::load_settings(settings_path, notes);

    vtw::BaseMap basemap;                    // the land and water; without it the screen has no ground
    {
        const std::string file = vtw::find_basemap_file(basemap_path);
        std::string problem;
        if (file.empty()) notes += "no base map file (data/basemap.bin): there will be no ground\n";
        else if (!vtw::load_basemap(file, basemap, problem)) notes += "base map: " + problem + "\n";
    }
    vtw::MyPlaces my_places;                 // the places you saved, kept next to the settings file
    {
        std::string problem;
        if (!my_places.load(vtw::places_path(settings.source), problem)) notes += "places: " + problem + "\n";
    }
    vtw::GroundMap ground(basemap);
    vtw::PlaceLabels places(basemap);
    vtw::PenMap pen_map(basemap);
    vtw::CarPen car_pen;                         // the car as a drawing (an arrow, or a dot), when the pen is on
    vtw::ScalePen scale_pen;                     // and the scale's bar
    vtw::UiState ui;
    vtw::KeyReader reader;
    vtw::CardsState cards;                   // when the keys card and the notes card are shown

    // the folder for what is kept between runs (none with --no-cache or no home folder)
    const std::string cache_dir = no_cache ? "" : (settings.cache_dir.empty() ? vtw::default_cache_dir() : settings.cache_dir);

    vtw::View view;
    view.set_cell_aspect(settings.cell_aspect);
    view.set_centre(settings.home);
    view.set_zoom_km(settings.zoom_km);
    view.set_size(cols, rows);                     // the map has the whole screen
    vtw::CellGrid grid(view);                      // the earth under each cell, and what is worked out from it, are kept from frame to frame
    vtw::GraticuleCache graticule;
    vtw::RainTints rain_tints;

    // start where you were looking last time, if you want that and there is something remembered
    vtw::ViewState saved_view;
    if (settings.remember_view && !cache_dir.empty() && vtw::load_view_state(cache_dir, saved_view)) {
        view.set_centre(saved_view.centre);
        view.set_zoom_km(saved_view.zoom_km);
        ui.graticule = saved_view.graticule;
        ui.names = saved_view.names;
        ui.legend = saved_view.legend;
    }
    auto current_view_state = [&]() {
        vtw::ViewState state;
        state.centre = view.centre();
        state.zoom_km = view.zoom_km();
        state.graticule = ui.graticule;
        state.names = ui.names;
        state.legend = ui.legend;
        return state;
    };
    vtw::ViewState last_saved = current_view_state();
    double last_save_time = 0;

    // asks for the first picture on the first frame (not at all with --offline)
    vtw::RadarStore store(cache_dir);
    const double unix_at_start = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    vtw::RadarFeed radar(settings, cache_dir.empty() ? nullptr : &store, unix_at_start);
    radar.set_offline(offline);

    vtw::GpsFeed gps(settings.gps_file);       // the car's position, from the file rasfled2 writes
    vtw::HeadingSmoother heading;               // eases the map round when it is heading up
    double last_frame_time = 0;
    vtw::Car car(settings.moving_mph);         // what the map shows of it: an arrow when moving, a + (held in place) when slow

    vtscreen::Display display;
    display.pictures_without_colour = true;           // the pen map is white without colour
    display.open(options, cols, rows);
    display.start();
    vtscreen::Picture picture;

    while (!display.stopping()) {
        const double t = display.time();

        // gather: the window may have been resized
        if (vtscreen::follow_resize(display, options, cols, rows)) {
            display.resize(cols, rows);
            view.set_size(cols, rows);
            pen_watcher.ask();                         // the sizes in pixels are old now; the answers come back with the keys
        }

        // gather: keys, which become commands on the view (or typing, while the go-to prompt is open). The terminal's answers about its
        // new size come back the same way: they are taken out here, and the pen support is worked out again from them.
        std::string typed;
        for (char c; (c = display.next_key()) != 0;) typed += c;
        typed = pen_watcher.feed(typed);
        if (pen_watcher.changed()) {
            pen_support = pen_watcher.support(cols, rows);
            vtw::apply_pen_support(display, pen_support);
        }
        for (char c : typed) reader.feed(c);
        reader.flush();
        for (vtw::Key key; reader.next(key);) {
            cards.key_pressed(t);
            if (ui.form.active) {                      // the card for saving a place takes every key
                vtw::MyPlace made;
                if (vtw::place_form_key(ui.form, key, made) == vtw::FormResult::Save) {
                    std::string why;
                    const bool saved = ui.form.editing >= 0 ? my_places.replace(ui.form.editing, made, why) : my_places.add(made, why);
                    if (saved) ui.form = vtw::PlaceForm();
                    else ui.form.error = why;
                }
            } else if (ui.prompt.active) {
                const vtw::PromptResult result = vtw::prompt_key(ui.prompt, key, basemap, view, &my_places.all());
                vtw::apply_prompt_result(result, ui);
                const int target = ui.prompt.target;
                if (result == vtw::PromptResult::EditPlace) ui.form = vtw::edit_place_form(my_places.all()[(size_t)target], target);
                if (result == vtw::PromptResult::DeletePlace) {
                    std::string why;
                    if (!my_places.remove(target, why)) { notes += "places: " + why + "\n"; cards.notes_dismissed = false; }
                }
            } else {
                vtw::apply_command(vtw::command_for_event(key), view, settings, ui);
            }
        }
        const bool typing = ui.prompt.active || ui.form.active;
        display.quit_on_q = !typing;                  // while typing, a q is a letter

        // gather: where the car is, and the map follows it if it is meant to
        const double unix_now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
        gps.update(unix_now);
        car.update(gps.state(), gps.fix());
        view.set_heading(heading.update(vtw::heading_target(ui.heading_up, ui.follow, car), t - last_frame_time));
        last_frame_time = t;
        vtw::follow_car(ui.follow, car, view);

        // gather: a new radar picture, if one has arrived, and a request if it is time
        radar.update(view, t);

        // output
        picture.init(rows - 1, cols);                 // (the library adds one: rows rows in all)
        if (!grid.built_for(view)) grid = vtw::CellGrid(view);        // kept while the view is the same, with what is worked out from it
        vtw::LayerBlend blend(picture);               // where layers overlap, the cell shows it
        ground.update(view);
        // the lines of the map: with the pen where the terminal can show it (and it covers the map), else letters
        const bool pen_on = ui.pen && vtw::pen_covers(pen_support, view.cols(), view.rows());
        vtw::draw_ground(ground, picture, blend, !pen_on);
        if (ui.graticule) graticule.draw(view, grid, picture, blend, !pen_on);       // with the pen only the numbers are letters; the lines are drawn below
        // the rain: letters, or with the pen contour lines (and in colour a dim tint under them)
        if (pen_on) {
            if (options.color) rain_tints.draw(grid, radar.frame(), radar.revision(), picture);
        } else {
            vtw::draw_radar(grid, radar.frame(), blend);
        }
        const std::vector<vtw::LabelSpan> own = vtw::draw_my_places(view, my_places.all(), picture);
        if (ui.names) {
            places.update(view);
            vtw::draw_places(places, picture, &own);
        }
        const int scale_limit = vtw::view_card_left(picture, view, settings, radar.status(t), ui.heading_up);     // the scale is centred, but stays clear of the view card
        vtw::draw_scale(view, picture, !pen_on, pen_support.cell_w, scale_limit);        // the bar is letters, or with the pen drawn below
        vtw::draw_car(view, car, picture, !pen_on);       // with the pen the car is a drawing (below), not a letter
        const vtw::Card driving = vtw::driving_card(gps.state(), gps.fix(), gps.problem(), gps.age(unix_now), car, ui.follow);
        vtw::draw_cards(picture, view, settings, notes, radar.status(t), cards.help_visible(t, typing),
                        cards.notes_visible(notes), ui.legend && radar.has_frame() && !typing,
                        typing ? nullptr : &driving, ui.heading_up, pen_on ? (options.color ? 1 : 2) : 0);
        vtw::draw_prompt(ui.prompt, basemap, picture, &my_places.all());
        if (ui.form.active) vtw::draw_card(picture, vtw::place_form_card(ui.form), vtw::Corner::TopLeft, 0);
        pen_map.update(view, picture, pen_support.cell_w, pen_support.cell_h, t, pen_on, !options.color, &radar.frame(), radar.revision(), ui.graticule);       // after all the text is on the picture
        if (pen_on) scale_pen.update(view, picture, pen_support.cell_w, pen_support.cell_h, !options.color, scale_limit);
        if (pen_on) car_pen.update(view, car, picture, pen_support.cell_w, pen_support.cell_h);      // after the map's drawing, so it is on top
        // show, then wait for the next frame
        display.show(picture, t);
        display.end_frame();

        // remember where you are looking, now and then (and when you leave)
        if (!cache_dir.empty() && settings.remember_view && t - last_save_time >= 30) {
            last_save_time = t;
            const vtw::ViewState now_state = current_view_state();
            std::string ignored;
            if (now_state.centre.lat != last_saved.centre.lat || now_state.centre.lon != last_saved.centre.lon ||
                now_state.zoom_km != last_saved.zoom_km || now_state.graticule != last_saved.graticule ||
                now_state.names != last_saved.names || now_state.legend != last_saved.legend) {
                vtw::save_view_state(cache_dir, now_state, ignored);
                last_saved = now_state;
            }
        }
    }
    if (!cache_dir.empty() && settings.remember_view) {
        std::string ignored;
        vtw::save_view_state(cache_dir, current_view_state(), ignored);
    }
    return 0;
}
