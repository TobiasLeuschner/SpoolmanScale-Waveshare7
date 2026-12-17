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
// The PN532 works: it sits on the sensor bus (GPIO43/44), away from the
// CH422G, whose command address 0x24 is the PN532's (pins.h).
// - Backlight PWM: the backlight enable sits on the expander, on or off only.
//   Levels between are made in the picture (display_ws7.cpp).
namespace board {

#if defined(BOARD_WS_LCD7)
constexpr const char* NAME            = "Waveshare ESP32-S3-Touch-LCD-7";
constexpr bool HAS_SPEAKER            = false;
constexpr bool HAS_HX711              = false;
constexpr bool HAS_PN532              = true;
constexpr bool HAS_BACKLIGHT_PWM      = false;
#else
constexpr const char* NAME            = "WT32-SC01 Plus";
constexpr bool HAS_SPEAKER            = true;
constexpr bool HAS_HX711              = true;
constexpr bool HAS_PN532              = true;
constexpr bool HAS_BACKLIGHT_PWM      = true;
#endif

// The GT911 touch chip on the board bus: 0x5D, or 0x14 when its INT line was
// high at reset.
constexpr uint8_t GT911_ADDR             = 0x5D;
constexpr uint8_t GT911_ADDR_ALT         = 0x14;

// An address on I2C_EXT that belongs to the board itself. The scan does not
// probe it and no driver may take an answer there for one of its own chips.
// None on either board: the Waveshare's CH422G and GT911 have a bus of their
// own (pins.h), so every address on I2C_EXT is a sensor's.
constexpr bool i2cAddrOwnedByBoard(uint8_t addr) {
  (void)addr;
  return false;
}

}  // namespace board
