/*
 * Status screen for the peripheral (right) half, drawn in portrait.
 *
 * The right half only knows its own battery and whether it is linked to the
 * left half. Adapted from ZMK's nice!view peripheral widget:
 * zmk/app/boards/shields/nice_view/widgets/peripheral_status.c.
 *
 *   y   0-13   link to the left half: Bluetooth symbol, or X when not linked
 *   y  27-50   battery icon and percentage
 *   y  54      divider
 *   y  58-127  "SOFLE", one letter per line
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/usb.h>

#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
#include <zmk/split/bluetooth/peripheral.h>
#endif

#include "portrait.h"
#include "status.h"

static struct {
    uint8_t battery;
    bool charging;
    bool linked;
} view;

static struct portrait_surface surface;
static bool ready;

static void redraw(void) {
    if (!ready) {
        return;
    }

    portrait_begin(&surface);

    portrait_text(&surface, 0, 0, PORTRAIT_W, &lv_font_montserrat_12, OLED_LIT,
                  LV_TEXT_ALIGN_CENTER, view.linked ? LV_SYMBOL_BLUETOOTH : LV_SYMBOL_CLOSE);
    portrait_battery(&surface, 27, view.battery, view.charging);
    portrait_hline(&surface, 0, 54, PORTRAIT_W, OLED_LIT);
    /* One letter per line on a 13 px pitch (tighter than the font's own line
     * height) so all five fit between the divider and the bottom edge. */
    static const char *const letters[] = {"S", "O", "F", "L", "E"};
    for (int i = 0; i < ARRAY_SIZE(letters); i++) {
        portrait_text(&surface, 0, 58 + i * 13, PORTRAIT_W, &lv_font_montserrat_12, OLED_LIT,
                      LV_TEXT_ALIGN_CENTER, letters[i]);
    }

    portrait_commit(&surface);
}

/* ---- battery ---------------------------------------------------------- */

struct battery_state {
    uint8_t level;
    bool usb_present;
};

static void battery_update_cb(struct battery_state state) {
    view.battery = state.level;
    view.charging = state.usb_present;
    redraw();
}

static struct battery_state battery_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);

    return (struct battery_state){
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_present = zmk_usb_is_powered(),
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(sofle_battery, struct battery_state, battery_update_cb,
                            battery_get_state)
ZMK_SUBSCRIPTION(sofle_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(sofle_battery, zmk_usb_conn_state_changed);
#endif

/* ---- link to the left half -------------------------------------------- */

struct link_state {
    bool linked;
};

static void link_update_cb(struct link_state state) {
    view.linked = state.linked;
    redraw();
}

static struct link_state link_get_state(const zmk_event_t *eh) {
    const struct zmk_split_peripheral_status_changed *ev =
        as_zmk_split_peripheral_status_changed(eh);

    if (ev != NULL) {
        return (struct link_state){.linked = ev->connected};
    }

#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
    return (struct link_state){.linked = zmk_split_bt_peripheral_is_connected()};
#else
    return (struct link_state){.linked = false};
#endif
}

ZMK_DISPLAY_WIDGET_LISTENER(sofle_link, struct link_state, link_update_cb, link_get_state)
ZMK_SUBSCRIPTION(sofle_link, zmk_split_peripheral_status_changed);

/* ---- setup ------------------------------------------------------------ */

void sofle_status_init(lv_obj_t *screen) {
    portrait_init(&surface, screen);

    sofle_battery_init();
    sofle_link_init();

    ready = true;
    redraw();
}
