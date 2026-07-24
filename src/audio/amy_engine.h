#pragma once
#include <stdint.h>

// AMY synth engine bring-up (CLAUDE.md §4). One polyphonic instrument
// ("synth 1"), patch params driven by the OSC/FILTER/ENV/LFO/FX panels.
// multithread/multicore are forced OFF — CLAUDE.md §3.3: exactly one
// task may touch the heap, and AMY must not spin up its own tasks.
namespace amy_engine {

constexpr uint8_t POLY_SYNTH = 1; // AMY instrument number for the main poly voice
constexpr uint8_t NUM_VOICES = 8; // polyphony budget

// Sequencer tracks each get their OWN independent AMY synth number (2..9)
// — AMY's `amy_event.synth` is itself a multi-timbral slot (its own voice
// pool + patch state), so this is the same mechanism POLY_SYNTH already
// uses, just one instance per track instead of one shared instrument.
// Monophonic (num_voices=1) per track: a sequencer row only ever plays one
// note at a time by design (core/sequencer.cpp).
constexpr uint8_t SEQ_TRACKS = 8;
constexpr uint8_t SEQ_SYNTH_BASE = 2;

void start();  // amy_start() with the correct config; defines the initial patch

// amy_update(); call every loop tick. Returns the just-rendered block
// (AMY_NCHANS non-interleaved per-channel blocks of AMY_BLOCK_SIZE int16
// samples each, channel 0 first — see amy.h) so anything that wants to
// tap it can, e.g. audio/serial_audio_stream.h's monitor-over-serial hack.
const int16_t* update();

// TRIED AND REVERTED (this session): a pauseForStorage()/resumeAfterStorage()
// pair built around amy_stop()+amy_start() again, meant to let storage
// modules pause audio around a live SD write (CLAUDE.md §3.1: SD access
// while I2S DMA is running risks heap corruption). Confirmed on hardware
// to cause a full device reboot instead (most likely a watchdog timeout,
// or amy_start() isn't safe to call a second time after amy_stop()) —
// WORSE than the plain-write behavior below, and the save didn't even
// complete. Do not reintroduce without solving that crash first; CLAUDE.md
// already notes other suspend-style workarounds for this exact conflict
// were tried and failed in the original prototype, which fits. The
// still-safe fix per CLAUDE.md's own spec would be: writes only update a
// RAM cache live, and actually reach SD at the next boot before audio
// starts — not yet implemented.

void noteOn(uint8_t note, uint8_t velocity);
void noteOff(uint8_t note);

// VOICE MODE — how note events turn into AMY voices. Handled entirely in
// this module (not AMY itself): POLY passes notes straight through;
// MONO keeps a held-note stack and always sounds only the most recent one
// (simple retrigger, not true legato); UNISON fires several detuned
// copies of the same note across AMY's own voice-stealing pool for a
// thickened/fattened sound.
enum VoiceMode : uint8_t { VOICE_POLY = 0, VOICE_MONO = 1, VOICE_UNISON = 2 };
void setVoiceMode(uint8_t mode);
void setGlideMs(float ms); // portamento — AMY's own portamento_ms field

// OSC
void setWave(uint8_t waveIndex);   // 0=SAW,1=PULSE,2=TRIANGLE,3=SINE
void setTune(float semitones);     // coarse detune, applied to note number
void setShape(float duty0to1);     // pulse width (audible on PULSE wave)
void setLevel(float level0to1);    // instrument volume

// FILTER
void setFilterType(uint8_t typeIndex); // 0=off,1=LPF,2=BPF,3=HPF,4=LPF24
void setFilterCutoff(float hz);
void setFilterResonance(float amount0to1);
void setFilterEnvAmount(float amount0to1); // envelope -> cutoff depth

// ENV (shared envelope: fully drives amplitude, depth-controlled on filter
// via setFilterEnvAmount above)
void setEnvAttack(float ms);
void setEnvDecay(float ms);
void setEnvSustain(float level0to1);
void setEnvRelease(float ms);

// LFO (single LFO; routed to pitch/filter/amp with independent depths)
void setLfoRate(float hz);
void setLfoToPitch(float depth0to1);
void setLfoToFilter(float depth0to1);
void setLfoToAmp(float depth0to1);

// FX (bus 0)
void setEchoTime(float ms);
void setEchoFeedback(float amount0to1);
void setEchoLevel(float amount0to1);
void setReverbLevel(float amount0to1);

// SEQUENCER TRACK VOICES — one independent synth per track (see
// SEQ_SYNTH_BASE above). No voice-mode/tune/LFO here: those are main-synth
// "live playing" concepts a backing track doesn't need for v1. Envelope is
// batched into one call (breakpoint arrays must be set together, like
// setEnvAttack/Decay/Sustain/Release are batched via sendEnvelope()
// internally for the main synth).
void seqNoteOn(uint8_t track, uint8_t note, uint8_t velocity);
void seqNoteOff(uint8_t track, uint8_t note);

void seqSetWave(uint8_t track, uint8_t waveIndex);
void seqSetShape(uint8_t track, float duty0to1);
void seqSetLevel(uint8_t track, float level0to1);
void seqSetFilterType(uint8_t track, uint8_t typeIndex);
void seqSetFilterCutoff(uint8_t track, float hz);
void seqSetFilterResonance(uint8_t track, float amount0to1);
void seqSetFilterEnvAmount(uint8_t track, float amount0to1);
void seqSetEnvelope(uint8_t track, float attackMs, float decayMs, float sustainLevel, float releaseMs);

} // namespace amy_engine
