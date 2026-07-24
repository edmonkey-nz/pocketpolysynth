#include "ui/panels/synth_panel.h"
#include "ui/render.h"
#include "audio/amy_engine.h"
#include "core/arpeggiator.h"
#include "core/param_registry.h"
#include <math.h>

namespace {

constexpr float PI_F = 3.14159265f;

// A thick filled quad between two points, with rounded end caps — used
// for every icon glyph below. Fills, not a stroke, so it renders reliably
// regardless of orientation (CLAUDE.md §2 display quirk: thin strokes
// near-vertical don't render on this panel; this sidesteps that
// entirely, and reads as a plain, simple line rather than a dotted trace).
void fillThickLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t thickness, int color) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f) { lcd.fillCircle(x0, y0, thickness / 2, color); return; }
    float nx = -dy / len * thickness / 2.0f;
    float ny = dx / len * thickness / 2.0f;
    int16_t ax = x0 + (int16_t)nx, ay = y0 + (int16_t)ny;
    int16_t bx = x0 - (int16_t)nx, by = y0 - (int16_t)ny;
    int16_t cx = x1 + (int16_t)nx, cy = y1 + (int16_t)ny;
    int16_t ddx = x1 - (int16_t)nx, ddy = y1 - (int16_t)ny;
    lcd.fillTriangle(ax, ay, bx, by, cx, cy, color);
    lcd.fillTriangle(bx, by, cx, cy, ddx, ddy, color);
    lcd.fillCircle(x0, y0, thickness / 2, color);
    lcd.fillCircle(x1, y1, thickness / 2, color);
}

// ── Waveform icons (SAW/PULSE/TRI/SINE) — simple, few-segment shapes ──
void traceContinuousWave(int16_t x, int16_t y, int16_t w, int16_t h, bool selected, uint8_t waveType) {
    int color = selected ? ui::COLOR_BG : ui::COLOR_ACCENT;
    int16_t centerY = y + h / 2;
    int16_t amp = h / 3;
    int16_t left = x + 6, right = x + w - 6;
    int16_t span = right - left;
    if (span <= 0) return;

    constexpr uint8_t N = 8;
    int16_t prevX = left, prevY = centerY;
    for (uint8_t i = 0; i <= N; i++) {
        float t = (float)i / N;
        float v;
        switch (waveType) {
            case 0: v = 2.0f * t - 1.0f; break; // SAW
            case 2: v = (t < 0.5f) ? (4.0f * t - 1.0f) : (3.0f - 4.0f * t); break; // TRIANGLE
            default: v = sinf(t * 2.0f * PI_F); break; // SINE
        }
        int16_t px = left + (int16_t)(t * span);
        int16_t py = centerY - (int16_t)(v * amp);
        if (i > 0) fillThickLine(prevX, prevY, px, py, 3, color);
        prevX = px;
        prevY = py;
    }
}

void drawSawIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)      { traceContinuousWave(x, y, w, h, sel, 0); }
void drawTriangleIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel) { traceContinuousWave(x, y, w, h, sel, 2); }
void drawSineIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)     { traceContinuousWave(x, y, w, h, sel, 3); }

void drawPulseIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel) {
    int color = sel ? ui::COLOR_BG : ui::COLOR_ACCENT;
    int16_t left = x + 6, right = x + w - 6;
    int16_t top = y + h / 2 - h / 4, bottom = y + h / 2 + h / 4;
    int16_t mid = left + (right - left) / 2;
    fillThickLine(left, top, mid, top, 3, color);
    fillThickLine(mid, top, mid, bottom, 3, color);
    fillThickLine(mid, bottom, right, bottom, 3, color);
}

const IconDrawFn kWaveIcons[] = { drawSawIcon, drawPulseIcon, drawTriangleIcon, drawSineIcon };

