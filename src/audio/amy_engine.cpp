#include "audio/amy_engine.h"
#include "hardware/pins.h"
#include <AMY-Arduino.h>

// Set to 1 to re-enable the original custom raw-oscillator patch — see the
// UNRESOLVED BUG comment on it in start() before doing so. Default 0 (use
// AMY's built-in Juno preset instead), confirmed working end-to-end.
#define USE_CUSTOM_RAW_OSCILLATOR_PATCH 0

namespace {

// LFO lives on a fixed raw oscillator index, well clear of the poly
// instrument's auto-allocated voice pool (NUM_VOICES=8 voices come from
// the low end of the pool of max_oscs=250) — AMY has no dedicated LFO
// type; it's just an oscillator whose output targets another
// oscillator's coefficients via mod_source (CLAUDE.md-external finding,
// see AMY src/amy.h mod_source / COEF_MOD).
constexpr uint16_t LFO_OSC = 200;

const uint16_t kWaves[] = { SAW_UP, PULSE, TRIANGLE, SINE };
const uint8_t kFilterTypes[] = { FILTER_NONE, FILTER_LPF, FILTER_BPF, FILTER_HPF, FILTER_LPF24 };

uint8_t g_waveIdx = 0;
uint8_t g_filterTypeIdx = 1; // LPF by default
float g_tuneSemitones = 0.0f;

uint8_t g_voiceMode = amy_engine::VOICE_POLY;

// MONO mode: a small held-note stack (last-note priority, simple
// retrigger rather than true legato — see amy_engine.h comment).
constexpr uint8_t MAX_HELD = 8;
uint8_t g_heldNotes[MAX_HELD];
uint8_t g_heldVel[MAX_HELD];
uint8_t g_heldCount = 0;

// UNISON mode: fires this many detuned copies of one note across AMY's
// own voice-stealing pool, since AMY's instrument layer keys voices by
// (fractional) note number — distinct fractional offsets look like
// distinct notes to it and so get distinct voices.
constexpr uint8_t UNISON_VOICES = 3;
constexpr float UNISON_DETUNE_SEMITONES = 0.08f;

void rawNoteOn(float note, uint8_t velocity) {
    amy_event e = amy_default_event();
    e.synth = amy_engine::POLY_SYNTH;
    e.midi_note = note;
    e.velocity = velocity / 127.0f;
    amy_add_event(&e);
}

void rawNoteOff(float note) {
    amy_event e = amy_default_event();
    e.synth = amy_engine::POLY_SYNTH;
    e.midi_note = note;
    e.velocity = 0;
    amy_add_event(&e);
}

void heldPush(uint8_t note, uint8_t velocity) {
    for (uint8_t i = 0; i < g_heldCount; i++) {
        if (g_heldNotes[i] == note) return; // already held (key repeat)
    }
    if (g_heldCount < MAX_HELD) {
        g_heldNotes[g_heldCount] = note;
        g_heldVel[g_heldCount] = velocity;
        g_heldCount++;
    }
}

void heldRemove(uint8_t note) {
    for (uint8_t i = 0; i < g_heldCount; i++) {
        if (g_heldNotes[i] == note) {
            for (uint8_t j = i; j < g_heldCount - 1; j++) {
                g_heldNotes[j] = g_heldNotes[j + 1];
                g_heldVel[j] = g_heldVel[j + 1];
            }
            g_heldCount--;
            return;
        }
    }
}

float g_attackMs = 10.0f, g_decayMs = 200.0f, g_sustainLevel = 0.7f, g_releaseMs = 300.0f;

// config_echo/config_reverb take every parameter on every call (no
// sparse/delta model like amy_event has), so cache current values and
// resend them all whenever any one knob changes.
float g_echoLevel = 0.0f, g_echoTimeMs = 300.0f, g_echoFeedback = 0.3f;
float g_reverbLevel = 0.0f;

void sendEnvelope() {
    amy_event e = amy_default_event();
    e.synth = amy_engine::POLY_SYNTH;
    e.eg0_times[0] = (uint32_t)g_attackMs;  e.eg0_values[0] = 1.0f;
    e.eg0_times[1] = (uint32_t)g_decayMs;   e.eg0_values[1] = g_sustainLevel;
    e.eg0_times[2] = (uint32_t)g_releaseMs; e.eg0_values[2] = 0.0f;
    // Same shape mirrored onto EG1 (filter envelope) — setFilterEnvAmount()
    // controls how much of it reaches the filter; there's only one set of
    // ADSR knobs (CLAUDE.md-external simplification for a compact UI).
    e.eg1_times[0] = (uint32_t)g_attackMs;  e.eg1_values[0] = 1.0f;
    e.eg1_times[1] = (uint32_t)g_decayMs;   e.eg1_values[1] = g_sustainLevel;
    e.eg1_times[2] = (uint32_t)g_releaseMs; e.eg1_values[2] = 0.0f;
    amy_add_event(&e);
}

void applyEcho() {
    config_echo(0, g_echoLevel, g_echoTimeMs, 750.0f, g_echoFeedback, 0.2f);
}

void applyReverb() {
    config_reverb(0, g_reverbLevel, 0.85f, 0.5f, 3000.0f);
}

void initSeqTrackSynth(uint8_t track) {
    // NOT YET CONFIRMED AUDIBLE (2026-07-24): this uses the same
    // from-scratch oscs_per_voice=1 raw-oscillator pattern as
    // USE_CUSTOM_RAW_OSCILLATOR_PATCH's poly patch above, which was
    // confirmed on hardware to render total silence for reasons not yet
    // root-caused. Sequencer audio hasn't been separately tested this
    // session (only save/load were confirmed working, not audible
    // output) — likely shares the same bug. Revisit alongside that fix.
    amy_event e = amy_default_event();
    e.synth = amy_engine::SEQ_SYNTH_BASE + track;
    e.num_voices = 1;       // one note at a time per row (core/sequencer.cpp)
    e.oscs_per_voice = 1;   // same from-scratch requirement as POLY_SYNTH above
    e.wave = SAW_UP;
    e.filter_type = FILTER_LPF;

    e.amp_coefs[COEF_CONST] = 0.0f;
    e.amp_coefs[COEF_VEL] = 1.0f;
    e.amp_coefs[COEF_EG0] = 1.0f;

    e.freq_coefs[COEF_CONST] = 0.0f;
    e.freq_coefs[COEF_NOTE] = 1.0f;

    e.filter_freq_coefs[COEF_CONST] = 1200.0f;
    e.resonance = 0.2f;
    e.duty_coefs[COEF_CONST] = 0.5f;
    amy_add_event(&e);

    amy_event env = amy_default_event();
    env.synth = amy_engine::SEQ_SYNTH_BASE + track;
    env.eg0_times[0] = 10;  env.eg0_values[0] = 1.0f;
    env.eg0_times[1] = 200; env.eg0_values[1] = 0.7f;
    env.eg0_times[2] = 300; env.eg0_values[2] = 0.0f;
    amy_add_event(&env);
}

} // namespace

