#!/usr/bin/env python3
"""Combined MIDI-in + audio-monitor session for PocketPolySynth.

midi_bridge.py and audio_monitor.py can't run at the same time — they'd
both try to open the board's serial port exclusively, and pyserial (like
most serial libraries) only lets one process hold a given port at once.
Reads and writes on the SAME open port from one process don't conflict
the same way, so this combines both: forwards VMPK's MIDI to the board
AND plays the board's audio stream back, together.

Install deps:
    pip install python-rtmidi pyserial sounddevice numpy

Usage:
    python3 live_session.py [serial_port]
    # port defaults to /dev/ttyUSB0 — check with `pio device list`.
    # Start VMPK first — this needs VMPK's port to already exist to find it.

On the board: Settings tab -> turn AUDIO STREAM on (or just play notes —
the monitor only produces sound once something's actually held). See
docs/USB_MONITOR.md for the full picture.
"""
import sys
import threading
import time

import numpy as np
import rtmidi
import sounddevice as sd
import serial

BAUD = 115200  # must match Serial.begin() in main.cpp
AUDIO_SAMPLE_RATE = 2756  # 44100 / DECIMATE(16) — must match serial_audio_stream.cpp
AUDIO_CHUNK_SAMPLES = 256

CANDIDATE_NAME_HINTS = ["vmpk", "midi out"]  # see midi_bridge.py for why "midi out", not "midi in"


def find_source_port(midi_in):
    ports = midi_in.get_ports()
    for i, name in enumerate(ports):
        lname = name.lower()
        if "through" in lname:
            continue
        if any(hint in lname for hint in CANDIDATE_NAME_HINTS):
            return i, name
    return None, None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"

    print(f"Opening {port} at {BAUD} baud (shared for MIDI-out and audio-in)...")
    ser = serial.Serial(port, BAUD, timeout=1)
    ser_lock = threading.Lock()  # writes (MIDI) and reads (audio) happen from different threads

    # --- MIDI: VMPK -> board -------------------------------------------
    midi_in = rtmidi.MidiIn()
    idx, name = find_source_port(midi_in)
    if idx is not None:
        midi_in.open_port(idx)
        print(f"MIDI: connected directly to {name}")
    else:
        print("MIDI: no VMPK-like port found — falling back to a virtual port")
        print("named 'PocketPolySynth Bridge' (connect VMPK's output to it manually).")
        midi_in.open_virtual_port("PocketPolySynth Bridge")

    def midi_callback(event, _data=None):
        message_bytes, _deltatime = event
        with ser_lock:
            ser.write(bytes(message_bytes))
        print(f"[midi] {list(message_bytes)}")

    midi_in.set_callback(midi_callback)

    # --- Audio: board -> speakers ----------------------------------------
    stats = {"bytes": 0, "last_report": time.monotonic()}

    def audio_callback(outdata, frames, time_info, status):
        need = frames * 2
        with ser_lock:
            raw = ser.read(need)
        stats["bytes"] += len(raw)
        now = time.monotonic()
        if now - stats["last_report"] > 3.0:
            print(f"[audio] {stats['bytes']} bytes in the last {now - stats['last_report']:.1f}s"
                  f" (0 = AUDIO STREAM is probably off, or no data arriving)")
            stats["bytes"] = 0
            stats["last_report"] = now
        if len(raw) < need:
            raw += b"\x00" * (need - len(raw))
        samples = np.frombuffer(raw, dtype="<i2").astype(np.float32) / 32768.0
        outdata[:, 0] = samples

    print(f"Audio: playing board stream at {AUDIO_SAMPLE_RATE} Hz mono once AUDIO STREAM is on.")
    print("Ctrl+C to stop.")

    with sd.OutputStream(
        samplerate=AUDIO_SAMPLE_RATE,
        channels=1,
        dtype="float32",
        blocksize=AUDIO_CHUNK_SAMPLES,
        callback=audio_callback,
    ):
        try:
            while True:
                sd.sleep(1000)
        except KeyboardInterrupt:
            print("\nStopped.")
        finally:
            midi_in.close_port()
            ser.close()


if __name__ == "__main__":
    main()
