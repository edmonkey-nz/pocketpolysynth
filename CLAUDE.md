# CLAUDE.md — PocketPolySynth

A portable, expandable polyphonic synthesizer on the ESP32-8048S050C
touchscreen board, using the AMY synth engine. Built with PlatformIO.

This file is the single source of truth for hard constraints, architecture,
and conventions. Read it fully before making changes. It encodes lessons
paid for the hard way in a prior prototype — respect them.

---

## 1. WHAT WE ARE BUILDING (the brief)

A polyphonic synth with:
1. **AMY audio engine** (keep AMY — do not swap it out).
2. **Clean on-screen GUI**: knobs, sliders, buttons across tabbed panels.
   Panels are modular and must be trivially extendable (add a new tab
   without touching unrelated code).
3. **USB-MIDI over USB-C**: play notes and receive CC. Every knob/slider/
   button is **MIDI-mappable via the GUI with a "MIDI learn" flow**
   (tap a control → "Learn" → move a knob on the MIDI device → bound).
4. **Multiple synth voices/instruments**, selectable and extendable:
   start with the AMY default poly synth; design so TB-303-style,
   TR-808-style, Moog-style, etc. can be added as "instrument modules"
   behind a common interface.
5. **Patch save/load to SD card.**
6. **Step sequencer with save/load.**
7. A **simple 1-octave on-screen test keyboard** on ONE panel, purely to
   audition sounds (not the primary play interface — MIDI is).

Design principle throughout: **simple, clean, and extendable.** Prefer a
small number of well-factored abstractions over clever special cases.

---

## 2. HARDWARE — ESP32-8048S050C (Sunton, ESP32-S3)

- ESP32-S3, 800x480 ST7262 **RGB parallel** display, 16MB flash, 8MB OPI PSRAM.
- MAX98357A I2S audio amp (mono). SPI SD card slot. GT911 capacitive touch.

### Build settings that MUST hold (see platformio.ini)
- `board = esp32-s3-devkitc-1` base, with explicit build flags below.
- **PSRAM: OPI** must be enabled (`-DBOARD_HAS_PSRAM`, opi flags). If PSRAM
  is not detected, boot prints `PSRAM: 0` and the board boot-loops.
  **On ANY boot loop, check PSRAM config FIRST.**
- **Arduino-ESP32 core 3.0.7 / IDF 5.1.x.** Newer cores (3.1.x+) have an
  LCD_CAM interrupt regression that instantly boot-loops the RGB panel.
  Pin the platform version — do not float it.
- Partition: huge_app (3MB app / 1MB SPIFFS). No OTA needed.
- `lcd.init()` MUST be the first peripheral call in setup.

### Confirmed pin map (verified working — do not change without re-verifying)
- Display RGB: B[8,3,46,9,1] G[5,6,7,15,16,4] R[45,48,47,21,14];
  DE=40, VSYNC=41, HSYNC=39, PCLK=42, backlight=GPIO2.
  Panel timing: pclk 16MHz, pclk_active_neg=1, all porches=8.
- Touch GT911 (I2C): SDA=19, SCL=20, RST=38, INT=18.
- Audio I2S: BCLK=19, LRCLK=18, DOUT=17 (v1.0 board; BCLK=0 on v1.1 PCBs).
- SD (SPI): CS=10, MOSI=11, SCK=12, MISO=13.

---

## 3. NON-NEGOTIABLE HARDWARE CONSTRAINTS

These are physics, not bugs. Architect around them.

