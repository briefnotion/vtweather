#include "draw_ground.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vtw {

namespace {

// Each line has its own brightness, a step apart, so that they can be told apart even without colour
// (and all stay below the rain, which starts at 0.36).
constexpr double RIVER_BRIGHTNESS = 0.15;
constexpr double ROAD_BRIGHTNESS = 0.16;
constexpr double STATE_BRIGHTNESS = 0.20;
constexpr double HIGHWAY_BRIGHTNESS = 0.23;
constexpr double COUNTRY_BRIGHTNESS = 0.26;
constexpr double COAST_BRIGHTNESS = 0.33;

// Water: a navy background, with letters a little brighter than it, the colour of the top of a wave.
// Without colour the letters show: the brightness is the lowest that makes
// any (a hair above the first of the 16 steps, 1/16, where the group of faint dots starts). Each
// water cell has a shimmer of its own: one change of letter every so many seconds, from 10 to 80, always
// a whole number of 5 second ticks (at the usual 30 frames a second; --fps speeds it all up or slows it).
// The ticks matter: any letter written under the lines drawn with ReGIS has them all sent again, so with
// cells changing at just any moment they were sent nearly every frame, and flickered badly.
constexpr double WATER_BRIGHTNESS = 0.07;
constexpr double WATER_SHIMMER_SLOWEST = 0.001;              // the range a cell's number is picked from, before
constexpr double WATER_SHIMMER_FASTEST = 0.01;               // it is moved to the nearest tick
constexpr double WATER_TICK_SECONDS = 5.0;
constexpr long WATER_FEWEST_TICKS = 2, WATER_MOST_TICKS = 16;       // 10 and 80 seconds
constexpr int WATER_R = 8, WATER_G = 22, WATER_B = 48;        // the background
constexpr int WAVE_R = 17, WAVE_G = 51, WAVE_B = 85;           // the letters (exact steps of vtscreen's 16, so sent as written)

// Land has no colour of its own and no letters: it is left as it is, showing the terminal's own
// background. Lines on the land are letters only, with no background colour; each kind is a layer.

// The shimmer of the cell at col, row. It looks random, but it has to be the same
// every time: the picture is drawn afresh every frame, and a shimmer that changed would flicker.
double water_shimmer(int col, int row) {
    uint32_t h = (uint32_t)row * 73856093u ^ (uint32_t)col * 19349663u;
    h ^= h >> 16; h *= 0x7feb352dU;
    h ^= h >> 15; h *= 0x846ca68bU;
    h ^= h >> 16;
    const double picked = WATER_SHIMMER_SLOWEST + (WATER_SHIMMER_FASTEST - WATER_SHIMMER_SLOWEST) * (h % 1024) / 1023.0;
    const double a_tick = vtscreen::SHIMMER_FRAMES / (30.0 * WATER_TICK_SECONDS);   // the shimmer of one change a tick
    const long ticks = std::min(std::max(std::lround(a_tick / picked), WATER_FEWEST_TICKS), WATER_MOST_TICKS);
    return a_tick / ticks;
}

void set_water(vtscreen::PicCell& cell, int col, int row) {
    cell.lum = WATER_BRIGHTNESS;
    cell.shimmer = water_shimmer(col, row);
    cell.r = WAVE_R; cell.g = WAVE_G; cell.b = WAVE_B;                    // the letters,
    cell.alt_lum = 1.0;                                                   // and the colour behind them
    cell.alt_r = WATER_R; cell.alt_g = WATER_G; cell.alt_b = WATER_B;
}

}  // namespace

void draw_ground(const GroundMap& ground, vtscreen::Picture& picture, LayerBlend& blend, bool lines) {
    for (int row = 0; row < ground.rows(); row++)
        for (int col = 0; col < ground.cols(); col++) {
            vtscreen::PicCell& cell = picture.at(row, col);
            const Ground kind = ground.at(col, row);
            const uint8_t features = ground.features_at(col, row);
            if (kind == Ground::Water) {                             // borders, roads and rivers do not run over water
                set_water(cell, col, row);
                continue;
            }
            if (!lines) continue;
            // Every line in the cell is a layer of its own (the two kinds of border, and the two of road, are one
            // layer each: the brighter kind is the one drawn).
            if (kind == Ground::Coast) blend.add(row, col, Layer::Coast, COAST_BRIGHTNESS, 190, 170, 120);
            if (features & FEATURE_COUNTRY) blend.add(row, col, Layer::Border, COUNTRY_BRIGHTNESS, 215, 120, 150);
            else if (features & FEATURE_STATE) blend.add(row, col, Layer::Border, STATE_BRIGHTNESS, 150, 120, 175);
            if (features & FEATURE_HIGHWAY) blend.add(row, col, Layer::Road, HIGHWAY_BRIGHTNESS, 230, 180, 85);
            else if (features & FEATURE_ROAD) blend.add(row, col, Layer::Road, ROAD_BRIGHTNESS, 165, 135, 80);
            if (features & FEATURE_RIVER) blend.add(row, col, Layer::River, RIVER_BRIGHTNESS, 70, 140, 205);
        }
}

}  // namespace vtw
