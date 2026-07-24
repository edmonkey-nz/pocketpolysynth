// ─────────────────────────────────────────────────────────────
// main.cpp — BOOT SEQUENCE ONLY. No application logic lives here.
// The order below is load-bearing (CLAUDE.md §6, §3.1, §3.2):
//   SD reads happen BEFORE audio starts.
//
// This is a minimal, buildable skeleton. Subsystems are stubbed so the
// project compiles and boots from day one; fill them in incrementally.
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <esp_log.h>
#include "hardware/pins.h"

// Set to 1 to bypass AMY/display/touch/UI entirely and just push a raw
// 440Hz square wave out the I2S pins via ESP_I2S — isolates "does audio
// even reach the amp/speaker" from "is AMY configured correctly"
// (CLAUDE.md §10: isolate one variable at a time).
//
// Used during bring-up: confirmed the ESP32 side generates a correct,
// changing I2S signal (pulsed on/off, multimeter read no change either
// way) — the silence traces to the onboard MAX98357A amp/speaker path,
// not the firmware. Real audio verification is blocked on that hardware
// fix (or the bt_bridge companion board, ../bt_bridge/CLAUDE.md). Keep
// building panel wiring against amy_engine in the meantime; flip this
// back to 1 if I2S-level bring-up ever needs re-isolating again.
#define DIAGNOSTIC_I2S_TONE_TEST 0

#if DIAGNOSTIC_I2S_TONE_TEST

#include <ESP_I2S.h>

namespace {
constexpr int FREQ_HZ = 440;
constexpr int AMPLITUDE = 8000;
constexpr int SAMPLE_RATE = 8000;
constexpr unsigned int HALF_WAVELEN = SAMPLE_RATE / FREQ_HZ / 2;

I2SClass i2s;
int32_t g_sample = AMPLITUDE;
unsigned int g_count = 0;
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[PocketPolySynth] I2S DIAGNOSTIC TONE TEST (pulsing 2s on/2s off)");
    Serial.printf("  pins: bclk=%d lrc=%d dout=%d\n", I2S_BCLK, I2S_LRCLK, I2S_DOUT);

    i2s.setPins(I2S_BCLK, I2S_LRCLK, I2S_DOUT);
    if (!i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
        Serial.println("  !! I2S begin() FAILED");
        while (1) delay(1000);
    }
    Serial.println("  I2S started");
}

void loop() {
    bool toneOn = (millis() / 2000) % 2 == 0; // 2s on, 2s off, repeating

    static bool lastToneOn = true;
    if (toneOn != lastToneOn) {
        Serial.println(toneOn ? "  -> TONE ON" : "  -> tone off");
        lastToneOn = toneOn;
    }

    int32_t out = 0;
    if (toneOn) {
        if (g_count % HALF_WAVELEN == 0) g_sample = -g_sample;
        out = g_sample;
    }

    i2s.write((uint8_t)out);
    i2s.write((uint8_t)(out >> 8));
    i2s.write((uint8_t)out);
    i2s.write((uint8_t)(out >> 8));
    g_count++;
}

#else // !DIAGNOSTIC_I2S_TONE_TEST — normal boot sequence

#include "hardware/display.h"
#include "hardware/touch.h"
#include "core/app.h"
#include "core/arpeggiator.h"
#include "midi/serial_midi.h"
#include "midi/midi_map.h"
#include "storage/sd_store.h"
#include "storage/patch_store.h"
#include "audio/amy_engine.h"
#include "core/ui_settings.h"
#include "storage/seq_store.h"
#include "core/sequencer.h"
#include "audio/serial_audio_stream.h"

