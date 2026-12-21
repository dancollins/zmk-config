/*
 * ZMK calls zmk_display_status_screen() when
 * CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y. Based on the nice!view shield's
 * custom_status_screen.c.
 *
 * SPDX-License-Identifier: MIT
 */

#include <lvgl.h>

#include "status.h"

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    sofle_status_init(screen);
    return screen;
}
