// Tests for your own places: reading typed coordinates, the file they are kept in, the card for saving and
// changing one, finding them with the go-to prompt (and changing and deleting them from it), and drawing them.
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "check.h"

#include "../src/coords.h"
#include "../src/draw_places.h"
#include "../src/input.h"
#include "../src/my_places.h"
#include "../src/place_form.h"
#include "../src/prompt.h"

namespace {

using vtw::GeoPoint;
using vtw::Key;
using vtw::KeyKind;
using vtw::MyPlace;

Key ch(char c) { Key k; k.kind = KeyKind::Char; k.ch = c; return k; }
Key kind(KeyKind kk) { Key k; k.kind = kk; return k; }

vtw::View make_view(double lat, double lon, double km) {
    vtw::View view;
    view.set_centre({lat, lon});
    view.set_zoom_km(km);
    view.set_size(100, 30);
    return view;
}

std::string slurp(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string row_text(const vtscreen::Picture& picture, int row) {
    std::string s;
    for (int c = 0; c < picture.cols; c++) {
        const vtscreen::PicCell& cell = picture.cell[(size_t)row * picture.cols + c];
        s += cell.text && cell.ch < 127 ? (char)cell.ch : ' ';
    }
    return s;
}

std::string all_text(const vtscreen::Picture& picture) {
    std::string s;
    for (int r = 0; r < picture.rows; r++) s += row_text(picture, r) + "\n";
    return s;
}

void coordinate_tests() {
    std::string why;
    GeoPoint p;
    // every way of writing the same place
    for (const char* text : {"37.69, -97.34", "37.69 -97.34", "37.69,-97.34", "  37.69 ,  -97.34  ", "+37.69, -97.34",
                             "37.69N 97.34W", "37.69n, 97.34w", "N37.69 W97.34", "N 37.69, W 97.34", "97.34W 37.69N",
                             "W97.34, N37.69", "37.69 N 97.34 W", "37.69N97.34W", "37.69, 97.34W", "37.69N, -97.34"}) {
        p = GeoPoint{0, 0};
        const bool ok = vtw::parse_lat_lon(text, p, why);
        CHECK(ok);
        if (!ok) std::printf("  refused '%s': %s\n", text, why.c_str());
        CHECK_NEAR(p.lat, 37.69, 1e-9);
        CHECK_NEAR(p.lon, -97.34, 1e-9);
    }
    CHECK(vtw::parse_lat_lon("33.9S 151.2E", p, why) && p.lat == -33.9 && p.lon == 151.2);
    CHECK(vtw::parse_lat_lon("-33.9 151.2", p, why) && p.lat == -33.9 && p.lon == 151.2);
    CHECK(vtw::parse_lat_lon("90 180", p, why) && p.lat == 90 && p.lon == 180);
    CHECK(vtw::parse_lat_lon(".5 -.5", p, why) && p.lat == 0.5 && p.lon == -0.5);
    // refused, with a reason, and the result left alone
    for (const char* text : {"", "37.69", "37.69,", "37.69, -97.34, 5", "37,69 -97,34", "-97.34W 37.69N", "37.69N -97.34W",
                             "37.69N 97.34N", "97E 37W", "91 0", "0 181", "-90.5 0", "37..7 97", "abc", "N W", "37.69-97.34",
                             "37.69 -97.34x", "1e5 2", "- 37 97", "nan 5"}) {
        p = GeoPoint{1, 2};
        why.clear();
        const bool ok = vtw::parse_lat_lon(text, p, why);
        CHECK(!ok);
        if (ok) std::printf("  accepted '%s' as %f %f\n", text, p.lat, p.lon);
        CHECK(!why.empty() && p.lat == 1 && p.lon == 2);
    }
    // one at a time, for the card's fields
    double v = 0;
    CHECK(vtw::parse_degrees("37.5", true, v, why) && v == 37.5);
    CHECK(vtw::parse_degrees("37.5S", true, v, why) && v == -37.5);
    CHECK(vtw::parse_degrees(" W97.25 ", false, v, why) && v == -97.25);
    CHECK(vtw::parse_degrees("-97.25", false, v, why) && v == -97.25);
    CHECK(!vtw::parse_degrees("97.25W", true, v, why) && !vtw::parse_degrees("37N", false, v, why));
    CHECK(!vtw::parse_degrees("91", true, v, why) && vtw::parse_degrees("91", false, v, why));
    CHECK(!vtw::parse_degrees("", true, v, why) && !vtw::parse_degrees("37 40", true, v, why) && !vtw::parse_degrees("-30N", true, v, why));
    // what counts as the start of coordinates, and what is still a name
    for (const char* text : {"3", "-9", "+1", ".5", "N30", "n 30", "W-9", "  30"}) CHECK(vtw::looks_like_coordinates(text));
    for (const char* text : {"", "n", "ne", "new york", "Wichita", "south bend", "E", "west 5th"}) CHECK(!vtw::looks_like_coordinates(text));
    // noise never gets through as something out of range
    std::mt19937 rng(5);
    const std::string letters = "0123456789 .,-+NSEWx";
    for (int i = 0; i < 20000; i++) {
        std::string text;
        for (int n = (int)(rng() % 20); n > 0; n--) text += letters[rng() % letters.size()];
        GeoPoint q{0, 0};
        if (vtw::parse_lat_lon(text, q, why)) CHECK(std::fabs(q.lat) <= 90 && std::fabs(q.lon) <= 180);
    }
}

void store_tests(const std::string& folder) {
    CHECK(vtw::places_path("built-in defaults") == "places.json");
    CHECK(vtw::places_path("settings.json") == "places.json");
    CHECK(vtw::places_path("/a/b/settings.json") == "/a/b/places.json");
    CHECK(vtw::places_path("dir/mine.json") == "dir/places.json");

    const std::string path = folder + "/places.json";
    std::remove(path.c_str());
    std::string why;
    {
        vtw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().empty() && why.empty());        // no file: no places, no problem
        CHECK(places.add({"Home", {37.5, -97.25}, 42}, why));
        CHECK(places.add({"Work \"two\"", {-33.9, 151.2}, 500}, why));
        CHECK(places.all().size() == 2);
        CHECK(!places.replace(2, {"x", {0, 0}, 1}, why) && !places.replace(-1, {"x", {0, 0}, 1}, why) && !places.remove(2, why));
    }
    {
        vtw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 2);
        if (places.all().size() == 2) {
            const MyPlace& home = places.all()[0];
            CHECK(home.name == "Home" && home.at.lat == 37.5 && home.at.lon == -97.25 && home.zoom_km == 42);
            CHECK(places.all()[1].name == "Work \"two\"");
        }
        CHECK(places.replace(0, {"House", {38, -98}, 60}, why));
        CHECK(places.remove(1, why));
    }
    {
        vtw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 1 && places.all()[0].name == "House" && places.all()[0].zoom_km == 60);
        CHECK(slurp(path + ".tmp").empty());
    }
    // a file that cannot be read in full is never written over
    const std::string good = R"({"name":"Kept","lat":1,"lon":2})";
    const std::string damaged[] = {"not json", "[1,2]", "{\"places\":5}", "{\"places\":[" + good + ",{\"name\":\"no lat\",\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":\"far\",\"lat\":99,\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":7,\"lat\":1,\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":\"z\",\"lat\":1,\"lon\":3,\"zoom_km\":\"a\"}]}"};
    for (const std::string& text : damaged) {
        std::ofstream(path) << text;
        vtw::MyPlaces places;
        why.clear();
        CHECK(!places.load(path, why) && !why.empty());
        std::string error;
        CHECK(!places.add({"New", {1, 1}, 10}, error) && !error.empty());
        CHECK(slurp(path) == text);                                                  // untouched
        if (!places.all().empty()) CHECK(places.all().size() == 1 && places.all()[0].name == "Kept");   // what could be read is shown
        if (!places.all().empty()) CHECK(!places.remove(0, error) && places.all().size() == 1);
    }
    // a zoom out of range is brought inside it; none at all is the default
    std::ofstream(path) << R"({"places":[{"name":"a","lat":1,"lon":2,"zoom_km":1e9},{"name":"b","lat":1,"lon":2}]})";
    {
        vtw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 2);
        CHECK(places.all()[0].zoom_km == vtw::MAX_KM_ACROSS && places.all()[1].zoom_km == 80);
    }
    // a file that cannot be written: nothing changes
    {
        vtw::MyPlaces places;
        CHECK(places.load(folder + "/no/such/folder/places.json", why));
        CHECK(!places.add({"a", {1, 1}, 10}, why) && places.all().empty());
        vtw::MyPlaces never_loaded;
        CHECK(!never_loaded.add({"a", {1, 1}, 10}, why));
    }
    std::remove(path.c_str());
}

