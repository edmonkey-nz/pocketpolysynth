#pragma once
#include "hardware/display.h"
#include "hardware/pins.h"

// Shared layout metrics + palette (CLAUDE.md §5 ui/render.h, §7 redraw
// discipline). Panels and widgets pull geometry/colors from here so
// "clean and consistent" isn't re-decided per file.
namespace ui {

constexpr int16_t TAB_BAR_H = 44;
constexpr int16_t CONTENT_Y = TAB_BAR_H;
constexpr int16_t CONTENT_H = SCREEN_H - TAB_BAR_H;

// Shared spacing standard — tighter than the original per-panel values,
// used consistently so pages read as one system rather than each panel
// picking its own margins.
constexpr int16_t PAGE_MARGIN = 20; // left/right page margin
constexpr int16_t KNOB_PITCH  = 110; // horizontal distance between knob centers/left-edges

// Small, deliberately limited palette.
constexpr int COLOR_BG      = TFT_BLACK;      // screen / panel background
constexpr int COLOR_SURFACE = TFT_NAVY;       // widget face / off-state fill
constexpr int COLOR_BORDER  = TFT_DARKGREY;   // rings, off-state outlines
constexpr int COLOR_TRACK   = TFT_DARKGREY;   // slider/knob unfilled track
constexpr int COLOR_FG      = TFT_WHITE;      // primary text
constexpr int COLOR_DIM     = TFT_LIGHTGREY;  // secondary text / inactive tab
constexpr int COLOR_ACCENT  = TFT_CYAN;       // active fill, indicators, on-state

// Clears the area below the tab bar. Call ONLY on tab/screen change —
// never per frame (CLAUDE.md §7: no full-screen per-frame repaints).
void clearContentArea();

// Groups a page into labeled sections (e.g. "OSC", "FILTER") — call once
// from a panel's drawChrome(), not per-frame. Same font/size as a Knob's
// own label so section labels read as part of the same visual system.
void drawSectionLabel(int16_t x, int16_t y, const char* label);

} // namespace ui