// ── Filter-response icons (OFF/LPF/BPF/HPF/LPF24) ────────────────────
void traceFilterCurve(int16_t x, int16_t y, int16_t w, int16_t h, bool selected, uint8_t typeIdx) {
    int color = selected ? ui::COLOR_BG : ui::COLOR_ACCENT;
    int16_t centerY = y + h / 2;
    int16_t amp = h / 3;
    int16_t left = x + 5, right = x + w - 5;
    int16_t span = right - left;
    if (span <= 0) return;

    if (typeIdx == 0) { // OFF/bypass — flat line
        fillThickLine(left, centerY, right, centerY, 3, color);
        return;
    }

    constexpr uint8_t N = 8;
    int16_t prevX = left, prevY = centerY;
    for (uint8_t i = 0; i <= N; i++) {
        float t = (float)i / N;
        float v;
        switch (typeIdx) {
            case 1: v = (t < 0.4f) ? 1.0f : (1.0f - (t - 0.4f) / 0.6f * 2.0f); break; // LPF
            case 2: v = (t < 0.5f) ? (-1.0f + 4.0f * t) : (3.0f - 4.0f * t); break;   // BPF
            case 3: v = (t < 0.6f) ? (-1.0f + t / 0.6f * 2.0f) : 1.0f; break;         // HPF
            default: v = (t < 0.55f) ? 1.0f : (t < 0.7f) ? (1.0f - (t - 0.55f) / 0.15f * 2.0f) : -1.0f; break; // LPF24
        }
        int16_t px = left + (int16_t)(t * span);
        int16_t py = centerY - (int16_t)(v * amp);
        if (i > 0) fillThickLine(prevX, prevY, px, py, 3, color);
        prevX = px;
        prevY = py;
    }
}

void drawOffIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)   { traceFilterCurve(x, y, w, h, sel, 0); }
void drawLpfIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)   { traceFilterCurve(x, y, w, h, sel, 1); }
void drawBpfIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)   { traceFilterCurve(x, y, w, h, sel, 2); }
void drawHpfIcon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel)   { traceFilterCurve(x, y, w, h, sel, 3); }
void drawLpf24Icon(int16_t x, int16_t y, int16_t w, int16_t h, bool sel) { traceFilterCurve(x, y, w, h, sel, 4); }

const IconDrawFn kFilterIcons[] = { drawOffIcon, drawLpfIcon, drawBpfIcon, drawHpfIcon, drawLpf24Icon };

const char* const kArpModeNames[] = { "UP", "DOWN", "UP-DN", "RAND" };
constexpr uint8_t kNumArpModes = 4;
const char* const kVoiceModeNames[] = { "POLY", "MONO", "UNISON" };

// ── Layout ────────────────────────────────────────────────────────────
// No borders (removed per feedback — the labels alone group each
// section). Pitch is wide enough that adjacent knob labels (e.g. the
// ENV row's SUSTAIN/RELEASE) never overlap.
constexpr int16_t LEFT_X  = ui::PAGE_MARGIN;
constexpr int16_t RIGHT_X = 410;
constexpr int16_t KNOB_D  = 48;
constexpr int16_t PITCH   = 85;
constexpr int16_t GRID_H  = 36;
constexpr int16_t GRID_GAP = 6;
constexpr int16_t LABEL_H = 18; // matches Knob's own label band height
constexpr int16_t LABEL_GAP = 2;
constexpr int16_t ROW_GAP = 6;
// Matches Knob's own internal layout constants (knob.cpp).
constexpr int16_t KNOB_FOOTPRINT_H = KNOB_D + 18 + 2 + 5 + 16;

constexpr int16_t ROW1_LABEL_Y = 46;
constexpr int16_t ROW1_CONTENT_Y = ROW1_LABEL_Y + LABEL_H + LABEL_GAP;
constexpr int16_t ROW1_CONTENT_H = GRID_H + GRID_GAP + KNOB_FOOTPRINT_H;

constexpr int16_t ROW2_LABEL_Y = ROW1_CONTENT_Y + ROW1_CONTENT_H + ROW_GAP;
constexpr int16_t ROW2_CONTENT_Y = ROW2_LABEL_Y + LABEL_H + LABEL_GAP;
constexpr int16_t ROW2_CONTENT_H = KNOB_FOOTPRINT_H;

