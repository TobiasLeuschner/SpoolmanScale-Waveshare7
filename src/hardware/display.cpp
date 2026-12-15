#include "display.h"

#include "app_config.h"
#include "display_panel.h"

#include <math.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "ui/touch_feedback.h"

// Set to 1 to enable touch coordinate debug output on Serial.
#define TOUCH_DEBUG 0

static void (*touch_activity_callback)() = nullptr;

static lv_disp_draw_buf_t draw_buf;
// Lines LVGL renders and flushes in one go. It walks the object tree once per
// strip, so the stock 10 lines made a full frame 32 walks: measured while
// scrolling, a frame took 78 ms and over 60 of them were rendering, not the
// bus. 20 lines cut the time per drawn line by 30 %.
//
// The buffer lives in PSRAM, which measured within 4 % of internal RAM at this
// size and leaves the internal heap to WiFi and TLS. It is not larger because
// of the data cache: 32 kB, shared with the fonts read from flash. 19 kB fit,
// and an 80 line buffer (77 kB) rendered a quarter slower per line than this.
static constexpr uint32_t DRAW_BUF_LINES          = 20;
// Only for a device whose PSRAM does not answer, taken from the internal heap
// at boot, when there is plenty of it.
static constexpr uint32_t DRAW_BUF_FALLBACK_LINES = 10;
static char draw_buf_info[16] = "";

const char* displayDrawBufInfo() { return draw_buf_info; }

// RGB565 gamma lookup. Two small tables (5-bit R/B, 6-bit G) keep the
// per-pixel cost to two array reads and some shifting.
static uint8_t  ui_lut5[32];
static uint8_t  ui_lut6[64];
static uint16_t ui_gain = 100;      // 100 == identity, transform skipped

uint16_t displayGetUiGain() { return ui_gain; }

void displaySetUiGain(uint16_t gamma_x100) {
  if (gamma_x100 < 100) gamma_x100 = 100;
  if (gamma_x100 > 300) gamma_x100 = 300;
  ui_gain = gamma_x100;
  if (ui_gain > 100) {
    const float inv = 100.0f / (float)ui_gain;   // exponent 1/gamma
    for (int i = 0; i < 32; i++)
      ui_lut5[i] = (uint8_t)lroundf(powf((float)i / 31.0f, inv) * 31.0f);
    for (int i = 0; i < 64; i++)
      ui_lut6[i] = (uint8_t)lroundf(powf((float)i / 63.0f, inv) * 63.0f);
  }
  // Only invalidated areas get re-flushed, so force a full repaint. Guarded
  // because this is also called from loadPrefs(), before lv_init() has run.
  if (lv_disp_get_default()) lv_obj_invalidate(lv_scr_act());
}

// Flush timing since the last displayFlushStatsTake(). Written by lvgl_flush()
// and read by the performance line in the log, both on the loop task.
static DisplayFlushStats flush_stats = {0, 0, 0};

DisplayFlushStats displayFlushStatsTake() {
  const DisplayFlushStats taken = flush_stats;
  flush_stats = {0, 0, 0};
  return taken;
}

// While displayCaptureFrame() runs, every strip also goes to this sink, row
// by row. The panel cannot be read back (no RD line), so the flush is the
// only place a finished frame passes through.
struct CaptureState {
  DisplayRowSink sink;
  void*          ctx;
  int            next_row;   // rows must arrive whole and in order
  bool           ok;
};
static CaptureState* capture = nullptr;

// The first render column of a screen column, and row of a screen row.
static int renderStartX(int v) {
  return (v * DISPLAY_SCALE_X_NUM + DISPLAY_SCALE_X_DEN - 1) / DISPLAY_SCALE_X_DEN;
}

static int renderStartY(int v) {
  return (v * DISPLAY_SCALE_Y_NUM + DISPLAY_SCALE_Y_DEN - 1) / DISPLAY_SCALE_Y_DEN;
}

// A render row as a screen row: every screen column takes its first render
// column. The picture is the screen's size whatever LVGL renders, so the
// screenshot on the Logs page stays one format on every board.
static const uint16_t* captureRow(const uint16_t* render_row) {
  if (DISPLAY_RENDER_W_PX == DISPLAY_W_PX) return render_row;
  static uint16_t row[DISPLAY_W_PX];
  for (int x = 0; x < DISPLAY_W_PX; x++) row[x] = render_row[renderStartX(x)];
  return row;
}

static void captureStrip(const lv_area_t *area, const lv_color_t *color_p, uint32_t w) {
  if (!capture->ok) return;
  if (area->x1 != 0 || (int)w != DISPLAY_RENDER_W_PX || area->y1 != capture->next_row) {
    capture->ok = false;
    return;
  }
  for (int32_t y = area->y1; y <= area->y2 && capture->ok; y++) {
    const int screen_y = (int)y * DISPLAY_SCALE_Y_DEN / DISPLAY_SCALE_Y_NUM;
    if (renderStartY(screen_y) != (int)y) continue;   // a repeat of the row above
    const uint16_t* row = (const uint16_t*)&color_p[(y - area->y1) * w];
    capture->ok = capture->sink(captureRow(row), screen_y, capture->ctx);
  }
  capture->next_row = area->y2 + 1;
}

