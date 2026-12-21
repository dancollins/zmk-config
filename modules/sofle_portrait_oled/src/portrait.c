/*
 * Portrait drawing surface for the Sofle's 128x32 SSD1306 OLED.
 * See portrait.h for how it works.
 *
 * SPDX-License-Identifier: MIT
 */

#include <ctype.h>
#include <string.h>

#include "glyphs.h"
#include "portrait.h"

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_ROTATION_90)
#define PORTRAIT_ROTATION LV_DISPLAY_ROTATION_90
#else
#define PORTRAIT_ROTATION LV_DISPLAY_ROTATION_270
#endif

/* Bitmaps: bit 31 = leftmost pixel. */
#define ROW(bits, width) ((uint32_t)(bits) << (32 - (width)))

/* Bluetooth rune, 7 x 11. */
static const uint32_t bt_rune[] = {
    ROW(0b0001000, 7), ROW(0b0001100, 7), ROW(0b0001010, 7), ROW(0b1001001, 7),
    ROW(0b0101010, 7), ROW(0b0011100, 7), ROW(0b0101010, 7), ROW(0b1001001, 7),
    ROW(0b0001010, 7), ROW(0b0001100, 7), ROW(0b0001000, 7),
};

/* Lightning bolt, 5 x 7. */
static const uint32_t bolt[] = {
    ROW(0b00011, 5), ROW(0b00110, 5), ROW(0b01100, 5), ROW(0b11111, 5),
    ROW(0b00110, 5), ROW(0b01100, 5), ROW(0b11000, 5),
};

static uint8_t lit_level;
static uint8_t dark_level;

void portrait_init(struct portrait_surface *s, lv_obj_t *parent) {
    lit_level = lv_color_luminance(OLED_LIT);
    dark_level = lv_color_luminance(OLED_DARK);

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
    /* Renders any queued draw task into the portrait buffer. */
    lv_canvas_finish_layer(s->draw_canvas, &s->layer);

    const lv_draw_buf_t *src = lv_canvas_get_draw_buf(s->draw_canvas);
    lv_draw_buf_t *dst = lv_canvas_get_draw_buf(s->shown_canvas);

    const uint32_t stride = dst->header.stride;

    lv_draw_sw_rotate(src->data, s->next_buf, PORTRAIT_W, PORTRAIT_H, src->header.stride,
                      stride, PORTRAIT_ROTATION, PORTRAIT_CF);

    /* Find the box of landscape pixels that changed. Every update goes over
     * I2C to the panel, so redrawing only that box keeps layer changes quick:
     * a new layer glyph is about a quarter of the screen. */
    int32_t x1 = PORTRAIT_H, y1 = PORTRAIT_W, x2 = -1, y2 = -1;
    for (int32_t y = 0; y < PORTRAIT_W; y++) {
        const uint8_t *now = s->next_buf + y * stride;
        const uint8_t *was = dst->data + y * stride;
        if (memcmp(now, was, PORTRAIT_H) == 0) {
            continue;
        }
        y1 = MIN(y1, y);
        y2 = y;
        for (int32_t x = 0; x < PORTRAIT_H; x++) {
            if (now[x] != was[x]) {
                x1 = MIN(x1, x);
                x2 = MAX(x2, x);
            }
        }
    }

    if (x2 < 0) {
        return; /* nothing changed */
    }

    memcpy(dst->data, s->next_buf, stride * PORTRAIT_W);

    /* The canvas sits at (0, 0), so its pixels are screen coordinates. The
     * display driver rounds the box out to whole 8-row pages. */
    lv_area_t area = {x1, y1, x2, y2};
    lv_obj_invalidate_area(s->shown_canvas, &area);
}

/* ---- pixels ------------------------------------------------------------- */

void portrait_px(struct portrait_surface *s, int32_t x, int32_t y, enum portrait_px op) {
    if (x < 0 || x >= PORTRAIT_W || y < 0 || y >= PORTRAIT_H) {
        return;
    }

    lv_draw_buf_t *buf = lv_canvas_get_draw_buf(s->draw_canvas);
    uint8_t *p = buf->data + y * buf->header.stride + x;

    switch (op) {
    case PX_LIT:
        *p = lit_level;
        break;
    case PX_DARK:
        *p = dark_level;
        break;
    case PX_XOR:
        *p = (*p == lit_level) ? dark_level : lit_level;
        break;
    }
}