namespace amy_engine {

void start() {
    amy_config_t cfg = amy_default_config();
    cfg.platform.multicore = 0;    // CLAUDE.md §3.3 — single-threaded only
    cfg.platform.multithread = 0;
    cfg.midi = AMY_MIDI_IS_NONE;    // we parse MIDI ourselves (serial_midi)
    cfg.audio = AMY_AUDIO_IS_I2S;
    cfg.i2s_bclk = I2S_BCLK;
    cfg.i2s_lrc  = I2S_LRCLK;
    cfg.i2s_dout = I2S_DOUT;
    cfg.i2s_din  = -1;
    cfg.i2s_mclk = -1;
#if USE_CUSTOM_RAW_OSCILLATOR_PATCH
    cfg.features.default_synths = 0; // we define our own patch, not Juno/DX7/drums
#else
    cfg.features.default_synths = 1; // Juno/DX7/drums presets available — see below
#endif
    amy_start(cfg);

    // LFO control oscillator.
    amy_event lfo = amy_default_event();
    lfo.osc = LFO_OSC;
    lfo.wave = TRIANGLE;
    lfo.freq_coefs[COEF_CONST] = 4.0f;
    lfo.freq_coefs[COEF_NOTE] = 0.0f;
    lfo.amp_coefs[COEF_CONST] = 1.0f;
    lfo.amp_coefs[COEF_VEL] = 0.0f;
    amy_add_event(&lfo);

#if USE_CUSTOM_RAW_OSCILLATOR_PATCH
    // UNRESOLVED BUG (2026-07-24) — do not enable without re-investigating
    // first. This from-scratch raw-oscillator patch (oscs_per_voice=1, no
    // preset/message/deltas) reliably produces total silence on real
    // hardware: confirmed voice allocation succeeds (patches_load_patch
    // finds free oscillators, no "cannot find N oscs" warning), confirmed
    // note-on events correctly find that voice (patches_voices_for_event
    // returns num_voices=1 for the right midi_note), and manual tracing of
    // amy_event_to_deltas_queue()/patches_event_has_voices() shows the
    // recursive delta path SHOULD apply amp_coefs/velocity correctly — yet
    // rendered output stays at peak=0 always, on and off, both measured
    // directly on this board's own I2S buffer and over a separately-
    // verified-clean I2S link to a second board. One real bug was found
    // and fixed along the way (e.mod_source = LFO_OSC got silently
    // corrupted to LFO_OSC+voice_base_osc by AMY's
    // EVENT_TO_DELTA_WITH_BASEOSC macro, since mod_source is meant as an
    // absolute oscillator reference but that macro treats all its targets
    // as voice-relative) — removing it did NOT fix the silence, so
    // something else is also wrong, not yet found. A stock preset patch
    // (Juno, patch_number=1, AMY's own default_synths) reliably produces
    // real, correct audio in this exact same project/hardware
    // configuration, so the bug is scoped to this custom-patch code path
    // specifically, not I2S/follower-mode/the bridge. Juno is the
    // temporary default (see #else below) until this is root-caused.
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.num_voices = NUM_VOICES;
    e.oscs_per_voice = 1;
    e.wave = kWaves[g_waveIdx];
    e.filter_type = kFilterTypes[g_filterTypeIdx];
    // NOT setting e.mod_source — see EVENT_TO_DELTA_WITH_BASEOSC note above.

    e.amp_coefs[COEF_CONST] = 0.0f;
    e.amp_coefs[COEF_VEL] = 1.0f;
    e.amp_coefs[COEF_EG0] = 1.0f;
    e.amp_coefs[COEF_MOD] = 0.0f;

    e.freq_coefs[COEF_CONST] = 0.0f;
    e.freq_coefs[COEF_NOTE] = 1.0f;
    e.freq_coefs[COEF_MOD] = 0.0f;

    e.filter_freq_coefs[COEF_CONST] = 1200.0f;
    e.filter_freq_coefs[COEF_EG1] = 0.0f;
    e.filter_freq_coefs[COEF_MOD] = 0.0f;

    e.resonance = 0.2f;
    e.duty_coefs[COEF_CONST] = 0.5f;

    amy_add_event(&e);
    sendEnvelope();
#else
    // STABLE DEFAULT (2026-07-24): AMY's own built-in Juno preset,
    // confirmed producing real audio end-to-end on this hardware
    // (on-board I2S measurement, over the bt_bridge I2S link, and audibly
    // over Bluetooth). Swap back to the custom patch above (flip
    // USE_CUSTOM_RAW_OSCILLATOR_PATCH to 1) once that bug is found — the
    // panel controls (setWave/setFilterType/etc.) currently have no effect
    // on this preset, since it ignores those raw-oscillator coefficients.
    {
        amy_event reset = amy_default_event();
        reset.reset_osc = RESET_AMY;
        amy_add_event(&reset);

        amy_event patch = amy_default_event();
        patch.synth = POLY_SYNTH;
        patch.patch_number = 1; // Juno preset
        patch.num_voices = NUM_VOICES;
        amy_add_event(&patch);
    }
#endif

    for (uint8_t t = 0; t < SEQ_TRACKS; t++) initSeqTrackSynth(t);
}

const int16_t* update() {
    return amy_update();
}

void noteOn(uint8_t note, uint8_t velocity) {
    float n = (float)note + g_tuneSemitones;
    switch (g_voiceMode) {
        case VOICE_MONO:
            if (g_heldCount > 0) {
                float prev = (float)g_heldNotes[g_heldCount - 1] + g_tuneSemitones;
                rawNoteOff(prev);
            }
            heldPush(note, velocity);
            rawNoteOn(n, velocity);
            break;
        case VOICE_UNISON:
            for (uint8_t i = 0; i < UNISON_VOICES; i++) {
                float detune = (i - (UNISON_VOICES - 1) / 2.0f) * UNISON_DETUNE_SEMITONES;
                rawNoteOn(n + detune, velocity);
            }
            break;
        default: // VOICE_POLY
            rawNoteOn(n, velocity);
            break;
    }
}

void noteOff(uint8_t note) {
    float n = (float)note + g_tuneSemitones;
    switch (g_voiceMode) {
        case VOICE_MONO:
            heldRemove(note);
            rawNoteOff(n);
            if (g_heldCount > 0) {
                // Last-note priority: retrigger whatever's still held.
                float prev = (float)g_heldNotes[g_heldCount - 1] + g_tuneSemitones;
                rawNoteOn(prev, g_heldVel[g_heldCount - 1]);
            }
            break;
        case VOICE_UNISON:
            for (uint8_t i = 0; i < UNISON_VOICES; i++) {
                float detune = (i - (UNISON_VOICES - 1) / 2.0f) * UNISON_DETUNE_SEMITONES;
                rawNoteOff(n + detune);
            }
            break;
        default: // VOICE_POLY
            rawNoteOff(n);
            break;
    }
}

void setVoiceMode(uint8_t mode) {
    if (mode > VOICE_UNISON) return;
    g_voiceMode = mode;
    g_heldCount = 0; // don't carry stale mono-stack state across a mode switch
}

void setGlideMs(float ms) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.portamento_ms = (uint16_t)ms;
    amy_add_event(&e);
}

