#include "board_io.h"

#if defined(BOARD_WS_LCD7)

#include <Arduino.h>
#include <Wire.h>

#include "app/app_state.h"
#include "hardware/sd_logger.h"
#include "pins.h"

// CH422G (WCH datasheet): no register addresses, every command is an I2C
// address of its own. 0x24 sets the system parameters, 0x38 writes IO0-IO7.
static constexpr uint8_t CH422G_CMD_SYSTEM   = 0x24;
static constexpr uint8_t CH422G_CMD_IO_WRITE = 0x38;
// System parameter IO_OE: IO0-IO7 are push-pull outputs.
static constexpr uint8_t CH422G_SYS_IO_OUTPUT = 0x01;

static constexpr uint32_t I2C_BOARD_HZ = 100000;

// The state at boot: touch and panel out of reset and powered, SD selected,
// USB (not CAN) on GPIO19/20, backlight still off until the panel shows black.
static constexpr uint8_t EXIO_BOOT =
    (1u << hw_pins::EXIO_TOUCH_RST) | (1u << hw_pins::EXIO_LCD_RST) |
    (1u << hw_pins::EXIO_LCD_VDD_EN);

static uint8_t s_out = EXIO_BOOT;
static bool s_ready = false;

TwoWire& boardI2c() { return Wire; }

static bool ch422gSend(uint8_t cmd, uint8_t value) {
  Wire.beginTransmission(cmd);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool boardBegin() {
  if (s_ready) return true;
  if (!Wire.begin(hw_pins::I2C_BOARD_SDA, hw_pins::I2C_BOARD_SCL, I2C_BOARD_HZ)) {
    Serial.println("Board: board I2C did not start, no IO expander, no panel");
    return false;
  }
  if (!ch422gSend(CH422G_CMD_SYSTEM, CH422G_SYS_IO_OUTPUT) ||
      !ch422gSend(CH422G_CMD_IO_WRITE, s_out)) {
    Serial.println("Board: CH422G IO expander does not answer, panel and SD stay off");
    return false;
  }
  s_ready = true;
  Serial.println("Board: Waveshare ESP32-S3-Touch-LCD-7, CH422G ready");
  return true;
}

bool boardExpanderWrite(uint8_t exio, bool high) {
  if (!s_ready) return false;
  const uint8_t want = high ? (uint8_t)(s_out | (1u << exio))
                            : (uint8_t)(s_out & ~(1u << exio));
  if (want == s_out) return true;
  if (!ch422gSend(CH422G_CMD_IO_WRITE, want)) {
    logSDf("Board: CH422G did not take EXIO%u = %u", (unsigned)exio, high ? 1u : 0u);
    return false;
  }
  s_out = want;
  return true;
}

#else

bool boardBegin() { return true; }
bool boardExpanderWrite(uint8_t, bool) { return false; }
TwoWire& boardI2c() { return Wire; }

#endif  // BOARD_WS_LCD7
