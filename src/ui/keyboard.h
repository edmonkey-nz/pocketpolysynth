#pragma once
#include <stdint.h>

// Full-screen modal QWERTY entry (CLAUDE.md §7 modal overlay pattern):
// uppercase letters only (no shift key) plus a digits/symbols toggle —
// matches typical hardware-synth patch-naming UX and keeps the touch
// surface simple. The symbol set is restricted to filename-safe
// characters, since typed text becomes an SD filename (CLAUDE.md §9).
//
// Usage: app::init() calls keyboard::init() once. Any panel can call
// keyboard::open() to request text; app::update() must check
// keyboard::isActive() and route touch/render to this module instead of
// the tab bar while a keyboard session is open.
namespace keyboard {

using DoneCB = void (*)(const char* text, bool accepted, void* ctx);

void init();  // register widgets — call once from app::init()
void open(const char* initialText, DoneCB cb, void* ctx);
bool isActive();
void render();
void onTouch(int16_t x, int16_t y, bool justPressed, bool justReleased);

} // namespace keyboard
