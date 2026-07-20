// ─────────────────────────────────────────────────────────────
// main.cpp — BOOT SEQUENCE ONLY. No application logic lives here.
// The order below is load-bearing (CLAUDE.md §6, §3.1, §3.2):
//   SD reads happen BEFORE audio starts; touch inits AFTER audio.
//
// This is a minimal, buildable skeleton. Subsystems are stubbed so the
// project compiles and boots from day one; fill them in incrementally.
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>
#include <esp_log.h>
#include "hardware/pins.h"

// NOTE: these are the intended subsystem headers (CLAUDE.md §5).
// Uncomment/implement them one at a time as you build each module.
// #include "hardware/display.h"
// #include "storage/sd_store.h"
// #include "storage/patch_store.h"
// #include "storage/seq_store.h"
// #include "midi/midi_map.h"
// #include "audio/amy_engine.h"
// #include "midi/usb_midi.h"
// #include "hardware/touch.h"
// #include "core/app.h"

void setup() {
    // 1) Serial + silence AMY's MIDI UART error spam (CLAUDE.md §4)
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
    // display.init();  display.splash("PocketPolySynth");

    // 3) SD mount
    // sd_store.init();

    // 4) ALL SD reads happen HERE, before audio (CLAUDE.md §3.1)
    // patch_store.preloadAll();
    // seq_store.preloadAll();
    // midi_map.preloadAll();

    // 5) Start AMY audio — after this line, SD is OFF-LIMITS
    // amy_engine.start();

    // 6) USB-MIDI
    // usb_midi.begin();

    // 7) Touch AFTER audio (polling mode, INT=-1) (CLAUDE.md §3.2)
    // touch.init();

    // 8) Build UI, apply boot patch, sync widgets
    // app.init();

    Serial.println("[PocketPolySynth] ready (skeleton)");
}

void loop() {
    // Single-threaded tick order (CLAUDE.md §3.3, §6):
    // touch.poll();
    // usb_midi.poll();
    // app.update();
    // amy_update();          // AMY is synchronous — must be pumped every loop
    // seq.tick();
    delay(2);                 // ~500Hz; real cadence set once audio is in
}
