#pragma once

#include <stdint.h>
#include <Wire.h>

// What a board needs before anything else touches its pins. On the Waveshare
// ESP32-S3-Touch-LCD-7 that is the board bus and the CH422G expander on it,
// which holds the SD card's CS, the panel's supply and reset, the backlight and
// the touch reset. Called once in appSetup(), before initSD(). Nothing to do
// on the WT32-SC01 Plus.
bool boardBegin();

// One CH422G output (hw_pins::EXIO_*) high or low. Writes only on a change.
// Loop task only, like everything else on I2C. False when the expander
// did not take it, or on a board without one.
bool boardExpanderWrite(uint8_t exio, bool high);

// The board's own I2C bus on the Waveshare (hw_pins::I2C_BOARD_*): the CH422G
// and the GT911 touch chip. Controller 0, the sensors' I2C_EXT is controller 1.
// Not used on the WT32-SC01 Plus.
TwoWire& boardI2c();