void form_tests() {
    const vtw::View view = make_view(37.123456, -97.5, 64);
    MyPlace made;
    {
        vtw::PlaceForm form = vtw::new_place_form(view);
        CHECK(form.active && form.editing == -1 && form.field == vtw::PlaceForm::NAME && form.name.empty());
        CHECK(form.lat == "37.12346" && form.lon == "-97.50000");                    // filled in with the middle of the map
        // Enter with no name does not save
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Stay);
        CHECK(!form.error.empty() && form.active);
        for (char c : std::string("  Camp q  ")) vtw::place_form_key(form, ch(c), made);
        CHECK(form.error.empty());
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Save);
        CHECK(made.name == "Camp q" && made.zoom_km == 64);
        CHECK_NEAR(made.at.lat, 37.12346, 1e-9);
        CHECK_NEAR(made.at.lon, -97.5, 1e-9);
    }
    {
        vtw::PlaceForm form = vtw::new_place_form(view);
        vtw::place_form_key(form, ch('x'), made);
        vtw::place_form_key(form, kind(KeyKind::Tab), made);
        CHECK(form.field == vtw::PlaceForm::LAT);
        while (!form.lat.empty()) vtw::place_form_key(form, kind(KeyKind::Backspace), made);
        vtw::place_form_key(form, kind(KeyKind::Backspace), made);                   // rubbing out nothing is harmless
        for (char c : std::string("12.5S")) vtw::place_form_key(form, ch(c), made);
        vtw::place_form_key(form, kind(KeyKind::Down), made);
        CHECK(form.field == vtw::PlaceForm::LON);
        vtw::place_form_key(form, kind(KeyKind::Down), made);
        CHECK(form.field == vtw::PlaceForm::NAME);
        vtw::place_form_key(form, kind(KeyKind::Up), made);
        CHECK(form.field == vtw::PlaceForm::LON);
        form.lon = "200";
        form.field = vtw::PlaceForm::NAME;
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Stay);
        CHECK(form.field == vtw::PlaceForm::LON && !form.error.empty());             // taken to the field that is wrong
        form.lon = "100E";
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Save);
        CHECK(made.at.lat == -12.5 && made.at.lon == 100);
        form.lat = "abc";
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Stay && form.field == vtw::PlaceForm::LAT);
        CHECK(vtw::place_form_key(form, kind(KeyKind::Escape), made) == vtw::FormResult::Cancelled && !form.active);
    }
    {
        vtw::PlaceForm form = vtw::new_place_form(view);
        for (int i = 0; i < 100; i++) vtw::place_form_key(form, ch('x'), made);
        CHECK(form.name.size() == vtw::MAX_PLACE_NAME);
        form.field = vtw::PlaceForm::LAT;
        for (int i = 0; i < 100; i++) vtw::place_form_key(form, ch('1'), made);
        CHECK(form.lat.size() == vtw::MAX_DEGREES_TYPED);
        vtw::place_form_key(form, ch('\x01'), made);
        vtw::place_form_key(form, kind(KeyKind::Left), made);
        CHECK(form.lat.size() == vtw::MAX_DEGREES_TYPED);
        form.field = vtw::PlaceForm::NAME;
        form.name = "Caf\xC3\xA9";
        vtw::place_form_key(form, kind(KeyKind::Backspace), made);                   // the whole of the last character
        CHECK(form.name == "Caf");
    }
    {
        vtw::PlaceForm form = vtw::edit_place_form({"Old", {1.5, -2.5}, 999}, 3);
        CHECK(form.editing == 3 && form.name == "Old" && form.lat == "1.50000" && form.lon == "-2.50000");
        CHECK(vtw::place_form_key(form, kind(KeyKind::Enter), made) == vtw::FormResult::Save);
        CHECK(made.name == "Old" && made.zoom_km == 999);                            // keeps its zoom
        const vtw::Card card = vtw::place_form_card(form);
        CHECK(card.title == "change place" && card.lines.size() == 4);
        CHECK(card.lines[0].key == "> name" && card.lines[0].text == "Old_" && card.lines[1].text == "1.50000 ");
        form.error = "why";
        CHECK(vtw::place_form_card(form).lines.size() == 5 && vtw::place_form_card(form).lines[4].text == "why");
        CHECK(vtw::place_form_card(vtw::new_place_form(view)).title == "save place");
    }
    {   // m opens the card
        vtw::View v = view;
        vtw::Settings settings;
        vtw::UiState ui;
        CHECK(vtw::command_for_key('m') == vtw::Command::SavePlace && vtw::command_for_key('M') == vtw::Command::SavePlace);
        vtw::apply_command(vtw::Command::SavePlace, v, settings, ui);
        CHECK(ui.form.active && ui.form.lat == "37.12346");
    }
}