constexpr int16_t ROW3_LABEL_Y = ROW2_CONTENT_Y + ROW2_CONTENT_H + ROW_GAP;
constexpr int16_t ROW3_CONTENT_Y = ROW3_LABEL_Y + LABEL_H + LABEL_GAP;

} // namespace

SynthPanel::SynthPanel()
    : _wave      (LEFT_X, ROW1_CONTENT_Y, 56, GRID_H, 6, 4, kWaveIcons, nullptr),
      _tune      (LEFT_X, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "TUNE",  -12.0f, 12.0f, 0.0f),
      _shape     (LEFT_X + PITCH, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "SHAPE", 0.0f, 1.0f, 0.5f),
      _level     (LEFT_X + PITCH * 2, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "LEVEL", 0.0f, 1.0f, 0.8f),

      _filterType(RIGHT_X, ROW1_CONTENT_Y, 48, GRID_H, 5, 5, kFilterIcons, nullptr),
      _cutoff    (RIGHT_X, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "CUTOFF", 40.0f, 8000.0f, 1200.0f),
      _reso      (RIGHT_X + PITCH, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "RESO",   0.0f, 1.0f, 0.2f),
      _envAmt    (RIGHT_X + PITCH * 2, ROW1_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "ENV AMT", 0.0f, 1.0f, 0.0f),

      _attack    (LEFT_X, ROW2_CONTENT_Y, KNOB_D, "ATTACK",  1.0f, 2000.0f, 10.0f),
      _decay     (LEFT_X + PITCH, ROW2_CONTENT_Y, KNOB_D, "DECAY",   1.0f, 2000.0f, 200.0f),
      _sustain   (LEFT_X + PITCH * 2, ROW2_CONTENT_Y, KNOB_D, "SUSTAIN", 0.0f, 1.0f, 0.7f),
      _release   (LEFT_X + PITCH * 3, ROW2_CONTENT_Y, KNOB_D, "RELEASE", 1.0f, 3000.0f, 300.0f),

      _lfoRate       (RIGHT_X, ROW2_CONTENT_Y, KNOB_D, "RATE",   0.1f, 20.0f, 4.0f),
      _lfoPitchDepth (RIGHT_X + PITCH, ROW2_CONTENT_Y, KNOB_D, "PITCH",  0.0f, 1.0f, 0.0f),
      _lfoFilterDepth(RIGHT_X + PITCH * 2, ROW2_CONTENT_Y, KNOB_D, "FILTER", 0.0f, 1.0f, 0.0f),
      _lfoAmpDepth   (RIGHT_X + PITCH * 3, ROW2_CONTENT_Y, KNOB_D, "AMP",    0.0f, 1.0f, 0.0f),

      _arpEnable (LEFT_X, ROW3_CONTENT_Y, 110, GRID_H, "ARP: OFF", false),
      _arpMode   (LEFT_X + 118, ROW3_CONTENT_Y, 110, GRID_H, kArpModeNames[0], true),
      _arpRate   (LEFT_X, ROW3_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "RATE", 0.5f, 16.0f, 4.0f),
      _arpOctaves(LEFT_X + PITCH, ROW3_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "OCTAVES", 1.0f, 3.0f, 1.0f),

      _voiceMode(RIGHT_X, ROW3_CONTENT_Y, 72, GRID_H, 6, 3, nullptr, kVoiceModeNames),
      _glide    (RIGHT_X, ROW3_CONTENT_Y + GRID_H + GRID_GAP, KNOB_D, "GLIDE", 0.0f, 500.0f, 0.0f) {
}

