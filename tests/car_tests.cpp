// Tests for the car: when it counts as moving (with a gap so it does not flicker), holding the position
// while slow, starting from a fresh fix, the arrow and its eight directions, and drawing it on the map.
#include <cmath>
#include <string>

#include "check.h"
#include "src/car.h"
#include "src/car_pen.h"

using namespace vtw;

namespace {

GpsFix reading(double lat, double lon, double mph, double heading = 90, bool heading_valid = true) {
    GpsFix f;
    f.fix = true;
    f.lat = lat;
    f.lon = lon;
    f.speed_kmph = (mph + 1e-9) / KMPH_TO_MPH;               // the 1e-9 so that a round trip through km/h cannot land a hair below the speed
    f.heading_deg = heading;
    f.heading_valid = heading_valid;
    return f;
}

char32_t at(const vtscreen::Picture& p, int row, int col) {
    const vtscreen::PicCell& c = p.at(row, col);
    return c.text ? c.ch : U' ';
}
char32_t at_cell(const vtscreen::Picture& p, int row, int col) { return at(p, row, col); }

}  // namespace

int main() {
    // ---- the units
    CHECK_NEAR(KMPH_TO_MPH * 100.0, 62.1371, 1e-9);
    CHECK_NEAR(METERS_TO_FEET * 1000.0, 3280.84, 1e-9);

    // ---- nothing until there is a fix
    {
        Car car;
        CHECK(!car.visible() && !car.arrow() && !car.moving());
        car.update(GpsState::NoFile, reading(1, 2, 60));
        CHECK(!car.visible());
        car.update(GpsState::NoFix, reading(1, 2, 60));
        CHECK(!car.visible());
        car.update(GpsState::Stale, reading(1, 2, 60));
        CHECK(!car.visible());
        car.update(GpsState::Bad, reading(1, 2, 60));
        CHECK(!car.visible());
        car.update(GpsState::Off, reading(1, 2, 60));
        CHECK(!car.visible());
    }

    // ---- moving: the live position and an arrow
    {
        Car car;
        car.update(GpsState::Fix, reading(37.0, -97.0, 60, 123));
        CHECK(car.visible() && car.moving() && car.arrow());
        CHECK_NEAR(car.position().lat, 37.0, 1e-12);
        CHECK_NEAR(car.position().lon, -97.0, 1e-12);
        CHECK_NEAR(car.heading(), 123, 1e-9);
        CHECK_NEAR(car.speed_mph(), 60, 1e-6);
        car.update(GpsState::Fix, reading(37.1, -97.1, 61, 124));
        CHECK_NEAR(car.position().lat, 37.1, 1e-12);                 // follows the live position while moving
        CHECK_NEAR(car.position().lon, -97.1, 1e-12);
        // moving, but the GPS does not trust the heading: no arrow
        car.update(GpsState::Fix, reading(37.2, -97.2, 61, 124, false));
        CHECK(car.moving() && !car.arrow());
    }

    // ---- the gap: on at 5 mph, off only below 3
    {
        Car car;                                                      // moving at 5 mph by default
        car.update(GpsState::Fix, reading(1, 1, 4.9));
        CHECK(!car.moving());
        car.update(GpsState::Fix, reading(1, 1, 5.0));
        CHECK(car.moving());
        car.update(GpsState::Fix, reading(1, 1, 4.0));
        CHECK(car.moving());                                          // still moving: in the gap
        car.update(GpsState::Fix, reading(1, 1, 3.01));
        CHECK(car.moving());
        car.update(GpsState::Fix, reading(1, 1, 2.9));
        CHECK(!car.moving());
        car.update(GpsState::Fix, reading(1, 1, 4.0));
        CHECK(!car.moving());                                         // and in the gap it stays off until 5
        car.update(GpsState::Fix, reading(1, 1, 5.01));
        CHECK(car.moving());
        // another limit
        Car slow(10.0);
        slow.update(GpsState::Fix, reading(1, 1, 9.9));
        CHECK(!slow.moving());
        slow.update(GpsState::Fix, reading(1, 1, 10.0));
        CHECK(slow.moving());
        slow.update(GpsState::Fix, reading(1, 1, 6.1));
        CHECK(slow.moving());
        slow.update(GpsState::Fix, reading(1, 1, 5.9));
        CHECK(!slow.moving());
    }

    // ---- slow: the position is held where it was, however the fix wanders
    {
        Car car;
        car.update(GpsState::Fix, reading(37.0, -97.0, 40));          // driving
        car.update(GpsState::Fix, reading(37.001, -97.001, 20));      // slowing, still moving: follows
        car.update(GpsState::Fix, reading(37.002, -97.002, 2));       // stopped: this one is the last that counts... and then it is held
        const GeoPoint held = car.position();
        CHECK(!car.moving());
        CHECK(!car.arrow());
        CHECK_NEAR(held.lat, 37.001, 1e-12);                          // held at the last position while it was moving
        CHECK_NEAR(held.lon, -97.001, 1e-12);
        for (int i = 0; i < 10; i++)                                  // the drift at a stop
            car.update(GpsState::Fix, reading(37.002 + 0.0001 * i, -97.002 - 0.0001 * i, 0.3 + 0.1 * i));
        CHECK_NEAR(car.position().lat, held.lat, 1e-12);
        CHECK_NEAR(car.position().lon, held.lon, 1e-12);
        CHECK_NEAR(car.speed_mph(), 1.2, 1e-6);                       // the live speed is still known
        car.update(GpsState::Fix, reading(37.01, -97.01, 12));        // moving off: back to the live position
        CHECK(car.moving());
        CHECK_NEAR(car.position().lat, 37.01, 1e-12);
    }

    // ---- the first fix and a fix that comes back start from the live position, whatever the speed
    {
        Car car;
        car.update(GpsState::Fix, reading(10.0, 20.0, 0));            // stopped from the first fix
        CHECK(car.visible() && !car.moving());
        CHECK_NEAR(car.position().lat, 10.0, 1e-12);
        car.update(GpsState::Fix, reading(10.5, 20.5, 0));
        CHECK_NEAR(car.position().lat, 10.0, 1e-12);                  // held
        car.update(GpsState::Stale, reading(10.5, 20.5, 0));          // the GPS is lost
        CHECK(!car.visible());
        car.update(GpsState::Fix, reading(50.0, 60.0, 1));            // it is back, a long way off, and slow
        CHECK(car.visible());
        CHECK_NEAR(car.position().lat, 50.0, 1e-12);                  // not the old held position
        CHECK_NEAR(car.position().lon, 60.0, 1e-12);
        car.update(GpsState::NoFix, reading(50.0, 60.0, 1));          // no fix for a moment, also loses the hold
        car.update(GpsState::Fix, reading(51.0, 61.0, 1));
        CHECK_NEAR(car.position().lat, 51.0, 1e-12);
        // moving state does not carry over a lost fix either
        Car moving;
        moving.update(GpsState::Fix, reading(1, 1, 30));
        CHECK(moving.moving());
        moving.update(GpsState::Stale, reading(1, 1, 30));
        CHECK(!moving.moving());
        moving.update(GpsState::Fix, reading(2, 2, 4));
        CHECK(!moving.moving());                                      // 4 mph is under the limit to turn on
    }

    // ---- the arrows and names, in steps of 45 degrees
    {
        struct { double h; const char* arrow; const char* name; } cases[] = {
            {0, "↑", "N"}, {22.4, "↑", "N"}, {22.6, "↗", "NE"}, {45, "↗", "NE"}, {67.4, "↗", "NE"}, {67.6, "→", "E"}, {90, "→", "E"},
            {135, "↘", "SE"}, {180, "↓", "S"}, {225, "↙", "SW"}, {270, "←", "W"}, {315, "↖", "NW"}, {337.4, "↖", "NW"},
            {337.6, "↑", "N"}, {359.9, "↑", "N"}, {360, "↑", "N"}, {405, "↗", "NE"}, {-45, "↖", "NW"}, {-90, "←", "W"}};
        for (const auto& c : cases) {
            CHECK(std::string(arrow_glyph(c.h, 0)) == c.arrow);
            CHECK(std::string(compass_name(c.h)) == c.name);
        }
        // with the map turned, up is a different direction: heading east on a map whose up is east points up
        CHECK(std::string(arrow_glyph(90, 90)) == "↑");
        CHECK(std::string(arrow_glyph(90, 0)) == "→");
        CHECK(std::string(arrow_glyph(0, 90)) == "←");
        CHECK(std::string(arrow_glyph(180, 90)) == "→");
    }

    // ---- drawing the car on the map
    {
        View view;
        view.set_cell_aspect(2.0);
        view.set_centre({37.0, -97.0});
        view.set_zoom_km(100);
        view.set_size(100, 30);
        vtscreen::Picture picture;
        picture.init(30, 100);

        // not visible: nothing
        Car car;
        draw_car(view, car, picture);
        for (const vtscreen::PicCell& c : picture.cell) CHECK(!c.text);

        // moving east: an arrow in the middle of the screen (the car is at the centre)
        car.update(GpsState::Fix, reading(37.0, -97.0, 50, 90));
        draw_car(view, car, picture);
        double col, row;
        view.to_cell({37.0, -97.0}, col, row);
        CHECK(at(picture, (int)row, (int)col) == U'→');
        const vtscreen::PicCell& cell = picture.at((int)row, (int)col);
        CHECK(cell.r == 255 && cell.g == 255 && cell.b == 255);        // white, not the home marker's yellow
        CHECK(cell.alt_lum > 0);                                       // on a dark background
        int drawn = 0;
        for (const vtscreen::PicCell& c : picture.cell) if (c.text) drawn++;
        CHECK(drawn == 1);

        // slow: a +
        vtscreen::Picture slow;
        slow.init(30, 100);
        Car stopped;
        stopped.update(GpsState::Fix, reading(37.0, -97.0, 0.5, 90));
        draw_car(view, stopped, slow);
        CHECK(at(slow, (int)row, (int)col) == U'+');

        // north up and heading up: the arrow follows the turn of the view
        view.set_heading(90);
        vtscreen::Picture turned;
        turned.init(30, 100);
        draw_car(view, car, turned);
        view.to_cell({37.0, -97.0}, col, row);
        CHECK(at(turned, (int)row, (int)col) == U'↑');
        view.set_heading(0);

        // off the screen: nothing
        vtscreen::Picture away;
        away.init(30, 100);
        Car far;
        far.update(GpsState::Fix, reading(45.0, -97.0, 50, 0));
        draw_car(view, far, away);
        for (const vtscreen::PicCell& c : away.cell) CHECK(!c.text);

        // at the edges of the screen: drawn at the first and last cells, never outside
        for (const GeoPoint& p : {view.at(0.2, 0.2), view.at(99.8, 0.2), view.at(0.2, 29.8), view.at(99.8, 29.8)}) {
            vtscreen::Picture edge;
            edge.init(30, 100);
            Car at_edge;
            at_edge.update(GpsState::Fix, reading(p.lat, p.lon, 50, 0));
            draw_car(view, at_edge, edge);
            int count = 0;
            for (const vtscreen::PicCell& c : edge.cell) if (c.text) count++;
            CHECK(count == 1);
        }
        // just off the edge: nothing
        for (const GeoPoint& p : {view.at(-0.5, 10), view.at(100.5, 10), view.at(50, -0.5), view.at(50, 30.5)}) {
            vtscreen::Picture off;
            off.init(30, 100);
            Car outside;
            outside.update(GpsState::Fix, reading(p.lat, p.lon, 50, 0));
            draw_car(view, outside, off);
            for (const vtscreen::PicCell& c : off.cell) CHECK(!c.text);
        }
    }

    // ---- following: the map stays on the car, when it is meant to and there is a fix
    {
        View view;
        view.set_cell_aspect(2.0);
        view.set_centre({10.0, 20.0});
        view.set_zoom_km(75);
        view.set_size(100, 30);

        Car car;
        CHECK(!follow_car(true, car, view));                   // no fix: the map stays where it is
        CHECK_NEAR(view.centre().lat, 10.0, 1e-12);
        car.update(GpsState::Fix, reading(37.5, -97.5, 60));
        CHECK(!follow_car(false, car, view));                  // not following: the map stays where it is
        CHECK_NEAR(view.centre().lat, 10.0, 1e-12);
        CHECK_NEAR(view.centre().lon, 20.0, 1e-12);
        CHECK(follow_car(true, car, view));                    // following: centred on the car, the zoom untouched
        CHECK_NEAR(view.centre().lat, 37.5, 1e-12);
        CHECK_NEAR(view.centre().lon, -97.5, 1e-12);
        CHECK_NEAR(view.zoom_km(), 75, 1e-12);
        car.update(GpsState::Fix, reading(37.6, -97.6, 60));
        follow_car(true, car, view);
        CHECK_NEAR(view.centre().lat, 37.6, 1e-12);            // and it keeps up with the car

        // slow: the map follows the HELD position, so it does not crawl about with the drift
        car.update(GpsState::Fix, reading(37.601, -97.601, 1));
        follow_car(true, car, view);
        const GeoPoint held = view.centre();
        for (int i = 0; i < 5; i++) {
            car.update(GpsState::Fix, reading(37.601 + 0.0003 * i, -97.601 - 0.0003 * i, 0.5));
            follow_car(true, car, view);
            CHECK_NEAR(view.centre().lat, held.lat, 1e-12);
            CHECK_NEAR(view.centre().lon, held.lon, 1e-12);
        }

        // the GPS is lost: it stops following (the map stays), and picks up again when the fix is back
        car.update(GpsState::Stale, reading(1, 1, 60));
        CHECK(!follow_car(true, car, view));
        CHECK_NEAR(view.centre().lat, held.lat, 1e-12);
        car.update(GpsState::Fix, reading(40.0, -100.0, 60));
        CHECK(follow_car(true, car, view));
        CHECK_NEAR(view.centre().lat, 40.0, 1e-12);

        // the centre is kept inside what the view allows
        car.update(GpsState::Fix, reading(84.0, 10.0, 60));
        follow_car(true, car, view);
        CHECK(view.centre().lat <= MAX_CENTRE_LATITUDE + 1e-9);
    }


    // ---- the car as a drawn arrow or dot (for when the map's lines are drawn with the pen)
    {
        // the drawing: inked at the middle and toward where it points, clear behind it, for every direction
        const double size = 17;
        for (double angle : {0.0, 45.0, 90.0, 135.0, 180.0, 225.0, 270.0, 315.0}) {
            const auto arrow = make_car_arrow(30, 30, angle, size, 60, 60);
            CHECK(arrow != nullptr && arrow->width() == 60 && arrow->height() == 60);
            vtpen::Canvas canvas(60, 60, arrow->width(), arrow->height());
            canvas.set_edge_levels(1);
            arrow->draw(canvas);
            const double rad = angle * 3.14159265358979323846 / 180.0;
            const double dx = std::sin(rad), dy = -std::cos(rad);                            // the way it points, on the screen
            auto inked = [&](double distance) {
                return canvas.pixel((int)std::lround(30 + dx * distance), (int)std::lround(30 + dy * distance)) != canvas.background();
            };
            CHECK(inked(0));                                                                // the middle
            CHECK(inked(0.7 * size));                                                        // toward the tip
            CHECK(!inked(-0.7 * size));                                                      // the notch at the back is clear
            CHECK(!inked(1.4 * size));                                                       // and nothing past the tip
            int ink = 0;
            for (int y = 0; y < 60; y++) for (int x = 0; x < 60; x++) ink += canvas.pixel(x, y) != canvas.background();
            CHECK(ink > 150 && ink < 900);                                                   // an arrow, not a speck or a block
        }
        CHECK(make_car_arrow(0, 0, 0, 10, 0, 10) == nullptr);

        // the dot: a round disc, filled, about as wide as it is tall, and nothing outside its radius
        {
            const double radius = 7.65;
            const auto dot = make_car_stop(20, 20, radius, 40, 40);
            CHECK(dot != nullptr && dot->width() == 40 && dot->height() == 40);
            vtpen::Canvas canvas(40, 40, dot->width(), dot->height());
            canvas.set_edge_levels(1);
            dot->draw(canvas);
            auto inked = [&](int x, int y) { return canvas.pixel(x, y) != canvas.background(); };
            CHECK(inked(20, 20) && inked(20 + 6, 20) && inked(20 - 6, 20) && inked(20, 20 + 6) && inked(20, 20 - 6));
            CHECK(!inked(20 + 11, 20) && !inked(20, 20 - 11) && !inked(20 + 9, 20 + 9));
            int ink = 0;
            for (int y = 0; y < 40; y++) for (int x = 0; x < 40; x++) ink += inked(x, y);
            CHECK(ink > 0.8 * 3.14159 * radius * radius && ink < 1.3 * 3.14159 * radius * radius);
            CHECK(make_car_stop(0, 0, 5, 0, 10) == nullptr);
        }

        // the cells it goes over: the whole arrow, kept inside the screen
        const CarArrowSpot middle = car_arrow_spot(450, 255, size, 9, 17, 100, 30);          // the middle of a 100 x 30 screen of 9 x 17 cells
        CHECK(middle.cols > 0 && middle.rows > 0);
        CHECK(middle.col * 9 <= 450 - size && (middle.col + middle.cols) * 9 >= 450 + size);
        CHECK(middle.row * 17 <= 255 - size && (middle.row + middle.rows) * 17 >= 255 + size);
        const CarArrowSpot corner = car_arrow_spot(2, 3, size, 9, 17, 100, 30);
        CHECK(corner.col == 0 && corner.row == 0 && corner.cols > 0 && corner.rows > 0);
        const CarArrowSpot far_corner = car_arrow_spot(899, 509, size, 9, 17, 100, 30);
        CHECK(far_corner.col + far_corner.cols == 100 && far_corner.row + far_corner.rows == 30);
        CHECK(car_arrow_spot(-200, 100, size, 9, 17, 100, 30).rows == 0);                      // well off the screen
        CHECK(car_arrow_spot(100, 100, size, 0, 17, 100, 30).rows == 0);                       // no cell size

        View view;
        view.set_cell_aspect(2.0);
        view.set_centre({37.0, -97.0});
        view.set_zoom_km(100);
        view.set_size(100, 30);
        auto vectors_on = [](const vtscreen::Picture& picture) { return picture.vectors.size(); };

        // moving with a direction: one drawing, over the car, which is kept while nothing changes
        Car car;
        car.update(GpsState::Fix, reading(37.0, -97.0, 50, 90));
        CarPen pen;
        vtscreen::Picture first;
        first.init(30, 100);
        pen.update(view, car, first, 9, 17);
        CHECK(vectors_on(first) == 1);
        vtscreen::Picture second;
        second.init(30, 100);
        pen.update(view, car, second, 9, 17);
        CHECK(vectors_on(second) == 1 && second.vectors[0].drawing == first.vectors[0].drawing);      // the same drawing, so it is not sent again
        CHECK(first.vectors[0].row == second.vectors[0].row && first.vectors[0].col == second.vectors[0].col);
        double col, row;
        view.to_cell({37.0, -97.0}, col, row);
        const vtscreen::VectorPlacement& over = first.vectors[0];
        CHECK(over.col <= col && over.col + over.cols >= col && over.row <= row && over.row + over.rows >= row);   // over the car

        // a turn of a degree or two is not a new drawing; a turn of ten degrees is
        car.update(GpsState::Fix, reading(37.0, -97.0, 50, 91.5));
        vtscreen::Picture nudged;
        nudged.init(30, 100);
        pen.update(view, car, nudged, 9, 17);
        CHECK(vectors_on(nudged) == 1 && nudged.vectors[0].drawing == first.vectors[0].drawing);
        car.update(GpsState::Fix, reading(37.0, -97.0, 50, 100));
        vtscreen::Picture turned;
        turned.init(30, 100);
        pen.update(view, car, turned, 9, 17);
        CHECK(vectors_on(turned) == 1 && turned.vectors[0].drawing != first.vectors[0].drawing);

        // a car that has moved is a new drawing, at its new place
        car.update(GpsState::Fix, reading(37.05, -97.0, 50, 100));
        vtscreen::Picture moved;
        moved.init(30, 100);
        pen.update(view, car, moved, 9, 17);
        CHECK(vectors_on(moved) == 1 && moved.vectors[0].drawing != turned.vectors[0].drawing && moved.vectors[0].row != turned.vectors[0].row);

        auto east_car = []() {
            Car moving;
            moving.update(GpsState::Fix, reading(37.0, -97.0, 50, 90));
            return moving;
        };
        // a car that is slow: a dot at its place, a drawing of its own, kept while nothing changes, and the arrow comes back
        Car slow;
        slow.update(GpsState::Fix, reading(37.0, -97.0, 0.5, 90));
        vtscreen::Picture dot1, dot2, back;
        dot1.init(30, 100);
        dot2.init(30, 100);
        back.init(30, 100);
        pen.update(view, slow, dot1, 9, 17);
        CHECK(vectors_on(dot1) == 1 && dot1.vectors[0].drawing != first.vectors[0].drawing);
        pen.update(view, slow, dot2, 9, 17);
        CHECK(vectors_on(dot2) == 1 && dot2.vectors[0].drawing == dot1.vectors[0].drawing);
        view.to_cell({37.0, -97.0}, col, row);
        CHECK(dot1.vectors[0].col <= col && dot1.vectors[0].col + dot1.vectors[0].cols >= col);
        CHECK(dot1.vectors[0].row <= row && dot1.vectors[0].row + dot1.vectors[0].rows >= row);
        pen.update(view, east_car(), back, 9, 17);
        CHECK(vectors_on(back) == 1 && back.vectors[0].drawing != dot1.vectors[0].drawing);

        // nothing for a car with no fix, off the screen, or when the cell size is not known
        vtscreen::Picture none;
        none.init(30, 100);
        Car lost;
        pen.update(view, lost, none, 9, 17);
        CHECK(vectors_on(none) == 0);
        pen.update(view, car, none, 0, 0);
        CHECK(vectors_on(none) == 0);
        Car far;
        far.update(GpsState::Fix, reading(45.0, -97.0, 50, 0));
        pen.update(view, far, none, 9, 17);
        CHECK(vectors_on(none) == 0);

        // the letter: with the car drawn the other way, no letter, moving or slow
        vtscreen::Picture letters;
        letters.init(30, 100);
        draw_car(view, car, letters, false);
        Car stopped;
        stopped.update(GpsState::Fix, reading(37.0, -97.0, 0.5, 90));
        draw_car(view, stopped, letters, false);
        for (const vtscreen::PicCell& c : letters.cell) CHECK(!c.text);
        view.to_cell({37.0, -97.0}, col, row);
        vtscreen::Picture plus;
        plus.init(30, 100);
        draw_car(view, stopped, plus);                                                      // the default is still the letter +
        CHECK(at_cell(plus, (int)row, (int)col) == U'+');
        vtscreen::Picture both;
        both.init(30, 100);
        Car east;
        east.update(GpsState::Fix, reading(37.0, -97.0, 50, 90));
        draw_car(view, east, both);                                                         // the default is still the letter arrow
        CHECK(at_cell(both, (int)row, (int)col) == U'→');
    }

    if (failures == 0) std::printf("all car tests passed\n");
    return failures == 0 ? 0 : 1;
}
