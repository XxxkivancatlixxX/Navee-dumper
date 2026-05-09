// esp32s3_swd_dump.ino
// SWD Firmware Dumper for ESP32-S3
// Dumps target flash over UART as hex, save with save_dump.py
// Onboard RGB LED (GPIO 48, WS2812) blinks blue on every info/data line

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

// --- Onboard RGB LED ---
#define LED_PIN        48   // GPIO 48 on most ESP32-S3 dev boards
#define LED_COUNT      1
#define LED_BRIGHTNESS 30   // 0-255, keep low

Adafruit_NeoPixel rgb(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

void led_blue()  { rgb.setPixelColor(0, rgb.Color(0, 0, 255)); rgb.show(); }
void led_red()   { rgb.setPixelColor(0, rgb.Color(255, 0, 0)); rgb.show(); }
void led_green() { rgb.setPixelColor(0, rgb.Color(0, 255, 0)); rgb.show(); }
void led_off()   { rgb.setPixelColor(0, rgb.Color(0, 0, 0));   rgb.show(); }

void led_blink_blue() {
  led_blue();
  delay(25);
  led_off();
}

// --- Pin config ---
#define SWDIO_PIN  4
#define SWDCLK_PIN 5

// --- SWD timing ---
#define SWD_DELAY_US 2  // Increase to 5 or 10 if reads are unstable

// --- Target config ---
// Adjust FLASH_BASE and FLASH_SIZE for your specific MCU
// Common STM32 flash sizes: 64K, 128K, 256K, 512K
#define FLASH_BASE   0x08000000UL
#define FLASH_SIZE   (256 * 1024)  // 256KB default — adjust as needed
#define DUMP_CHUNK   4             // bytes per read (word-aligned, do not change)

// DP register addresses
#define DP_IDCODE    0x00
#define DP_ABORT     0x00
#define DP_CTRL_STAT 0x04
#define DP_SELECT    0x08
#define DP_RDBUFF    0x0C

// MEM-AP register addresses
#define AP_CSW  0x00
#define AP_TAR  0x04
#define AP_DRW  0x0C

// SWD ACK values
#define SWD_ACK_OK    0x1
#define SWD_ACK_WAIT  0x2
#define SWD_ACK_FAULT 0x4

// -------------------------------------------------------
// Low-level SWD bit-bang
// -------------------------------------------------------

inline void swd_clk_pulse() {
  digitalWrite(SWDCLK_PIN, LOW);
  delayMicroseconds(SWD_DELAY_US);
  digitalWrite(SWDCLK_PIN, HIGH);
  delayMicroseconds(SWD_DELAY_US);
}

void swd_write_bit(uint8_t bit) {
  pinMode(SWDIO_PIN, OUTPUT);
  digitalWrite(SWDIO_PIN, bit & 1);
  swd_clk_pulse();
}

uint8_t swd_read_bit() {
  pinMode(SWDIO_PIN, INPUT);
  digitalWrite(SWDCLK_PIN, LOW);
  delayMicroseconds(SWD_DELAY_US);
  uint8_t bit = digitalRead(SWDIO_PIN);
  digitalWrite(SWDCLK_PIN, HIGH);
  delayMicroseconds(SWD_DELAY_US);
  return bit;
}

void swd_write_bits(uint32_t data, int count) {
  pinMode(SWDIO_PIN, OUTPUT);
  for (int i = 0; i < count; i++) {
    digitalWrite(SWDIO_PIN, (data >> i) & 1);
    swd_clk_pulse();
  }
}

uint32_t swd_read_bits(int count) {
  uint32_t data = 0;
  pinMode(SWDIO_PIN, INPUT);
  for (int i = 0; i < count; i++) {
    digitalWrite(SWDCLK_PIN, LOW);
    delayMicroseconds(SWD_DELAY_US);
    if (digitalRead(SWDIO_PIN)) data |= (1u << i);
    digitalWrite(SWDCLK_PIN, HIGH);
    delayMicroseconds(SWD_DELAY_US);
  }
  return data;
}

// -------------------------------------------------------
// SWD line reset + JTAG-to-SWD switch sequence
// -------------------------------------------------------

void swd_line_reset() {
  pinMode(SWDIO_PIN, OUTPUT);
  for (int i = 0; i < 56; i++) {
    digitalWrite(SWDIO_PIN, HIGH);
    swd_clk_pulse();
  }
}

void swd_jtag_to_swd() {
  swd_line_reset();
  swd_write_bits(0x9EE7, 16); // JTAG-to-SWD magic sequence
  swd_line_reset();
  swd_write_bits(0x00, 2);    // 2 idle clocks
}

// -------------------------------------------------------
// SWD packet transfer
// -------------------------------------------------------

uint8_t swd_transfer(uint8_t APnDP, uint8_t RnW, uint8_t addr, uint32_t *data) {
  uint8_t req = 0x81;
  req |= (APnDP & 1) << 1;
  req |= (RnW   & 1) << 2;
  req |= (addr  & 0x3) << 3;

  uint8_t parity = __builtin_popcount((APnDP & 1) | ((RnW & 1) << 1) | ((addr & 3) << 2)) & 1;
  req |= parity << 5;

  pinMode(SWDIO_PIN, OUTPUT);
  swd_write_bits(req, 8);

  swd_read_bit(); // turnaround

  uint8_t ack = swd_read_bits(3);

  if (ack == SWD_ACK_OK) {
    if (RnW) {
      *data = swd_read_bits(32);
      swd_read_bit(); // parity
      pinMode(SWDIO_PIN, OUTPUT);
      swd_write_bit(0);
    } else {
      pinMode(SWDIO_PIN, OUTPUT);
      uint8_t wp = __builtin_popcount(*data) & 1;
      swd_write_bits(*data, 32);
      swd_write_bit(wp);
    }
  } else {
    pinMode(SWDIO_PIN, OUTPUT);
    swd_write_bit(0);
  }

  swd_write_bit(0); // idle
  return ack;
}

// -------------------------------------------------------
// DP / AP helpers
// -------------------------------------------------------

bool dp_write(uint8_t reg, uint32_t val) {
  uint32_t d = val;
  return swd_transfer(0, 0, (reg >> 2) & 3, &d) == SWD_ACK_OK;
}

bool dp_read(uint8_t reg, uint32_t *val) {
  return swd_transfer(0, 1, (reg >> 2) & 3, val) == SWD_ACK_OK;
}

bool ap_write(uint8_t reg, uint32_t val) {
  uint32_t d = val;
  return swd_transfer(1, 0, (reg >> 2) & 3, &d) == SWD_ACK_OK;
}

// -------------------------------------------------------
// MEM-AP: read a 32-bit word from target address
// -------------------------------------------------------

bool mem_read32(uint32_t addr, uint32_t *val) {
  if (!ap_write(AP_TAR, addr)) return false;
  uint32_t dummy = 0;
  swd_transfer(1, 1, (AP_DRW >> 2) & 3, &dummy);
  return dp_read(DP_RDBUFF, val);
}

// -------------------------------------------------------
// SWD initialisation
// -------------------------------------------------------

bool swd_init() {
  pinMode(SWDCLK_PIN, OUTPUT);
  pinMode(SWDIO_PIN, OUTPUT);
  digitalWrite(SWDCLK_PIN, HIGH);
  digitalWrite(SWDIO_PIN, HIGH);

  swd_jtag_to_swd();

  uint32_t idcode = 0;
  if (!dp_read(DP_IDCODE, &idcode)) {
    Serial.println("[ERR] Failed to read IDCODE — check wiring");
    led_red();
    return false;
  }

  Serial.printf("[INFO] IDCODE: 0x%08X\n", idcode);
  led_blink_blue();

  if (idcode == 0x00000000 || idcode == 0xFFFFFFFF) {
    Serial.println("[ERR] IDCODE invalid — no target detected");
    led_red();
    return false;
  }

  uint32_t ctrl = 0x50000000;
  if (!dp_write(DP_CTRL_STAT, ctrl)) return false;

  uint32_t stat = 0;
  for (int i = 0; i < 100; i++) {
    dp_read(DP_CTRL_STAT, &stat);
    if ((stat & 0xF0000000) == 0xF0000000) break;
    delay(10);
  }
  Serial.printf("[INFO] CTRL/STAT: 0x%08X\n", stat);
  led_blink_blue();

  if (!dp_write(DP_SELECT, 0x00000000)) return false;

  uint32_t csw = 0x23000052;
  if (!ap_write(AP_CSW, csw)) return false;

  return true;
}

// -------------------------------------------------------
// Main dump routine
// -------------------------------------------------------

void dump_flash() {
  Serial.println("[INFO] Starting flash dump...");
  led_blink_blue();

  Serial.printf("[INFO] Base: 0x%08X  Size: %u bytes\n", FLASH_BASE, FLASH_SIZE);
  led_blink_blue();

  Serial.println("[DUMP_START]");
  led_blink_blue();

  uint32_t errors = 0;

  for (uint32_t offset = 0; offset < FLASH_SIZE; offset += DUMP_CHUNK) {
    uint32_t addr = FLASH_BASE + offset;
    uint32_t val  = 0;

    if (!mem_read32(addr, &val)) {
      Serial.printf("[ERR] Read failed at 0x%08X\n", addr);
      led_red();
      errors++;
      if (errors > 16) {
        Serial.println("[ERR] Too many errors — aborting. RDP may be active.");
        led_red();
        break;
      }
      swd_init();
      continue;
    }

    // Output: ADDR:VALUE
    Serial.printf("%08X:%08X\n", addr, val);

    // Blink blue on every word — also blink on progress lines (every 4KB)
    if ((offset & 0xFFF) == 0) {
      Serial.printf("[PROGRESS] %u / %u bytes\n", offset, FLASH_SIZE);
      led_blink_blue();
    }
  }

  Serial.println("[DUMP_END]");
  Serial.printf("[INFO] Done. Errors: %u\n", errors);

  if (errors == 0) {
    led_green(); // solid green = success
  } else {
    led_red();   // solid red = finished with errors
  }
}

// -------------------------------------------------------
// Arduino entry points
// -------------------------------------------------------

void setup() {
  Serial.begin(921600);
  while (!Serial) delay(10);

  // Init RGB LED
  rgb.begin();
  rgb.setBrightness(LED_BRIGHTNESS);
  led_off();

  Serial.println("\n[INFO] ESP32-S3 SWD Firmware Dumper");
  led_blink_blue();

  Serial.println("[INFO] Initializing SWD...");
  led_blink_blue();

  if (!swd_init()) {
    Serial.println("[ERR] SWD init failed. Check wiring and target power.");
    led_red();
    return;
  }

  Serial.println("[INFO] SWD init OK");
  led_blink_blue();

  dump_flash();
}

void loop() {
  // Dump is one-shot — nothing to do here
}
