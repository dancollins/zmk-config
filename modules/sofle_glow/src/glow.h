/*
 * Sofle per-key RGB. Same commands as ZMK's rgb_underglow, plus the
 * "keys" effect. Adapted from ZMK (MIT, Copyright (c) 2020 The ZMK
 * Contributors).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

struct glow_hsb {
    uint16_t h;
    uint8_t s;
    uint8_t b;
};

int glow_toggle(void);
int glow_get_state(bool *on);
int glow_on(void);
int glow_off(void);
int glow_calc_effect(int direction);
int glow_select_effect(int effect);
int glow_cycle_effect(int direction);
struct glow_hsb glow_calc_hue(int direction);
struct glow_hsb glow_calc_sat(int direction);
struct glow_hsb glow_calc_brt(int direction);
int glow_change_hue(int direction);
int glow_change_sat(int direction);
int glow_change_brt(int direction);
int glow_change_spd(int direction);
int glow_set_hsb(struct glow_hsb color);

/* Sent by the left half to both halves, never bound to a key. param2 is 1
 * while SOFLE_GLOW_LAYER is the top layer. Clear of ZMK's RGB_*_CMD range. */
#define GLOW_LAYER_CMD 0x100
int glow_set_layer_active(bool active);
