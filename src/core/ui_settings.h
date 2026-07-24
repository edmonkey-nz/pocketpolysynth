#pragma once

// Small UI-level system settings — separate from patches and from MIDI
// mappings, persisted at /config/ui_settings.json (CLAUDE.md §9-style:
// one file per settings category). Add more the same way as new
// Settings-page toggles are needed.
namespace ui_settings {

void preloadAll(); // call at boot
void tick(); // call every loop tick — flushes a debounced pending save (see setXxx below)

bool showKnobPercent();
void setShowKnobPercent(bool show); // also queues a save (see tick())

// Both of these gate use of the same physical serial link (docs/MIDI_OPTIONS.md,
// docs/USB_MONITOR.md) — see those docs for the tradeoffs before flipping them.

// [midi]/cc debug prints in serial_midi.cpp. Turn OFF before connecting a
// real serial->MIDI bridge (Hairless etc.) — otherwise the interleaved
// text looks like corrupt MIDI to it. Default ON (matches prior
// compile-time SERIAL_MIDI_DEBUG_LOG default) for normal development use.
bool midiDebugLog();
void setMidiDebugLog(bool on); // also queues a save (see tick())

// Streams a downsampled mono PCM monitor feed out over the same serial
// link (see audio/serial_audio_stream.h) — a stopgap for hearing the
// synth before the bt_bridge companion board exists. Default OFF.
bool audioStreamEnabled();
void setAudioStreamEnabled(bool on); // also queues a save (see tick())

} // namespace ui_settings
