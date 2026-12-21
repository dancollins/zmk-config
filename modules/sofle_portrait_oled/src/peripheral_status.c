/*
 * Status screen for the peripheral (right) half, drawn in portrait.
 *
 * Adapted from ZMK's nice!view peripheral widget:
 * zmk/app/boards/shields/nice_view/widgets/peripheral_status.c.
 *
 * Laid out like the left half, and like it shows nothing while things are
 * normal. ZMK keeps layer state on the left half only, so there is no layer
 * glyph here.
 *
 *   y   1-13   crossed-out Bluetooth symbol while not linked to the left half
 *   y 114-126  battery icon; a bolt is cut into it while charging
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

#define Y_LINK 1
#define Y_BATTERY 114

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

    if (!view.linked) {
        portrait_bt_crossed(&surface, 11, Y_LINK);
    }
    portrait_battery(&surface, Y_BATTERY, view.battery, view.charging);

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