### 3.1 SD + audio cannot coexist at runtime
Any SD access while AMY's I2S DMA is running corrupts the heap
(`assert failed: block_trim_free tlsf.c:496`) → reboot. This is a
hardware-level PSRAM/DMA cache conflict, PROVEN by isolation testing.
NOT fixable by SPI speed, separate SPI bus, or scheduler suspension
(`vTaskSuspendAll` asserts against the SD driver's blocking semaphore).

**Mandatory architecture:** the storage layer reads everything into a RAM
cache at boot, BEFORE `amy_start()`. After audio starts, the SD card is
never touched. Saves update the RAM cache immediately and are flushed to SD
only at a safe point (next boot before audio starts). See §5 storage.

### 3.2 GPIO18 is shared: I2S_LRCLK == touch INT
Once audio runs, GPIO18 toggles at audio rate; if touch uses INT it reports
phantom touches at (799,479). **Touch MUST use polling mode (INT = -1)** and
be initialized AFTER audio starts.

### 3.3 Single-threaded loop() only
Stable config: AMY synchronous (`multithread=0, multicore=0`), everything
driven from ONE `loop()` on Core 1. No separate FreeRTOS UI task — `Wire`/
touch is not thread-safe across tasks, and cross-task heap use corrupts the
allocator. Exactly one task touches the heap.

### 3.4 No Arduino String / no STL containers in hot paths
`String`, `std::unordered_map`, etc. churn the heap and, combined with AMY's
allocations, corrupt the TLSF allocator. Use fixed `char[N]` buffers and
fixed arrays everywhere in audio/storage/UI hot paths. Voice tracking uses
`uint8_t noteVoice[128]` / `uint8_t voiceNote[VOICES]`, never a map.

---

## 4. AMY ENGINE NOTES (keep AMY)

- Include `<AMY-Arduino.h>`. Plain C API, no C++ class.
- Correct start config:
  `cfg.audio=AMY_AUDIO_IS_I2S; multithread=0; multicore=0;
   midi=AMY_MIDI_IS_NONE; i2s_bclk/lrc/dout set; amy_start(cfg);`
- Because synchronous: call `amy_update()` every loop() iteration.
- **Volume is `float[4]`** (per channel), not scalar:
  `for(int c=0;c<4;c++) amy_global.volume[c]=…;`
- Events: `amy_event e=amy_default_event(); e.time=0; …; amy_add_event(&e);`
  — `e.time=0` is mandatory (bypasses sequencer tag errors).
- `amy_parse_message(char*, amy_event*)` — 2 args in our version.
- **UART spam fix:** `esp_log_level_set("uart", ESP_LOG_NONE);` as the FIRST
  line of setup(). AMY starts a MIDI UART regardless of config and spams
  `uart_read_bytes ... driver error` otherwise.
- ESP32-S3 has **BLE only, no Classic BT / A2DP** — no Bluetooth audio out.

---

## 5. ARCHITECTURE (target module layout under src/)

Keep modules small, single-responsibility, and decoupled via interfaces.

```
src/
  main.cpp                 Boot sequence ONLY (see §6). No logic.
  core/
    app.h/.cpp             Owns subsystems, runs the loop() tick order.
    params.h               SynthParams struct — the single source of patch
                           state. Every editable value lives here.
    param_registry.h       Enumerable list of all params (id, name, min,
                           max, getter/setter). Powers GUI + MIDI mapping
                           generically — NO hand-wired per-control code.
  audio/
    engine.h               Abstract Instrument interface (noteOn/Off,
                           setParam, render/apply). Common to all synths.
    amy_engine.h/.cpp      AMY-backed implementation + voice allocation.
    instruments/           One file per instrument "personality":
      poly_default.h        AMY default poly.
      acid_303.h            TB-303-style (future).
      drums_808.h           TR-808-style (future).
      moog_ladder.h         Moog-style (future).
  ui/
    render.h               The renderer contract: dirty-rect discipline
                           (see §7). Owns the full-redraw rules.
    widgets/               Knob, Slider, Button, Selector, ToggleGrid.
                           Each owns its bounds + dirty flag + value.
    panel.h                Panel base: init/draw/onTouch/onRelease/
                           syncFromParams. Panels are self-contained.
    panels/                One file per tab. Adding a tab = add a file +
      osc_panel.h            register it in the tab list. Nothing else.
      filter_panel.h
      env_panel.h
      lfo_panel.h
      fx_panel.h
      master_panel.h
      patch_panel.h         SD patch browser (RAM-cache backed).
      seq_panel.h           Sequencer + save/load browser.
      keys_panel.h          1-octave test keyboard (audition only).
      midimap_panel.h       MIDI-learn / mapping UI.
    tab_bar.h              Tab strip; drives which panel is active.
  midi/
    usb_midi.h/.cpp        USB-MIDI in (note + CC). See §8.
    midi_map.h             CC/note -> param-id bindings. Learn mode. Saved
                           to SD alongside patches (RAM-cache same rules).
  storage/
    sd_store.h/.cpp        Low-level SD (boot-time read, safe-point write).
    patch_store.h          RAM-cache of patches (preload/list/load/save/
                           flush). Mirrors constraint §3.1 exactly.
    seq_store.h            RAM-cache of sequences (same pattern).
  hardware/
    display.h/.cpp         LovyanGFX RGB panel bring-up.
    touch.h/.cpp           GT911 polling-mode wrapper (INT=-1), gesture
                           tracking with one-shot flags reset per poll.
    pins.h                 ALL pin defines in one place (see §2 map).
```

### The two abstractions that make it extendable
- **`Instrument` interface** (audio/engine.h): every synth type implements
  the same small interface. Adding TB-303/808/Moog = add one file, register
  it in a list. The rest of the app never special-cases instrument type.
- **`param_registry`**: every editable parameter is registered once with an
  id, display name, range, and get/set. The GUI builds controls from the
  registry, and MIDI-learn binds CC→param-id through the SAME registry. This
  is what makes "all knobs/sliders/buttons MIDI-mappable" fall out for free
  instead of being wired per-control.

---

## 6. BOOT SEQUENCE (order is load-bearing — see §3.1/§3.2)

main.cpp does ONLY this, in this exact order:
1. `Serial.begin(); esp_log_level_set("uart", ESP_LOG_NONE);`  (UART silence)
2. `display.init();`  (lcd.init must be first peripheral; show splash)
3. `sd_store.init();`  (mount SD)
4. `patch_store.preloadAll(); seq_store.preloadAll();
    midi_map.preloadAll();`  (ALL SD reads happen HERE, before audio)
5. `amy_engine.start();`  (audio DMA now running — SD is off-limits)
6. `usb_midi.begin();`
7. `touch.init();`  (AFTER audio; polling mode, INT=-1)
8. `app.init();`  (build panels, apply boot patch, sync widgets)
9. loop(): `touch.poll(); midi.poll(); app.update();
           amy_update(); seq.tick();`  (single thread, ~2ms cadence)

---

## 7. RENDER / REDRAW DISCIPLINE (design this FIRST)

The prior build's #1 bug source was an ad-hoc redraw system (flashing,
double highlights, stuck buttons, dialog bleed). Rules, enforced everywhere:
- Each widget owns a `dirty` flag and repaints ONLY its own bounds.
- Full-screen clear happens ONLY on tab/screen change, never per frame.
- Modal overlays (dialogs, file browsers) draw their static chrome ONCE,
  then update only the changed sub-region (e.g. a text field) per input.
