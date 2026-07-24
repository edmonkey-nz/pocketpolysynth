#pragma once
#include <stdint.h>

// Stopgap audio monitoring over the same CH340 serial-USB link already
// used for MIDI-in (docs/USB_MONITOR.md) — lets you hear the synth from a
// computer before the bt_bridge companion board exists. Not hi-fi: the
// link's realistic bandwidth can't carry AMY's real 44.1kHz stereo output,
// so this taps amy_engine::update()'s rendered block, keeps channel 0 only,
// and decimates it down to a mono feed a UART link can actually sustain.
// A host-side Python script (docs/audio_monitor.py) reads and plays it.
//
// Shares the link with MIDI-in and debug prints — gated by
// ui_settings::audioStreamEnabled() precisely because turning it on means
// nothing else should be writing text to Serial at the same time (a stray
// print still can — see ui_settings.h — this only covers the steady
// audio-vs-debug-log conflict, not every one-off status print).
namespace serial_audio_stream {

// `block` is amy_engine::update()'s return value: AMY_NCHANS
// (non-interleaved) per-channel blocks of AMY_BLOCK_SIZE int16 samples
// each, channel 0 first. Call every loop tick; no-ops when disabled
// (unless a test tone is active — see triggerTestTone()).
void maybeStream(const int16_t* block);

// Streams a locally-generated 440Hz sine wave for ~1s, entirely bypassing
// AMY (no amy_engine::noteOn() call at all) — a safe way to test the whole
// board->computer audio pipe. Exists because amy_engine::noteOn() was
// confirmed on hardware to crash the board when triggered from a touch
// button press (see settings_panel.h) — this sidesteps that code path
// completely rather than trying to work around it. Safe to call directly
// from a button's touch callback: no AMY/voice-allocation code involved.
// Works regardless of ui_settings::audioStreamEnabled().
void triggerTestTone();

} // namespace serial_audio_stream
