/*
 * Status screen for the central (left) half, drawn in portrait.
 *
 * The event wiring (battery, output/BLE profile, layer) is adapted from ZMK's
 * nice!view central widget: zmk/app/boards/shields/nice_view/widgets/status.c.
 *
 * Nothing is shown while things are normal; marks appear only when they say
 * something:
 *
 *   y   1-13   USB symbol when the output is USB; on Bluetooth, nothing
 *              while the profile is connected, else a crossed-out Bluetooth
 *              symbol and the profile number it is waiting on
 *   y  29-59   layer glyph (none for the base layer)
 *   y  72-82   CAPS bar while Caps Lock is on (optional)
 *   y 114-126  battery icon; a bolt is cut into it while charging
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>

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

#include "glyphs.h"
#include "portrait.h"
#include "status.h"

#define Y_CONNECTION 1
#define Y_GLYPH 29
#define Y_CAPS 72
#define Y_BATTERY 114

/* Everything the screen shows. Only touched from the display work queue. */
static struct {
    uint8_t battery;
    bool charging;

    enum zmk_transport transport;
    int active_profile;
    bool profile_connected;

    zmk_keymap_layer_index_t layer_index;

    bool caps_lock;
} view;

static struct portrait_surface surface;
static bool ready;

static void draw_connection(void) {
    switch (view.transport) {
    case ZMK_TRANSPORT_USB:
        portrait_text(&surface, 0, Y_CONNECTION - 1, PORTRAIT_W, &lv_font_montserrat_12,
                      OLED_LIT, LV_TEXT_ALIGN_CENTER, LV_SYMBOL_USB);
        break;

    case ZMK_TRANSPORT_BLE:
        if (!view.profile_connected) {
            char num[12];
            snprintf(num, sizeof(num), "%d", view.active_profile + 1);
            portrait_bt_crossed(&surface, 4, Y_CONNECTION);
            portrait_text(&surface, 17, Y_CONNECTION, PORTRAIT_W - 17,
                          &lv_font_montserrat_12, OLED_LIT, LV_TEXT_ALIGN_LEFT, num);
        }
        break;

    default:
        portrait_bt_crossed(&surface, 11, Y_CONNECTION);
        break;
    }
}

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)

/* Timings of the previous update, in microseconds (F is a count). Shown on
 * the next redraw, so press and release a layer key: the numbers then
 * describe the press. */
static struct {
    uint32_t event_cyc;  /* when the layer event was raised */
    uint32_t commit_cyc; /* when the redraw finished */
    uint32_t refr_cyc, flush_cyc;
    uint32_t flushes_now, flush_us_now;
    uint32_t q_us, d_us, w_us, r_us, f, b_us;
} dbg;

static uint32_t cyc_us(uint32_t from) { return k_cyc_to_us_floor32(k_cycle_get_32() - from); }

static void dbg_display_cb(lv_event_t *e) {
    switch (lv_event_get_code(e)) {
    case LV_EVENT_REFR_START:
        dbg.refr_cyc = k_cycle_get_32();
        dbg.flushes_now = 0;
        dbg.flush_us_now = 0;
        break;
    case LV_EVENT_FLUSH_START:
        dbg.flush_cyc = k_cycle_get_32();
        dbg.flushes_now++;
        break;
    case LV_EVENT_FLUSH_FINISH:
        dbg.flush_us_now += cyc_us(dbg.flush_cyc);
        break;
    case LV_EVENT_REFR_READY:
        /* Refreshes with nothing to draw send no flush: keep the last real one. */
        if (dbg.flushes_now > 0 && dbg.commit_cyc != 0) {
            /* Only the refresh that follows a layer change is recorded. */
            dbg.w_us = k_cyc_to_us_floor32(dbg.refr_cyc - dbg.commit_cyc);
            dbg.commit_cyc = 0;
            dbg.r_us = cyc_us(dbg.refr_cyc);
            dbg.f = dbg.flushes_now;
            dbg.b_us = dbg.flush_us_now;
        }
        break;
    default:
        break;
    }
}

/* "D1.2" below 10 ms, "D123" below 1 s: four characters fit the width. */
static void dbg_line(int32_t y, char label, uint32_t us) {
    char text[8];
    if (us < 10000) {
        snprintf(text, sizeof(text), "%c%u.%u", label, us / 1000, (us / 100) % 10);
    } else if (us < 1000000) {
        snprintf(text, sizeof(text), "%c%u", label, us / 1000);
    } else {
        snprintf(text, sizeof(text), "%c>1s", label);
    }
    portrait_text(&surface, 0, y, PORTRAIT_W, &lv_font_unscii_8, OLED_LIT, LV_TEXT_ALIGN_LEFT,
                  text);
}

static void draw_debug(void) {
    char text[8];
    dbg_line(62, 'Q', dbg.q_us);
    dbg_line(70, 'D', dbg.d_us);
    dbg_line(78, 'W', dbg.w_us);
    dbg_line(86, 'R', dbg.r_us);
    snprintf(text, sizeof(text), "F%u", dbg.f);
    portrait_text(&surface, 0, 94, PORTRAIT_W, &lv_font_unscii_8, OLED_LIT, LV_TEXT_ALIGN_LEFT,
                  text);
    dbg_line(102, 'B', dbg.b_us);
}

#endif

static void redraw(void) {
    if (!ready) {
        return;
    }

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)
    const uint32_t start = k_cycle_get_32();
    const bool from_layer = dbg.event_cyc != 0;
    const uint32_t q_now = from_layer ? k_cyc_to_us_floor32(start - dbg.event_cyc) : 0;
    dbg.event_cyc = 0;
#endif

    portrait_begin(&surface);

    draw_connection();
    portrait_glyph(&surface, Y_GLYPH, sofle_layer_glyph(view.layer_index));
#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)
    draw_debug();
#else
    if (view.caps_lock) {
        portrait_caps(&surface, Y_CAPS);
    }
#endif
    portrait_battery(&surface, Y_BATTERY, view.battery, view.charging);

    portrait_commit(&surface);

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)
    /* Shown on the next redraw, alongside that update's refresh numbers. */
    if (from_layer) {
        dbg.q_us = q_now;
        dbg.d_us = cyc_us(start);
        dbg.commit_cyc = k_cycle_get_32();
    }
#endif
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
    enum zmk_transport transport;
    int active_profile;
    bool connected;
};

static void output_update_cb(struct output_state state) {
    view.transport = state.transport;
    view.active_profile = state.active_profile;
    view.profile_connected = state.connected;
    redraw();
}

static struct output_state output_get_state(const zmk_event_t *_eh) {
    struct output_state state = {
        .transport = zmk_endpoint_get_selected().transport,
    };

#if IS_ENABLED(CONFIG_ZMK_BLE)
    state.active_profile = zmk_ble_active_profile_index();
    state.connected = zmk_ble_active_profile_is_connected();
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
};

static void layer_update_cb(struct layer_state state) {
    view.layer_index = state.index;
    redraw();
}

static struct layer_state layer_get_state(const zmk_event_t *eh) {
#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)
    if (eh != NULL) {
        dbg.event_cyc = k_cycle_get_32();
    }
#endif
    return (struct layer_state){.index = zmk_keymap_highest_layer_active()};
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

#if IS_ENABLED(CONFIG_SOFLE_PORTRAIT_OLED_DEBUG_TIMING)
    lv_display_add_event_cb(lv_display_get_default(), dbg_display_cb, LV_EVENT_ALL, NULL);
#endif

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
