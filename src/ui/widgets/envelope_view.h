#pragma once
#include "ui/widgets/widget.h"

// Passive ADSR-shape preview — never captures touch, purely a visual
// readout driven by whatever panel owns it (wire each ADSR knob's
// onChange to call setADSR()). Segment widths for attack/decay/release
// are schematic (proportional to each 0..1 value), not calibrated to real
// time — there's no audio engine to calibrate against yet.
class EnvelopeView : public Widget {
public:
    EnvelopeView(int16_t x, int16_t y, int16_t w, int16_t h, const char* label);

    void setADSR(float attack, float decay, float sustain, float release);
    bool hitTest(int16_t, int16_t) const override { return false; }

protected:
    void draw() override;

private:
    char _label[16];
    float _a = 0.0f, _d = 0.0f, _s = 1.0f, _r = 0.0f;
};
