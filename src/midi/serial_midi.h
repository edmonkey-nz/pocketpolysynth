#pragma once
#include <stdint.h>

// MIDI IN over the existing CH340 serial-USB link, not native USB-MIDI:
// the ESP32-S3's native USB is hard-wired to GPIO19/20, which this board
// already uses for touch — see CLAUDE.md §8. A host-side bridge (Hairless
// MIDI<->Serial or equivalent) reads MIDI from a virtual port (as seen by
// VMPK/a DAW) and forwards the raw bytes over this same Serial connection.
//
// NOTE: while a real bridge is attached, nothing else may write to Serial
// in the device->host direction — any interleaved text would be read by
// the bridge as corrupt MIDI. Debug logging here is gated behind
// ui_settings::midiDebugLog() for that reason; turn it off (Settings tab)
// before connecting a real host-side bridge.
namespace serial_midi {

using NoteCB = void (*)(uint8_t note, uint8_t velocity, bool on, void* ctx);
using CCCB   = void (*)(uint8_t cc, uint8_t value, void* ctx);

void init();
void poll(); // call every loop tick; parses any bytes waiting on Serial
void onNote(NoteCB cb, void* ctx);
void onCC(CCCB cb, void* ctx);

// Timestamp (millis()) of the last fully-parsed note/CC message, 0 if
// none yet — lets the UI show a "receiving MIDI" indicator without
// needing a separate serial monitor (which can't run at the same time as
// a host-side bridge holding the port anyway).
uint32_t lastActivityMs();

} // namespace serial_midi
