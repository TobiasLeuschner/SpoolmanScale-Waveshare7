#pragma once

#include <stdint.h>

// What a board needs before anything else touches its pins. On the Waveshare
// ESP32-S3-Touch-LCD-7 that is I2C_EXT and the CH422G expander behind it,
// which holds the SD card's CS, the panel's supply and reset, the backlight and
// the touch reset. Called once in appSetup(), before initSD(). Nothing to do
// on the WT32-SC01 Plus.
bool boardBegin();

// One CH422G output (hw_pins::EXIO_*) high or low. Writes only on a change.
// Loop task only, like everything else on I2C_EXT. False when the expander
// did not take it, or on a board without one.
bool boardExpanderWrite(uint8_t exio, bool high);
