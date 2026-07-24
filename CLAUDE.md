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

### I2S role: this board is now a follower/slave, not master
Changed during `bt_bridge` companion-board bring-up — full reasoning in
`../bt_bridge/CLAUDE.md` §0. Short version: the bt_bridge board (classic
ESP32) needs to receive this board's I2S audio, but classic ESP32's I2S
RX/slave mode is unreliable (confirmed on hardware + documented
upstream). Fix was to swap roles: bt_bridge is now I2S master
(generates BCLK/LRCLK), this board is a follower.
Patched in the vendored AMY library, NOT in this repo's own source —
`.pio/libdeps/esp32-8048S050C/AMY Synthesizer/src/i2s.c`,
`esp32_setup_i2s()`: `I2S_ROLE_MASTER` → `I2S_ROLE_SLAVE`. That's a
build-cache dir excluded from git, so **this patch is silently lost on
a clean library reinstall** — needs to move to a fork of
`shorepine/amy` (or a local `lib/` override) pinned in
`platformio.ini` before it's durable.
**Consequence:** this board's onboard MAX98357A speaker shares the same
BCLK/LRCLK lines as the bt_bridge tap, so it now only produces audio
while the bt_bridge board is connected and powered — no longer fully
standalone. Accepted tradeoff, not a bug.

### Known display quirk — thin vertical lines don't render
Discovered during display bring-up (milestone 1, hardware/display.cpp): a
single-pixel-wide vertical line (e.g. `drawRect`'s left/right edges) is not
visibly on screen — confirmed by direct eyes-on-hardware observation (not
a camera artifact), tried at multiple x-offsets and inset amounts. Solid
fills, text, and single-pixel *horizontal* lines all render fine. Tried and
ruled out: `hsync_back_porch`/`vsync_back_porch` (43/12 vs 8/8) and
`pclk_active_neg` (0 vs 1) — neither changed the symptom at all, which
argues against a timing/signal-integrity cause. Root cause not yet found.
**Implication for later UI work:** avoid relying on single-pixel-wide
vertical strokes for widget borders, selection outlines, or touch
calibration crosshairs — use filled rects or ≥2px-wide vertical strokes
instead, and verify on hardware before depending on thin vertical detail.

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

**Confirmed approach (milestone 2 touch bring-up, hardware/touch.cpp):** the
chosen library (TAMC_GT911) has no ISR path at all (its interrupt handler is
dead/commented-out code), so nothing ever attaches an interrupt to GPIO18 —
but its `begin()` unconditionally calls a `reset()` that otherwise drives
the INT pin as a GPIO **output** for the chip's power-on reset +
I2C-address-select handshake. **Construct it with INT = -1**
(`TAMC_GT911(sda, scl, -1, rst, w, h)`), not the real GPIO18 — this makes
the library skip touching that pin entirely (reset still completes fine via
the RST pin alone, at the default I2C address), sidestepping the sharing
conflict completely. With `-1` there's no conflict regardless of init
order, so the original ordering below in §6 (touch initialized after audio)
stands as written. Rotation is `ROTATION_INVERTED` (matches this board's
physical touch/panel orientation — `ROTATION_NORMAL` mismaps coordinates).

**Second finding from the same bring-up session — throttle the read rate:**
`TAMC_GT911::read()` clears the chip's touch-status flag on every call. At
first, calling it from every ~2ms `loop()` tick made `isTouched`/`touches`
read 0 almost always, even mid-drag (confirmed on hardware: coordinates
still drifted plausibly with the finger, but the touch flag was essentially
never set) — reading/clearing faster than GT911's own internal scan cycle
races its refresh. Fix: only call `gt911.read()` every ~15ms
(`hardware/touch.cpp`, `READ_INTERVAL_MS`); confirmed this tracks real
drags reliably. If touch ever feels unresponsive again, check this
constant first before suspecting wiring/I2C address.

**Third finding — debounce gesture start/end, don't trust raw isTouched
edges:** the GT911 can report `isTouched=false` for a poll or two even
while a finger is still physically down mid-gesture. Treating every single
false reading as an immediate release fragments one continuous drag into
several spurious press/release cycles (breaks Knob's relative-drag anchor
in particular, since each spurious press resets the drag reference point).
Fix: track a `gestureActive` flag that only clears once the gap since the
last positive read exceeds `GESTURE_TIMEOUT_MS` (150ms) — `justPressed`/
`justReleased` fire off transitions of that flag, not raw per-poll
`isTouched`. One-shot flags still reset unconditionally at the top of
every `poll()` call, per §7.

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
    serial_midi.h/.cpp     MIDI in over the CH340 serial link, not native
                           USB (native USB needs GPIO19/20 — conflicts
                           with touch on this board). See §8.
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
6. `serial_midi.init();`  (rides the existing Serial/CH340 link — no
    peripheral-claiming ordering constraint like native USB would have)
7. `touch.init();`  (AFTER audio; construct with INT=-1 — see §3.2)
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

**BLOCKED as originally planned — hardware pin conflict found (2026-07-20),
before any code was written or hardware touched:** on the ESP32-S3, native
USB (both USB-Serial-JTAG and the full USB-OTG/TinyUSB peripheral) is
hard-wired to GPIO19 (D-) and GPIO20 (D+) — this is fixed silicon routing,
**not remappable via IOMUX or any firmware config.** This board's pin map
(§2) already assigns those exact pins to touch: `TOUCH_SDA=19,
TOUCH_SCL=20`, and `I2S_BCLK=19` on v1.0 PCBs. So enabling
`ARDUINO_USB_MODE=1` to get class-compliant USB-MIDI would mean the native
USB PHY and the GT911 touch I2C bus (and I2S BCLK) are contending for the
same two physical pins — this is a genuine electrical conflict, not a
"might need to press BOOT" risk. It would not produce a working USB-MIDI
device, and would likely break touch. **Do not set `ARDUINO_USB_MODE`/
`ARDUINO_USB_CDC_ON_BOOT` on this board without re-wiring touch off
GPIO19/20 first** (a hardware change, not a software one).

**Practical path instead: MIDI-over-serial via the existing CH340 link.**
The board's USB-C port already works reliably through the CH340 UART
bridge (used for flashing/serial all along) — that connection doesn't
touch GPIO19/20 at all. Sending raw MIDI bytes over that same UART, with a
host-side bridge (e.g. Hairless MIDI↔Serial, or a small python-rtmidi +
pyserial script) presenting a virtual MIDI port to VMPK/DAWs, reuses
already-proven wiring with zero pin conflicts. Downside: needs one extra
piece of host-side software; upside: no hardware rework, works today.
Revisit native USB-MIDI only if the touch controller is ever moved off
GPIO19/20 on a future board revision.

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
