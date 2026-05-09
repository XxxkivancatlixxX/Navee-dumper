# ESP32-S3 SWD Firmware Dumper

Dumps firmware from a scooter controller (or any SWD-capable MCU) using an ESP32-S3 as the debug host.

## Wiring

| ESP32-S3 Pin | Controller SWD Pad |
|--------------|--------------------|
| GPIO 4       | SWDIO              |
| GPIO 5       | SWDCLK             |
| GND          | GND                |
| —            | VCC (use scooter's own power, do NOT feed 3.3V from ESP32) |

> Keep wires short. Do not power the controller from the ESP32-S3.

## Setup

### Arduino (ESP32-S3)
1. Open `esp32s3_swd_dump.ino` in Arduino IDE
2. Board: **ESP32S3 Dev Module**
3. Upload speed: 921600
4. Flash the sketch

### Python (PC)
```bash
pip install pyserial
```
Edit `PORT` in `save_dump.py` to match your serial port (e.g. `COM3` on Windows).

## Usage

1. Flash the sketch to the ESP32-S3
2. Wire SWDIO / SWDCLK / GND to the controller board
3. Power the scooter controller (from its battery)
4. Run: `python save_dump.py`
5. Reset the ESP32-S3 — the dump starts automatically
6. Output is saved as `firmware.bin`

## Configuration

Edit these defines in the `.ino` file if needed:

| Define        | Default        | Notes                                      |
|---------------|----------------|--------------------------------------------|
| `SWDIO_PIN`   | 4              | Any GPIO on ESP32-S3                       |
| `SWDCLK_PIN`  | 5              | Any GPIO on ESP32-S3                       |
| `SWD_DELAY_US`| 2              | Increase to 5–10 if reads are unstable     |
| `FLASH_BASE`  | 0x08000000     | STM32 default — check your MCU datasheet   |
| `FLASH_SIZE`  | 256 * 1024     | Try 64K / 128K / 256K / 512K               |

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| IDCODE = 0x00000000 or 0xFFFFFFFF | No connection — check wiring |
| IDCODE read fails | Increase `SWD_DELAY_US` |
| Reads return 0x00 consistently | RDP (read protection) is active on the MCU |
| Too many errors, dump aborts | RDP Level 1/2 active — cannot bypass via SWD |
| Wrong data / garbage | Wrong `FLASH_BASE` or `FLASH_SIZE` — check MCU marking |

## Analysing the Dump

- **Ghidra** — free, supports ARM Cortex-M (STM32)
- **Binwalk** — `binwalk firmware.bin` for quick entropy/signature scan
- **STM32CubeProgrammer** — can identify the MCU if you connect via ST-Link instead
