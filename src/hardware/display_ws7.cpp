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
#include <string.h>

#include "app/app_state.h"
#include "board.h"
#include "board_io.h"
#include "display.h"
#include "pins.h"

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
// Two bounce buffers of 10 lines in internal RAM (2 x 16 kB). Without them the
// LCD DMA reads the frame buffer straight from PSRAM, and while WiFi is busy
// the picture tears and drifts sideways, the complaint every review of this
// board has.
static constexpr uint32_t LCD_BOUNCE_LINES = 10;
static constexpr uint32_t LCD_DMA_BURST_BYTES = 64;

// Panel reset (EXIO3) low this long, then this long before the first frame.
static constexpr uint32_t LCD_RESET_LOW_MS  = 10;
static constexpr uint32_t LCD_RESET_WAIT_MS = 20;

static esp_lcd_panel_handle_t s_panel = nullptr;
static uint16_t* s_fb = nullptr;

// ------------------------------------------------------------------ GT911

static constexpr uint16_t GT911_REG_STATUS = 0x814E;   // bit 7 ready, bits 0-3 points
static constexpr uint16_t GT911_REG_POINTS = 0x814F;   // 8 bytes per point
static constexpr uint8_t  GT911_STATUS_READY = 0x80;
static constexpr uint8_t  GT911_STATUS_COUNT = 0x0F;
static constexpr uint8_t  GT911_POINT_BYTES  = 8;
static constexpr uint8_t  GT911_POINTS_MAX   = 2;      // all LVGL and the gesture hook use
// INT low through the reset selects 0x5D (GT911 datasheet, power-on timing).
static constexpr uint32_t GT911_RESET_LOW_MS   = 10;
static constexpr uint32_t GT911_ADDR_LATCH_MS  = 5;
static constexpr uint32_t GT911_READY_MS       = 50;

static uint8_t s_gt_addr = 0;
static uint8_t s_gt_points = 0;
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
// fingers are where they were, so the last one is handed back.
static void gtPoll() {
  uint8_t status = 0;
  if (!s_gt_addr || !gtRead(GT911_REG_STATUS, &status, 1)) return;
  if (!(status & GT911_STATUS_READY)) return;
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

// Straight into the frame buffer. The bounce buffers copy from it with the
// CPU, through the same cache, so no write-back is needed.
void panelWrite(int x, int y, int w, int h, const uint16_t* px) {
  if (!s_fb) return;
  const size_t row_bytes = (size_t)w * sizeof(uint16_t);
  for (int row = 0; row < h; row++) {
    uint16_t* dst = s_fb + (size_t)(y + row) * PANEL_W_PX + IMAGE_X_PX + x;
    memcpy(dst, px + (size_t)row * w, row_bytes);
  }
}

// The backlight enable is a plain on/off line: every level above 0 is on.
void panelSetBrightness(uint8_t brightness) {
  boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, brightness > 0);
}

void panelBacklightOff() { boardExpanderWrite(hw_pins::EXIO_BACKLIGHT, false); }

void panelBacklightOn(uint8_t brightness) { panelSetBrightness(brightness > 0 ? brightness : 1); }

// An RGB panel has no sleep command; dark is what is left.
void panelSleep() { panelBacklightOff(); }

// The GT911 changes its INT line on a touch. Which way depends on the
// configuration Waveshare flashed into it, so the wake waits for the level
// it does not have now. The expander keeps its outputs through deep sleep:
// panel powered, backlight off.
void panelPrepareDeepSleep() {
  panelBacklightOff();
  const gpio_num_t pin = (gpio_num_t)hw_pins::TOUCH_INT;
  const int idle = gpio_get_level(pin);
  esp_sleep_enable_ext0_wakeup(pin, idle ? 0 : 1);
}

#endif  // BOARD_WS_LCD7
