// The Waveshare ESP32-S3-Touch-LCD-7: an 800x480 RGB panel (ST7262) on
// esp_lcd, a GT911 touch chip and a CH422G expander for reset and backlight,
// both on the board's own I2C bus (boardI2c()).
//
// LVGL renders the whole 800x480 panel here (DISPLAY_RENDER_W_PX), the
// 480x320 layouts of the WT32-SC01 Plus at 5/3 across and 3/2 down, with
// fonts of 3/2 the size (src/ui/ui_scale_shim.h).
#if defined(BOARD_WS_LCD7)

#include "display_panel.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_sleep.h>
#include <lvgl.h>
#include <math.h>
#include <string.h>

#include "app/app_state.h"
#include "board.h"
#include "board_io.h"
#include "display.h"
#include "pins.h"
#include "sd_logger.h"

static constexpr int PANEL_W_PX = 800;
static constexpr int PANEL_H_PX = 480;
static constexpr int IMAGE_X_PX = (PANEL_W_PX - DISPLAY_RENDER_W_PX) / 2;   // 0
static_assert(DISPLAY_RENDER_H_PX == PANEL_H_PX, "the render height is not the panel's");
static_assert(DISPLAY_RENDER_W_PX <= PANEL_W_PX, "the render width is wider than the panel");

// Timing of the panel, as in Waveshare's ESP32_Display_Panel board file for
// this board. 16 MHz gives about 39 frames a second. A higher clock takes more
// of the PSRAM's bandwidth, which WiFi needs too.
static constexpr uint32_t LCD_PCLK_HZ      = 16000000;
static constexpr uint32_t LCD_HSYNC_PULSE  = 4;
static constexpr uint32_t LCD_HSYNC_BACK   = 8;
static constexpr uint32_t LCD_HSYNC_FRONT  = 8;
static constexpr uint32_t LCD_VSYNC_PULSE  = 4;
static constexpr uint32_t LCD_VSYNC_BACK   = 8;
static constexpr uint32_t LCD_VSYNC_FRONT  = 8;
static constexpr uint32_t LCD_DATA_BITS    = 16;
// Two bounce buffers of 6 lines in internal RAM (2 x 9.6 kB). Without them the
// LCD DMA reads the frame buffer straight from PSRAM, and while WiFi is busy
// the picture tears and drifts sideways, the complaint every review of this
// board has. They were 10 lines: that left 57 kB of internal heap at idle, and
// the Bluetooth stack does not start below 60 (ble_service.cpp), so no scan
// and no print ever ran. Fewer lines leave the refill less time, 0.3 ms here.
// The panel's height has to be a multiple of it.
static constexpr uint32_t LCD_BOUNCE_LINES = 6;
static_assert(PANEL_H_PX % LCD_BOUNCE_LINES == 0, "the frame is not a whole number of bounce buffers");
static constexpr uint32_t LCD_DMA_BURST_BYTES = 64;

// Panel reset (EXIO3) low this long, then this long before the first frame.
static constexpr uint32_t LCD_RESET_LOW_MS  = 10;
static constexpr uint32_t LCD_RESET_WAIT_MS = 20;

static esp_lcd_panel_handle_t s_panel = nullptr;
static uint16_t* s_fb = nullptr;

// ------------------------------------------------------------------ GT911

static constexpr uint16_t GT911_REG_STATUS = 0x814E;   // bit 7 ready, bits 0-3 points
static constexpr uint16_t GT911_REG_POINTS = 0x814F;   // 8 bytes per point
// Bits 0-1: INT on a rising edge, a falling edge, low while or high while
// there is something to fetch.
static constexpr uint16_t GT911_REG_MODULE_SWITCH1 = 0x804D;
static constexpr uint8_t  GT911_INT_MODE_MASK = 0x03;
static constexpr uint8_t  GT911_STATUS_READY = 0x80;
static constexpr uint8_t  GT911_STATUS_COUNT = 0x0F;
static constexpr uint8_t  GT911_POINT_BYTES  = 8;
static constexpr uint8_t  GT911_POINTS_MAX   = 2;      // all LVGL and the gesture hook use
// INT low through the reset selects 0x5D (GT911 datasheet, power-on timing).
static constexpr uint32_t GT911_RESET_LOW_MS   = 10;
static constexpr uint32_t GT911_ADDR_LATCH_MS  = 5;
static constexpr uint32_t GT911_READY_MS       = 50;
// A finger on the glass is reported every few milliseconds. The chip holds a
// report until it is acknowledged, so after a pass that blocked the loop the
// last one can be of a finger long gone, with no lift after it. Such a touch
// would stay down for good and keep the display from ever dimming.
static constexpr uint32_t GT911_TOUCH_STALE_MS = 300;

