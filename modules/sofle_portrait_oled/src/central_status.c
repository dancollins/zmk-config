/*
 * Status screen for the central (left) half, drawn in portrait.
 *
 * The event wiring (battery, output/BLE profile, layer) is adapted from ZMK's
 * nice!view widget: zmk/app/boards/shields/nice_view/widgets/status.c.
 *
 *   y   0-13   connection: USB symbol, or Bluetooth symbol + profile number
 *   y  16-23   the five BLE profiles: filled = connected, outline = paired,
 *              dot = empty; the selected one is underlined
 *   y  27-50   battery icon and percentage
 *   y  54      divider
 *   y  58-110  layer name (wraps)
 *   y 115-126  CAPS marker while Caps Lock is on (optional)
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/usb.h>

#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#endif

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_CAPS_LOCK)
#include <dt-bindings/zmk/hid_indicators.h>
#include <zmk/events/hid_indicators_changed.h>
#include <zmk/hid_indicators.h>
#endif

#include "portrait.h"
#include "status.h"

#define PROFILE_SLOTS 5

/* Everything the screen shows. Only touched from the display work queue. */
static struct {
    uint8_t battery;
    bool charging;

    struct zmk_endpoint_instance endpoint;
    int active_profile;
    bool profile_connected[PROFILE_SLOTS];
    bool profile_bonded[PROFILE_SLOTS];

    zmk_keymap_layer_index_t layer_index;
    const char *layer_name;

    bool caps_lock;
} view;

static struct portrait_surface surface;
static bool ready;

static void draw_connection(void) {
    char text[16] = {};

    switch (view.endpoint.transport) {
    case ZMK_TRANSPORT_USB:
        snprintf(text, sizeof(text), LV_SYMBOL_USB);
        break;
    case ZMK_TRANSPORT_BLE:
        snprintf(text, sizeof(text), LV_SYMBOL_BLUETOOTH "%d", view.active_profile + 1);
        break;
    default:
        snprintf(text, sizeof(text), LV_SYMBOL_CLOSE);
        break;
    }

    portrait_text(&surface, 0, 0, PORTRAIT_W, &lv_font_montserrat_12, OLED_LIT,
                  LV_TEXT_ALIGN_CENTER, text);
}

#if IS_ENABLED(CONFIG_ZMK_BLE)
static void draw_profiles(void) {
    const int32_t y = 16;

    for (int i = 0; i < PROFILE_SLOTS; i++) {
        const int32_t x = 1 + i * 6;

        if (view.profile_connected[i]) {
            portrait_rect(&surface, x, y, 5, 5, OLED_LIT);
        } else if (view.profile_bonded[i]) {
            portrait_frame(&surface, x, y, 5, 5, OLED_LIT);
        } else {
            portrait_rect(&surface, x + 2, y + 2, 1, 1, OLED_LIT);
        }

        if (i == view.active_profile) {
            portrait_hline(&surface, x, y + 7, 5, OLED_LIT);
        }
    }
}
#endif

static void draw_layer(void) {
    char fallback[12];
    const char *name = view.layer_name;

    if (name == NULL || name[0] == '\0') {
        snprintf(fallback, sizeof(fallback), "L%d", view.layer_index);
        name = fallback;
    }

    portrait_text(&surface, 0, 58, PORTRAIT_W, &lv_font_montserrat_12, OLED_LIT,
                  LV_TEXT_ALIGN_CENTER, name);
}

static void draw_caps(void) {
    if (!view.caps_lock) {
        return;
    }

    portrait_rect(&surface, 0, 115, PORTRAIT_W, 12, OLED_LIT);
    portrait_text(&surface, 0, 117, PORTRAIT_W, &lv_font_unscii_8, OLED_DARK,
                  LV_TEXT_ALIGN_CENTER, "CAPS");
}

static void redraw(void) {
    if (!ready) {
        return;
    }

    portrait_begin(&surface);

    draw_connection();
#if IS_ENABLED(CONFIG_ZMK_BLE)
    draw_profiles();
#endif
    portrait_battery(&surface, 27, view.battery, view.charging);
    portrait_hline(&surface, 0, 54, PORTRAIT_W, OLED_LIT);
    draw_layer();
    draw_caps();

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

/* ---- output: USB / BLE profile ---------------------------------------- */

struct output_state {
    struct zmk_endpoint_instance endpoint;
    int active_profile;
    bool connected[PROFILE_SLOTS];
    bool bonded[PROFILE_SLOTS];
};

static void output_update_cb(struct output_state state) {
    view.endpoint = state.endpoint;
    view.active_profile = state.active_profile;
    memcpy(view.profile_connected, state.connected, sizeof(view.profile_connected));
    memcpy(view.profile_bonded, state.bonded, sizeof(view.profile_bonded));
    redraw();
}

static struct output_state output_get_state(const zmk_event_t *_eh) {
    struct output_state state = {
        .endpoint = zmk_endpoint_get_selected(),
    };

#if IS_ENABLED(CONFIG_ZMK_BLE)
    state.active_profile = zmk_ble_active_profile_index();
    for (int i = 0; i < MIN(PROFILE_SLOTS, ZMK_BLE_PROFILE_COUNT); ++i) {
        state.connected[i] = zmk_ble_profile_is_connected(i);
        state.bonded[i] = !zmk_ble_profile_is_open(i);
    }
#endif

    return state;
}

ZMK_DISPLAY_WIDGET_LISTENER(sofle_output, struct output_state, output_update_cb,
                            output_get_state)
ZMK_SUBSCRIPTION(sofle_output, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(sofle_output, zmk_usb_conn_state_changed);
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(sofle_output, zmk_ble_active_profile_changed);
#endif

/* ---- layer ------------------------------------------------------------ */

struct layer_state {
    zmk_keymap_layer_index_t index;
    const char *name;
};

static void layer_update_cb(struct layer_state state) {
    view.layer_index = state.index;
    view.layer_name = state.name;
    redraw();
}

static struct layer_state layer_get_state(const zmk_event_t *eh) {
    zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();

    return (struct layer_state){
        .index = index,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index)),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(sofle_layer, struct layer_state, layer_update_cb, layer_get_state)
ZMK_SUBSCRIPTION(sofle_layer, zmk_layer_state_changed);

/* ---- caps lock -------------------------------------------------------- */

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_CAPS_LOCK)

struct caps_state {
    bool on;
};

static void caps_update_cb(struct caps_state state) {
    view.caps_lock = state.on;
    redraw();
}

static struct caps_state caps_get_state(const zmk_event_t *eh) {
    return (struct caps_state){
        .on = (zmk_hid_indicators_get_current_profile() & HID_INDICATOR_CAPS_LOCK) != 0,
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(sofle_caps, struct caps_state, caps_update_cb, caps_get_state)
ZMK_SUBSCRIPTION(sofle_caps, zmk_hid_indicators_changed);

#endif

/* ---- setup ------------------------------------------------------------ */

void sofle_status_init(lv_obj_t *screen) {
    portrait_init(&surface, screen);

    /* Each *_init() reads the current state and runs its callback once.
     * Hold off drawing until all of them have filled in `view`. */
    sofle_battery_init();
    sofle_output_init();
    sofle_layer_init();
#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_CAPS_LOCK)
    sofle_caps_init();
#endif

    ready = true;
    redraw();
}