- Selection lists clear the whole list region each redraw so exactly one
  row can be highlighted (no additive highlight bug).
- Touch one-shot flags (justPressed / justReleased) are reset at the TOP of
  each poll, so they are true for exactly one frame.
- The active panel's `onRelease` is ALWAYS called on gesture end so
  momentary buttons clear their pressed state.
- After a patch load, call `syncFromParams()` on every panel so widget
  positions reflect loaded values, then force one full redraw.

If a UX bug recurs "in a different shape," suspect this layer — fix the
rule, not the symptom.

---

## 8. USB-MIDI + MIDI MAPPING

- USB-MIDI device mode over USB-C (native USB, TinyUSB MIDI). Requires
  `-D ARDUINO_USB_MODE=1 -D ARDUINO_USB_CDC_ON_BOOT=1` and TinyUSB MIDI.
  NOTE: native USB may contend with the USB-serial-JTAG used for flashing —
  verify upload still works; may need to press BOOT to flash.
- Incoming: Note On/Off → engine noteOn/Off; CC → look up binding in
  `midi_map`, set the bound param via `param_registry`.
- **MIDI learn flow:** GUI → tap a control → "Learn" → next incoming CC is
  bound to that control's param-id. Binding stored in `midi_map`, persisted
  to SD (RAM-cache rules, §3.1).
- Keep a sensible default map so it's usable before any learning.

---

## 9. STORAGE FORMAT

- Patches: JSON per patch in `/patches/NAME.json`. All of SynthParams.
- Sequences: JSON per seq in `/sequences/NAME.json` (rows, steps, bpm,
  per-row instrument + note).
- MIDI map: single JSON `/config/midimap.json`.
- `_last.json` records the boot patch to reload.
- ArduinoJson for (de)serialize. Fixed char buffers for names.

---

## 10. WORKFLOW (PlatformIO + VS Code + Claude Code)

- `platformio.ini` pins platform + lib versions. Never float them.
- Build: `pio run`. Upload: `pio run -t upload`. Serial: `pio device monitor`.
- One hardware-affecting change per flash; isolate one variable at a time.
- The real bottleneck is physical flash-and-observe cycles, not editing —
  design experiments accordingly. Prefer small standalone test sketches in
  `test/` to isolate a subsystem before integrating.
- When adding an instrument or panel, follow the existing module pattern;
  do not special-case. If you can't add it without touching unrelated files,
  the abstraction is wrong — fix the abstraction.

## 11. DEFINITION OF DONE for any change
- Builds clean under the pinned platform.
- No `String`/STL in audio/storage/UI hot paths.
- No SD access after `amy_start()`.
- Redraw follows §7 (no full-screen per-frame repaints).
- If it adds a param: registered in `param_registry` (so GUI + MIDI-map
  pick it up automatically).
