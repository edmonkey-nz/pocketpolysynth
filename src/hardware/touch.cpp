#include "hardware/touch.h"
#include "hardware/pins.h"
#include <TAMC_GT911.h>
#include <Arduino.h>

namespace {
// INT intentionally NOT wired to TOUCH_INT (GPIO18/I2S_LRCLK) here: passing
// -1 tells the library to never touch that pin at all, including the
// brief GPIO-output use during begin()'s reset/address-select handshake.
// That sidesteps the sharing conflict entirely, rather than requiring
// touch::init() to run before amy_engine.start() — see CLAUDE.md §3.2.
TAMC_GT911 gt911(TOUCH_SDA, TOUCH_SCL, -1, TOUCH_RST, SCREEN_W, SCREEN_H);
TouchState g_state;

uint32_t g_lastReadMs = 0;
// GT911's own internal scan cycle is much slower than our ~2ms loop tick,
// and read() clears the chip's status flag on every call — reading faster
// than the chip's native scan rate races its refresh (see CLAUDE.md §3.2).
constexpr uint32_t READ_INTERVAL_MS = 15;

// The GT911 can report isTouched=false for a poll or two even while a
// finger is still physically down mid-gesture. Treat a touch as still
// "active" until the gap since the last positive read exceeds this, so a
// continuous drag doesn't fragment into spurious press/release cycles.
constexpr uint32_t GESTURE_TIMEOUT_MS = 150;
uint32_t g_lastTouchMs = 0;
bool g_gestureActive = false;
}

namespace touch {

void init() {
    gt911.begin();
    gt911.setRotation(ROTATION_INVERTED); // matches this board's touch/panel orientation
}

void poll() {
    // One-shot flags are valid for exactly one poll() call (CLAUDE.md §7).
    g_state.justPressed = false;
    g_state.justReleased = false;

    uint32_t now = millis();
    if (now - g_lastReadMs < READ_INTERVAL_MS) return;
    g_lastReadMs = now;

    gt911.read();

    if (gt911.isTouched) {
        g_state.x = gt911.points[0].x;
        g_state.y = gt911.points[0].y;
        g_lastTouchMs = now;

        if (!g_gestureActive) {
            g_gestureActive = true;
            g_state.justPressed = true;
        }
    } else if (g_gestureActive && (now - g_lastTouchMs) > GESTURE_TIMEOUT_MS) {
        g_gestureActive = false;
        g_state.justReleased = true;
    }

    g_state.pressed = g_gestureActive;
}

const TouchState& state() { return g_state; }

} // namespace touch
