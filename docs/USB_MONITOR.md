# Testing MIDI-in and audio-monitor over USB

Both features share the same CH340 serial-USB link (`docs/MIDI_OPTIONS.md`
covers why there's no native USB-MIDI/audio on this board). Two Settings
toggles control what's currently allowed to write to that link:

- **MIDI DEBUG LOG** (Settings tab) — prints `[midi] note on ...` / `[midi]
  cc ...` as MIDI arrives. Default ON. Turn it **off** before connecting a
  real MIDI bridge (Hairless etc.) — interleaved text looks like corrupt
  MIDI to it.
- **AUDIO STREAM** (Settings tab) — streams a downsampled mono monitor
  feed of AMY's output out over the same link (`audio/serial_audio_stream.h`).
  Default OFF.

Baud rate is **115200** — this is Hairless MIDI<->Serial Bridge's actual
dropdown ceiling (confirmed on hardware; its GUI doesn't offer anything
higher), so the firmware matches it rather than the other way around. The
audio monitor is decimated hard (~2.7kHz mono, ~5.5KB/s) to fit
comfortably under 115200 baud's ~11.5KB/s raw capacity alongside MIDI
bytes — very lo-fi, but reliable. Match 115200 in any serial monitor,
Hairless, or other host-side tool you point at the board.

Save/load/delete status prints (`[patch] saved '...'` etc.) are NOT gated
by either toggle — they're rare, deliberate actions, not continuous
traffic, so the tradeoff is a single interjected line (a small
click/glitch in the audio stream, or one garbage-looking MIDI byte
sequence to a bridge) rather than a sustained corruption. Worth knowing,
not worth the extra plumbing to fully silence for how often it fires.

## Testing MIDI-in (VMPK -> board)

1. Settings tab -> turn **MIDI DEBUG LOG** off.
2. Install a serial<->MIDI bridge — e.g. **Hairless MIDI<->Serial Bridge**
   (free, cross-platform).
3. Point Hairless at the board's port (`pio device list` to find it — it
   can renumber after a replug) at **115200 baud** (Hairless's max).
4. Hairless creates a virtual MIDI port. Select it as VMPK's MIDI output
   in VMPK's MIDI connection settings.
5. Play a note in VMPK. If the onboard amp isn't fixed yet / bt_bridge
   isn't ready, you won't hear anything from THIS path — this only proves
   MIDI bytes are reaching the board. Turn MIDI DEBUG LOG back on and
   watch a serial monitor directly (bypassing Hairless) to confirm receipt
   if needed.

## Testing the audio monitor (board -> computer speakers)

1. `pip install pyserial sounddevice numpy` on your computer.
2. Settings tab -> turn **AUDIO STREAM** on. (Turning MIDI DEBUG LOG off
   too is recommended, so its text doesn't interject clicks.)
3. `python3 docs/audio_monitor.py [port]` (defaults to `/dev/ttyUSB0`).
4. You need an actual note sounding to hear anything — there's no
   on-screen keyboard yet, so that means MIDI-in (above) has to be
   working first. Once a note's held, turning SYNTH-tab knobs should
   audibly change it through the low-fi (~2.7kHz mono) monitor feed. This
   is deliberately not hi-fi; it's a stopgap for "does this sound right"
   while bt_bridge isn't ready yet.

**TEST TONE button** (Settings tab, confirmed working on hardware):
streams a locally-generated 440Hz sine wave for ~1s, entirely bypassing
AMY — no `amy_engine::noteOn()` call at all. Tap it any time to confirm
the board->computer pipe works, no MIDI/note source needed.

This exists because a real note-triggered tone was tried first and
reverted: `amy_engine::noteOn()` reliably reboots the board when
triggered by a real touch/button event, confirmed via isolated on-device
tests (`DIAGNOSTIC_NOTE_ON_TEST` in `main.cpp`, currently off) — noteOn()
alone and noteOn()-while-streaming both tested clean with no touch
involved, so the crash is specifically "noteOn() + a real touch event at
the same moment," not noteOn(), streaming, or call-stack depth in
isolation. Likely touch-controller (I2C) contention, but confirming that
needs real on-device debugging tools (logic analyzer, JTAG) this session
didn't have access to. Matters beyond the test tone: the on-screen
keyboard CLAUDE.md calls for eventually would *also* trigger noteOn() from
touch — this needs solving before that gets built. See
`SettingsPanel::_testTone`'s comment in `settings_panel.h`.

## Running both at once

Electrically fine — MIDI-in (host->board) and audio-out (board->host) use
opposite directions of the same full-duplex UART, so they don't collide
with each other. The only real collision is between AUDIO STREAM and any
Serial *text* output (debug logs, save-status prints) going the same
board->host direction — hence MIDI DEBUG LOG defaulting to something you'd
turn off when running the monitor.
