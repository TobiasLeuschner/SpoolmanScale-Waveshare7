#pragma once

// The UI at 3/2 on the Waveshare ESP32-S3-Touch-LCD-7.
//
// Every screen of the firmware is laid out in 480x320 pixels, in absolute
// coordinates. LVGL renders 720x480 on this board (display.h), and this header
// turns every coordinate, size, padding, radius and font the UI hands LVGL
// into that size on the way in, and every size LVGL hands back into the
// layout's pixels on the way out. The UI code stays as it is and keeps
// computing in 480x320; text is rendered at the larger font size, sharp,
// instead of being upscaled.
//
// It is not included by hand: ui_scale.py puts it in front of every source in
// src/ui and src/app of the waveshare-s3-lcd7 build, and only there. The label
// printer's rendering in src/services keeps its own pixels: a label is printed
// at its real size whatever the panel.
//
// What it does not reach: a draw callback that paints into the draw context
// works in render pixels (lv_obj_get_coords and lv_indev_get_point stay in
// render pixels as well, so the two agree) and scales its own offsets with
// uiPx(). A function handed to LVGL by pointer (an animation's exec_cb that is
// lv_obj_set_x itself) is not scaled; wrap it in a lambda.

#include <lvgl.h>

#include "hardware/display.h"
#include "ui/ui_scale.h"

#if defined(BOARD_WS_LCD7)

// An image from the firmware (an icon, a logo) grows with the layout. A symbol
// or a file is left alone: a symbol is text in an already scaled font.
static inline void uiImgSetSrc(lv_obj_t* img, const void* src) {
  lv_img_set_src(img, src);
  if (lv_img_src_get_type(src) != LV_IMG_SRC_VARIABLE) return;
  lv_img_set_size_mode(img, LV_IMG_SIZE_MODE_REAL);
  lv_img_set_zoom(img, (uint16_t)(LV_IMG_ZOOM_NONE * DISPLAY_SCALE_Y_NUM / DISPLAY_SCALE_Y_DEN));
}

// ---- position and size --------------------------------------------------
#define lv_obj_set_pos(o, x, y)            lv_obj_set_pos((o), uiPxX(x), uiPxY(y))
#define lv_obj_set_x(o, x)                 lv_obj_set_x((o), uiPxX(x))
#define lv_obj_set_y(o, y)                 lv_obj_set_y((o), uiPxY(y))
#define lv_obj_set_size(o, w, h)           lv_obj_set_size((o), uiPxX(w), uiPxY(h))
#define lv_obj_set_width(o, w)             lv_obj_set_width((o), uiPxX(w))
#define lv_obj_set_height(o, h)            lv_obj_set_height((o), uiPxY(h))
#define lv_obj_set_content_width(o, w)     lv_obj_set_content_width((o), uiPxX(w))
#define lv_obj_set_content_height(o, h)    lv_obj_set_content_height((o), uiPxY(h))
#define lv_obj_align(o, a, x, y)           lv_obj_align((o), (a), uiPxX(x), uiPxY(y))
#define lv_obj_align_to(o, b, a, x, y)     lv_obj_align_to((o), (b), (a), uiPxX(x), uiPxY(y))
#define lv_obj_set_ext_click_area(o, s)    lv_obj_set_ext_click_area((o), uiPxY(s))

#define lv_obj_get_width(o)                uiUnPxX(lv_obj_get_width(o))
#define lv_obj_get_height(o)               uiUnPxY(lv_obj_get_height(o))
#define lv_obj_get_x(o)                    uiUnPxX(lv_obj_get_x(o))
#define lv_obj_get_y(o)                    uiUnPxY(lv_obj_get_y(o))
#define lv_obj_get_x2(o)                   uiUnPxX(lv_obj_get_x2(o))
#define lv_obj_get_y2(o)                   uiUnPxY(lv_obj_get_y2(o))
#define lv_obj_get_x_aligned(o)            uiUnPxX(lv_obj_get_x_aligned(o))
#define lv_obj_get_y_aligned(o)            uiUnPxY(lv_obj_get_y_aligned(o))
#define lv_obj_get_content_width(o)        uiUnPxX(lv_obj_get_content_width(o))
#define lv_obj_get_content_height(o)       uiUnPxY(lv_obj_get_content_height(o))
#define lv_obj_get_self_width(o)           uiUnPxX(lv_obj_get_self_width(o))
#define lv_obj_get_self_height(o)          uiUnPxY(lv_obj_get_self_height(o))

