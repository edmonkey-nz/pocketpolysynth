#pragma once
#include <stdint.h>

// Every editable parameter is registered here once: an id, its real-world
// value range, and get/set accessors. This is what makes "save every
// control's value" and "MIDI-learn any control" work generically instead
// of each panel needing bespoke serialize/deserialize or CC-binding code
// (CLAUDE.md §5). The range exists specifically so an incoming 0-127 MIDI
// CC can be rescaled correctly per param (e.g. filter cutoff is
// 40-8000Hz, tune is -12..12 semitones) — see midi/midi_map.cpp.
//
// Only widgets that represent persistent synth state get registered
// (knobs, sliders, toggle-style buttons) — momentary/action buttons
// (TRIG, SET NAME, LOAD, SAVE AS...) are deliberately NOT registered,
// since they have no meaningful value to save/restore or map MIDI to.
namespace param_registry {

constexpr uint8_t MAX_PARAMS = 48;

using GetFn = float (*)(void* ctx);
using SetFn = void (*)(float value, void* ctx);

// Register a param. id must be stable across boots (used as the SD JSON
// key) and unique. Returns false (no-op) if the registry is full or id
// is a duplicate.
bool add(const char* id, float rangeMin, float rangeMax, GetFn getter, SetFn setter, void* ctx);

uint8_t count();
const char* idAt(uint8_t index);
float getAt(uint8_t index);
void setAt(uint8_t index, float value);
float minAt(uint8_t index);
float maxAt(uint8_t index);

// Find-by-id. Registry is small and this only runs on save/load/MIDI-map
// lookups (not a hot path).
int8_t indexOf(const char* id);
bool setById(const char* id, float value);

} // namespace param_registry
