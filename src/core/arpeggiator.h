#pragma once
#include <stdint.h>

// Timer-driven arpeggiator, our own code rather than AMY's built-in
// sequencer — AMY's sequencer just replays one fixed delta list per tag
// on a schedule; it has no note-table/direction logic to build a musical
// arp on top of (confirmed by reading src/sequencer.c). Tracks held MIDI
// notes and, when enabled, steps through them at a set rate.
namespace arpeggiator {

enum Mode : uint8_t { UP = 0, DOWN = 1, UP_DOWN = 2, RANDOM = 3 };

void init();
void tick(); // call every loop tick

// Feed raw MIDI note events here instead of calling amy_engine directly.
// Passes straight through to amy_engine when disabled; tracks held notes
// and lets tick() drive amy_engine when enabled.
void noteEvent(uint8_t note, uint8_t velocity, bool on);

void setEnabled(bool on);
bool isEnabled();
void setMode(Mode m);
void setRateHz(float hz);   // steps per second
void setOctaves(uint8_t n); // 1..3

} // namespace arpeggiator