void setWave(uint8_t waveIndex) {
    if (waveIndex >= 4) return;
    g_waveIdx = waveIndex;
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.wave = kWaves[g_waveIdx];
    amy_add_event(&e);
}

void setTune(float semitones) {
    g_tuneSemitones = semitones; // applied next noteOn/noteOff, not retroactively
}

void setShape(float duty0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.duty_coefs[COEF_CONST] = duty0to1;
    amy_add_event(&e);
}

void setLevel(float level0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.synth_level = level0to1;
    amy_add_event(&e);
}

void setFilterType(uint8_t typeIndex) {
    if (typeIndex >= 5) return;
    g_filterTypeIdx = typeIndex;
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.filter_type = kFilterTypes[g_filterTypeIdx];
    amy_add_event(&e);
}

void setFilterCutoff(float hz) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.filter_freq_coefs[COEF_CONST] = hz;
    amy_add_event(&e);
}

void setFilterResonance(float amount0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.resonance = amount0to1;
    amy_add_event(&e);
}

void setFilterEnvAmount(float amount0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.filter_freq_coefs[COEF_EG1] = amount0to1 * 4000.0f; // Hz of sweep at max
    amy_add_event(&e);
}

void setEnvAttack(float ms)   { g_attackMs = ms;      sendEnvelope(); }
void setEnvDecay(float ms)    { g_decayMs = ms;        sendEnvelope(); }
void setEnvSustain(float lvl) { g_sustainLevel = lvl;  sendEnvelope(); }
void setEnvRelease(float ms)  { g_releaseMs = ms;      sendEnvelope(); }