void setup() {
    // 1) Serial + silence AMY's MIDI UART error spam (CLAUDE.md §4)
    // 115200: matches Hairless MIDI<->Serial Bridge's baud dropdown ceiling
    // (docs/USB_MONITOR.md) — the audio-monitor hack (audio/serial_audio_stream.h)
    // is decimated hard enough to fit comfortably under this instead of
    // needing a higher rate Hairless can't offer.
    Serial.begin(115200);
    delay(200);
    esp_log_level_set("uart", ESP_LOG_NONE);
    Serial.println("\n[PocketPolySynth] boot");
    Serial.printf("  Heap: %d  PSRAM: %d\n", ESP.getFreeHeap(), ESP.getFreePsram());

    // If PSRAM reads 0 here, fix platformio.ini memory_type=qio_opi first.
    if (ESP.getFreePsram() == 0) {
        Serial.println("  !! PSRAM=0 — check OPI PSRAM config (see CLAUDE.md §2)");
    }

    // 2) Display first (lcd.init must be the first peripheral call)
    display::init();
    char psramMsg[32];
    snprintf(psramMsg, sizeof(psramMsg), "PSRAM: %d bytes", ESP.getFreePsram());
    display::splash("PocketPolySynth", psramMsg);
    delay(700); // let the splash actually be seen before the UI takes over

    // 3) SD mount
    if (!sd_store::init()) {
        Serial.println("  !! SD mount failed — check card/wiring (CLAUDE.md §2 SD pins)");
    }

    // 4) ALL SD reads happen HERE, before audio (CLAUDE.md §3.1). Patches
    // are read into a RAM cache now so patch_store::load()/save() never
    // touch SD again once audio is running.
    patch_store::preloadAll();
    Serial.printf("  Patches on SD: %d\n", patch_store::count());
    midi_map::preloadAll(); // system setting, not a patch — /config/midimap.json
    Serial.printf("  MIDI CC mappings: %d\n", midi_map::count());
    ui_settings::preloadAll(); // another system setting — /config/ui_settings.json
    seq_store::preloadAll();
    Serial.printf("  Saved sequences: %d\n", seq_store::count());

    // 5) Start AMY audio — after this line, SD is OFF-LIMITS (CLAUDE.md §3.1)
    amy_engine::start();

    // AMY's i2s.c runs this board as an I2S FOLLOWER, taking its clock
    // from the ../../bt_bridge companion board (see
    // INCIDENT_i2s_follower_crash.md for the full history). Currently
    // reverted to I2S_ROLE_MASTER (standalone, no bt_bridge dependency) —
    // see i2s.c for the current role and why.

    // 6) MIDI in — over the existing Serial/CH340 link, not native USB
    // (native USB needs GPIO19/20, which this board uses for touch; see
    // CLAUDE.md §8).
    serial_midi::init();
    serial_midi::onNote([](uint8_t note, uint8_t velocity, bool on, void*) {
        // Routed through the arpeggiator, which passes straight to
        // amy_engine when the arp is off (core/arpeggiator.cpp).
        arpeggiator::noteEvent(note, velocity, on);
        // Always fed to the sequencer too (mirrors midi_map::onCC) — a
        // no-op unless a track is currently armed for note-learn.
        if (on) sequencer::onMidiNote(note);
    }, nullptr);
    serial_midi::onCC([](uint8_t cc, uint8_t value, void*) {
        midi_map::onCC(cc, value);
    }, nullptr);

    // 7) Touch — polling mode, constructed with INT=-1 (CLAUDE.md §3.2),
    // so there's no GPIO18/I2S ordering constraint against audio.
    //
    // TEMPORARILY DISABLED (2026-07-24): a hardware rework attempt today
    // (moving touch's SDA off GPIO19 to GPIO0, to allow bt_bridge +
    // touch at the same time — see INCIDENT_i2s_follower_crash.md) left
    // the touch controller's physical connection in an uncertain state —
    // a trace was cut near a pull-up resistor (R4) intending to free
    // GPIO19, and a bodge wire to GPIO0 was later removed again. Calling
    // touch::init() now crashes the board even with pins.h reverted to
    // the original, long-stable TOUCH_SDA=19 + I2S master config,
    // strongly suggesting touch is currently disconnected from the ESP32
    // on both pins (not a software regression — this exact config was
    // solid for the entire project before today). Re-enable once the
    // physical connection is confirmed/restored (likely needs a jumper
    // from R4's signal pad back to GPIO19, undoing the cut).
#if 0
    touch::init();
#endif

    // 8) Build UI, apply boot patch, sync widgets
    app::init();

    Serial.println("[PocketPolySynth] ready (skeleton)");
}

void loop() {
    // Single-threaded tick order (CLAUDE.md §3.3, §6):
#if 0 // touch::init() disabled above — see that comment
    touch::poll();
#endif
    serial_midi::poll();
    app::update(); // also ticks arpeggiator + sequencer regardless of active tab
    ui_settings::tick(); // flushes a debounced settings save, if one's pending

    const int16_t* block = amy_engine::update(); // AMY is synchronous — must be pumped every loop
    serial_audio_stream::maybeStream(block); // no-op unless enabled in Settings

    delay(2);                 // ~500Hz
}

#endif // DIAGNOSTIC_I2S_TONE_TEST