void SynthPanel::init() {
    addWidget(&_wave);
    addWidget(&_tune);
    addWidget(&_shape);
    addWidget(&_level);
    addWidget(&_filterType);
    addWidget(&_cutoff);
    addWidget(&_reso);
    addWidget(&_envAmt);
    addWidget(&_attack);
    addWidget(&_decay);
    addWidget(&_sustain);
    addWidget(&_release);
    addWidget(&_lfoRate);
    addWidget(&_lfoPitchDepth);
    addWidget(&_lfoFilterDepth);
    addWidget(&_lfoAmpDepth);
    addWidget(&_arpEnable);
    addWidget(&_arpMode);
    addWidget(&_arpRate);
    addWidget(&_arpOctaves);
    addWidget(&_voiceMode);
    addWidget(&_glide);

    _wave.onChange(onWaveChange, this);
    _tune.onChange(onTuneChange, this);
    _shape.onChange(onShapeChange, this);
    _level.onChange(onLevelChange, this);

    _filterType.onChange(onFilterTypeChange, this);
    _cutoff.onChange(onCutoffChange, this);
    _reso.onChange(onResoChange, this);
    _envAmt.onChange(onEnvAmtChange, this);

    _attack.onChange(onADSRChange, this);
    _decay.onChange(onADSRChange, this);
    _sustain.onChange(onADSRChange, this);
    _release.onChange(onADSRChange, this);

    _lfoRate.onChange(onLfoRateChange, this);
    _lfoPitchDepth.onChange(onLfoPitchDepthChange, this);
    _lfoFilterDepth.onChange(onLfoFilterDepthChange, this);
    _lfoAmpDepth.onChange(onLfoAmpDepthChange, this);

    _arpEnable.onPress(onArpEnablePress, this);
    _arpMode.onPress(onArpModePress, this);
    _arpRate.onChange(onArpRateChange, this);
    _arpOctaves.onChange(onArpOctavesChange, this);

    _voiceMode.onChange(onVoiceModeChange, this);
    _glide.onChange(onGlideChange, this);

    // Apply initial values so AMY/arpeggiator and the UI start in sync.
    amy_engine::setWave(_wave.selectedIndex());
    amy_engine::setTune(_tune.value());
    amy_engine::setShape(_shape.value());
    amy_engine::setLevel(_level.value());
    amy_engine::setFilterType(_filterType.selectedIndex());
    amy_engine::setFilterCutoff(_cutoff.value());
    amy_engine::setFilterResonance(_reso.value());
    amy_engine::setFilterEnvAmount(_envAmt.value());
    amy_engine::setEnvAttack(_attack.value());
    amy_engine::setEnvDecay(_decay.value());
    amy_engine::setEnvSustain(_sustain.value());
    amy_engine::setEnvRelease(_release.value());
    amy_engine::setLfoRate(_lfoRate.value());
    amy_engine::setLfoToPitch(_lfoPitchDepth.value());
    amy_engine::setLfoToFilter(_lfoFilterDepth.value());
    amy_engine::setLfoToAmp(_lfoAmpDepth.value());
    arpeggiator::setMode(arpeggiator::Mode(_arpModeIdx));
    arpeggiator::setRateHz(_arpRate.value());
    arpeggiator::setOctaves((uint8_t)(_arpOctaves.value() + 0.5f));
    amy_engine::setVoiceMode(_voiceMode.selectedIndex());
    amy_engine::setGlideMs(_glide.value());

    _wave.registerParam("osc.wave");
    _tune.registerParam("osc.tune");
    _shape.registerParam("osc.shape");
    _level.registerParam("osc.level");
    _filterType.registerParam("filter.type");
    _cutoff.registerParam("filter.cutoff");
    _reso.registerParam("filter.reso");
    _envAmt.registerParam("filter.envAmt");
    _attack.registerParam("env.attack");
    _decay.registerParam("env.decay");
    _sustain.registerParam("env.sustain");
    _release.registerParam("env.release");
    _lfoRate.registerParam("lfo.rate");
    _lfoPitchDepth.registerParam("lfo.pitchDepth");
    _lfoFilterDepth.registerParam("lfo.filterDepth");
    _lfoAmpDepth.registerParam("lfo.ampDepth");
    _arpEnable.registerParam("arp.enable");
    _arpRate.registerParam("arp.rate");
    _arpOctaves.registerParam("arp.octaves");
    param_registry::add(
        "arp.mode", 0.0f, (float)(kNumArpModes - 1),
        [](void* ctx) { return (float)static_cast<SynthPanel*>(ctx)->_arpModeIdx; },
        [](float v, void* ctx) {
            auto* self = static_cast<SynthPanel*>(ctx);
            uint8_t idx = (uint8_t)(v + 0.5f);
            if (idx >= kNumArpModes) idx = 0;
            self->_arpModeIdx = idx;
            self->_arpMode.setLabel(kArpModeNames[idx]);
            arpeggiator::setMode(arpeggiator::Mode(idx));
        },
        this);
    _voiceMode.registerParam("voice.mode");
    _glide.registerParam("voice.glideMs");
}

