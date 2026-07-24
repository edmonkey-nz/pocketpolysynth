#include "hardware/display.h"
#include "hardware/pins.h"

LGFX::LGFX() {
    { auto cfg = _panel.config();
      cfg.memory_width  = SCREEN_W;
      cfg.memory_height = SCREEN_H;
      cfg.panel_width   = SCREEN_W;
      cfg.panel_height  = SCREEN_H;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      _panel.config(cfg); }

    { auto cfg = _bus.config();
      cfg.panel = &_panel;

      cfg.pin_d0  = LCD_B0;
      cfg.pin_d1  = LCD_B1;
      cfg.pin_d2  = LCD_B2;
      cfg.pin_d3  = LCD_B3;
      cfg.pin_d4  = LCD_B4;
      cfg.pin_d5  = LCD_G0;
      cfg.pin_d6  = LCD_G1;
      cfg.pin_d7  = LCD_G2;
      cfg.pin_d8  = LCD_G3;
      cfg.pin_d9  = LCD_G4;
      cfg.pin_d10 = LCD_G5;
      cfg.pin_d11 = LCD_R0;
      cfg.pin_d12 = LCD_R1;
      cfg.pin_d13 = LCD_R2;
      cfg.pin_d14 = LCD_R3;
      cfg.pin_d15 = LCD_R4;

      cfg.pin_henable = LCD_DE;
      cfg.pin_vsync   = LCD_VSYNC;
      cfg.pin_hsync   = LCD_HSYNC;
      cfg.pin_pclk    = LCD_PCLK;
      cfg.freq_write  = 16000000;

      // Panel timing — confirmed working on this board (CLAUDE.md §2).
      // Do not change without re-verifying on hardware.
      cfg.hsync_polarity    = 0;
      cfg.hsync_front_porch = 8;
      cfg.hsync_pulse_width = 4;
      cfg.hsync_back_porch  = 8;
      cfg.vsync_polarity    = 0;
      cfg.vsync_front_porch = 8;
      cfg.vsync_pulse_width = 4;
      cfg.vsync_back_porch  = 8;
      cfg.pclk_active_neg   = 1;
      cfg.de_idle_high      = 0;
      cfg.pclk_idle_high    = 0;

      _bus.config(cfg);
      _panel.setBus(&_bus); }

    { auto cfg = _light.config();
      cfg.pin_bl      = LCD_BL;
      cfg.invert      = false;
      cfg.freq        = 44100;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light); }

    // Framebuffer lives in PSRAM — this is an 800x480 panel, far too big
    // for internal SRAM alongside AMY + heap (CLAUDE.md §2 PSRAM note).
    { auto cfg = _panel.config_detail();
      cfg.use_psram = 1; // 0=SRAM only, 1=PSRAM+SRAM, 2=PSRAM only
      _panel.config_detail(cfg); }

    setPanel(&_panel);
}

LGFX lcd;

namespace display {

void init() {
    lcd.init();               // must be the first peripheral call (CLAUDE.md §2)
    lcd.setRotation(0);
    lcd.setBrightness(255);
    lcd.fillScreen(TFT_BLACK);
}

void splash(const char* title, const char* subtitle) {
    lcd.fillScreen(TFT_BLACK);

    lcd.setTextDatum(lgfx::middle_center);

    lcd.setFont(&fonts::FreeSansBold24pt7b);
    lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    lcd.drawString(title, SCREEN_W / 2, SCREEN_H / 2 - 20);

    lcd.setFont(&fonts::FreeSans12pt7b);
    lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    lcd.drawString(subtitle ? subtitle : "display OK", SCREEN_W / 2, SCREEN_H / 2 + 40);
}

} // namespace display
