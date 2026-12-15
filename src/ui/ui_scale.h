#pragma once

// Layout pixels and render pixels. Every screen is laid out in 480x320 layout
// pixels; LVGL renders DISPLAY_RENDER_W_PX x DISPLAY_RENDER_H_PX (display.h).
// On the WT32-SC01 Plus the two are the same and all of this does nothing.
// On the Waveshare ESP32-S3-Touch-LCD-7, ui_scale_shim.h applies these to
// every call into LVGL by itself; a draw callback, which paints into render
// pixels, applies them by hand.

#include <lvgl.h>

#include "hardware/display.h"

#if defined(BOARD_WS_LCD7)

LV_FONT_DECLARE(lv_font_montserrat_ext_38)
LV_FONT_DECLARE(lv_font_montserrat_ext_42)
LV_FONT_DECLARE(lv_font_montserrat_ext_44)
LV_FONT_DECLARE(lv_font_montserrat_ext_48)

// A layout length in render pixels, across (X), down (Y), or one that has no
// direction, a radius or a border (uiPx, scaled as down, like the fonts).
// LVGL's special values (LV_SIZE_CONTENT, LV_PCT(), LV_RADIUS_CIRCLE,
// LV_COORD_MAX and beyond) pass unchanged.
static inline lv_coord_t uiScale(lv_coord_t v, int num, int den) {
  if (!LV_COORD_IS_PX(v) || v >= LV_COORD_MAX || v <= -LV_COORD_MAX) return v;
  return (lv_coord_t)((int32_t)v * num / den);
}

// A length LVGL measured, back in layout pixels, rounded to the nearest.
static inline lv_coord_t uiUnscale(lv_coord_t v, int num, int den) {
  const int32_t n = (int32_t)v * den;
  const int32_t half = num / 2;
  return (lv_coord_t)(n >= 0 ? (n + half) / num : (n - half) / num);
}

static inline lv_coord_t uiPxX(lv_coord_t v) { return uiScale(v, DISPLAY_SCALE_X_NUM, DISPLAY_SCALE_X_DEN); }
static inline lv_coord_t uiPxY(lv_coord_t v) { return uiScale(v, DISPLAY_SCALE_Y_NUM, DISPLAY_SCALE_Y_DEN); }
static inline lv_coord_t uiPx(lv_coord_t v)  { return uiPxY(v); }
static inline lv_coord_t uiUnPxX(lv_coord_t v) { return uiUnscale(v, DISPLAY_SCALE_X_NUM, DISPLAY_SCALE_X_DEN); }
static inline lv_coord_t uiUnPxY(lv_coord_t v) { return uiUnscale(v, DISPLAY_SCALE_Y_NUM, DISPLAY_SCALE_Y_DEN); }
static inline lv_coord_t uiUnPx(lv_coord_t v)  { return uiUnPxY(v); }

// The font a layout font is rendered in: the largest of the set at or below
// 3/2 its size, so a text never outgrows the box its layout gave it.
struct UiFontPair {
  const lv_font_t* layout;
  const lv_font_t* render;
};

static inline const UiFontPair* uiFontPairs(size_t* count) {
  static const UiFontPair pairs[] = {
    {&lv_font_montserrat_ext_8,  &lv_font_montserrat_ext_12},
    {&lv_font_montserrat_ext_10, &lv_font_montserrat_ext_14},
    {&lv_font_montserrat_ext_12, &lv_font_montserrat_ext_18},
    {&lv_font_montserrat_ext_14, &lv_font_montserrat_ext_20},
    {&lv_font_montserrat_ext_16, &lv_font_montserrat_ext_24},
    {&lv_font_montserrat_ext_18, &lv_font_montserrat_ext_26},
    {&lv_font_montserrat_ext_20, &lv_font_montserrat_ext_30},
    {&lv_font_montserrat_ext_22, &lv_font_montserrat_ext_32},
    {&lv_font_montserrat_ext_24, &lv_font_montserrat_ext_36},
    {&lv_font_montserrat_ext_26, &lv_font_montserrat_ext_38},
    {&lv_font_montserrat_ext_28, &lv_font_montserrat_ext_42},
    {&lv_font_montserrat_ext_30, &lv_font_montserrat_ext_44},
    {&lv_font_montserrat_ext_32, &lv_font_montserrat_ext_48},
    {&lv_font_montserrat_ext_34, &lv_font_montserrat_ext_48},
    {&lv_font_montserrat_ext_36, &lv_font_montserrat_ext_48},
  };
  *count = sizeof(pairs) / sizeof(pairs[0]);
  return pairs;
}

static inline const lv_font_t* uiFont(const lv_font_t* font) {
  size_t n = 0;
  const UiFontPair* pairs = uiFontPairs(&n);
  for (size_t i = 0; i < n; i++) {
    if (pairs[i].layout == font) return pairs[i].render;
  }
  return font;
}

// The layout font a rendered one stands for, so that a text measured with it
// comes out in layout pixels.
static inline const lv_font_t* uiFontLayout(const lv_font_t* font) {
  size_t n = 0;
  const UiFontPair* pairs = uiFontPairs(&n);
  for (size_t i = 0; i < n; i++) {
    if (pairs[i].render == font) return pairs[i].layout;
  }
  return font;
}

#else

static inline lv_coord_t uiPx(lv_coord_t v) { return v; }
static inline lv_coord_t uiPxX(lv_coord_t v) { return v; }
static inline lv_coord_t uiPxY(lv_coord_t v) { return v; }
static inline lv_coord_t uiUnPx(lv_coord_t v) { return v; }
static inline lv_coord_t uiUnPxX(lv_coord_t v) { return v; }
static inline lv_coord_t uiUnPxY(lv_coord_t v) { return v; }
static inline const lv_font_t* uiFont(const lv_font_t* font) { return font; }
static inline const lv_font_t* uiFontLayout(const lv_font_t* font) { return font; }

#endif  // BOARD_WS_LCD7

// An area in layout pixels as the render pixels it covers, and back.
static inline lv_area_t uiAreaPx(const lv_area_t& a) {
  return { uiPxX(a.x1), uiPxY(a.y1), (lv_coord_t)(uiPxX(a.x2 + 1) - 1), (lv_coord_t)(uiPxY(a.y2 + 1) - 1) };
}

static inline lv_area_t uiAreaUnPx(const lv_area_t& a) {
  return { uiUnPxX(a.x1), uiUnPxY(a.y1), (lv_coord_t)(uiUnPxX(a.x2 + 1) - 1), (lv_coord_t)(uiUnPxY(a.y2 + 1) - 1) };
}
