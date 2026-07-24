#include "ui/widgets/knob.h"
#include "ui/render.h"
#include "core/param_registry.h"
#include "core/ui_settings.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

namespace {
constexpr float DEG2RAD  = 3.14159265f / 180.0f;
constexpr int16_t LABEL_H   = 18;
constexpr int16_t VALUE_H   = 16;
constexpr int16_t TOP_GAP   = 2; // between label and circle
constexpr int16_t VALUE_GAP = 5; // between circle and value readout below it
// Full vertical drag distance (px) that sweeps min..max. Small enough for
// a comfortable one-handed drag, large enough for fine control.
constexpr float DRAG_RANGE_PX = 150.0f;
}

Knob::Knob(int16_t x, int16_t y, int16_t diameter, const char* label,
           float minVal, float maxVal, float initial)
    : Widget(x, y, diameter, diameter + LABEL_H + TOP_GAP + VALUE_GAP + VALUE_H),
      _rangeMin(minVal), _rangeMax(maxVal), _value(initial), _diameter(diameter) {
    strncpy(_label, label, sizeof(_label) - 1);
    _label[sizeof(_label) - 1] = '\0';
}

void Knob::setValue(float v) {
    if (v < _rangeMin) v = _rangeMin;
    if (v > _rangeMax) v = _rangeMax;
    if (v == _value) return;
    _value = v;
    markDirty();
    if (_cb) _cb(_label, _value, _ctx);
}

void Knob::showValueLabel(const char* suffix) {
    _alwaysShowValue = true;
    strncpy(_valueSuffix, suffix, sizeof(_valueSuffix) - 1);
    _valueSuffix[sizeof(_valueSuffix) - 1] = '\0';
    markDirty();
}

void Knob::registerParam(const char* id) {
    param_registry::add(
        id, _rangeMin, _rangeMax,
        [](void* ctx) { return static_cast<Knob*>(ctx)->value(); },
        [](float v, void* ctx) { static_cast<Knob*>(ctx)->setValue(v); },
        this);
}

void Knob::onTouchDown(int16_t px, int16_t py) {
    _pressed = true;
    _dragStartY = py;
    _dragStartValue = _value;
    markDirty();
}

void Knob::onTouchMove(int16_t px, int16_t py) {
    float delta = (float)(_dragStartY - py) / DRAG_RANGE_PX * (_rangeMax - _rangeMin);
    setValue(_dragStartValue + delta);
}

void Knob::onTouchUp() {
    _pressed = false;
    markDirty();
}

void Knob::draw() {
    int16_t cx = boundsX + _diameter / 2;
    int16_t cy = boundsY + LABEL_H + TOP_GAP + _diameter / 2;
    int16_t r  = _diameter / 2;

    // Ring drawn as two filled circles rather than a 1px outline stroke —
    // thin strokes that pass near-vertical don't render reliably on this
    // panel (see CLAUDE.md §2 display quirk note).
    lcd.fillCircle(cx, cy, r, _pressed ? ui::COLOR_ACCENT : ui::COLOR_BORDER);
    lcd.fillCircle(cx, cy, r - 3, ui::COLOR_SURFACE);

    float t = (_value - _rangeMin) / (_rangeMax - _rangeMin);
    float angleRad = (-135.0f + t * 270.0f) * DEG2RAD;
    int16_t dotR = r - 10;
    int16_t px = cx + (int16_t)(dotR * sinf(angleRad));
    int16_t py = cy - (int16_t)(dotR * cosf(angleRad));
    lcd.fillCircle(px, py, 4, ui::COLOR_ACCENT);

    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(lgfx::top_center);
    lcd.setTextColor(ui::COLOR_FG, ui::COLOR_BG);
    lcd.drawString(_label, cx, boundsY);

    // Always clear the value-text band first — otherwise toggling the
    // setting off leaves the last-drawn "%" text as a stale ghost, since
    // skipping drawString() alone doesn't erase anything.
    lcd.fillRect(boundsX, boundsY + boundsH - VALUE_H, boundsW, VALUE_H, ui::COLOR_BG);
    if (_alwaysShowValue) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%.0f%s", _value, _valueSuffix);
        lcd.setTextDatum(lgfx::bottom_center);
        lcd.setTextColor(ui::COLOR_DIM, ui::COLOR_BG);
        lcd.drawString(buf, cx, boundsY + boundsH);
    } else if (ui_settings::showKnobPercent()) {
        char buf[8];
        int pct = (int)(t * 100.0f + 0.5f);
        snprintf(buf, sizeof(buf), "%d%%", pct);
        lcd.setTextDatum(lgfx::bottom_center);
        lcd.setTextColor(ui::COLOR_DIM, ui::COLOR_BG);
        lcd.drawString(buf, cx, boundsY + boundsH);
    }
}
