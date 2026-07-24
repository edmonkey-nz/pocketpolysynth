#pragma once
// ─────────────────────────────────────────────────────────────
// display.h — RGB panel bring-up (LovyanGFX). CLAUDE.md §2, §5, §6.
// lcd.init() must be the FIRST peripheral call in setup() (§2).
// ─────────────────────────────────────────────────────────────

#ifndef LGFX_USE_V1
#define LGFX_USE_V1
#endif
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>

// Confirmed-working RGB panel driver for the ESP32-8048S050C (CLAUDE.md §2).
// Do not change pins/timing here without re-verifying on hardware.
class LGFX : public lgfx::LGFX_Device {
public:
    LGFX();

private:
    lgfx::Panel_RGB _panel;
    lgfx::Bus_RGB   _bus;
    lgfx::Light_PWM _light;
};

// Global panel instance. Later hardware/UI modules (touch, ui/render)
// draw and calibrate through this same object.
extern LGFX lcd;

namespace display {

// Bring up the RGB panel + backlight. Must be the first peripheral call
// in setup(), before SD/audio/touch (CLAUDE.md §2, §6).
void init();

// One-shot boot splash proving the panel + PSRAM + LovyanGFX are working.
// subtitle is optional (pass nullptr to omit), e.g. a PSRAM byte count.
void splash(const char* title, const char* subtitle = nullptr);

} // namespace display
