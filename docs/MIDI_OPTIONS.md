# MIDI-in options for PocketPolySynth

Written 2026-07-21 while bringing up MIDI input. Full technical detail on
the hardware conflict lives in `CLAUDE.md` §8 — this doc is the "what are
my choices and their tradeoffs" reference to come back to later.

## The constraint

The original plan (CLAUDE.md §8) was native USB-MIDI: the board enumerates
as a class-compliant MIDI device over its USB-C port, plug-and-play for
any computer or DAW. That's **blocked on this board**: the ESP32-S3's
native USB peripheral is hard-wired to GPIO19 (D-) and GPIO20 (D+) — fixed
silicon routing, not remappable in firmware — and this board's touch
controller already uses those exact same two pins (`TOUCH_SDA=19`,
`TOUCH_SCL=20`; also `I2S_BCLK=19` on v1.0 PCBs). Turning on native USB
mode would contend with touch, not produce a working MIDI device.

## Options considered

**A. Serial-MIDI bridge over the existing CH340 link — chosen, implemented.**
Raw MIDI bytes travel over the same USB-serial connection already used for
flashing/logging (`/dev/ttyUSB0`, CH340 chip — separate hardware from the
native USB pins, no conflict). A host-side bridge app (Hairless MIDI↔Serial,
or a custom python-rtmidi + pyserial script) reads/writes that serial port
and presents a normal virtual MIDI port to VMPK, a DAW, or anything else.
- ✅ Zero pin conflicts, reuses wiring already proven reliable.
- ✅ Firmware side (`src/midi/serial_midi.h/.cpp`) is written and
  bench-tested by injecting raw MIDI bytes directly over serial — Note
  On/Off, CC, and running status all parse correctly.
- ⚠️ Needs one extra piece of software running on the computer (the
  bridge). Not "plug into any machine, zero setup."
- ⚠️ The bridge treats the whole serial link as a pure MIDI byte stream in
  both directions — our own debug `Serial.printf` logging must be turned
  off (`SERIAL_MIDI_DEBUG_LOG` in `serial_midi.cpp`) before connecting a
  real bridge, or the interleaved text will look like corrupt MIDI to it.

**B. BLE-MIDI (wireless).** The ESP32-S3 has BLE, and BLE-MIDI is a real
standard most OSes/DAWs support natively — no USB pins involved at all, so
no conflict. Fits the project's "portable" brief nicely.
- ⚠️ Not implemented. BLE stacks run their own background FreeRTOS tasks
  that touch the heap — the same risk category as the SD+audio heap
  corruption bug documented in CLAUDE.md §3.1/§3.3 (only one task may
  touch the heap). Would need isolation testing before trusting it
  alongside AMY, once AMY exists.
- Worth revisiting later as a stretch goal, not a near-term default.

**C. Physically rewire touch off GPIO19/20.** Frees native USB-MIDI for
real, but means re-routing the touch panel's connection to different
pins on the physical board — soldering/bodge-wire territory, likely
impractical on this dev board, and touch is "verified working, don't
change without re-verifying" for good reason (CLAUDE.md §2). Only makes
sense for a future board revision or if you want to take on hardware rework.

**D. External MIDI-DIN hardware on a spare UART.** Solves "a real hardware
synth/keyboard with 5-pin DIN MIDI out plugged directly into the board,"
which is a different scenario than "VMPK/a DAW on the computer talks to
the board over the cable already plugged in." Worth considering once you
have a MIDI-DIN-equipped keyboard, independent of A/B/C above.

**Dead end, worth knowing so it doesn't come up again:** USB Host mode
(the ESP32 reading a class-compliant USB-MIDI keyboard as a host, rather
than being a MIDI device itself) uses the exact same GPIO19/20 pins in a
different role. Blocked by the identical conflict as native device mode.

## Testing option A for real

Superseded by `docs/USB_MONITOR.md`, written once AMY existed and this
needed to share the link with an audio-monitor stopgap too. Two notes that
changed since this doc was first written:

- `SERIAL_MIDI_DEBUG_LOG` is no longer a compile-time flag — it's the
  **MIDI DEBUG LOG** toggle on the Settings tab (`ui_settings.h`), no
  reflash needed to turn it on/off.
- Baud rate stays **115200** (an earlier bump to 921600 for the audio
  monitor's bandwidth was reverted — Hairless MIDI<->Serial Bridge's own
  GUI dropdown doesn't go above 115200, so the audio monitor's decimation
  was tightened instead to fit under that ceiling).

See `docs/USB_MONITOR.md` for the current step-by-step for both MIDI-in
and the audio monitor, including running them together.