void prompt_tests(const vtw::BaseMap& map) {
    const std::vector<MyPlace> mine = {{"Zed camp", {10, 20}, 33}, {"Wichita house", {37.5, -97.5}, 12},
                                       {"Aunt", {-5, 6}, 700}, {"The Wichita spot", {1, 1}, 5}};
    auto names = [&](const std::string& typed) {
        std::string out;
        for (const vtw::Suggestion& s : vtw::suggestions(map, &mine, typed)) out += s.name + (s.mine >= 0 ? "*" : "") + "|";
        return out;
    };
    CHECK(names("") == "Aunt*|The Wichita spot*|Wichita house*|Zed camp*|");          // nothing typed: all yours, by the alphabet
    const std::string wich = names("wich");
    CHECK(wich.rfind("Wichita house*|The Wichita spot*|Wichita|", 0) == 0);           // yours first, a start before a middle
    CHECK(vtw::suggestions(map, &mine, "wich").size() <= vtw::MAX_SUGGESTIONS);
    CHECK(vtw::suggestions(map, &mine, "a").size() == vtw::MAX_SUGGESTIONS);
    CHECK(names("37.5").empty() && names("-9").empty());
    CHECK(vtw::suggestions(map, nullptr, "").empty());
    std::vector<MyPlace> many;
    for (int i = 0; i < 10; i++) many.push_back({std::string("p") + (char)('a' + i), {(double)i, 0}, 50});
    CHECK(vtw::suggestions(map, &many, "").size() == 10);                             // none of yours is ever left out

    // going to one of yours brings its zoom back
    {
        vtw::View view = make_view(40, -100, 80);
        vtw::PromptState p;
        p.active = true;
        for (char c : std::string("aunt")) vtw::prompt_key(p, ch(c), map, view, &mine);
        CHECK(vtw::prompt_key(p, kind(KeyKind::Enter), map, view, &mine) == vtw::PromptResult::Jumped);
        CHECK(view.centre().lat == -5 && view.centre().lon == 6 && view.zoom_km() == 700 && !p.active);
    }
    // coordinates
    {
        vtw::View view = make_view(40, -100, 80);
        vtw::PromptState p;
        p.active = true;
        for (char c : std::string("37.5, ")) vtw::prompt_key(p, ch(c), map, view, &mine);
        CHECK(vtw::prompt_key(p, kind(KeyKind::Enter), map, view, &mine) == vtw::PromptResult::Stay && p.active);
        CHECK(view.centre().lat == 40);
        for (char c : std::string("97.25W")) vtw::prompt_key(p, ch(c), map, view, &mine);
        CHECK(vtw::prompt_key(p, kind(KeyKind::Tab), map, view, &mine) == vtw::PromptResult::Stay);
        CHECK(vtw::prompt_key(p, kind(KeyKind::Delete), map, view, &mine) == vtw::PromptResult::Stay && !p.confirming);
        CHECK(vtw::prompt_key(p, kind(KeyKind::Enter), map, view, &mine) == vtw::PromptResult::Jumped);
        CHECK(view.centre().lat == 37.5 && view.centre().lon == -97.25 && view.zoom_km() == 80);
        // from far out the jump zooms in, and a latitude past the map's reach stops at it
        vtw::View far = make_view(40, -100, 3000);
        vtw::PromptState q;
        q.active = true;
        for (char c : std::string("85 10")) vtw::prompt_key(q, ch(c), map, far);
        CHECK(vtw::prompt_key(q, kind(KeyKind::Enter), map, far) == vtw::PromptResult::Jumped);
        CHECK(far.centre().lat == vtw::MAX_CENTRE_LATITUDE && far.zoom_km() == vtw::ZOOM_ON_JUMP_KM);
        vtw::PromptState long_one;
        long_one.active = true;
        const std::string text = "-37.123456 S, -120.123456";
        for (char c : text) vtw::prompt_key(long_one, ch(c), map, far);
        CHECK(long_one.typed == text);
    }
    // Tab changes one of yours; a city cannot be changed
    {
        vtw::View view = make_view(40, -100, 80);
        vtw::PromptState p;
        p.active = true;
        vtw::prompt_key(p, kind(KeyKind::Down), map, view, &mine);
        vtw::prompt_key(p, kind(KeyKind::Down), map, view, &mine);                   // the third: Wichita house, number 1
        CHECK(vtw::prompt_key(p, kind(KeyKind::Tab), map, view, &mine) == vtw::PromptResult::EditPlace);
        CHECK(!p.active && p.target == 1 && view.centre().lat == 40);
        vtw::PromptState q;
        q.active = true;
        for (char c : std::string("denver")) vtw::prompt_key(q, ch(c), map, view, &mine);
        CHECK(vtw::prompt_key(q, kind(KeyKind::Tab), map, view, &mine) == vtw::PromptResult::Stay && q.active && q.target == -1);
        vtw::prompt_key(q, kind(KeyKind::Delete), map, view, &mine);
        CHECK(!q.confirming);
    }
    // Delete asks first; only y deletes
    for (const Key& answer : {ch('n'), ch('x'), ch('q'), kind(KeyKind::Escape), kind(KeyKind::Enter), kind(KeyKind::Delete), ch('y'), ch('Y')}) {
        vtw::View view = make_view(40, -100, 80);
        vtw::PromptState p;
        p.active = true;
        p.selected = 3;                                                              // Zed camp, number 0
        CHECK(vtw::prompt_key(p, kind(KeyKind::Delete), map, view, &mine) == vtw::PromptResult::Stay && p.confirming);
        const vtw::PromptResult result = vtw::prompt_key(p, answer, map, view, &mine);
        const bool yes = answer.kind == KeyKind::Char && (answer.ch == 'y' || answer.ch == 'Y');
        CHECK(result == (yes ? vtw::PromptResult::DeletePlace : vtw::PromptResult::Stay));
        CHECK(p.active && !p.confirming && p.typed.empty() && view.centre().lat == 40);
        if (yes) CHECK(p.target == 0 && p.selected == 2);
        else CHECK(p.target == -1 && p.selected == 3);
    }
    // drawing
    {
        vtscreen::Picture picture;
        picture.init(29, 100);
        vtw::PromptState p;
        p.active = true;
        vtw::draw_prompt(p, map, picture, &mine);
        CHECK(row_text(picture, 29).find("go to: _") != std::string::npos);
        CHECK(row_text(picture, 28).find("Tab change, Delete remove") != std::string::npos);
        CHECK(row_text(picture, 27).find(" * Aunt  5.0S 6.0E") != std::string::npos);
        CHECK(row_text(picture, 24).find(" * Zed camp") != std::string::npos);
        p.confirming = true;
        picture.init(29, 100);
        vtw::draw_prompt(p, map, picture, &mine);
        CHECK(row_text(picture, 28).find("delete Aunt?  y / n") != std::string::npos);
        p.confirming = false;
        p.selected = 9;
        picture.init(29, 100);
        vtw::draw_prompt(p, map, picture, &many);                                    // a long list scrolls with the choice
        const std::string text = all_text(picture);
        CHECK(text.find(" * pj ") != std::string::npos && text.find(" * pe ") != std::string::npos && text.find(" * pd ") == std::string::npos);
        vtw::PromptState c;
        c.active = true;
        c.typed = "37.5 -97";
        picture.init(29, 100);
        vtw::draw_prompt(c, map, picture, &mine);
        CHECK(row_text(picture, 28).find("Enter to go to  37.5N 97.0W") != std::string::npos);
        c.typed = "37.5";
        picture.init(29, 100);
        vtw::draw_prompt(c, map, picture, &mine);
        CHECK(row_text(picture, 28).find("two numbers") != std::string::npos);
        c.typed = "85 1";
        picture.init(29, 100);
        vtw::draw_prompt(c, map, picture, &mine);
        CHECK(row_text(picture, 28).find("only reaches 80") != std::string::npos);
    }
}

