#pragma once
#include "ui/widgets/widget.h"

// Rotary-style control. A flat touchscreen can't sense a finger rotating
// around a knob face, so value change is a *relative* vertical drag from
// the touch-down point (like a soft-takeover hardware knob) rather than
// "jump to touch angle", which would snap the value on first contact.
class Knob : public Widget {
public:
    Knob(int16_t x, int16_t y, int16_t diameter, const char* label,
         float minVal, float maxVal, float initial);

    float value() const { return _value; }
    void setValue(float v);
    void onChange(ValueChangeCB cb, void* ctx) { _cb = cb; _ctx = ctx; }
    void registerParam(const char* id); // exposes this knob to param_registry

    // Forces the raw value (not %) to always show below the knob,
    // regardless of ui_settings::showKnobPercent() — for knobs like BPM
    // where the real number matters more than a hidden-by-default percent
    // readout. `suffix` is appended as-is (e.g. " BPM").
    void showValueLabel(const char* suffix = "");

    void onTouchDown(int16_t px, int16_t py) override;
    void onTouchMove(int16_t px, int16_t py) override;
    void onTouchUp() override;

protected:
    void draw() override;

private:
    char _label[16];
    char _valueSuffix[8] = "";
    bool _alwaysShowValue = false;
    float _rangeMin, _rangeMax, _value;
    int16_t _diameter;
    int16_t _dragStartY = 0;
    float _dragStartValue = 0;
    bool _pressed = false;
    ValueChangeCB _cb = nullptr;
    void* _ctx = nullptr;
};
