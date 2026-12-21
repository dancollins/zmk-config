/*
 * Portrait drawing surface for the Sofle's 128x32 SSD1306 OLED.
 *
 * Everything is drawn on a hidden 32 px wide x 128 px tall canvas. When a
 * frame is done, portrait_commit() rotates it with lv_draw_sw_rotate() into
 * the visible 128x32 canvas that matches the panel. This is the same approach
 * as ZMK's nice!view shield (zmk/app/boards/shields/nice_view/widgets/util.c),
 * except the source and destination are not square, so they need two buffers.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

#define PORTRAIT_W 32
#define PORTRAIT_H 128

/* L8 is the smallest format lv_draw_sw_rotate() supports. */
#define PORTRAIT_CF LV_COLOR_FORMAT_L8
#define PORTRAIT_BPP LV_COLOR_FORMAT_GET_BPP(PORTRAIT_CF)

#define PORTRAIT_BUF_SIZE                                                                          \
    LV_CANVAS_BUF_SIZE(PORTRAIT_W, PORTRAIT_H, PORTRAIT_BPP, LV_DRAW_BUF_STRIDE_ALIGN)
#define LANDSCAPE_BUF_SIZE                                                                         \
    LV_CANVAS_BUF_SIZE(PORTRAIT_H, PORTRAIT_W, PORTRAIT_BPP, LV_DRAW_BUF_STRIDE_ALIGN)

/*
 * The Sofle's OLED node sets `inversion-on`, and ZMK uses LVGL's mono theme
 * (light background, dark text). So on this panel LVGL *black* is a lit pixel.
 * OLED_LIT / OLED_DARK hide that so the drawing code reads naturally.
 */
#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_INVERTED)
#define OLED_LIT lv_color_white()
#define OLED_DARK lv_color_black()
#else
#define OLED_LIT lv_color_black()
#define OLED_DARK lv_color_white()
#endif

struct portrait_surface {
    lv_obj_t *draw_canvas;  /* hidden, 32 x 128 */
    lv_obj_t *shown_canvas; /* visible, 128 x 32 */
    uint8_t draw_buf[PORTRAIT_BUF_SIZE];
    uint8_t shown_buf[LANDSCAPE_BUF_SIZE];
    lv_layer_t layer;
};

/* Creates both canvases on `parent` (the screen). */
void portrait_init(struct portrait_surface *s, lv_obj_t *parent);

/* Clears the portrait canvas and opens a layer to draw on: s->layer. */
void portrait_begin(struct portrait_surface *s);

/* Finishes drawing, rotates onto the visible canvas and redraws it. */
void portrait_commit(struct portrait_surface *s);

/* Drawing helpers. Coordinates are portrait: x 0..31, y 0..127. */
void portrait_rect(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                   lv_color_t color);
void portrait_frame(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                    lv_color_t color);
void portrait_hline(struct portrait_surface *s, int32_t x, int32_t y, int32_t w,
                    lv_color_t color);
/* Text in a box of width `w` starting at (x, y); wraps onto further lines. */
void portrait_text(struct portrait_surface *s, int32_t x, int32_t y, int32_t w,
                   const lv_font_t *font, lv_color_t color, lv_text_align_t align,
                   const char *txt);

/* A battery icon with its fill level, plus the percentage underneath. */
void portrait_battery(struct portrait_surface *s, int32_t y, uint8_t level, bool charging);
