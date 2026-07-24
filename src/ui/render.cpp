#include "ui/render.h"

namespace ui {

void clearContentArea() {
    lcd.fillRect(0, CONTENT_Y, SCREEN_W, CONTENT_H, COLOR_BG);
}

void drawSectionLabel(int16_t x, int16_t y, const char* label) {
    lcd.setFont(&fonts::FreeSans9pt7b); // matches Knob's own label font/size
    lcd.setTextDatum(lgfx::top_left);
    lcd.setTextColor(COLOR_FG, COLOR_BG);
    lcd.drawString(label, x, y);
}

} // namespace ui
