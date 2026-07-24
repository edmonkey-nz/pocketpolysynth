#include "ui/widgets/button.h"
#include "ui/render.h"
#include "core/param_registry.h"
#include <string.h>

Button::Button(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, bool momentary)
    : Widget(x, y, w, h), _momentary(momentary) {
    strncpy(_label, label, sizeof(_label) - 1);
    _label[sizeof(_label) - 1] = '\0';
}

void Button::setValue(bool on) {
    _on = on;
    markDirty();
    // Fire the same callback a real touch-driven toggle would, so a
    // patch-load-driven change (via registerParam) has the same side
    // effects as a finger tap, not just a visual update.
    if (_cb) _cb(_label, _on, _ctx);
}

void Button::setLabel(const char* label) {
    strncpy(_label, label, sizeof(_label) - 1);
    _label[sizeof(_label) - 1] = '\0';
    markDirty();
}

void Button::registerParam(const char* id) {
    param_registry::add(
        id, 0.0f, 1.0f,
        [](void* ctx) { return static_cast<Button*>(ctx)->value() ? 1.0f : 0.0f; },
        [](float v, void* ctx) { static_cast<Button*>(ctx)->setValue(v >= 0.5f); },
        this);
}

void Button::onTouchDown(int16_t px, int16_t py) {
    _pressed = true;
    markDirty();
    if (_momentary && _cb) _cb(_label, true, _ctx);
}

void Button::onTouchUp() {
    _pressed = false;
    if (_momentary) {
        if (_cb) _cb(_label, false, _ctx);
    } else {
        _on = !_on;
        if (_cb) _cb(_label, _on, _ctx);
    }
    markDirty();
}

void Button::draw() {
    bool lit = _momentary ? _pressed : (_on || _pressed);

    // Outer/inner fill pair gives an outlined look when off and a solid
    // fill when on/pressed — same fill-only approach as Knob's ring.
    lcd.fillRoundRect(boundsX, boundsY, boundsW, boundsH, 8,
                       lit ? ui::COLOR_ACCENT : ui::COLOR_SURFACE);
    lcd.fillRoundRect(boundsX + 2, boundsY + 2, boundsW - 4, boundsH - 4, 6,
                       lit ? ui::COLOR_ACCENT : ui::COLOR_BG);

    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::middle_center);
    lcd.setTextColor(lit ? ui::COLOR_BG : ui::COLOR_FG, lit ? ui::COLOR_ACCENT : ui::COLOR_BG);
    lcd.drawString(_label, boundsX + boundsW / 2, boundsY + boundsH / 2);
}
