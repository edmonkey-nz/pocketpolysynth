#pragma once
#include "ui/widgets/widget.h"

// Rectangular touch button. momentary=true is a trigger: the callback
// fires "on" on touch-down and "off" on release, and the visual returns
// to off as soon as the finger lifts (gate/trigger actions). momentary=
// false is a toggle: state flips and the callback fires once, on release
// (on/off switches).
class Button : public Widget {
public:
    Button(int16_t x, int16_t y, int16_t w, int16_t h, const char* label,
           bool momentary);

    bool value() const { return _on; }
    void setValue(bool on); // toggle buttons only; fires onPress like a real toggle would
    void onPress(PressCB cb, void* ctx) { _cb = cb; _ctx = ctx; }
    void setLabel(const char* label);
    // Exposes this button to param_registry as a 0/1 float. Only call for
    // toggle buttons (momentary=false) — momentary buttons are actions,
    // not persistent state, and have nothing meaningful to save/restore.
    void registerParam(const char* id);

    void onTouchDown(int16_t px, int16_t py) override;
    void onTouchUp() override;

protected:
    void draw() override;

private:
    char _label[16];
    bool _momentary;
    bool _on = false;
    bool _pressed = false;
    PressCB _cb = nullptr;
    void* _ctx = nullptr;
};