static uint8_t s_gt_addr = 0;
static uint8_t s_gt_points = 0;
static uint32_t s_gt_report_ms = 0;   // when the last report came in
static int16_t s_gt_x[GT911_POINTS_MAX];
static int16_t s_gt_y[GT911_POINTS_MAX];

static bool gtRead(uint16_t reg, uint8_t* buf, uint8_t len) {
  boardI2c().beginTransmission(s_gt_addr);
  boardI2c().write((uint8_t)(reg >> 8));
  boardI2c().write((uint8_t)(reg & 0xFF));
  if (boardI2c().endTransmission() != 0) return false;
  if (boardI2c().requestFrom(s_gt_addr, len) != len) return false;
  for (uint8_t i = 0; i < len; i++) buf[i] = (uint8_t)boardI2c().read();
  return true;
}

static bool gtWrite8(uint16_t reg, uint8_t value) {
  boardI2c().beginTransmission(s_gt_addr);
  boardI2c().write((uint8_t)(reg >> 8));
  boardI2c().write((uint8_t)(reg & 0xFF));
  boardI2c().write(value);
  return boardI2c().endTransmission() == 0;
}

static bool gtAnswers(uint8_t addr) {
  boardI2c().beginTransmission(addr);
  return boardI2c().endTransmission() == 0;
}

static bool gtBegin() {
  // After a wake from deep sleep the INT pin is still an RTC input.
  rtc_gpio_deinit((gpio_num_t)hw_pins::TOUCH_INT);
  pinMode(hw_pins::TOUCH_INT, OUTPUT);
  digitalWrite(hw_pins::TOUCH_INT, LOW);
  boardExpanderWrite(hw_pins::EXIO_TOUCH_RST, false);
  delay(GT911_RESET_LOW_MS);
  boardExpanderWrite(hw_pins::EXIO_TOUCH_RST, true);
  delay(GT911_ADDR_LATCH_MS);
  pinMode(hw_pins::TOUCH_INT, INPUT);
  delay(GT911_READY_MS);

  if (gtAnswers(board::GT911_ADDR)) s_gt_addr = board::GT911_ADDR;
  else if (gtAnswers(board::GT911_ADDR_ALT)) s_gt_addr = board::GT911_ADDR_ALT;
  if (!s_gt_addr) {
    Serial.println("Display: GT911 touch does not answer on 0x5D or 0x14");
    return false;
  }
  Serial.printf("Display: GT911 touch on 0x%02X\n", s_gt_addr);
  return true;
}

// A touch on the black bands lands on the nearest column of the picture.
static int16_t toRender(int panel_px, int limit) {
  if (panel_px < 0) return 0;
  return (int16_t)(panel_px < limit ? panel_px : limit - 1);
}

// A new report only arrives when the status says so. Between reports the
// fingers are where they were, so the last one is handed back, until it is
// too old to be true.
static void gtPoll() {
  uint8_t status = 0;
  if (!s_gt_addr) return;
  if (!gtRead(GT911_REG_STATUS, &status, 1) || !(status & GT911_STATUS_READY)) {
    if (millis() - s_gt_report_ms >= GT911_TOUCH_STALE_MS) s_gt_points = 0;
    return;
  }
  s_gt_report_ms = millis();
  uint8_t n = status & GT911_STATUS_COUNT;
  if (n > GT911_POINTS_MAX) n = GT911_POINTS_MAX;
  uint8_t raw[GT911_POINTS_MAX * GT911_POINT_BYTES];
  if (n > 0 && !gtRead(GT911_REG_POINTS, raw, n * GT911_POINT_BYTES)) n = 0;
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t* p = raw + i * GT911_POINT_BYTES;   // id, x lo, x hi, y lo, y hi
    s_gt_x[i] = toRender((int)(p[1] | (p[2] << 8)) - IMAGE_X_PX, DISPLAY_RENDER_W_PX);
    s_gt_y[i] = toRender((int)(p[3] | (p[4] << 8)), DISPLAY_RENDER_H_PX);
  }
  s_gt_points = n;
  gtWrite8(GT911_REG_STATUS, 0);   // hands the buffer back to the chip
}

uint8_t panelReadTouch(int16_t* xs, int16_t* ys, uint8_t max_points) {
  gtPoll();
  for (uint8_t i = 0; i < s_gt_points && i < max_points; i++) {
    xs[i] = s_gt_x[i];
    ys[i] = s_gt_y[i];
  }
  return s_gt_points;
}

// ------------------------------------------------------------------ panel

