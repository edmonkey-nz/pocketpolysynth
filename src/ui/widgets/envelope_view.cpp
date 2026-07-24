#include "ui/widgets/envelope_view.h"
#include "ui/render.h"
#include <string.h>

namespace {
constexpr int16_t LABEL_H = 18;
constexpr int16_t MARGIN  = 8;

// Filled trapezoid between (x0,y0) and (x1,y1) down to baseline — a fill,
// not a stroke, so the envelope's near-vertical attack/release edges
// render reliably (see CLAUDE.md §2 display quirk note).
void fillTrapezoid(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t baseline, int color) {
    if (x1 <= x0) return;
    lcd.fillTriangle(x0, baseline, x0, y0, x1, y1, color);
    lcd.fillTriangle(x0, baseline, x1, y1, x1, baseline, color);
}
}

EnvelopeView::EnvelopeView(int16_t x, int16_t y, int16_t w, int16_t h, const char* label)
    : Widget(x, y, w, h) {
    strncpy(_label, label, sizeof(_label) - 1);
    _label[sizeof(_label) - 1] = '\0';
}

void EnvelopeView::setADSR(float attack, float decay, float sustain, float release) {
    _a = attack;
    _d = decay;
    _s = sustain;
    _r = release;
    markDirty();
}

void EnvelopeView::draw() {
    lcd.fillRect(boundsX, boundsY, boundsW, boundsH, ui::COLOR_BG);

    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::top_left);
    lcd.setTextColor(ui::COLOR_FG, ui::COLOR_BG);
    lcd.drawString(_label, boundsX, boundsY);

    int16_t graphY = boundsY + LABEL_H;
    int16_t graphH = boundsH - LABEL_H;
    int16_t top    = graphY + MARGIN;
    int16_t bottom = graphY + graphH - MARGIN;

    int16_t segW = boundsW / 4;
    int16_t x0 = boundsX;
    int16_t x1 = x0 + (int16_t)(_a * segW);
    int16_t x2 = x1 + (int16_t)(_d * segW);
    int16_t x3 = x2 + segW; // fixed-width visual "held" sustain segment
    int16_t x4 = x3 + (int16_t)(_r * segW);
    int16_t ySustain = bottom - (int16_t)(_s * (bottom - top));

    fillTrapezoid(x0, bottom,    x1, top,      bottom, ui::COLOR_ACCENT);
    fillTrapezoid(x1, top,       x2, ySustain, bottom, ui::COLOR_ACCENT);
    fillTrapezoid(x2, ySustain,  x3, ySustain, bottom, ui::COLOR_ACCENT);
    fillTrapezoid(x3, ySustain,  x4, bottom,   bottom, ui::COLOR_ACCENT);
}
