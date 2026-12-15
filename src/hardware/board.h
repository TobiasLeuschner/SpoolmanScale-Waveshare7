#pragma once

#include <stdint.h>

// The board this firmware is built for. The PlatformIO environment chooses:
// waveshare-s3-lcd7 sets BOARD_WS_LCD7 for the Waveshare ESP32-S3-Touch-LCD-7,
// wt32-sc01-plus sets nothing and builds for the WT32-SC01 Plus.
//
// What the Waveshare board does not have, and why:
// - Speaker: GPIO35-37, the WT32's I2S pins, are the octal PSRAM there.
//   Driving them would stop the PSRAM, so sound stays off.
// - HX711: no two free pins. The NAU7802 on I2C is the load cell ADC.
// - PN532: its address 0x24 is a command address of the CH422G IO expander on
//   the same bus. A PN532 frame there switches the expander's outputs off,
//   panel supply and backlight included. Only the PN7160 (0x28) is used.
// - Backlight PWM: the backlight enable sits on the expander, on or off only.
namespace board {

#if defined(BOARD_WS_LCD7)
constexpr const char* NAME            = "Waveshare ESP32-S3-Touch-LCD-7";
constexpr bool HAS_SPEAKER            = false;
constexpr bool HAS_HX711              = false;
constexpr bool HAS_PN532              = false;
constexpr bool HAS_BACKLIGHT_PWM      = false;
#else
constexpr const char* NAME            = "WT32-SC01 Plus";
constexpr bool HAS_SPEAKER            = true;
constexpr bool HAS_HX711              = true;
constexpr bool HAS_PN532              = true;
constexpr bool HAS_BACKLIGHT_PWM      = true;
#endif

// The CH422G answers on two address blocks, its command bytes (Waveshare wiki,
// "reserved I2C addresses"); the GT911 touch chip on 0x5D, or 0x14 when its
// INT line was high at reset.
constexpr uint8_t CH422G_ADDR_LOW_FIRST  = 0x20;
constexpr uint8_t CH422G_ADDR_LOW_LAST   = 0x27;
constexpr uint8_t CH422G_ADDR_HIGH_FIRST = 0x30;
constexpr uint8_t CH422G_ADDR_HIGH_LAST  = 0x3F;
constexpr uint8_t GT911_ADDR             = 0x5D;
constexpr uint8_t GT911_ADDR_ALT         = 0x14;

// An address on I2C_EXT that belongs to the board itself. The scan does not
// probe it and no driver may take an answer there for one of its own chips.
constexpr bool i2cAddrOwnedByBoard(uint8_t addr) {
#if defined(BOARD_WS_LCD7)
  return (addr >= CH422G_ADDR_LOW_FIRST && addr <= CH422G_ADDR_LOW_LAST) ||
         (addr >= CH422G_ADDR_HIGH_FIRST && addr <= CH422G_ADDR_HIGH_LAST) ||
         addr == GT911_ADDR || addr == GT911_ADDR_ALT;
#else
  (void)addr;
  return false;
#endif
}

}  // namespace board