// ---- scrolling ------------------------------------------------------------
#define lv_obj_scroll_to(o, x, y, a)       lv_obj_scroll_to((o), uiPxX(x), uiPxY(y), (a))
#define lv_obj_scroll_to_x(o, x, a)        lv_obj_scroll_to_x((o), uiPxX(x), (a))
#define lv_obj_scroll_to_y(o, y, a)        lv_obj_scroll_to_y((o), uiPxY(y), (a))
#define lv_obj_scroll_by(o, x, y, a)       lv_obj_scroll_by((o), uiPxX(x), uiPxY(y), (a))
#define lv_obj_scroll_by_bounded(o, x, y, a) lv_obj_scroll_by_bounded((o), uiPxX(x), uiPxY(y), (a))
#define lv_obj_get_scroll_x(o)             uiUnPxX(lv_obj_get_scroll_x(o))
#define lv_obj_get_scroll_y(o)             uiUnPxY(lv_obj_get_scroll_y(o))
#define lv_obj_get_scroll_top(o)           uiUnPxY(lv_obj_get_scroll_top(o))
#define lv_obj_get_scroll_bottom(o)        uiUnPxY(lv_obj_get_scroll_bottom(o))
#define lv_obj_get_scroll_left(o)          uiUnPxX(lv_obj_get_scroll_left(o))
#define lv_obj_get_scroll_right(o)         uiUnPxX(lv_obj_get_scroll_right(o))

