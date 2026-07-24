#include "ui/widgets/slider.h"
#include "ui/render.h"
#include "core/param_registry.h"
#include <string.h>
#include <stdio.h>

namespace {
constexpr int16_t LABEL_H = 18;
constexpr int16_t GAP     = 2;
constexpr int16_t TRACK_H = 28;
constexpr int16_t THUMB_W = 26;
}

Slider::Slider(int16_t x, int16_t y, int16_t trackW, const char* label,
               float minVal, float maxVal, float initial)
    : Widget(x, y, trackW, LABEL_H + GAP + TRACK_H),
      _rangeMin(minVal), _rangeMax(maxVal), _value(initial), _trackW(trackW) {
    strncpy(_label, label, sizeof(_label) - 1);
    _label[sizeof(_label) - 1] = '\0';
}

void Slider::setValue(float v) {
    if (v < _rangeMin) v = _rangeMin;
    if (v > _rangeMax) v = _rangeMax;
    if (v == _value) return;
    _value = v;
    markDirty();
    if (_cb) _cb(_label, _value, _ctx);
}

void Slider::registerParam(const char* id) {
    param_registry::add(
        id, _rangeMin, _rangeMax,
        [](void* ctx) { return static_cast<Slider*>(ctx)->value(); },
        [](float v, void* ctx) { static_cast<Slider*>(ctx)->setValue(v); },
        this);
}

void Slider::setValueFromTouchX(int16_t px) {
    int16_t clamped = px;
    if (clamped < boundsX) clamped = boundsX;
    if (clamped > boundsX + _trackW) clamped = boundsX + _trackW;
    float t = (float)(clamped - boundsX) / (float)_trackW;
    setValue(_rangeMin + t * (_rangeMax - _rangeMin));
}

void Slider::onTouchDown(int16_t px, int16_t py) { setValueFromTouchX(px); }
void Slider::onTouchMove(int16_t px, int16_t py) { setValueFromTouchX(px); }

void Slider::draw() {
    int16_t trackY    = boundsY + LABEL_H + GAP;
    int16_t trackMidY = trackY + TRACK_H / 2;

    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextColor(ui::COLOR_FG, ui::COLOR_BG);
    lcd.setTextDatum(lgfx::top_left);
    lcd.drawString(_label, boundsX, boundsY);

    float t = (_value - _rangeMin) / (_rangeMax - _rangeMin);
    char buf[8];
    int pct = (int)(t * 100.0f + 0.5f);
    snprintf(buf, sizeof(buf), "%d%%", pct);
    lcd.setTextColor(ui::COLOR_DIM, ui::COLOR_BG);
    lcd.setTextDatum(lgfx::top_right);
    lcd.drawString(buf, boundsX + boundsW, boundsY);

    // Clear the full thumb-height band first — the thumb is taller than
    // the groove line, so redrawing only the groove left a ghost trail of
    // the thumb's previous x position outside the groove's band.
    lcd.fillRect(boundsX, trackY, _trackW, TRACK_H, ui::COLOR_BG);

    // Track: filled rounded-rect groove split into "filled"/"remaining"
    // portions — both are fills, never a thin stroke.
    int16_t fillW = (int16_t)(t * _trackW);
    lcd.fillRoundRect(boundsX, trackMidY - 4, _trackW, 8, 4, ui::COLOR_TRACK);
    if (fillW > 0) {
        lcd.fillRoundRect(boundsX, trackMidY - 4, fillW, 8, 4, ui::COLOR_ACCENT);
    }

    int16_t thumbX = boundsX + fillW - THUMB_W / 2;
    if (thumbX < boundsX) thumbX = boundsX;
    if (thumbX > boundsX + _trackW - THUMB_W) thumbX = boundsX + _trackW - THUMB_W;
    lcd.fillRoundRect(thumbX, trackY, THUMB_W, TRACK_H, 6, ui::COLOR_SURFACE);
    lcd.fillRoundRect(thumbX + 3, trackY + 3, THUMB_W - 6, TRACK_H - 6, 4, ui::COLOR_ACCENT);
}
