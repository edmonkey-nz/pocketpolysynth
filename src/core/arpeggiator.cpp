#include "core/arpeggiator.h"
#include "audio/amy_engine.h"
#include <Arduino.h>

namespace {
constexpr uint8_t MAX_HELD = 16;
uint8_t g_heldNotes[MAX_HELD];
uint8_t g_heldCount = 0;

bool g_enabled = false;
arpeggiator::Mode g_mode = arpeggiator::UP;
float g_rateHz = 4.0f;
uint8_t g_octaves = 1;

uint32_t g_lastStepMs = 0;
int16_t g_stepIndex = 0;
bool g_stepDirUp = true;
int16_t g_currentNote = -1;

void addHeld(uint8_t note) {
    for (uint8_t i = 0; i < g_heldCount; i++) {
        if (g_heldNotes[i] == note) return;
    }
    if (g_heldCount < MAX_HELD) g_heldNotes[g_heldCount++] = note;
}

void removeHeld(uint8_t note) {
    for (uint8_t i = 0; i < g_heldCount; i++) {
        if (g_heldNotes[i] == note) {
            for (uint8_t j = i; j < g_heldCount - 1; j++) g_heldNotes[j] = g_heldNotes[j + 1];
            g_heldCount--;
            return;
        }
    }
}

void stopCurrent() {
    if (g_currentNote >= 0) {
        amy_engine::noteOff((uint8_t)g_currentNote);
        g_currentNote = -1;
    }
}

// Note for a given logical pattern step (wraps safely for any step value,
// including negative), or -1 if there's nothing held to play.
int16_t noteForStep(int32_t step) {
    if (g_heldCount == 0) return -1;
    int32_t patternLen = (int32_t)g_heldCount * g_octaves;
    if (patternLen <= 0) return -1;

    int32_t idx = g_mode == arpeggiator::RANDOM
        ? random(patternLen)
        : ((step % patternLen) + patternLen) % patternLen;

    uint8_t noteIdx = (uint8_t)(idx % g_heldCount);
    uint8_t octave = (uint8_t)(idx / g_heldCount);
    int16_t note = g_heldNotes[noteIdx] + 12 * octave;
    return (note > 127) ? 127 : note;
}
} // namespace

namespace arpeggiator {

void init() {
    g_lastStepMs = millis();
}

void noteEvent(uint8_t note, uint8_t velocity, bool on) {
    if (!g_enabled) {
        if (on) amy_engine::noteOn(note, velocity);
        else amy_engine::noteOff(note);
        return;
    }
    if (on) addHeld(note);
    else removeHeld(note);

    if (g_heldCount == 0) {
        stopCurrent();
        g_stepIndex = 0;
    }
}

void setEnabled(bool on) {
    if (on == g_enabled) return;
    g_enabled = on;
    stopCurrent();
    g_stepIndex = 0;
    if (!on) {
        // Leaving arp mode — clear held-note memory rather than risk a
        // stale note; anything still physically held will re-add itself
        // via its own note-on already having arrived.
        g_heldCount = 0;
    }
}

bool isEnabled() { return g_enabled; }
void setMode(Mode m) { g_mode = m; }
void setRateHz(float hz) { g_rateHz = (hz > 0.1f) ? hz : 0.1f; }
void setOctaves(uint8_t n) { g_octaves = (n >= 1 && n <= 3) ? n : 1; }

void tick() {
    if (!g_enabled || g_heldCount == 0) return;

    uint32_t now = millis();
    uint32_t stepMs = (uint32_t)(1000.0f / g_rateHz);
    if (now - g_lastStepMs < stepMs) return;
    g_lastStepMs = now;

    stopCurrent();

    int16_t note;
    if (g_mode == UP_DOWN) {
        note = noteForStep(g_stepIndex);
        int32_t patternLen = (int32_t)g_heldCount * g_octaves;
        if (g_stepDirUp) {
            g_stepIndex++;
            if (g_stepIndex >= patternLen - 1) g_stepDirUp = (patternLen > 1);
        } else {
            g_stepIndex--;
            if (g_stepIndex <= 0) g_stepDirUp = true;
        }
    } else if (g_mode == DOWN) {
        note = noteForStep(-g_stepIndex);
        g_stepIndex++;
    } else { // UP or RANDOM
        note = noteForStep(g_stepIndex);
        g_stepIndex++;
    }

    if (note >= 0) {
        amy_engine::noteOn((uint8_t)note, 100);
        g_currentNote = note;
    }
}

} // namespace arpeggiator