// ---- local style, lengths ---------------------------------------------------
#define lv_obj_set_style_width(o, v, s)          lv_obj_set_style_width((o), uiPxX(v), (s))
#define lv_obj_set_style_min_width(o, v, s)      lv_obj_set_style_min_width((o), uiPxX(v), (s))
#define lv_obj_set_style_max_width(o, v, s)      lv_obj_set_style_max_width((o), uiPxX(v), (s))
#define lv_obj_set_style_height(o, v, s)         lv_obj_set_style_height((o), uiPxY(v), (s))
#define lv_obj_set_style_min_height(o, v, s)     lv_obj_set_style_min_height((o), uiPxY(v), (s))
#define lv_obj_set_style_max_height(o, v, s)     lv_obj_set_style_max_height((o), uiPxY(v), (s))
#define lv_obj_set_style_x(o, v, s)              lv_obj_set_style_x((o), uiPxX(v), (s))
#define lv_obj_set_style_y(o, v, s)              lv_obj_set_style_y((o), uiPxY(v), (s))
#define lv_obj_set_style_size(o, v, s)           lv_obj_set_style_size((o), uiPxY(v), (s))
#define lv_obj_set_style_translate_x(o, v, s)    lv_obj_set_style_translate_x((o), uiPxX(v), (s))
#define lv_obj_set_style_translate_y(o, v, s)    lv_obj_set_style_translate_y((o), uiPxY(v), (s))
#define lv_obj_set_style_radius(o, v, s)         lv_obj_set_style_radius((o), uiPxY(v), (s))
#define lv_obj_set_style_border_width(o, v, s)   lv_obj_set_style_border_width((o), uiPxY(v), (s))
#define lv_obj_set_style_outline_width(o, v, s)  lv_obj_set_style_outline_width((o), uiPxY(v), (s))
#define lv_obj_set_style_outline_pad(o, v, s)    lv_obj_set_style_outline_pad((o), uiPxY(v), (s))
#define lv_obj_set_style_shadow_width(o, v, s)   lv_obj_set_style_shadow_width((o), uiPxY(v), (s))
#define lv_obj_set_style_shadow_ofs_x(o, v, s)   lv_obj_set_style_shadow_ofs_x((o), uiPxX(v), (s))
#define lv_obj_set_style_shadow_ofs_y(o, v, s)   lv_obj_set_style_shadow_ofs_y((o), uiPxY(v), (s))
#define lv_obj_set_style_shadow_spread(o, v, s)  lv_obj_set_style_shadow_spread((o), uiPxY(v), (s))
#define lv_obj_set_style_line_width(o, v, s)     lv_obj_set_style_line_width((o), uiPxY(v), (s))
#define lv_obj_set_style_arc_width(o, v, s)      lv_obj_set_style_arc_width((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_all(o, v, s)        lv_obj_set_style_pad_all((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_hor(o, v, s)        lv_obj_set_style_pad_hor((o), uiPxX(v), (s))
#define lv_obj_set_style_pad_ver(o, v, s)        lv_obj_set_style_pad_ver((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_gap(o, v, s)        lv_obj_set_style_pad_gap((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_top(o, v, s)        lv_obj_set_style_pad_top((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_bottom(o, v, s)     lv_obj_set_style_pad_bottom((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_left(o, v, s)       lv_obj_set_style_pad_left((o), uiPxX(v), (s))
#define lv_obj_set_style_pad_right(o, v, s)      lv_obj_set_style_pad_right((o), uiPxX(v), (s))
#define lv_obj_set_style_pad_row(o, v, s)        lv_obj_set_style_pad_row((o), uiPxY(v), (s))
#define lv_obj_set_style_pad_column(o, v, s)     lv_obj_set_style_pad_column((o), uiPxX(v), (s))
#define lv_obj_set_style_text_letter_space(o, v, s) lv_obj_set_style_text_letter_space((o), uiPxX(v), (s))
#define lv_obj_set_style_text_line_space(o, v, s)   lv_obj_set_style_text_line_space((o), uiPxY(v), (s))
#define lv_obj_set_style_text_font(o, f, s)      lv_obj_set_style_text_font((o), uiFont(f), (s))

#define lv_obj_get_style_width(o, p)             uiUnPxX(lv_obj_get_style_width((o), (p)))
#define lv_obj_get_style_height(o, p)            uiUnPxY(lv_obj_get_style_height((o), (p)))
#define lv_obj_get_style_radius(o, p)            uiUnPxY(lv_obj_get_style_radius((o), (p)))
#define lv_obj_get_style_border_width(o, p)      uiUnPxY(lv_obj_get_style_border_width((o), (p)))
#define lv_obj_get_style_pad_top(o, p)           uiUnPxY(lv_obj_get_style_pad_top((o), (p)))
#define lv_obj_get_style_pad_bottom(o, p)        uiUnPxY(lv_obj_get_style_pad_bottom((o), (p)))
#define lv_obj_get_style_pad_left(o, p)          uiUnPxX(lv_obj_get_style_pad_left((o), (p)))
#define lv_obj_get_style_pad_right(o, p)         uiUnPxX(lv_obj_get_style_pad_right((o), (p)))
#define lv_obj_get_style_pad_row(o, p)           uiUnPxY(lv_obj_get_style_pad_row((o), (p)))
#define lv_obj_get_style_pad_column(o, p)        uiUnPxX(lv_obj_get_style_pad_column((o), (p)))
#define lv_obj_get_style_text_font(o, p)         uiFontLayout(lv_obj_get_style_text_font((o), (p)))