void drawing_tests(const vtw::BaseMap& map) {
    const vtw::View view = make_view(40, -100, 100);
    GeoPoint mid = view.centre();
    vtscreen::Picture picture;
    picture.init(29, 100);
    const std::vector<MyPlace> mine = {{"Here", mid, 10}, {"Away", {-40, 100}, 10}};
    const std::vector<vtw::LabelSpan> spans = vtw::draw_my_places(view, mine, picture);
    CHECK(spans.size() == 1);
    CHECK(all_text(picture).find("* Here") != std::string::npos);
    CHECK(all_text(picture).find("Away") == std::string::npos);
    if (spans.size() == 1) CHECK(spans[0].to - spans[0].from == 5);
    // at the right edge the name goes to the left
    {
        vtscreen::Picture p;
        p.init(29, 100);
        double col, row;
        view.to_cell(mid, col, row);
        vtw::View turned = view;
        turned.pan_cells(-(99 - col), 0);
        const std::vector<vtw::LabelSpan> at_edge = vtw::draw_my_places(turned, mine, p);
        CHECK(at_edge.size() == 1 && all_text(p).find("Here *") != std::string::npos);
    }
    // a city that would run into one of yours is left out; others stay
    const vtw::View wide = make_view(37.69, -97.34, 1500);
    vtw::PlaceLabels labels(map);
    labels.update(wide);
    CHECK(labels.labels().size() > 2);
    if (labels.labels().size() > 2) {
        const std::string first = labels.labels()[0].text, second = labels.labels()[1].text;
        const std::vector<vtw::LabelSpan> taken = {{labels.labels()[0].row, labels.labels()[0].col, labels.labels()[0].col}};
        vtscreen::Picture p;
        p.init(29, 100);
        vtw::draw_places(labels, p, &taken);
        CHECK(all_text(p).find(first) == std::string::npos);
        CHECK(all_text(p).find(second) != std::string::npos);
        vtscreen::Picture q;
        q.init(29, 100);
        vtw::draw_places(labels, q);
        CHECK(all_text(q).find(first) != std::string::npos);
    }
}

}  // namespace

int main() {
    vtw::BaseMap map;
    std::string problem;
    CHECK(vtw::load_basemap(std::string(VTW_DATA_DIR) + "/basemap.bin", map, problem));
    char folder[] = "/tmp/vtw_places_XXXXXX";
    const bool made = mkdtemp(folder) != nullptr;
    CHECK(made);
    coordinate_tests();
    if (made) store_tests(folder);
    form_tests();
    prompt_tests(map);
    drawing_tests(map);
    if (made) rmdir(folder);
    if (failures == 0) std::printf("all place tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
