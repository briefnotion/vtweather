// Tests for the scale: a round number of miles that fits, its label, the bar as letters and as a drawing.
#include <cmath>
#include <string>

#include "check.h"
#include "src/scale.h"

using namespace vtw;

namespace {

View view_of(int cols, int rows, double zoom_km, double lat = 40) {
    View v;
    v.set_cell_aspect(2.0);
    v.set_size(cols, rows);
    v.set_centre({lat, -100});
    v.set_zoom_km(zoom_km);
    return v;
}

std::u32string row_text(const vtscreen::Picture& p, int row) {
    std::u32string s;
    for (int c = 0; c < p.cols; c++) s += p.at(row, c).text ? p.at(row, c).ch : U' ';
    return s;
}

}  // namespace

int main() {
    CHECK_NEAR(KM_PER_MILE * MILES_PER_KM, 1.0, 1e-12);
    CHECK_NEAR(100 * MILES_PER_KM, 62.1371, 1e-3);

    // ---- a round number of miles, the longest that fits
    {
        const View v = view_of(100, 30, 1000);                    // 10 km (6.2 miles) a column at the centre
        const ScaleBar bar = scale_bar(v);
        CHECK(bar.miles > 0);
        CHECK(bar.cols <= 24.0 && bar.cols >= SCALE_MIN_COLS);
        CHECK_NEAR(bar.cols, bar.miles / (v.km_per_col() * MILES_PER_KM), 1e-9);
        // 1, 2 or 5 times a power of ten
        const double power = std::pow(10.0, std::floor(std::log10(bar.miles) + 1e-9));
        const double lead = bar.miles / power;
        CHECK(std::fabs(lead - 1) < 1e-9 || std::fabs(lead - 2) < 1e-9 || std::fabs(lead - 5) < 1e-9);
        // and the next one up does not fit
        const double next = lead < 1.5 ? 2 * power : (lead < 3 ? 5 * power : 10 * power);
        CHECK(next / (v.km_per_col() * MILES_PER_KM) > 24.0);
        CHECK(bar.label == "20 mi" || bar.label == "50 mi" || bar.label == "10 mi" || bar.label == "100 mi");
        // a narrow screen: a quarter of its width
        const ScaleBar narrow = scale_bar(view_of(40, 30, 1000));
        CHECK(narrow.cols <= 10.0 + 1e-9 && narrow.miles > 0);
        // nothing when even the smallest does not fit, or there is nothing to measure
        CHECK(scale_bar(view_of(12, 30, 1000)).miles == 0);
        CHECK(scale_bar(view_of(1, 1, 1000)).miles == 0);
    }

    // ---- the label
    {
        View close = view_of(100, 30, 2);                          // 2 km across: a fraction of a mile
        const ScaleBar bar = scale_bar(close);
        CHECK(bar.miles > 0 && bar.miles < 1);
        CHECK(bar.label.find('.') != std::string::npos && bar.label.find(" mi") == bar.label.size() - 3);
        const ScaleBar far = scale_bar(view_of(100, 30, 6000));
        CHECK(far.miles >= 100 && far.label.find('.') == std::string::npos);
        // the same screen at the same zoom: the same scale wherever the map is turned
        View turned = view_of(100, 30, 1000);
        turned.set_heading(37);
        CHECK(scale_bar(turned).miles == scale_bar(view_of(100, 30, 1000)).miles);
    }

    // ---- as letters: a bar a whole number of cells, then the label, on the row above the last
    {
        const View v = view_of(100, 30, 1000);
        vtscreen::Picture p;
        p.init(29, 100);                                           // 30 rows in all
        draw_scale(v, p, true);
        const int row = scale_row(p);
        CHECK(row == p.rows - 2);
        const ScaleBar bar = scale_bar(v);
        const int cells = std::max(2, (int)std::lround(bar.cols));
        const std::u32string text = row_text(p, row);
        const int total = cells + 1 + (int)bar.label.size();
        const int col = scale_col(total, 100, 1 << 30);
        CHECK(std::abs((col - 1) - (100 - col - total)) <= 1 + 1);                  // in the middle: the same room on both sides (to a cell)
        CHECK(text[col] == U'├' && text[col + cells - 1] == U'┤');
        CHECK(text[col + 1] == U'─');
        CHECK(text.find(std::u32string(bar.label.begin(), bar.label.end())) == (size_t)(col + cells + 1));
        // a card in the way: as far left as it takes to end before it
        vtscreen::Picture clear;
        clear.init(29, 100);
        draw_scale(v, clear, true, 0, 60);
        const std::u32string moved = row_text(clear, row);
        const int moved_col = scale_col(total, 100, 60);
        CHECK(moved_col + total <= 59 && moved_col < col);
        CHECK(moved[moved_col] == U'├' && moved.find_last_not_of(U' ') == (size_t)(moved_col + total - 1));
        for (int r = 0; r < p.rows; r++) if (r != row) CHECK(row_text(p, r).find_first_not_of(U' ') == std::u32string::npos);
        // too small a picture: nothing
        vtscreen::Picture tiny;
        tiny.init(2, 100);
        draw_scale(v, tiny, true);
        for (const vtscreen::PicCell& c : tiny.cell) CHECK(!c.text);
    }

    // ---- where it goes
    {
        CHECK(scale_col(30, 100, 1 << 30) == 35);                                    // centred
        CHECK(scale_col(30, 100, 60) == 29);                                         // ends at column 58, before the card at 60
        CHECK(scale_col(30, 100, 20) == 1);                                          // never left of the first column
        CHECK(scale_col(30, 100, 75) == 35);                                         // room enough: stays in the middle
    }

    // ---- with the pen: the label is the only letter, after the room the drawn bar takes
    {
        const View v = view_of(100, 30, 1000);
        const ScaleBar bar = scale_bar(v);
        vtscreen::Picture p;
        p.init(29, 100);
        const int cw = 8, ch = 16;
        draw_scale(v, p, false, cw);
        const int cells = scale_pen_cells(bar.cols * cw, cw);
        CHECK(cells * cw >= bar.cols * cw + 2);
        const std::u32string text = row_text(p, scale_row(p));
        CHECK(text.find(U'─') == std::u32string::npos && text.find(U'├') == std::u32string::npos);
        const int col = scale_col(cells + 1 + (int)bar.label.size(), 100, 1 << 30);
        CHECK(text.find(std::u32string(bar.label.begin(), bar.label.end())) == (size_t)(col + cells + 1));

        ScalePen pen;
        pen.update(v, p, cw, ch, false);
        CHECK(make_scale_bar(bar.cols * cw, cells * cw, ch, false) != nullptr);
        CHECK(make_scale_bar(0, 100, 16, false) == nullptr && make_scale_bar(50, 0, 16, false) == nullptr);
        // nothing, and no trouble, with no cell size or a picture too small
        ScalePen none;
        none.update(v, p, 0, ch, false);
        vtscreen::Picture tiny;
        tiny.init(2, 100);
        none.update(v, tiny, cw, ch, false);
    }

    if (failures == 0) std::printf("all scale tests passed\n");
    return failures == 0 ? 0 : 1;
}