void setLfoRate(float hz) {
    amy_event e = amy_default_event();
    e.osc = LFO_OSC;
    e.freq_coefs[COEF_CONST] = hz;
    amy_add_event(&e);
}

void setLfoToPitch(float depth0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.freq_coefs[COEF_MOD] = depth0to1 * 20.0f; // Hz of pitch wobble at max
    amy_add_event(&e);
}

void setLfoToFilter(float depth0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.filter_freq_coefs[COEF_MOD] = depth0to1 * 3000.0f; // Hz of cutoff wobble
    amy_add_event(&e);
}

void setLfoToAmp(float depth0to1) {
    amy_event e = amy_default_event();
    e.synth = POLY_SYNTH;
    e.amp_coefs[COEF_MOD] = depth0to1;
    amy_add_event(&e);
}

void setEchoTime(float ms)      { g_echoTimeMs = ms;      applyEcho(); }
void setEchoFeedback(float amt) { g_echoFeedback = amt;   applyEcho(); }
void setEchoLevel(float amt)    { g_echoLevel = amt;      applyEcho(); }
void setReverbLevel(float amt)  { g_reverbLevel = amt;    applyReverb(); }

void seqNoteOn(uint8_t track, uint8_t note, uint8_t velocity) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.midi_note = (float)note;
    e.velocity = velocity / 127.0f;
    amy_add_event(&e);
}

