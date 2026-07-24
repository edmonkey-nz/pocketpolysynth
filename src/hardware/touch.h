#pragma once
#include <stdint.h>

// GT911 capacitive touch, polling mode only (CLAUDE.md §3.2): GPIO18 is
// shared with I2S_LRCLK, so touch never uses interrupts and poll() never
// reads the INT pin's level. init() must run BEFORE amy_engine.start(),
// though — the GT911 reset/address-select handshake briefly drives the
// INT pin as a GPIO output, which is only safe while I2S hasn't claimed
// that pin yet. poll() is pure I2C after that and is safe every tick,
// including once audio is running.
struct TouchState {
    int16_t x = 0;
    int16_t y = 0;
    bool pressed = false;      // finger currently down
    bool justPressed = false;  // true for exactly one poll() call
    bool justReleased = false; // true for exactly one poll() call
};

namespace touch {

void init();
void poll();
const TouchState& state();

} // namespace touch
