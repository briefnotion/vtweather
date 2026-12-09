#include "pen_support.h"

#include <algorithm>

#include "vtscreen/vtscreen.h"

#if defined(VTSCREEN_VECTORS) && !defined(_WIN32) && __has_include("vtpen_probe_posix.h")
#include <unistd.h>

#include "vtpen_probe_posix.h"
#define VTW_CAN_PROBE 1
#endif

namespace vtw {

PenSupport pen_support_from(const vtpen::Capabilities& cap, int map_cols, int map_rows) {
    PenSupport support;
    if (!cap.answered || cap.cell_w <= 0 || cap.cell_h <= 0) return support;
    if (cap.regis) {
        PenSupport regis;
        regis.kind = PenKind::Regis;
        regis.cell_w = cap.cell_w; regis.cell_h = cap.cell_h;
        regis.surface_w = cap.max_width > 0 ? cap.max_width : 800;
        regis.surface_h = cap.max_height > 0 ? cap.max_height : 480;
        if (cap.window_w > 0) regis.surface_w = std::min(regis.surface_w, cap.window_w);
        if (cap.window_h > 0) regis.surface_h = std::min(regis.surface_h, cap.window_h);
        if (pen_covers(regis, map_cols, map_rows)) return regis;
    }
    if (cap.sixel) {
        support.kind = PenKind::Sixel;
        support.cell_w = cap.cell_w; support.cell_h = cap.cell_h;
    }
    return support;
}

bool pen_covers(const PenSupport& support, int map_cols, int map_rows) {
    switch (support.kind) {
        case PenKind::Sixel: return true;
        case PenKind::Regis:
            return (long long)map_cols * support.cell_w <= support.surface_w && (long long)map_rows * support.cell_h <= support.surface_h;
        default: return false;
    }
}

PenSupport detect_pen_support(int map_cols, int map_rows, vtpen::Capabilities* capabilities) {
#ifdef VTW_CAN_PROBE
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return PenSupport();
    const vtpen::Capabilities found = vtpen::probe_terminal(STDIN_FILENO, STDOUT_FILENO, 1000);
    if (capabilities) *capabilities = found;
    return pen_support_from(found, map_cols, map_rows);
#else
    (void)map_cols; (void)map_rows; (void)capabilities;
    return PenSupport();
#endif
}

void apply_pen_support(const PenSupport& support) {
#ifdef VTSCREEN_VECTORS
    vtscreen::set_image_support(0, 0);
    vtscreen::set_regis_support(0, 0, 0, 0);
    if (support.kind == PenKind::Sixel) vtscreen::set_image_support(support.cell_w, support.cell_h);
    if (support.kind == PenKind::Regis) vtscreen::set_regis_support(support.cell_w, support.cell_h, support.surface_w, support.surface_h);
#else
    (void)support;
#endif
}

void apply_pen_support(vtscreen::Display& display, const PenSupport& support) {
    apply_pen_support(support);
#ifdef VTSCREEN_VECTORS
    display.enable_images(support.kind == PenKind::Sixel ? support.cell_w : 0, support.kind == PenKind::Sixel ? support.cell_h : 0);
    if (support.kind == PenKind::Regis) display.enable_regis(support.cell_w, support.cell_h, support.surface_w, support.surface_h);
    else display.enable_regis(0, 0, 0, 0);
#else
    (void)display;
#endif
}

#ifdef VTW_CAN_PROBE
struct PenWatcher::Impl {
    explicit Impl(const vtpen::Capabilities& capabilities) : watch(capabilities, STDOUT_FILENO) {}
    vtpen::ResizeWatcher watch;
};
#else
struct PenWatcher::Impl {};
#endif

PenWatcher::PenWatcher() {}
PenWatcher::~PenWatcher() {}

void PenWatcher::start(const vtpen::Capabilities& capabilities) {
#ifdef VTW_CAN_PROBE
    if (capabilities.answered) impl_.reset(new Impl(capabilities));
#else
    (void)capabilities;
#endif
}

bool PenWatcher::active() const { return impl_ != nullptr; }

void PenWatcher::ask() {
#ifdef VTW_CAN_PROBE
    if (impl_) impl_->watch.ask();
#endif
}

std::string PenWatcher::feed(const std::string& bytes) {
#ifdef VTW_CAN_PROBE
    if (impl_) return impl_->watch.feed(bytes);
#endif
    return bytes;
}

bool PenWatcher::changed() {
#ifdef VTW_CAN_PROBE
    if (impl_) return impl_->watch.changed();
#endif
    return false;
}

PenSupport PenWatcher::support(int map_cols, int map_rows) const {
#ifdef VTW_CAN_PROBE
    if (impl_) return pen_support_from(impl_->watch.capabilities(), map_cols, map_rows);
#endif
    (void)map_cols; (void)map_rows;
    return PenSupport();
}

}  // namespace vtw
