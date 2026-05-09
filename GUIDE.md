# Full Step-by-Step Guide

Dumps firmware from a scooter controller (or any SWD-capable MCU) using an ESP32-S3 as the debug host.

---

## What you need

- ESP32-S3 dev board
- 3x dupont jumper wires
- Your scooter powered on from its own battery
- PC with Arduino IDE and Python installed

---

## Step 1 — Identify your MCU

Open the scooter controller enclosure and find the main chip on the PCB.
Read the text printed on top of it. Common ones:

| Chip | Flash size |
|------|------------|
| STM32F103C6 | 32KB |
| STM32F103C8 | 64KB |
| STM32F103CB | 128KB |
| STM32F103RC | 256KB |
| GD32F103C8  | 64KB  |
| STM32F030C8 | 64KB  |
| STM32G071   | 128KB |

If you can't read the markings, take a photo and look it up.

---

## Step 2 — Find the SWD pads on the controller board

Look for a 4-pin header or unpopulated holes near the MCU labeled:
`SWDIO` `SWDCLK` `GND` `3.3V`

Sometimes labeled `DIO` `CLK` `G` `V`, or hidden under a sticker.

---

## Step 3 — Wire it up (3 cables only)

| Cable | ESP32-S3 pin | Controller SWD pad |
|-------|--------------|--------------------|
| 1     | GPIO 4       | SWDIO              |
| 2     | GPIO 5       | SWDCLK             |
| 3     | GND          | GND                |

```
ESP32-S3                Controller PCB
---------               --------------
GPIO 4   ------------>  SWDIO
GPIO 5   ------------>  SWDCLK
GND      ------------>  GND
```

> Do NOT connect 3.3V from the ESP32 — let the scooter power its own board from the battery.
> Keep wires short to avoid noise and read errors.

---

## Step 4 — Update the code for your MCU

Open `esp32s3_swd_dump.ino` and set the correct flash size:

```cpp
#define FLASH_BASE   0x08000000UL  // same for all STM32/GD32, do not change
#define FLASH_SIZE   (128 * 1024)  // change this to match your chip
```

---

## Step 5 — Install the library

In Arduino IDE: `Sketch → Include Library → Manage Libraries`
Search **Adafruit NeoPixel** and click Install.

---

## Step 6 — Flash the ESP32-S3

1. Open `esp32s3_swd_dump.ino` in Arduino IDE
2. Board: `Tools → Board → esp32 → ESP32S3 Dev Module`
3. Port: `Tools → Port → COMx`
4. Click Upload

---

## Step 7 — Run the dump

1. Connect the 3 wires between ESP32-S3 and the controller SWD pads
2. Power the scooter on
3. Open a terminal in this folder and run:
   ```
   python save_dump.py
   ```
4. Edit `PORT` in `save_dump.py` to match your ESP32-S3 serial port (e.g. `COM3`)
5. Reset the ESP32-S3 (press the reset button)
6. Watch the blue LED blink as data streams in
7. `firmware.bin` is saved automatically when the dump finishes

---

## LED status

| Color | Meaning |
|-------|---------|
| Blue blink | Info line or data passing through |
| Solid green | Dump finished successfully |
| Solid red | Error (bad wiring, read failure, or RDP active) |

---

## Configuration

| Define | Default | Notes |
|--------|---------|-------|
| `SWDIO_PIN` | 4 | Any GPIO on ESP32-S3 |
| `SWDCLK_PIN` | 5 | Any GPIO on ESP32-S3 |
| `SWD_DELAY_US` | 2 | Increase to 5–10 if reads are unstable |
| `FLASH_BASE` | 0x08000000 | Same for all STM32/GD32 |
| `FLASH_SIZE` | 256 * 1024 | Match to your chip |
| `LED_PIN` | 48 | Onboard WS2812 on most ESP32-S3 boards |
| `LED_BRIGHTNESS` | 30 | 0–255 |

---

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| IDCODE = 0x00000000 or 0xFFFFFFFF | No connection — check wiring |
| IDCODE read fails | Increase `SWD_DELAY_US` to 5 or 10 |
| Reads return 0x00 consistently | RDP (read protection) is active on the MCU |
| Too many errors, dump aborts | RDP Level 1/2 active — cannot bypass via SWD |
| Wrong data / garbage output | Wrong `FLASH_SIZE` — check MCU marking |
| LED stays red after init | SWD init failed — check wiring and scooter power |

---

## Analysing the dump

- **Ghidra** — free, supports ARM Cortex-M (STM32/GD32)
- **Binwalk** — `binwalk firmware.bin` for quick entropy/signature scan
- **STM32CubeProgrammer** — can identify the MCU if you have an ST-Link
