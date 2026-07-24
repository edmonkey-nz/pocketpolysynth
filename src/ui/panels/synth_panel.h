#pragma once
#include "ui/panel.h"
#include "ui/widgets/knob.h"
#include "ui/widgets/button.h"
#include "ui/widgets/toggle_grid.h"

// The whole synth voice on one dense screen: OSC + FILTER (row 1),
// ENV + LFO (row 2), ARP + VOICE/GLIDE (row 3) — each grouped in a
// labeled, bordered section. FX/PATCH/SETTINGS stay on their own tabs.
// Drives audio/amy_engine and core/arpeggiator directly.
class SynthPanel : public Panel {
public:
    SynthPanel();

    void init() override;
    void drawChrome() override;

private:
    static void onWaveChange(uint8_t index, void* ctx);
    static void onTuneChange(const char* label, float v, void* ctx);
    static void onShapeChange(const char* label, float v, void* ctx);
    static void onLevelChange(const char* label, float v, void* ctx);

    static void onFilterTypeChange(uint8_t index, void* ctx);
    static void onCutoffChange(const char* label, float v, void* ctx);
    static void onResoChange(const char* label, float v, void* ctx);
    static void onEnvAmtChange(const char* label, float v, void* ctx);

    static void onADSRChange(const char* label, float v, void* ctx);

    static void onLfoRateChange(const char* label, float v, void* ctx);
    static void onLfoPitchDepthChange(const char* label, float v, void* ctx);
    static void onLfoFilterDepthChange(const char* label, float v, void* ctx);
    static void onLfoAmpDepthChange(const char* label, float v, void* ctx);

    static void onArpEnablePress(const char* label, bool on, void* ctx);
    static void onArpModePress(const char* label, bool down, void* ctx);
    static void onArpRateChange(const char* label, float v, void* ctx);
    static void onArpOctavesChange(const char* label, float v, void* ctx);
    void cycleArpMode();

    static void onVoiceModeChange(uint8_t index, void* ctx);
    static void onGlideChange(const char* label, float v, void* ctx);

    // OSC
    ToggleGrid _wave;
    Knob _tune;
    Knob _shape;
    Knob _level;

    // FILTER
    ToggleGrid _filterType;
    Knob _cutoff;
    Knob _reso;
    Knob _envAmt;

    // ENV
    Knob _attack;
    Knob _decay;
    Knob _sustain;
    Knob _release;

    // LFO
    Knob _lfoRate;
    Knob _lfoPitchDepth;
    Knob _lfoFilterDepth;
    Knob _lfoAmpDepth;

    // ARP
    Button _arpEnable;
    Button _arpMode;
    Knob _arpRate;
    Knob _arpOctaves;
    uint8_t _arpModeIdx = 0;

    // VOICE / GLIDE
    ToggleGrid _voiceMode;
    Knob _glide;
};
