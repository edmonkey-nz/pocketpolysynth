#pragma once
#include <stdint.h>

// CC -> param_registry-id bindings ("MIDI learn", CLAUDE.md §8) plus their
// SD persistence. This is a system setting, not a patch: one global map
// shared across all patches, stored separately at /config/midimap.json
// (CLAUDE.md §9) — other future system-wide settings would live in that
// same /config/ directory alongside it.
namespace midi_map {

constexpr uint8_t MAX_BINDINGS = 32;

void preloadAll(); // call at boot, alongside patch_store::preloadAll()

bool bind(uint8_t cc, const char* paramId);   // also saves
bool unbind(uint8_t cc);                      // also saves
const char* paramForCC(uint8_t cc);           // nullptr if unbound

uint8_t count();
uint8_t ccAt(uint8_t index);
const char* paramIdAt(uint8_t index);

// MIDI-learn flow (CLAUDE.md §8): call startLearn(paramId) when a
// control's "Learn" action is triggered; the next incoming CC (via
// onCC()) binds to that param-id and learn mode ends automatically.
void startLearn(const char* paramId);
void cancelLearn();
bool isLearning();
const char* learningParamId();

// Feed every incoming CC here (wire to serial_midi::onCC). Binds it if
// currently learning; otherwise applies its value (rescaled to the
// bound param's real range) if the CC is already mapped.
void onCC(uint8_t cc, uint8_t value);

} // namespace midi_map