static bool rgbPanelCreate() {
  esp_lcd_rgb_panel_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.clk_src = LCD_CLK_SRC_DEFAULT;
  cfg.timings.pclk_hz = LCD_PCLK_HZ;
  cfg.timings.h_res = PANEL_W_PX;
  cfg.timings.v_res = PANEL_H_PX;
  cfg.timings.hsync_pulse_width = LCD_HSYNC_PULSE;
  cfg.timings.hsync_back_porch = LCD_HSYNC_BACK;
  cfg.timings.hsync_front_porch = LCD_HSYNC_FRONT;
  cfg.timings.vsync_pulse_width = LCD_VSYNC_PULSE;
  cfg.timings.vsync_back_porch = LCD_VSYNC_BACK;
  cfg.timings.vsync_front_porch = LCD_VSYNC_FRONT;
  cfg.timings.flags.pclk_active_neg = 1;
  cfg.data_width = LCD_DATA_BITS;
  cfg.bits_per_pixel = LCD_DATA_BITS;
  cfg.num_fbs = 1;
  cfg.bounce_buffer_size_px = PANEL_W_PX * LCD_BOUNCE_LINES;
  cfg.dma_burst_size = LCD_DMA_BURST_BYTES;
  cfg.hsync_gpio_num = hw_pins::LCD_HSYNC;
  cfg.vsync_gpio_num = hw_pins::LCD_VSYNC;
  cfg.de_gpio_num = hw_pins::LCD_DE;
  cfg.pclk_gpio_num = hw_pins::LCD_PCLK;
  cfg.disp_gpio_num = -1;
  for (int i = 0; i < (int)LCD_DATA_BITS; i++) cfg.data_gpio_nums[i] = hw_pins::LCD_DATA[i];
  cfg.flags.fb_in_psram = 1;

  esp_err_t err = esp_lcd_new_rgb_panel(&cfg, &s_panel);
  if (err == ESP_OK) err = esp_lcd_panel_reset(s_panel);
  if (err == ESP_OK) err = esp_lcd_panel_init(s_panel);
  void* fb = nullptr;
  if (err == ESP_OK) err = esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &fb);
  if (err != ESP_OK || !fb) {
    Serial.printf("Display: RGB panel failed: %s\n", esp_err_to_name(err));
    return false;
  }
  s_fb = (uint16_t*)fb;
  return true;
}

bool panelBegin() {
  // boardBegin() has run: the expander holds the panel powered and out of
  // reset. A reset pulse here gives it a defined start after a deep sleep too.
  if (!boardBegin()) return false;
  boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, false);
  boardExpanderWrite(hw_pins::EXIO_LCD_VDD_EN, true);
  boardExpanderWrite(hw_pins::EXIO_LCD_RST, false);
  delay(LCD_RESET_LOW_MS);
  boardExpanderWrite(hw_pins::EXIO_LCD_RST, true);
  delay(LCD_RESET_WAIT_MS);

  if (!rgbPanelCreate()) return false;
  memset(s_fb, 0, (size_t)PANEL_W_PX * PANEL_H_PX * sizeof(uint16_t));
  // A missing touch chip leaves a screen that shows but cannot be operated;
  // still better than none, the web interface works either way.
  gtBegin();
  boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, true);
  return true;
}

// The backlight enable is a plain on/off line, so every level between is made
// in the picture: each pixel is darkened on its way into the frame buffer. The
// backlight itself stays on, so black keeps its glow.
static constexpr uint8_t LEVEL_FULL = 255;
// A level is a share of light, as the duty of a PWM backlight is; a pixel
// value is not. The usual display gamma turns one into the other.
static constexpr float PANEL_GAMMA = 2.2f;
static constexpr int LUT5_SIZE = 32;   // red and blue, 5 bit
static constexpr int LUT6_SIZE = 64;   // green, 6 bit
static uint8_t s_level = LEVEL_FULL;
static uint16_t s_lut5[LUT5_SIZE];
static uint16_t s_lut6[LUT6_SIZE];

static void setPictureLevel(uint8_t level) {
  if (level == s_level) return;
  s_level = level;
  const float k = powf((float)level / LEVEL_FULL, 1.0f / PANEL_GAMMA);
  for (int i = 0; i < LUT5_SIZE; i++) s_lut5[i] = (uint16_t)lroundf(i * k);
  for (int i = 0; i < LUT6_SIZE; i++) s_lut6[i] = (uint16_t)lroundf(i * k);
  // What stands in the frame buffer has the old level: draw everything again.
  if (lv_disp_get_default()) lv_obj_invalidate(lv_scr_act());
}

