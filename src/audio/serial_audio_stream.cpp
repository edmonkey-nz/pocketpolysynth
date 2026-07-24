#include "audio/serial_audio_stream.h"
#include "core/ui_settings.h"
#include <AMY-Arduino.h>
#include <Arduino.h>
#include <math.h>

namespace {
// AMY's real output is 44.1kHz stereo (AMY_SAMPLE_RATE/AMY_NCHANS in
// amy.h) — roughly 176KB/s, far past what this UART link can sustain.
// Baud is 115200 (see main.cpp comment — Hairless MIDI<->Serial's GUI
// caps out there, so that's the shared ceiling), giving ~11.5KB/s of raw
// capacity. Decimating by 16 (~2.7kHz mono, ~5.5KB/s) leaves comfortable
// headroom under that for MIDI bytes and occasional text — very lo-fi,
// but enough to confirm "yes, that knob changed the sound" while waiting
// for bt_bridge. MUST stay a power-of-two divisor of AMY_BLOCK_SIZE (256)
// — anything else makes SAMPLES_PER_BLOCK's integer division undercount
// vs. the actual loop iterations below, overflowing the stack buffer.
constexpr uint8_t DECIMATE = 16;
constexpr uint32_t EFFECTIVE_SAMPLE_RATE = AMY_SAMPLE_RATE / DECIMATE; // must match docs/audio_monitor.py's SAMPLE_RATE

constexpr uint16_t SAMPLES_PER_BLOCK = AMY_BLOCK_SIZE / DECIMATE;
constexpr uint16_t BYTES_PER_BLOCK = SAMPLES_PER_BLOCK * 2;

constexpr float TEST_TONE_HZ = 440.0f;
constexpr uint32_t TEST_TONE_DURATION_MS = 1000;
// TWO_PI is Arduino.h's own macro (6.283185...) — reused as-is below.

uint32_t g_testToneEndAtMs = 0; // 0 = not active
float g_testTonePhase = 0.0f;

bool writeBlockIfRoom(const uint8_t* bytes, uint16_t len) {
    // Serial.write() on this platform BLOCKS the calling task once its
    // internal TX buffer fills — if the host ever drains slower than we
    // produce, that block can run long enough to trip the task watchdog
    // (a silent reset, no crash dump). Drop this block instead of
    // risking that: a skipped block is an inaudible/brief glitch, not a
    // reset.
    if (Serial.availableForWrite() < len) return false;
    Serial.write(bytes, len);
    return true;
}
} // namespace

namespace serial_audio_stream {

void triggerTestTone() {
    g_testToneEndAtMs = millis() + TEST_TONE_DURATION_MS;
    g_testTonePhase = 0.0f;
}

void maybeStream(const int16_t* block) {
    if (g_testToneEndAtMs != 0) {
        if (millis() >= g_testToneEndAtMs) {
            g_testToneEndAtMs = 0;
        } else {
            uint8_t buf[BYTES_PER_BLOCK];
            constexpr float PHASE_INC = TWO_PI * TEST_TONE_HZ / (float)EFFECTIVE_SAMPLE_RATE;
            for (uint16_t i = 0; i < SAMPLES_PER_BLOCK; i++) {
                int16_t sample = (int16_t)(sinf(g_testTonePhase) * 10000.0f);
                buf[i * 2] = (uint8_t)(sample & 0xFF);
                buf[i * 2 + 1] = (uint8_t)((sample >> 8) & 0xFF);
                g_testTonePhase += PHASE_INC;
                if (g_testTonePhase >= TWO_PI) g_testTonePhase -= TWO_PI;
            }
            writeBlockIfRoom(buf, BYTES_PER_BLOCK);
            return;
        }
    }

    if (!ui_settings::audioStreamEnabled() || !block) return;

    // block[0..AMY_BLOCK_SIZE-1] is channel 0 (see amy.h: AMY_NCHANS
    // sequential non-interleaved per-channel blocks) — channel 1 is
    // dropped entirely for this mono monitor feed.
    uint8_t buf[BYTES_PER_BLOCK];
    uint16_t o = 0;
    for (uint16_t i = 0; i < AMY_BLOCK_SIZE; i += DECIMATE) {
        int16_t sample = block[i];
        buf[o++] = (uint8_t)(sample & 0xFF);
        buf[o++] = (uint8_t)((sample >> 8) & 0xFF);
    }
    writeBlockIfRoom(buf, BYTES_PER_BLOCK);
}

} // namespace serial_audio_stream
