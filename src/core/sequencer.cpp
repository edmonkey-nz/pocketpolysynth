#include "core/sequencer.h"
#include "audio/amy_engine.h"
#include "storage/patch_store.h"
#include <Arduino.h>
#include <string.h>

namespace {
seq_store::SeqPattern g_pattern;
bool g_playing = false;
int8_t g_currentStep = -1;
uint32_t g_lastStepMs = 0;

bool g_trackSounding[seq_store::NUM_TRACKS] = {};
uint8_t g_lastPlayedNote[seq_store::NUM_TRACKS] = {};

int8_t g_learningTrack = -1;

void stopAllNotes() {
    for (uint8_t t = 0; t < seq_store::NUM_TRACKS; t++) {
        if (g_trackSounding[t]) {
            amy_engine::seqNoteOff(t, g_lastPlayedNote[t]);
            g_trackSounding[t] = false;
        }
    }
}

// Collects the recognized fields out of a saved patch's raw (id, value)
// pairs so the envelope can be sent as one batched event (breakpoint
// arrays need to be set together — see amy_engine::seqSetEnvelope).
struct PatchScan {
    uint8_t waveIdx = 0;
    uint8_t filterTypeIdx = 1; // LPF
    float shape = 0.5f;
    float level = 0.8f;
    float cutoff = 1200.0f;
    float reso = 0.2f;
    float envAmt = 0.0f;
    float attack = 10.0f, decay = 200.0f, sustain = 0.7f, release = 300.0f;
};

void scanPatchParam(const char* id, float value, void* ctx) {
    auto* s = static_cast<PatchScan*>(ctx);
    if (!strcmp(id, "osc.wave")) s->waveIdx = (uint8_t)(value + 0.5f);
    else if (!strcmp(id, "osc.shape")) s->shape = value;
    else if (!strcmp(id, "osc.level")) s->level = value;
    else if (!strcmp(id, "filter.type")) s->filterTypeIdx = (uint8_t)(value + 0.5f);
    else if (!strcmp(id, "filter.cutoff")) s->cutoff = value;
    else if (!strcmp(id, "filter.reso")) s->reso = value;
    else if (!strcmp(id, "filter.envAmt")) s->envAmt = value;
    else if (!strcmp(id, "env.attack")) s->attack = value;
    else if (!strcmp(id, "env.decay")) s->decay = value;
    else if (!strcmp(id, "env.sustain")) s->sustain = value;
    else if (!strcmp(id, "env.release")) s->release = value;
    // osc.tune, lfo.*, arp.*, voice.*, fx.* intentionally ignored — those
    // are main-synth "live playing" concepts, not per-row backing sounds.
}

void advanceStep() {
    int8_t prevStep = g_currentStep;
    g_currentStep = (g_currentStep + 1) % seq_store::NUM_STEPS;

    for (uint8_t t = 0; t < seq_store::NUM_TRACKS; t++) {
        seq_store::Track& track = g_pattern.tracks[t];
        if (track.muted) continue;

        bool prevWasSlide = (prevStep >= 0) &&
            track.steps[prevStep].active && track.steps[prevStep].slide;

        // Slide: skip the note-off from the previous step so the new
        // note-on arrives while the old one is still sounding, letting
        // AMY's own portamento_ms glide handle the transition. Nothing in
        // the UI sets slide yet (future.md's data model reserves the
        // field for a later melodic instrument), so this path isn't
        // reachable in practice today — kept correct for when it is.
        if (g_trackSounding[t] && !prevWasSlide) {
            amy_engine::seqNoteOff(t, g_lastPlayedNote[t]);
            g_trackSounding[t] = false;
        }

        const seq_store::Step& step = track.steps[g_currentStep];
        if (step.active) {
            uint8_t note = (step.note != 0) ? step.note : track.defaultNote;
            uint8_t velocity = step.accent ? 127 : 90;
            amy_engine::seqNoteOn(t, note, velocity);
            g_lastPlayedNote[t] = note;
            g_trackSounding[t] = true;
        }
    }
}
} // namespace