static void copyDarkened(uint16_t* dst, const uint16_t* src, int count) {
  for (int i = 0; i < count; i++) {
    const uint16_t c = src[i];
    dst[i] = (uint16_t)((s_lut5[c >> 11] << 11) | (s_lut6[(c >> 5) & 0x3F] << 5) | s_lut5[c & 0x1F]);
  }
}

// Straight into the frame buffer. The bounce buffers copy from it with the
// CPU, through the same cache, so no write-back is needed.
void panelWrite(int x, int y, int w, int h, const uint16_t* px) {
  if (!s_fb) return;
  const size_t row_bytes = (size_t)w * sizeof(uint16_t);
  for (int row = 0; row < h; row++) {
    uint16_t* dst = s_fb + (size_t)(y + row) * PANEL_W_PX + IMAGE_X_PX + x;
    const uint16_t* src = px + (size_t)row * w;
    if (s_level == LEVEL_FULL) memcpy(dst, src, row_bytes);
    else copyDarkened(dst, src, w);
  }
}

// 0 is the backlight off, and leaves the picture's level as it is.
void panelSetBrightness(uint8_t brightness) {
  if (brightness > 0) setPictureLevel(brightness);
  boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, brightness > 0);
}

void panelBacklightOff() { boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, false); }

void panelBacklightOn(uint8_t brightness) { panelSetBrightness(brightness > 0 ? brightness : 1); }

// An RGB panel has no sleep command; dark is what is left.
void panelSleep() { panelBacklightOff(); }

// The INT line has to hold one level this long before the wake is armed on the
// other one, and is given up on after the second figure.
static constexpr uint32_t WAKE_QUIET_MS      = 400;
static constexpr uint32_t WAKE_QUIET_MAX_MS  = 4000;
static constexpr uint32_t WAKE_SAMPLE_US     = 50;    // the chip's pulses are shorter than 1 ms
static constexpr uint32_t PANEL_OFF_SETTLE_MS = 200;

// Waits until the INT line rests and returns the level it rests at. The chip
// repeats its pulse until the report behind it is fetched, so every pulse is
// answered by fetching. *pulses counts them, *quiet says whether it came to rest.
static int touchIntRestLevel(gpio_num_t pin, uint32_t* pulses, bool* quiet) {
  const uint32_t start_ms = millis();
  uint32_t since_ms = start_ms;
  int level = gpio_get_level(pin);
  *pulses = 0;
  *quiet = false;
  while (millis() - start_ms < WAKE_QUIET_MAX_MS) {
    if (millis() - since_ms >= WAKE_QUIET_MS) {
      *quiet = true;
      break;
    }
    delayMicroseconds(WAKE_SAMPLE_US);
    const int now = gpio_get_level(pin);
    if (now == level) continue;
    (*pulses)++;
    gtPoll();
    level = gpio_get_level(pin);
    since_ms = millis();
  }
  return level;
}

// The GT911 changes its INT line on a touch. Which way depends on the
// configuration Waveshare flashed into it, so the wake waits for the level the
// line does not rest at. Read once, right as the backlight went off, that
// level could be a pulse, and the scale woke the moment it slept. So the panel
// goes into reset first, which ends its scanning next to the touch sensor, and
// the line is watched until it is quiet. A weak pull towards the rest level
// keeps it there where the chip does not drive it. The expander keeps its
// outputs through deep sleep: panel powered and in reset, backlight off, touch
// chip running.
void panelPrepareDeepSleep() {
  panelBacklightOff();
  boardExpanderWrite(hw_pins::EXIO_LCD_RST, false);
  delay(PANEL_OFF_SETTLE_MS);
  gtPoll();

  const gpio_num_t pin = (gpio_num_t)hw_pins::TOUCH_INT;
  uint32_t pulses = 0;
  bool quiet = false;
  const int idle = touchIntRestLevel(pin, &pulses, &quiet);
  const esp_err_t err = esp_sleep_enable_ext0_wakeup(pin, idle ? 0 : 1);
  if (idle) {
    rtc_gpio_pulldown_dis(pin);
    rtc_gpio_pullup_en(pin);
  } else {
    rtc_gpio_pullup_dis(pin);
    rtc_gpio_pulldown_en(pin);
  }
  uint8_t int_mode = 0;
  const bool mode_ok = s_gt_addr && gtRead(GT911_REG_MODULE_SWITCH1, &int_mode, 1);
  logSDf("Display: touch wake on INT %s, line %s after %lu pulse(s), chip INT mode %d, arm %s",
         idle ? "low" : "high", quiet ? "quiet" : "NOT quiet", (unsigned long)pulses,
         mode_ok ? (int)(int_mode & GT911_INT_MODE_MASK) : -1, esp_err_to_name(err));
}

#endif  // BOARD_WS_LCD7
