#!/usr/bin/env python3
"""Play PocketPolySynth's serial audio-monitor stream on this computer.

Stopgap for hearing the synth before the bt_bridge companion board exists
(see ../CLAUDE.md and docs/USB_MONITOR.md). Reads raw 16-bit signed
little-endian mono PCM at ~2.7kHz from the board's serial port and plays
it live. Very lo-fi by design — 115200 baud is shared with MIDI-in via
Hairless MIDI<->Serial Bridge, whose GUI caps out there, so the audio
decimation (audio/serial_audio_stream.h) is tuned to fit comfortably under
that ceiling rather than needing a rate Hairless can't offer.

Requires: AUDIO STREAM enabled on the Settings tab (or just tap TEST TONE
for a quick pipe check with no note/MIDI needed), and nothing else
actively printing to Serial at the same time (MIDI DEBUG LOG off is
safest).

Install deps:
    pip install pyserial sounddevice numpy

Usage:
    python3 audio_monitor.py [port]
    # port defaults to /dev/ttyUSB0; on Windows this looks like COM5, etc.
    # find it with `pio device list` or your OS's device manager.
"""
import sys
import time

import numpy as np
import sounddevice as sd
import serial

BAUD = 115200
SAMPLE_RATE = 2756  # 44100 / DECIMATE(16) — must match serial_audio_stream.cpp
CHUNK_SAMPLES = 256  # samples per audio callback


def play_local_test_tone():
    """440Hz beep played directly through this computer's speakers, with
    no ESP32/serial involved at all — isolates "is my computer's audio
    output even working" from anything happening on the board's side."""
    print("Playing a local 440Hz test tone (no board involved) — you should hear a beep now...")
    duration = 0.6
    t = np.linspace(0, duration, int(SAMPLE_RATE * duration), endpoint=False)
    tone = 0.3 * np.sin(2 * np.pi * 440 * t).astype(np.float32)
    sd.play(tone, SAMPLE_RATE)
    sd.wait()
    print("If you didn't hear that, the problem is your computer's audio output/device"
          " selection, not the board — check system volume and default output device.")


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"

    print("Output devices sounddevice can see:")
    print(sd.query_devices())
    print()

    play_local_test_tone()
    print()

    print(f"Opening {port} at {BAUD} baud...")
    ser = serial.Serial(port, BAUD, timeout=1)

    print(f"Playing board audio at {SAMPLE_RATE} Hz mono. Ctrl+C to stop.")
    print("Tap TEST TONE on the board's Settings tab for a quick pipe check,")
    print("or play a note via MIDI-in (docs/USB_MONITOR.md) to hear the real synth.")

    stats = {"bytes": 0, "last_report": time.monotonic()}

    def callback(outdata, frames, time_info, status):
        need = frames * 2  # 2 bytes per sample
        raw = ser.read(need)
        stats["bytes"] += len(raw)
        now = time.monotonic()
        if now - stats["last_report"] > 2.0:
            print(f"  ({stats['bytes']} bytes received in the last {now - stats['last_report']:.1f}s"
                  f" — 0 means no data is arriving at all: check the board's port/baud"
                  f" and that AUDIO STREAM is on)")
            stats["bytes"] = 0
            stats["last_report"] = now
        if len(raw) < need:
            raw += b"\x00" * (need - len(raw))  # underrun — fill with silence
        samples = np.frombuffer(raw, dtype="<i2").astype(np.float32) / 32768.0
        outdata[:, 0] = samples

    with sd.OutputStream(
        samplerate=SAMPLE_RATE,
        channels=1,
        dtype="float32",
        blocksize=CHUNK_SAMPLES,
        callback=callback,
    ):
        try:
            while True:
                sd.sleep(1000)
        except KeyboardInterrupt:
            print("\nStopped.")


if __name__ == "__main__":
    main()
