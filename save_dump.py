#!/usr/bin/env python3
"""
save_dump.py
Captures the SWD firmware dump from the ESP32-S3 over serial
and saves it as a raw binary file (firmware.bin).

Usage:
    pip install pyserial
    python save_dump.py

Edit PORT below to match your ESP32-S3 serial port.
  Windows: "COM3", "COM4", etc.
  Linux:   "/dev/ttyUSB0" or "/dev/ttyACM0"
  macOS:   "/dev/cu.usbserial-..."
"""

import serial
import struct
import sys

# ---- Config ----
PORT     = "COM3"          # <-- change this to your port
BAUD     = 921600
OUT_FILE = "firmware.bin"
# ----------------

def main():
    print(f"Opening {PORT} at {BAUD} baud...")
    try:
        ser = serial.Serial(PORT, BAUD, timeout=10)
    except serial.SerialException as e:
        print(f"[ERROR] Could not open port: {e}")
        sys.exit(1)

    data = {}
    capturing = False
    total_words = 0

    print("Waiting for dump to start (reset your ESP32-S3 if needed)...\n")

    while True:
        try:
            raw = ser.readline()
        except serial.SerialException as e:
            print(f"[ERROR] Serial read error: {e}")
            break

        line = raw.decode("utf-8", errors="replace").strip()

        # Always print device output so you can see progress
        print(line)

        if line == "[DUMP_START]":
            capturing = True
            data = {}
            print("\n--- Capture started ---\n")
            continue

        if line == "[DUMP_END]":
            print("\n--- Capture ended ---")
            break

        if not capturing:
            continue

        # Skip info / progress / error lines
        if line.startswith("["):
            continue

        # Parse "ADDR:VALUE"
        if ":" not in line:
            continue
        parts = line.split(":")
        if len(parts) != 2:
            continue
        try:
            addr = int(parts[0], 16)
            val  = int(parts[1], 16)
            data[addr] = val
            total_words += 1
        except ValueError:
            print(f"[WARN] Could not parse line: {line}")
            continue

    ser.close()

    if not data:
        print("[ERROR] No data captured.")
        sys.exit(1)

    # Write sorted by address as little-endian 32-bit words
    base_addr = min(data.keys())
    top_addr  = max(data.keys()) + 4
    size      = top_addr - base_addr

    print(f"\nBase address : 0x{base_addr:08X}")
    print(f"Top address  : 0x{top_addr:08X}")
    print(f"Size         : {size} bytes ({size // 1024} KB)")
    print(f"Words read   : {total_words}")

    with open(OUT_FILE, "wb") as f:
        for addr in range(base_addr, top_addr, 4):
            word = data.get(addr, 0xFFFFFFFF)  # fill gaps with 0xFF
            f.write(struct.pack("<I", word))

    print(f"\nSaved: {OUT_FILE}  ({size} bytes)")
    print("You can open it with Ghidra, Binwalk, or a hex editor.")

if __name__ == "__main__":
    main()
