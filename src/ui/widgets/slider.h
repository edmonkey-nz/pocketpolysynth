#pragma once
#include "ui/widgets/widget.h"

// Horizontal slider. Unlike Knob's relative drag, a slider's track has an
// obvious 1:1 spatial mapping, so tapping or dragging anywhere on the
// track jumps the thumb straight to that position — the expected feel.
class Slider : public Widget {
public:
    Slider(int16_t x, int16_t y, int16_t trackW, const char* label,
           float minVal, float maxVal, float initial);

    float value() const { return _value; }
    void setValue(float v);
    void onChange(ValueChangeCB cb, void* ctx) { _cb = cb; _ctx = ctx; }
    void registerParam(const char* id); // exposes this slider to param_registry

    void onTouchDown(int16_t px, int16_t py) override;
    void onTouchMove(int16_t px, int16_t py) override;

protected:
    void draw() override;

private:
    void setValueFromTouchX(int16_t px);

    char _label[16];
    float _rangeMin, _rangeMax, _value;
    int16_t _trackW;
    ValueChangeCB _cb = nullptr;
    void* _ctx = nullptr;
};
