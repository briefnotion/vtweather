#include "draw_places.h"

#include <algorithm>



namespace vtw {

namespace {

constexpr int OWN_R = 120, OWN_G = 235, OWN_B = 235;

// How many cells a UTF-8 name takes (one a character).
int cells_of(const std::string& s) {
    int cells = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) cells++;
    return cells;
}

bool runs_into(const LabelSpan& span, const std::vector<LabelSpan>& taken) {
    return std::any_of(taken.begin(), taken.end(), [&](const LabelSpan& t) {
        return t.row == span.row && span.from <= t.to + 1 && span.to >= t.from - 1;
    });
}

}  // namespace

std::vector<LabelSpan> draw_my_places(const View& view, const std::vector<MyPlace>& places, vtscreen::Picture& picture) {
    std::vector<LabelSpan> taken;
    for (const MyPlace& place : places) {
        double x, y;
        view.to_cell(place.at, x, y);
        if (!(x >= 0 && y >= 0 && x < view.cols() && y < view.rows())) continue;
        const int col = (int)x, row = (int)y;
        if (col >= picture.cols || row >= picture.rows) continue;
        const int length = cells_of(place.name);
        int text_col = col + 2;                                                 // the *, a space, the name
        if (text_col + length > picture.cols && col - 1 - length >= 0) text_col = col - 1 - length;
        picture.text(row, col, "*", OWN_R, OWN_G, OWN_B);
        picture.text(row, text_col, place.name, OWN_R, OWN_G, OWN_B);
        taken.push_back({row, std::min(col, text_col), std::max(col, text_col + length - 1)});
    }
    return taken;
}

void draw_places(const PlaceLabels& places, vtscreen::Picture& picture, const std::vector<LabelSpan>* taken) {
    for (const PlaceLabel& label : places.labels()) {
        const LabelSpan span{label.row, std::min(label.col, label.text_col),
                             std::max(label.col, label.text_col + cells_of(label.text) - 1)};
        if (taken && runs_into(span, *taken)) continue;
        int level = 170;                                     // small towns: grey
        if (label.population >= 1000000) level = 240;        // big cities: white
        else if (label.population >= 150000) level = 205;
        const int r = level, g = level, b = level > 200 ? level - 10 : level - 15;
        picture.text(label.row, label.col, "\xE2\x80\xA2", r, g, b);       // a dot
        picture.text(label.row, label.text_col, label.text, r, g, b);
    }
}

}  // namespace vtw