namespace sequencer {

void init() {
    strncpy(g_pattern.name, "UNTITLED", sizeof(g_pattern.name) - 1);
    g_lastStepMs = millis();
}

void play() {
    if (g_playing) return;
    g_playing = true;
    g_currentStep = -1;
    g_lastStepMs = millis();
}

void stop() {
    if (!g_playing) return;
    g_playing = false;
    stopAllNotes();
    g_currentStep = -1;
}

bool isPlaying() { return g_playing; }
int8_t currentStep() { return g_currentStep; }

void setBpm(float bpm) {
    if (bpm >= 40.0f && bpm <= 300.0f) g_pattern.bpm = bpm;
}
float bpm() { return g_pattern.bpm; }

void toggleStep(uint8_t track, uint8_t step) {
    if (track >= seq_store::NUM_TRACKS || step >= seq_store::NUM_STEPS) return;
    seq_store::Step& s = g_pattern.tracks[track].steps[step];
    s.active = !s.active;
}

bool isStepActive(uint8_t track, uint8_t step) {
    if (track >= seq_store::NUM_TRACKS || step >= seq_store::NUM_STEPS) return false;
    return g_pattern.tracks[track].steps[step].active;
}

void toggleMute(uint8_t track) {
    if (track >= seq_store::NUM_TRACKS) return;
    g_pattern.tracks[track].muted = !g_pattern.tracks[track].muted;
}

void setMuted(uint8_t track, bool muted) {
    if (track >= seq_store::NUM_TRACKS) return;
    g_pattern.tracks[track].muted = muted;
}

bool isMuted(uint8_t track) {
    if (track >= seq_store::NUM_TRACKS) return false;
    return g_pattern.tracks[track].muted;
}

uint8_t defaultNote(uint8_t track) {
    if (track >= seq_store::NUM_TRACKS) return 60;
    return g_pattern.tracks[track].defaultNote;
}

void armNoteLearn(uint8_t track) {
    if (track >= seq_store::NUM_TRACKS) return;
    g_learningTrack = track;
}

void cancelNoteLearn() { g_learningTrack = -1; }
bool isLearningNote() { return g_learningTrack >= 0; }
int8_t learningTrack() { return g_learningTrack; }

void onMidiNote(uint8_t note) {
    if (g_learningTrack < 0) return;
    g_pattern.tracks[g_learningTrack].defaultNote = note;
    g_learningTrack = -1;
}

bool setTrackPatch(uint8_t track, const char* patchName) {
    if (track >= seq_store::NUM_TRACKS) return false;

    PatchScan scan;
    if (!patch_store::forEachParam(patchName, scanPatchParam, &scan)) return false;

    strncpy(g_pattern.tracks[track].instrumentName, patchName,
            sizeof(g_pattern.tracks[track].instrumentName) - 1);
    g_pattern.tracks[track].instrumentName[sizeof(g_pattern.tracks[track].instrumentName) - 1] = '\0';

    amy_engine::seqSetWave(track, scan.waveIdx);
    amy_engine::seqSetShape(track, scan.shape);
    amy_engine::seqSetLevel(track, scan.level);
    amy_engine::seqSetFilterType(track, scan.filterTypeIdx);
    amy_engine::seqSetFilterCutoff(track, scan.cutoff);
    amy_engine::seqSetFilterResonance(track, scan.reso);
    amy_engine::seqSetFilterEnvAmount(track, scan.envAmt);
    amy_engine::seqSetEnvelope(track, scan.attack, scan.decay, scan.sustain, scan.release);
    return true;
}

const char* trackPatchName(uint8_t track) {
    if (track >= seq_store::NUM_TRACKS) return "";
    return g_pattern.tracks[track].instrumentName;
}

const char* patternName() { return g_pattern.name; }

bool loadPattern(const char* name) {
    seq_store::SeqPattern loaded;
    if (!seq_store::load(name, loaded)) return false;
    stop();
    g_pattern = loaded;
    return true;
}

bool savePattern(const char* name) {
    strncpy(g_pattern.name, name, sizeof(g_pattern.name) - 1);
    g_pattern.name[sizeof(g_pattern.name) - 1] = '\0';
    return seq_store::save(name, g_pattern);
}

void tick() {
    if (!g_playing) return;
    uint32_t now = millis();
    // 16th notes: 4 steps per beat.
    uint32_t stepMs = (uint32_t)(60000.0f / g_pattern.bpm / 4.0f);
    if (now - g_lastStepMs < stepMs) return;
    g_lastStepMs = now;
    advanceStep();
}

} // namespace sequencer
