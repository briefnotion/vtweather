#include "rain_style.h"

#include <algorithm>
#include <cmath>

#include "draw_radar.h"
#include "rain_contours.h"

namespace vtw {

namespace {

constexpr uint8_t BAND_COLOUR[RAIN_BANDS][3] = {{70, 210, 130}, {240, 220, 50}, {245, 120, 30}, {220, 40, 200}};
constexpr double TINT_SHARE = 0.30;                       // how much of a band's colour is the tint under it

}  // namespace

RainStyle rain_style(int band, bool white) {
    band = std::max(0, std::min(RAIN_BANDS - 1, band));
    RainStyle style;
    const FillPattern fill_by_band[RAIN_BANDS] = {FillPattern::Dots, FillPattern::Horizontal, FillPattern::Rising, FillPattern::Falling};
    style.line = LineStyle::Solid;
    style.fill = fill_by_band[band];
    if (white) {
        style.r = style.g = style.b = 255;
    } else {
        style.r = BAND_COLOUR[band][0]; style.g = BAND_COLOUR[band][1]; style.b = BAND_COLOUR[band][2];
    }
    return style;
}

RainTint rain_tint(int dbz) {
    const RainLook look = rain_look(dbz);
    return {(int)std::lround(look.r * TINT_SHARE), (int)std::lround(look.g * TINT_SHARE), (int)std::lround(look.b * TINT_SHARE)};
}

// Retired: the tint used to be a share of the band's own colour, one of four.
#if 0
RainTint rain_tint(int band) {
    band = std::max(0, std::min(RAIN_BANDS - 1, band));
    return {(int)std::lround(BAND_COLOUR[band][0] * TINT_SHARE), (int)std::lround(BAND_COLOUR[band][1] * TINT_SHARE),
            (int)std::lround(BAND_COLOUR[band][2] * TINT_SHARE)};
}
#endif

}  // namespace vtw
