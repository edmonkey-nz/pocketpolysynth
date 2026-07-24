#pragma once
#include "storage/seq_store.h"

// Step-sequencer playback (CLAUDE.md §5 core/, milestone 11). Own
// timer-driven tick logic, same reasoning as arpeggiator.cpp: AMY's
// built-in sequencer just replays one fixed delta-event list per tag on
// a schedule — no note-table/direction/mute logic — so this is hand-rolled
// against amy_engine directly instead.
//
// Owns exactly one "current" SeqPattern — the one being played/edited —
// separately from seq_store's RAM cache of named patterns on SD.
// loadPattern/savePattern move data between the two.
namespace sequencer {

void init();
void tick(); // call every loop tick

void play();
void stop();
bool isPlaying();
int8_t currentStep(); // -1 when stopped, else 0..NUM_STEPS-1 (playhead for UI)

void setBpm(float bpm);
float bpm();

void toggleStep(uint8_t track, uint8_t step);
bool isStepActive(uint8_t track, uint8_t step);

void toggleMute(uint8_t track);
void setMuted(uint8_t track, bool muted); // absolute set — for syncing a widget's state, not a real toggle
bool isMuted(uint8_t track);

uint8_t defaultNote(uint8_t track); // note a step plays when its own note==0

// MIDI-learn for a track's default note (mirrors midi_map's CC-learn
// flow): arm a track, then feed it the next incoming Note On via
// onMidiNote() — called unconditionally from main.cpp's MIDI note
// callback, a no-op unless a track is currently armed.
void armNoteLearn(uint8_t track);
void cancelNoteLearn();
bool isLearningNote();
int8_t learningTrack(); // -1 if none armed
void onMidiNote(uint8_t note);

// Assigns a saved patch (from patch_store) to a track's own independent
// AMY synth (audio/amy_engine.h SEQ_SYNTH_BASE) — this is what makes each
// row able to genuinely sound different, not just play a different note.
// Only osc/filter/env ids are recognized; lfo/arp/voice/fx ids in the
// saved patch are silently ignored (main-synth-only concepts for v1).
bool setTrackPatch(uint8_t track, const char* patchName);
const char* trackPatchName(uint8_t track);

const char* patternName();
bool loadPattern(const char* name);
bool savePattern(const char* name); // saves the current pattern under `name`

} // namespace sequencer
