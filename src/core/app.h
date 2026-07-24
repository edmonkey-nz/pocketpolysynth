#pragma once

// Owns the app's subsystems above the hardware layer — currently the tab
// bar + panels — and drives per-tick UI updates. main.cpp only calls
// app::init() once (CLAUDE.md §6 step 8) and app::update() every loop()
// tick; it never touches panels/widgets directly.
namespace app {

void init();   // build tab bar, register panels, first full draw
void update(); // touch dispatch + per-tick redraw

} // namespace app
