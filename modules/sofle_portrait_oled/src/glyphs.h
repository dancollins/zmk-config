/*
 * Layer glyphs: a 31x31 lit circle with a letter or digit cut out.
 * The bitmaps are generated into glyphs.c by tools/gen_glyphs.py.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#define GLYPH_SIZE 31

extern const char sofle_glyph_chars[];
extern const uint32_t sofle_glyphs[][GLYPH_SIZE];

/*
 * The glyph for a keymap layer index, from CONFIG_SOFLE_PORTRAIT_OLED_LAYER_GLYPHS
 * (one character per layer). NULL when that layer shows nothing.
 */
const uint32_t *sofle_layer_glyph(uint8_t layer);
