# Getting Started — PlatformIO + VS Code + Claude Code

You're new to PlatformIO, so here's the whole path from zero to a board that
boots. Your machine is Ubuntu ("drillpress"), which is the easy case.

## 1. Install the tools (once)

1. **VS Code** — if not already installed:
   `sudo snap install code --classic`  (or from code.visualstudio.com)
2. **PlatformIO IDE extension** — in VS Code: Extensions (Ctrl+Shift+X) →
   search "PlatformIO IDE" → Install. First launch downloads the core;
   give it a few minutes.
   - PlatformIO needs `git` and Python 3.10–3.13. On Ubuntu:
     `sudo apt install git python3 python3-venv`
3. **Claude Code** — install per Anthropic's docs, then in a terminal at the
   project root run `claude`. It reads `CLAUDE.md` automatically, so it starts
   already knowing this project's hard constraints.

## 2. Open the project

`File → Open Folder →` the `pocketpolysynth/` directory. PlatformIO detects
`platformio.ini` and sets everything up. The first build downloads the
pinned toolchain + libraries — this is slow ONCE, then cached.

## 3. The three commands you'll actually use

PlatformIO adds a toolbar at the bottom of VS Code, but the terminal is
clearer while learning. Open a terminal in the project root:

- **Build:**            `pio run`
- **Upload to board:**  `pio run -t upload`
- **Serial monitor:**   `pio device monitor`
  (exit the monitor with `Ctrl+C`)

Build + upload + monitor in one go:
`pio run -t upload -t monitor`

## 4. Plug in the board

- Connect the ESP32-8048S050C by USB-C.
- Find the port: `pio device list` (usually `/dev/ttyACM0` or `/dev/ttyUSB0`).
- If upload fails with a permissions error:
  `sudo usermod -a -G dialout $USER` then log out/in (Linux serial perms).
- If native USB-MIDI later makes uploads stubborn, hold the **BOOT** button
  as you start the upload, release after it begins (CLAUDE.md §8).

## 5. First boot (the skeleton)

The included `src/main.cpp` is a minimal skeleton. Build + upload + monitor.
You should see:

```
[PocketPolySynth] boot
  Heap: ...  PSRAM: 8385412
[PocketPolySynth] ready (skeleton)
```

- **If `PSRAM:` shows a big number (~8.3M)** → OPI PSRAM is configured right.
- **If `PSRAM: 0` or it boot-loops** → the memory type / core version is
  wrong. See CLAUDE.md §2. This is the single most common first-run issue.

## 6. How to work with Claude Code on this

- `CLAUDE.md` encodes the constraints — you won't have to re-explain the
  SD+audio conflict, GPIO18, the single-thread rule, etc.
- Ask for **one module at a time**, in the order of CLAUDE.md §5/§6:
  display → SD/storage → AMY engine → touch → UI panels → USB-MIDI →
  MIDI-mapping → sequencer. Each is a clean, testable increment.
- Claude Code can read the serial monitor output and edit files in place,
  so the flash-and-observe loop is much tighter than copy-paste.
- The real bottleneck is still *physical flash cycles*. Change one thing per
  flash so a failure points at one cause.

## 7. Suggested build order (each is a "done" milestone)

1. **Display** — splash screen renders. Proves board + PSRAM + LovyanGFX.
2. **Touch** — dot follows finger (polling mode). Proves GT911.
3. **AMY** — a test tone plays on boot. Proves I2S audio.
4. **Storage** — patches preload into RAM at boot; list prints to serial.
5. **UI framework** — tab bar + one panel with a working knob (redraw rules).
6. **Params + registry** — a knob edits a registered param; value persists.
7. **Patch save/load** — save current params, reload after reboot.
8. **USB-MIDI in** — external keyboard plays notes.
9. **MIDI learn** — bind a CC to a param via the GUI.
10. **More panels** — filter/env/lfo/fx, all extendable.
11. **Sequencer** — steps play; save/load.
12. **1-octave test keys panel** — audition sounds on-screen.
13. **More instruments** — 303/808/Moog behind the Instrument interface.

Tackle them top-down; don't skip ahead. Each milestone that boots cleanly is
real progress you can't lose.
