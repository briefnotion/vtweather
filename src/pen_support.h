// What the terminal can draw the pen map with, found by asking it (vtpen's probe) once at start-up:
// ReGIS (small and quick, but only as big as the terminal's ReGIS screen: it has to cover the whole map), else Sixel
// (pixels, any size), else nothing, and then the map is letters only, as it was before the pen.
#pragma once

#include <memory>
#include <string>

#include "vtpen_probe.h"

namespace vtscreen { class Display; }

namespace vtw {

enum class PenKind { None, Sixel, Regis };

struct PenSupport {
    PenKind kind = PenKind::None;
    int cell_w = 0, cell_h = 0;          // one character cell, in pixels
    int surface_w = 0, surface_h = 0;    // the ReGIS screen, in pixels (ReGIS only)
};

// What to use, from what the terminal said, for a map cols x rows cells big: ReGIS if it lists ReGIS, says how big a cell
// is, and its ReGIS screen (the biggest picture it allows, at most the window) covers the whole map; else Sixel if it
// can draw it and says how big a cell is; else none.
PenSupport pen_support_from(const vtpen::Capabilities& capabilities, int map_cols, int map_rows);

// Can the pen map be drawn over a map of this many cells? Always with Sixel; with ReGIS only if its screen covers the
// map (a window made bigger since start-up may not be covered any more); never with none.
bool pen_covers(const PenSupport& support, int map_cols, int map_rows);

// Ask the terminal on standard input and output (about a second at most). None if they are not a terminal, if it does not
// answer, or on a system where vtpen's probe is not available (Windows). What the terminal said is also put in `capabilities`
// when it is given (hand it to PenWatcher::start).
PenSupport detect_pen_support(int map_cols, int map_rows, vtpen::Capabilities* capabilities = nullptr);

// Tell vtscreen: set_image_support for Sixel, set_regis_support for ReGIS. Call before the Display is opened.
void apply_pen_support(const PenSupport& support);

// The same for a Display that is already open (a window made bigger or smaller, so the support was worked out again): vtscreen is told,
// and the Display switches to ReGIS, to Sixel pixels or to neither, as `support` says.
void apply_pen_support(vtscreen::Display& display, const PenSupport& support);

// Keeps what the terminal can draw up to date while the program runs and the window is resized: the sizes found at start-up are old
// after a resize, and a ReGIS screen cut from the old window size no longer covers a bigger one. It asks again (vtpen's ResizeWatcher),
// takes the answers out of the keys, and works the support out anew. Does nothing (and holds nothing back) when it was not started, and
// on a system where vtpen's probe is not available.
//
//   PenWatcher watcher;  watcher.start(capabilities);         // after detect_pen_support
//   on a resize:         watcher.ask();
//   each frame:          typed = watcher.feed(typed);         // the bytes that came from the keyboard; call it even with none
//                        if (watcher.changed()) { support = watcher.support(cols, rows); apply_pen_support(display, support); }
class PenWatcher {
public:
    PenWatcher();
    ~PenWatcher();
    PenWatcher(const PenWatcher&) = delete;
    PenWatcher& operator=(const PenWatcher&) = delete;

    // Begin watching, from what the terminal said at start-up. Only if it answered at all.
    void start(const vtpen::Capabilities& capabilities);
    bool active() const;
    void ask();                                       // the window was resized: ask the terminal again
    std::string feed(const std::string& bytes);       // returns the bytes with the terminal's answers taken out
    bool changed();                                   // true once when the sizes are new
    PenSupport support(int map_cols, int map_rows) const;   // what to use now, for a map this many cells big

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace vtw