void SynthPanel::drawChrome() {
    ui::drawSectionLabel(LEFT_X, ROW1_LABEL_Y, "OSC");
    ui::drawSectionLabel(RIGHT_X, ROW1_LABEL_Y, "FILTER");
    ui::drawSectionLabel(LEFT_X, ROW2_LABEL_Y, "ENV");
    ui::drawSectionLabel(RIGHT_X, ROW2_LABEL_Y, "LFO");
    ui::drawSectionLabel(LEFT_X, ROW3_LABEL_Y, "ARP");
    ui::drawSectionLabel(RIGHT_X, ROW3_LABEL_Y, "VOICE");
}

void SynthPanel::onWaveChange(uint8_t index, void*) { amy_engine::setWave(index); }
void SynthPanel::onTuneChange(const char*, float v, void*) { amy_engine::setTune(v); }
void SynthPanel::onShapeChange(const char*, float v, void*) { amy_engine::setShape(v); }
void SynthPanel::onLevelChange(const char*, float v, void*) { amy_engine::setLevel(v); }

void SynthPanel::onFilterTypeChange(uint8_t index, void*) { amy_engine::setFilterType(index); }
void SynthPanel::onCutoffChange(const char*, float v, void*) { amy_engine::setFilterCutoff(v); }
void SynthPanel::onResoChange(const char*, float v, void*) { amy_engine::setFilterResonance(v); }
void SynthPanel::onEnvAmtChange(const char*, float v, void*) { amy_engine::setFilterEnvAmount(v); }

void SynthPanel::onADSRChange(const char*, float, void* ctx) {
    auto* self = static_cast<SynthPanel*>(ctx);
    amy_engine::setEnvAttack(self->_attack.value());
    amy_engine::setEnvDecay(self->_decay.value());
    amy_engine::setEnvSustain(self->_sustain.value());
    amy_engine::setEnvRelease(self->_release.value());
}

void SynthPanel::onLfoRateChange(const char*, float v, void*) { amy_engine::setLfoRate(v); }
void SynthPanel::onLfoPitchDepthChange(const char*, float v, void*) { amy_engine::setLfoToPitch(v); }
void SynthPanel::onLfoFilterDepthChange(const char*, float v, void*) { amy_engine::setLfoToFilter(v); }
void SynthPanel::onLfoAmpDepthChange(const char*, float v, void*) { amy_engine::setLfoToAmp(v); }

void SynthPanel::cycleArpMode() {
    _arpModeIdx = (_arpModeIdx + 1) % kNumArpModes;
    _arpMode.setLabel(kArpModeNames[_arpModeIdx]);
    arpeggiator::setMode(arpeggiator::Mode(_arpModeIdx));
}

void SynthPanel::onArpEnablePress(const char*, bool on, void* ctx) {
    auto* self = static_cast<SynthPanel*>(ctx);
    arpeggiator::setEnabled(on);
    self->_arpEnable.setLabel(on ? "ARP: ON" : "ARP: OFF");
}

void SynthPanel::onArpModePress(const char*, bool down, void* ctx) {
    if (!down) return;
    static_cast<SynthPanel*>(ctx)->cycleArpMode();
}

void SynthPanel::onArpRateChange(const char*, float v, void*) { arpeggiator::setRateHz(v); }
void SynthPanel::onArpOctavesChange(const char*, float v, void*) { arpeggiator::setOctaves((uint8_t)(v + 0.5f)); }

void SynthPanel::onVoiceModeChange(uint8_t index, void*) { amy_engine::setVoiceMode(index); }
void SynthPanel::onGlideChange(const char*, float v, void*) { amy_engine::setGlideMs(v); }
