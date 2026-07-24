#!/usr/bin/env python3
"""Bridge VMPK (or any ALSA MIDI source) to PocketPolySynth's serial port.

Replaces Hairless MIDI<->Serial Bridge, which doesn't play well with
modern Linux audio stacks (see docs/USB_MONITOR.md). Auto-connects
directly to VMPK's own MIDI output port (no manual patchbay/aconnect step
needed — confirmed working this way when a virtual-port + manual-connect
approach hit ALSA capability errors); forwards raw MIDI bytes to the
board over serial, matching what src/midi/serial_midi.cpp expects (note
on/off, CC, running status).

Install deps:
    pip install python-rtmidi pyserial

Usage:
    python3 midi_bridge.py [serial_port]
    # port defaults to /dev/ttyUSB0 — check with `pio device list`
    # (it can renumber after a replug).
    # Start VMPK FIRST, then run this — it needs VMPK's port to already
    # exist to find and connect to it.

Unlike Hairless, this script only ever WRITES to the serial port (host ->
board) — it never reads, so the board's MIDI DEBUG LOG setting doesn't
interfere with it either way.
"""
import sys
import time

import rtmidi
import serial

BAUD = 115200  # must match Serial.begin() in main.cpp

# Matched case-insensitively against available ALSA MIDI source names.
# VMPK's actual note-output port is (confusingly) named "MIDI Out" on
# this system, not "MIDI In" — verified directly via python-rtmidi's own
# port list rather than assumed from aconnect's -o/-i output, which read
# backwards from what actually worked.
CANDIDATE_NAME_HINTS = ["vmpk", "midi out"]


def find_source_port(midi_in):
    ports = midi_in.get_ports()
    for i, name in enumerate(ports):
        lname = name.lower()
        if "through" in lname:
            continue  # the generic ALSA "Midi Through" port, never what we want
        if any(hint in lname for hint in CANDIDATE_NAME_HINTS):
            return i, name
    return None, None


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"

    print(f"Opening {port} at {BAUD} baud...")
    ser = serial.Serial(port, BAUD)

    midi_in = rtmidi.MidiIn()
    idx, name = find_source_port(midi_in)

    if idx is not None:
        midi_in.open_port(idx)
        print(f"Connected directly to: {name}")
    else:
        available = midi_in.get_ports()
        print("Couldn't find a VMPK-like port automatically. Available MIDI sources:")
        for i, n in enumerate(available):
            print(f"  {i}: {n}")
        print("Falling back to a virtual port named 'PocketPolySynth Bridge' —")
        print("connect VMPK's output to it manually (VMPK's own MIDI Connections")
        print("dialog, or `aconnect <vmpk-port> <this-port>`).")
        midi_in.open_virtual_port("PocketPolySynth Bridge")

    def callback(event, _data=None):
        message_bytes, _deltatime = event
        ser.write(bytes(message_bytes))
        print(f"[bridge] {list(message_bytes)}")

    midi_in.set_callback(callback)

    print("Bridging MIDI -> board. Ctrl+C to stop.")
    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\nStopped.")
    finally:
        midi_in.close_port()
        ser.close()


if __name__ == "__main__":
    main()
