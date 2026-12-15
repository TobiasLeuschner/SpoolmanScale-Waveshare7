#pragma once

#include <stdint.h>

// The panel and touch chip of the board this build is for. display.cpp holds
// what every board shares (LVGL, the gamma lift, frame capture, the gesture
// hook) and reaches the hardware only through these. One file implements them
// per board: display_wt32.cpp for the WT32-SC01 Plus, display_ws7.cpp for the
// Waveshare ESP32-S3-Touch-LCD-7. Every coordinate here is in LVGL's render
// space, DISPLAY_RENDER_W_PX x DISPLAY_RENDER_H_PX, whatever the panel's own
// size.

// Panel, touch and backlight up, the screen black, the backlight at full.
bool panelBegin();

// One strip LVGL has rendered: w x h RGB565 pixels at (x, y).
void panelWrite(int x, int y, int w, int h, const uint16_t* px);

// Fingers down right now, up to max_points, and where the first ones are.
uint8_t panelReadTouch(int16_t* xs, int16_t* ys, uint8_t max_points);

void panelSetBrightness(uint8_t brightness);
void panelBacklightOff();
void panelBacklightOn(uint8_t brightness);
void panelSleep();
void panelPrepareDeepSleep();