void portrait_rect(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                   enum portrait_px op) {
    for (int32_t j = 0; j < h; j++) {
        for (int32_t i = 0; i < w; i++) {
            portrait_px(s, x + i, y + j, op);
        }
    }
}

void portrait_frame(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                    enum portrait_px op) {
    for (int32_t i = 0; i < w; i++) {
        portrait_px(s, x + i, y, op);
        portrait_px(s, x + i, y + h - 1, op);
    }
    for (int32_t j = 1; j < h - 1; j++) {
        portrait_px(s, x, y + j, op);
        portrait_px(s, x + w - 1, y + j, op);
    }
}

void portrait_bitmap(struct portrait_surface *s, int32_t x, int32_t y, int32_t w, int32_t h,
                     const uint32_t *rows, enum portrait_px op) {
    for (int32_t j = 0; j < h; j++) {
        for (int32_t i = 0; i < w && i < 32; i++) {
            if (rows[j] & (UINT32_C(1) << (31 - i))) {
                portrait_px(s, x + i, y + j, op);
            }
        }
    }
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
     * often pass a stack buffer. Render now, then reopen the layer, so the
     * pixel helpers above never race a queued task. */
    lv_canvas_finish_layer(s->draw_canvas, &s->layer);
    lv_canvas_init_layer(s->draw_canvas, &s->layer);
}

/* ---- the Sofle screen's pieces ---------------------------------------- */

void portrait_battery(struct portrait_surface *s, int32_t y, uint8_t level, bool charging) {
    if (level > 100) {
        level = 100;
    }

    /* Body 28 x 13, terminal 2 x 5 on the right: 30 px wide in all. */
    portrait_frame(s, 0, y, 28, 13, PX_LIT);
    portrait_rect(s, 28, y + 4, 2, 5, PX_LIT);

    /* Fill inside a 1 px gap: up to 24 x 9. */
    int32_t fill = (level * 24 + 50) / 100;
    portrait_rect(s, 2, y + 2, fill, 9, PX_LIT);

    /* The bolt flips whatever is under it, so it shows on the fill and on
     * the empty part alike. */
    if (charging) {
        portrait_bitmap(s, 11, y + 3, 5, ARRAY_SIZE(bolt), bolt, PX_XOR);
    }
}

void portrait_bt_crossed(struct portrait_surface *s, int32_t x, int32_t y) {
    portrait_bitmap(s, x + 1, y + 1, 7, ARRAY_SIZE(bt_rune), bt_rune, PX_LIT);

    /* A 2 px stroke from bottom-left to top-right, with a 1 px dark edge on
     * each side so it reads against the rune. */
    for (int32_t j = 0; j < 13; j++) {
        int32_t sx = x + 7 - (j * 7 + 6) / 12;
        portrait_px(s, sx - 1, y + j, PX_DARK);
        portrait_px(s, sx, y + j, PX_LIT);
        portrait_px(s, sx + 1, y + j, PX_LIT);
        portrait_px(s, sx + 2, y + j, PX_DARK);
    }
}

void portrait_glyph(struct portrait_surface *s, int32_t y, const uint32_t *glyph) {
    if (glyph != NULL) {
        portrait_bitmap(s, 0, y, GLYPH_SIZE, GLYPH_SIZE, glyph, PX_LIT);
    }
}

void portrait_caps(struct portrait_surface *s, int32_t y) {
    portrait_rect(s, 0, y, PORTRAIT_W, 11, PX_LIT);
    portrait_text(s, 0, y + 2, PORTRAIT_W, &lv_font_unscii_8, OLED_DARK, LV_TEXT_ALIGN_CENTER,
                  "CAPS");
}

/* ---- layer glyph lookup ------------------------------------------------ */

const uint32_t *sofle_layer_glyph(uint8_t layer) {
    static const char lut[] = CONFIG_SOFLE_PORTRAIT_OLED_LAYER_GLYPHS;

    if (layer >= sizeof(lut) - 1) {
        return NULL;
    }

    const char ch = toupper((unsigned char)lut[layer]);
    const char *hit = strchr(sofle_glyph_chars, ch);
    if (ch == ' ' || hit == NULL) {
        return NULL;
    }

    return sofle_glyphs[hit - sofle_glyph_chars];
}