static void lvgl_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
  // The gamma pass counts: it is part of what a flush costs.
  const uint32_t flush_start_us = micros();
  uint32_t w = area->x2 - area->x1 + 1;
  uint32_t h = area->y2 - area->y1 + 1;
  // Before the gamma pass: the picture as the UI drew it, the same colours the
  // simulator shows, not the lift this one panel gets.
  if (capture) captureStrip(area, color_p, w);
  if (ui_gain > 100) {
    const uint32_t n = w * h;
    for (uint32_t i = 0; i < n; i++) {
      uint16_t c = color_p[i].full;
      color_p[i].full = (uint16_t)((ui_lut5[(c >> 11) & 0x1F] << 11) |
                                   (ui_lut6[(c >>  5) & 0x3F] <<  5) |
                                   (ui_lut5[ c        & 0x1F]));
    }
  }
  panelWrite(area->x1, area->y1, (int)w, (int)h, (const uint16_t*)color_p);
  const uint32_t flush_us = micros() - flush_start_us;
  if (flush_us > flush_stats.max_us) flush_stats.max_us = flush_us;
  flush_stats.sum_us += flush_us;
  flush_stats.count++;
  lv_disp_flush_ready(drv);
}

bool displayCaptureFrame(DisplayRowSink sink, void* ctx) {
  if (!sink || !lv_disp_get_default()) return false;
  CaptureState state = {sink, ctx, 0, true};
  capture = &state;
  // The whole area, so every layer in it is drawn again, lv_layer_top() too,
  // and LVGL merges whatever else was pending into the one full-width area.
  lv_obj_invalidate(lv_scr_act());
  lv_refr_now(NULL);
  capture = nullptr;
  return state.ok && state.next_row == DISPLAY_RENDER_H_PX;
}

static bool (*touch_gesture_hook)(uint8_t points) = nullptr;
static bool touch_held_by_gesture = false;

void displaySetTouchGestureHook(bool (*hook)(uint8_t points)) {
  touch_gesture_hook = hook;
}

// What the first finger had pressed loses its look, and its release becomes
// PRESS_LOST instead of a click: the way touch_feedback.cpp cancels a press
// that slid off its button. Runs inside the read, where LVGL has set the
// active input device.
static void dropPressForGesture() {
  lv_indev_t* indev = lv_indev_get_act();
  if (!indev) return;
  lv_obj_t* pressed = indev->proc.types.pointer.act_obj;
  if (pressed) lv_obj_clear_state(pressed, LV_STATE_PRESSED);
  lv_indev_wait_release(indev);
}

// The chip reports up to two points; LVGL only ever gets the first. The
// second only tells the gesture hook that two fingers are down.
static constexpr uint8_t TOUCH_POINTS_READ = 2;

static void lvgl_touch(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  int16_t xs[TOUCH_POINTS_READ], ys[TOUCH_POINTS_READ];
  const uint8_t points = panelReadTouch(xs, ys, TOUCH_POINTS_READ);
  const bool gesture = touch_gesture_hook && touch_gesture_hook(points);
  if (gesture && !touch_held_by_gesture) dropPressForGesture();
  touch_held_by_gesture = gesture;
  if (gesture) {
    data->state = LV_INDEV_STATE_REL;
    if (touch_activity_callback) touch_activity_callback();
    return;
  }
  if (points > 0) {
    const int16_t x = xs[0], y = ys[0];
    data->state = LV_INDEV_STATE_PR;
    data->point.x = x;
    data->point.y = y;
    if (touch_activity_callback) touch_activity_callback();
    #if TOUCH_DEBUG
    static unsigned long last_log = 0;
    if (millis() - last_log > 200) {
      Serial.printf("TOUCH x=%d y=%d\n", x, y);
      last_log = millis();
    }
    #endif
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

bool displayHardwareBegin(void (*touch_activity_cb)()) {
  touch_activity_callback = touch_activity_cb;

  if (!panelBegin()) {
    Serial.println("Display: panel init failed");
    return false;
  }

  lv_init();
  uint32_t buf_lines = DRAW_BUF_LINES;
  const char* buf_where = "psram";
  lv_color_t* buf = (lv_color_t*)heap_caps_malloc(
      DISPLAY_RENDER_W_PX * buf_lines * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) {
    Serial.println("Display: no PSRAM for the draw buffer, using internal RAM");
    buf_lines = DRAW_BUF_FALLBACK_LINES;
    buf_where = "int";
    buf = (lv_color_t*)heap_caps_malloc(
        DISPLAY_RENDER_W_PX * buf_lines * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  }
  if (!buf) {
    Serial.println("Display: no memory for the draw buffer");
    return false;
  }
  const uint32_t buf_px = DISPLAY_RENDER_W_PX * buf_lines;
  snprintf(draw_buf_info, sizeof(draw_buf_info), "%s/%u", buf_where, (unsigned)buf_lines);
  lv_disp_draw_buf_init(&draw_buf, buf, NULL, buf_px);
  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = DISPLAY_RENDER_W_PX;
  disp_drv.ver_res = DISPLAY_RENDER_H_PX;
  // LVGL's own theme sizes its paddings from the DPI: scaled with the rest.
  disp_drv.dpi = LV_DPI_DEF * DISPLAY_SCALE_Y_NUM / DISPLAY_SCALE_Y_DEN;
  disp_drv.flush_cb = lvgl_flush;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = lvgl_touch;
  indev_drv.feedback_cb = touchFeedback;
  lv_indev_drv_register(&indev_drv);

  return true;
}

void displaySetBrightness(uint8_t brightness) { panelSetBrightness(brightness); }
void displayBacklightOff() { panelBacklightOff(); }
void displayBacklightOn(uint8_t brightness) { panelBacklightOn(brightness); }
void displayPanelSleep() { panelSleep(); }
void displayPrepareDeepSleep() { panelPrepareDeepSleep(); }