// ---- shared styles, lengths -----------------------------------------------
#define lv_style_set_width(st, v)          lv_style_set_width((st), uiPxX(v))
#define lv_style_set_min_width(st, v)      lv_style_set_min_width((st), uiPxX(v))
#define lv_style_set_max_width(st, v)      lv_style_set_max_width((st), uiPxX(v))
#define lv_style_set_height(st, v)         lv_style_set_height((st), uiPxY(v))
#define lv_style_set_min_height(st, v)     lv_style_set_min_height((st), uiPxY(v))
#define lv_style_set_max_height(st, v)     lv_style_set_max_height((st), uiPxY(v))
#define lv_style_set_x(st, v)              lv_style_set_x((st), uiPxX(v))
#define lv_style_set_y(st, v)              lv_style_set_y((st), uiPxY(v))
#define lv_style_set_size(st, v)           lv_style_set_size((st), uiPxY(v))
#define lv_style_set_translate_x(st, v)    lv_style_set_translate_x((st), uiPxX(v))
#define lv_style_set_translate_y(st, v)    lv_style_set_translate_y((st), uiPxY(v))
#define lv_style_set_radius(st, v)         lv_style_set_radius((st), uiPxY(v))
#define lv_style_set_border_width(st, v)   lv_style_set_border_width((st), uiPxY(v))
#define lv_style_set_outline_width(st, v)  lv_style_set_outline_width((st), uiPxY(v))
#define lv_style_set_outline_pad(st, v)    lv_style_set_outline_pad((st), uiPxY(v))
#define lv_style_set_shadow_width(st, v)   lv_style_set_shadow_width((st), uiPxY(v))
#define lv_style_set_shadow_ofs_x(st, v)   lv_style_set_shadow_ofs_x((st), uiPxX(v))
#define lv_style_set_shadow_ofs_y(st, v)   lv_style_set_shadow_ofs_y((st), uiPxY(v))
#define lv_style_set_shadow_spread(st, v)  lv_style_set_shadow_spread((st), uiPxY(v))
#define lv_style_set_line_width(st, v)     lv_style_set_line_width((st), uiPxY(v))
#define lv_style_set_arc_width(st, v)      lv_style_set_arc_width((st), uiPxY(v))
#define lv_style_set_pad_all(st, v)        lv_style_set_pad_all((st), uiPxY(v))
#define lv_style_set_pad_hor(st, v)        lv_style_set_pad_hor((st), uiPxX(v))
#define lv_style_set_pad_ver(st, v)        lv_style_set_pad_ver((st), uiPxY(v))
#define lv_style_set_pad_gap(st, v)        lv_style_set_pad_gap((st), uiPxY(v))
#define lv_style_set_pad_top(st, v)        lv_style_set_pad_top((st), uiPxY(v))
#define lv_style_set_pad_bottom(st, v)     lv_style_set_pad_bottom((st), uiPxY(v))
#define lv_style_set_pad_left(st, v)       lv_style_set_pad_left((st), uiPxX(v))
#define lv_style_set_pad_right(st, v)      lv_style_set_pad_right((st), uiPxX(v))
#define lv_style_set_pad_row(st, v)        lv_style_set_pad_row((st), uiPxY(v))
#define lv_style_set_pad_column(st, v)     lv_style_set_pad_column((st), uiPxX(v))
#define lv_style_set_text_letter_space(st, v) lv_style_set_text_letter_space((st), uiPxX(v))
#define lv_style_set_text_line_space(st, v)   lv_style_set_text_line_space((st), uiPxY(v))
#define lv_style_set_text_font(st, f)      lv_style_set_text_font((st), uiFont(f))

// ---- the screen ------------------------------------------------------------
// LVGL's resolution is the render size; a layout that asks for the screen's
// width or height means the layout's.
#undef LV_HOR_RES
#undef LV_VER_RES
#define LV_HOR_RES DISPLAY_W_PX
#define LV_VER_RES DISPLAY_H_PX

// ---- images and the theme -------------------------------------------------
#define lv_img_set_src(o, src)             uiImgSetSrc((o), (src))
#define lv_img_set_zoom(o, z)              lv_img_set_zoom((o), (uint16_t)((uint32_t)(z) * DISPLAY_SCALE_Y_NUM / DISPLAY_SCALE_Y_DEN))
#define lv_theme_default_init(d, p, s, dark, f) lv_theme_default_init((d), (p), (s), (dark), uiFont(f))

#endif  // BOARD_WS_LCD7
