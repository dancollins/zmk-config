/*
 * Entry point shared by the central (left) and peripheral (right) screens.
 * Only one of central_status.c / peripheral_status.c is built per half.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <lvgl.h>

void sofle_status_init(lv_obj_t *screen);
