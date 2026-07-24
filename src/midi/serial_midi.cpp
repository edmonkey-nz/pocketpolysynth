#include "midi/serial_midi.h"
#include "core/ui_settings.h"
#include <Arduino.h>

namespace {
uint8_t g_runningStatus = 0;
uint8_t g_buf[2];
uint8_t g_bufLen = 0;

serial_midi::NoteCB g_noteCb = nullptr;
void* g_noteCtx = nullptr;
serial_midi::CCCB g_ccCb = nullptr;
void* g_ccCtx = nullptr;

uint32_t g_lastActivityMs = 0;
}

namespace serial_midi {

void init() {
    // Serial is already begun (main.cpp setup() step 1) — nothing to do.
}

void onNote(NoteCB cb, void* ctx) { g_noteCb = cb; g_noteCtx = ctx; }
void onCC(CCCB cb, void* ctx) { g_ccCb = cb; g_ccCtx = ctx; }

void poll() {
    while (Serial.available()) {
        uint8_t b = (uint8_t)Serial.read();

        if (b & 0x80) {
            // Status byte. Ignore system realtime/common/sysex (0xF0+) —
            // not needed for note/CC input; reset running status so we
            // don't misinterpret their data bytes.
            g_runningStatus = (b < 0xF0) ? b : 0;
            g_bufLen = 0;
            continue;
        }

        if (g_runningStatus == 0) continue; // stray data byte, no active status

        g_buf[g_bufLen++] = b;
        uint8_t type = g_runningStatus & 0xF0;

        uint8_t need = (type == 0xC0 || type == 0xD0) ? 1 : 2; // PC/aftertouch = 1 data byte
        if (g_bufLen < need) continue;

        switch (type) {
            case 0x90: // note on (velocity 0 == note off, per spec)
                if (g_noteCb) g_noteCb(g_buf[0], g_buf[1], g_buf[1] > 0, g_noteCtx);
                g_lastActivityMs = millis();
                if (ui_settings::midiDebugLog()) {
                    Serial.printf("[midi] note %s %d vel %d\n", g_buf[1] > 0 ? "on" : "off", g_buf[0], g_buf[1]);
                }
                break;
            case 0x80: // note off
                if (g_noteCb) g_noteCb(g_buf[0], g_buf[1], false, g_noteCtx);
                g_lastActivityMs = millis();
                if (ui_settings::midiDebugLog()) {
                    Serial.printf("[midi] note off %d vel %d\n", g_buf[0], g_buf[1]);
                }
                break;
            case 0xB0: // CC
                if (g_ccCb) g_ccCb(g_buf[0], g_buf[1], g_ccCtx);
                g_lastActivityMs = millis();
                if (ui_settings::midiDebugLog()) {
                    Serial.printf("[midi] cc %d = %d\n", g_buf[0], g_buf[1]);
                }
                break;
            default:
                break; // PC/pitch-bend/aftertouch etc. not handled yet
        }
        g_bufLen = 0;
    }
}

uint32_t lastActivityMs() { return g_lastActivityMs; }

} // namespace serial_midi