void seqNoteOff(uint8_t track, uint8_t note) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.midi_note = (float)note;
    e.velocity = 0;
    amy_add_event(&e);
}

void seqSetWave(uint8_t track, uint8_t waveIndex) {
    if (track >= SEQ_TRACKS || waveIndex >= 4) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.wave = kWaves[waveIndex];
    amy_add_event(&e);
}

void seqSetShape(uint8_t track, float duty0to1) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.duty_coefs[COEF_CONST] = duty0to1;
    amy_add_event(&e);
}

void seqSetLevel(uint8_t track, float level0to1) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.synth_level = level0to1;
    amy_add_event(&e);
}

void seqSetFilterType(uint8_t track, uint8_t typeIndex) {
    if (track >= SEQ_TRACKS || typeIndex >= 5) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.filter_type = kFilterTypes[typeIndex];
    amy_add_event(&e);
}

void seqSetFilterCutoff(uint8_t track, float hz) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.filter_freq_coefs[COEF_CONST] = hz;
    amy_add_event(&e);
}

void seqSetFilterResonance(uint8_t track, float amount0to1) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.resonance = amount0to1;
    amy_add_event(&e);
}

void seqSetFilterEnvAmount(uint8_t track, float amount0to1) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.filter_freq_coefs[COEF_EG1] = amount0to1 * 4000.0f;
    amy_add_event(&e);
}

void seqSetEnvelope(uint8_t track, float attackMs, float decayMs, float sustainLevel, float releaseMs) {
    if (track >= SEQ_TRACKS) return;
    amy_event e = amy_default_event();
    e.synth = SEQ_SYNTH_BASE + track;
    e.eg0_times[0] = (uint32_t)attackMs;  e.eg0_values[0] = 1.0f;
    e.eg0_times[1] = (uint32_t)decayMs;   e.eg0_values[1] = sustainLevel;
    e.eg0_times[2] = (uint32_t)releaseMs; e.eg0_values[2] = 0.0f;
    amy_add_event(&e);
}

} // namespace amy_engine
