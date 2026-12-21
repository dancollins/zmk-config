/*
 * Portrait drawing surface for the Sofle's 128x32 SSD1306 OLED.
 * See portrait.h for how it works.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <string.h>

#include "portrait.h"

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_ROTATION_90)
#define PORTRAIT_ROTATION LV_DISPLAY_ROTATION_90
#else
#define PORTRAIT_ROTATION LV_DISPLAY_ROTATION_270
#endif

void portrait_init(struct portrait_surface *s, lv_obj_t *parent) {
    lv_obj_set_style_pad_all(parent, 0, LV_PART_MAIN);
    lv_obj_remove_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    /* Off-screen portrait canvas: drawn into, never rendered by LVGL. */
    s->draw_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(s->draw_canvas, s->draw_buf, PORTRAIT_W, PORTRAIT_H, PORTRAIT_CF);
    lv_obj_add_flag(s->draw_canvas, LV_OBJ_FLAG_HIDDEN);

    /* On-screen landscape canvas covering the whole panel. */
    s->shown_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(s->shown_canvas, s->shown_buf, PORTRAIT_H, PORTRAIT_W, PORTRAIT_CF);
    lv_obj_set_pos(s->shown_canvas, 0, 0);
    lv_canvas_fill_bg(s->shown_canvas, OLED_DARK, LV_OPA_COVER);
}

void portrait_begin(struct portrait_surface *s) {
    lv_canvas_fill_bg(s->draw_canvas, OLED_DARK, LV_OPA_COVER);
    lv_canvas_init_layer(s->draw_canvas, &s->layer);
}

void portrait_commit(struct portrait_surface *s) {
    /* Renders every queued draw task into the portrait buffer. */
    lv_canvas_finish_layer(s->draw_canvas, &s->layer);

    const lv_draw_buf_t *src = lv_canvas_get_draw_buf(s->draw_canvas);
    lv_draw_buf_t *dst = lv_canvas_get_draw_buf(s->shown_canvas);

    lv_draw_sw_rotate(src->data, dst->data, PORTRAIT_W, PORTRAIT_H, src->header.stride,
                      dst->header.stride, PORTRAIT_ROTATION, PORTRAIT_CF);

    lv_obj_invalidate(s->shown_canvas);
}

void portrait_rect(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                   lv_color_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = LV_OPA_COVER;

    lv_area_t area = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(&s->layer, &dsc, &area);
}

void portrait_frame(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                    lv_color_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_color = color;
    dsc.border_width = 1;
    dsc.border_opa = LV_OPA_COVER;

    lv_area_t area = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(&s->layer, &dsc, &area);
}

void portrait_hline(struct portrait_surface *s, int32_t x, int32_t y, int32_t w,
                    lv_color_t color) {
    portrait_rect(s, x, y, w, 1, color);
}

void portrait_text(struct portrait_surface *s, int32_t x, int32_t y, int32_t w,
                   const lv_font_t *font, lv_color_t color, lv_text_align_t align,
                   const char *txt) {
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.color = color;
    dsc.font = font;
    dsc.align = align;
    dsc.text = txt;

    lv_area_t area = {x, y, x + w - 1, PORTRAIT_H - 1};
    lv_draw_label(&s->layer, &dsc, &area);

    /* lv_draw_label only queues a task that still points at `txt`, and callers
     * often pass a stack buffer. Render now, then reopen the layer. */
    lv_canvas_finish_layer(s->draw_canvas, &s->layer);
    lv_canvas_init_layer(s->draw_canvas, &s->layer);
}

void portrait_battery(struct portrait_surface *s, int32_t y, uint8_t level, bool charging) {
    if (level > 100) {
        level = 100;
    }

    /* Body 26 x 10 with a 2 x 4 terminal on the right: 29 px wide in all. */
    portrait_frame(s, 1, y, 26, 10, OLED_LIT);
    portrait_rect(s, 27, y + 3, 2, 4, OLED_LIT);

    int32_t fill = (level * 22 + 50) / 100;
    if (fill > 0) {
        portrait_rect(s, 3, y + 2, fill, 6, OLED_LIT);
    }

    char text[12];
    if (charging) {
        snprintf(text, sizeof(text), LV_SYMBOL_CHARGE "%d", level);
    } else {
        snprintf(text, sizeof(text), "%d%%", level);
    }
    portrait_text(s, 0, y + 12, PORTRAIT_W, &lv_font_montserrat_12, OLED_LIT,
                  LV_TEXT_ALIGN_CENTER, text);
}
