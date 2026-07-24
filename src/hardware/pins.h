#pragma once
// ─────────────────────────────────────────────────────────────
// pins.h — ALL pin assignments for the ESP32-8048S050C in one place.
// Verified working. Do not change without re-verifying on hardware.
// See CLAUDE.md §2 for the constraints tied to these pins.
// ─────────────────────────────────────────────────────────────

// ── Display (ST7262 RGB parallel, LovyanGFX) ─────────────────
// Blue
#define LCD_B0  8
#define LCD_B1  3
#define LCD_B2  46
#define LCD_B3  9
#define LCD_B4  1
// Green
#define LCD_G0  5
#define LCD_G1  6
#define LCD_G2  7
#define LCD_G3  15
#define LCD_G4  16
#define LCD_G5  4
// Red
#define LCD_R0  45
#define LCD_R1  48
#define LCD_R2  47
#define LCD_R3  21
#define LCD_R4  14
// Sync / clock
#define LCD_DE      40
#define LCD_VSYNC   41
#define LCD_HSYNC   39
#define LCD_PCLK    42
#define LCD_BL      2   // backlight

// ── Touch (GT911, I2C) ───────────────────────────────────────
// REVERTED to GPIO19 (2026-07-24): a GPIO0 rework was attempted (moving
// touch's SDA off the shared I2S_BCLK pin, to let touch and the bt_bridge
// follower-mode work at the same time — see
// INCIDENT_i2s_follower_crash.md) but didn't get to a confirmed-working
// state on real hardware and was paused. This board is back to its
// original, long-stable standalone config: touch on GPIO19, I2S as
// master (see i2s.c) — no bt_bridge dependency. Revisit the GPIO0 move
// later if picking this back up; check the physical trace-cut/rewire
// state on the board before assuming either pin is authoritative.
#define TOUCH_SDA   19
#define TOUCH_SCL   20
#define TOUCH_RST   38
#define TOUCH_INT   18   // shared with I2S_LRCLK! use polling (INT=-1). See §3.2

// ── Audio (MAX98357A, I2S) ───────────────────────────────────
// NOTE: on v1.1 PCBs, I2S_BCLK is GPIO0 instead of 19 — see TOUCH_SDA
// caution above.
#define I2S_BCLK    19
#define I2S_LRCLK   18   // == TOUCH_INT (GPIO18)
#define I2S_DOUT    17

// ── SD card (SPI) ────────────────────────────────────────────
#define SD_CS       10
#define SD_MOSI     11
#define SD_SCK      12
#define SD_MISO     13

// ── Screen geometry ──────────────────────────────────────────
#define SCREEN_W    800
#define SCREEN_H    480
