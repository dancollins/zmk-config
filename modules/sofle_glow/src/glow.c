/*
 * Sofle per-key RGB for the SK6812 Mini-E chain (one LED under each key).
 *
 * Effects 0-3 are ZMK's solid, breathe, spectrum and swirl, adapted from
 * app/src/rgb_underglow.c (MIT, Copyright (c) 2020 The ZMK Contributors).
 * Effect 4, "keys", gives each LED a role: rainbow (SOFLE_GLOW_RAINBOW_KEYS),
 * accent (SOFLE_GLOW_ACCENT_KEYS) or base (every other key, dark unless
 * SOFLE_GLOW_BASE_LIT). Brightness and
 * speed come from the usual commands; hue and saturation come from Kconfig.
 * On top of any effect, SOFLE_GLOW_LAYER_KEYS light up while one chosen layer
 * is active (sent to both halves by src/behavior_glow.c).
 * To add an effect: write a function that fills pixels[], add it to
 * effects[] and raise SOFLE_GLOW_EFF_START's range in Kconfig.
 */

#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/logging/log.h>

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <drivers/ext_power.h>
#include <zmk/activity.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/workqueue.h>

#include "glow.h"

LOG_MODULE_REGISTER(sofle_glow, CONFIG_ZMK_LOG_LEVEL);

#if !DT_HAS_CHOSEN(zmk_underglow)
#error "sofle_glow needs a zmk,underglow chosen node"
#endif

#define STRIP_CHOSEN DT_CHOSEN(zmk_underglow)
#define NUM_PIXELS DT_PROP(STRIP_CHOSEN, chain_length)

#define HUE_MAX 360
#define SAT_MAX 100
#define BRT_MAX 100
#define TICK_MS 50

/* Saved to flash as-is: change the layout and the saved copy is ignored. */
struct glow_state {
    struct glow_hsb color;
    uint8_t speed;
    uint8_t effect;
    uint16_t step;
    bool on;
};

static const struct device *const strip = DEVICE_DT_GET(STRIP_CHOSEN);
static struct led_rgb pixels[NUM_PIXELS];
static struct led_rgb shown[NUM_PIXELS];
static bool shown_valid;
enum key_role { ROLE_BASE, ROLE_ACCENT, ROLE_RAINBOW };
static uint8_t key_role[NUM_PIXELS];
static struct glow_state state;
static bool idle;
static uint8_t layer_key[NUM_PIXELS];
static bool layer_active;

#if IS_ENABLED(CONFIG_SOFLE_GLOW_EXT_POWER) || IS_ENABLED(CONFIG_SOFLE_GLOW_VCC_ON_AT_BOOT)
static const struct device *const ext_power = DEVICE_DT_GET(DT_INST(0, zmk_ext_power_generic));
#endif

/* ---- colour helpers (from ZMK) ---- */

static struct glow_hsb scale_min_max(struct glow_hsb hsb) {
    hsb.b = CONFIG_SOFLE_GLOW_BRT_MIN +
            (CONFIG_SOFLE_GLOW_BRT_MAX - CONFIG_SOFLE_GLOW_BRT_MIN) * hsb.b / BRT_MAX;
    return hsb;
}

static struct glow_hsb scale_zero_max(struct glow_hsb hsb) {
    hsb.b = hsb.b * CONFIG_SOFLE_GLOW_BRT_MAX / BRT_MAX;
    return hsb;
}

static struct led_rgb hsb_to_rgb(struct glow_hsb hsb) {
    float r = 0, g = 0, b = 0;
    uint8_t i = hsb.h / 60;
    float v = hsb.b / ((float)BRT_MAX);
    float s = hsb.s / ((float)SAT_MAX);
    float f = hsb.h / ((float)HUE_MAX) * 6 - i;
    float p = v * (1 - s);
    float q = v * (1 - f * s);
    float t = v * (1 - (1 - f) * s);

    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    case 5: r = v; g = p; b = q; break;
    }

    return (struct led_rgb){.r = r * 255, .g = g * 255, .b = b * 255};
}

/* ---- effects ---- */

static void effect_solid(void) {
    struct led_rgb c = hsb_to_rgb(scale_min_max(state.color));
    for (int i = 0; i < NUM_PIXELS; i++) {
        pixels[i] = c;
    }
}

static void effect_breathe(void) {
    struct glow_hsb hsb = state.color;
    hsb.b = abs(state.step - 1200) / 12;
    struct led_rgb c = hsb_to_rgb(scale_zero_max(hsb));
    for (int i = 0; i < NUM_PIXELS; i++) {
        pixels[i] = c;
    }
    state.step += state.speed * 10;
    if (state.step > 2400) {
        state.step = 0;
    }
}

static void effect_spectrum(void) {
    struct glow_hsb hsb = state.color;
    hsb.h = state.step;
    struct led_rgb c = hsb_to_rgb(scale_min_max(hsb));
    for (int i = 0; i < NUM_PIXELS; i++) {
        pixels[i] = c;
    }
    state.step = (state.step + state.speed) % HUE_MAX;
}

static void effect_swirl(void) {
    for (int i = 0; i < NUM_PIXELS; i++) {
        struct glow_hsb hsb = state.color;
        hsb.h = (HUE_MAX / NUM_PIXELS * i + state.step) % HUE_MAX;
        pixels[i] = hsb_to_rgb(scale_min_max(hsb));
    }
    state.step = (state.step + state.speed * 2) % HUE_MAX;
}

/* Rainbow, accent or base colour per LED, at the current brightness. */
static void effect_keys(void) {
    uint8_t b = state.color.b;
#if IS_ENABLED(CONFIG_SOFLE_GLOW_BASE_LIT)
    struct led_rgb base = hsb_to_rgb(scale_min_max(
        (struct glow_hsb){CONFIG_SOFLE_GLOW_BASE_HUE, CONFIG_SOFLE_GLOW_BASE_SAT, b}));
#else
    struct led_rgb base = {0};
#endif
    struct led_rgb accent = hsb_to_rgb(scale_min_max(
        (struct glow_hsb){CONFIG_SOFLE_GLOW_ACCENT_HUE, CONFIG_SOFLE_GLOW_ACCENT_SAT, b}));
    struct led_rgb rainbow = hsb_to_rgb(scale_min_max((struct glow_hsb){state.step % HUE_MAX, 100, b}));

    for (int i = 0; i < NUM_PIXELS; i++) {
        switch (key_role[i]) {
        case ROLE_RAINBOW: pixels[i] = rainbow; break;
        case ROLE_ACCENT: pixels[i] = accent; break;
        default: pixels[i] = base; break;
        }
    }
    state.step = (state.step + state.speed) % HUE_MAX;
}

static void (*const effects[])(void) = {
    effect_solid, effect_breathe, effect_spectrum, effect_swirl, effect_keys,
};
#define NUM_EFFECTS ARRAY_SIZE(effects)

BUILD_ASSERT(CONFIG_SOFLE_GLOW_EFF_START < ARRAY_SIZE(effects), "SOFLE_GLOW_EFF_START out of range");

/* While the chosen layer is active, its keys override the effect. */
static void overlay_layer_keys(void) {
    if (!layer_active) {
        return;
    }
    struct led_rgb c = hsb_to_rgb(scale_min_max((struct glow_hsb){
        CONFIG_SOFLE_GLOW_LAYER_HUE, CONFIG_SOFLE_GLOW_LAYER_SAT, state.color.b}));
    for (int i = 0; i < NUM_PIXELS; i++) {
        if (layer_key[i]) {
            pixels[i] = c;
        }
    }
}

/* ---- driving the strip ---- */

/* Send pixels[] only when it differs from what the LEDs already show, so
 * the static effects cost nothing between changes. */
static void show(void) {
    if (shown_valid && memcmp(pixels, shown, sizeof(pixels)) == 0) {
        return;
    }
    /* led_strip_update_rgb may rewrite the buffer it is given. */
    memcpy(shown, pixels, sizeof(pixels));
    int err = led_strip_update_rgb(strip, pixels, NUM_PIXELS);
    memcpy(pixels, shown, sizeof(pixels));
    shown_valid = err == 0;
    if (err < 0) {
        LOG_ERR("Failed to update the LED strip (%d)", err);
    }
}

static void tick_work_cb(struct k_work *work) {
    effects[state.effect]();
    overlay_layer_keys();
    show();
}
K_WORK_DEFINE(tick_work, tick_work_cb);

static void tick_timer_cb(struct k_timer *timer) {
    k_work_submit_to_queue(zmk_workqueue_lowprio_work_q(), &tick_work);
}
K_TIMER_DEFINE(tick_timer, tick_timer_cb, NULL);

static void dark_work_cb(struct k_work *work) {
    memset(pixels, 0, sizeof(pixels));
    show();
}
K_WORK_DEFINE(dark_work, dark_work_cb);

/* Only switches power off if this module switched it on, so a boot with
 * the LEDs off leaves &ext_power's own saved setting alone. */
static void set_ext_power(bool enable) {
#if IS_ENABLED(CONFIG_SOFLE_GLOW_EXT_POWER)
    static bool powered;
    if (!device_is_ready(ext_power) || (!enable && !powered)) {
        return;
    }
    powered = enable;
    int rc = enable ? ext_power_enable(ext_power) : ext_power_disable(ext_power);
    if (rc != 0) {
        LOG_ERR("Unable to switch EXT_POWER: %d", rc);
    }
#endif
}

/* Light up or go dark to match state.on and idle. Does not save anything.
 * Idle only sends black: the OLED shares VCC, so idle never cuts it. */
static void apply(void) {
    if (state.on && !idle) {
        set_ext_power(true);
        /* The LEDs may have lost power, so resend even an unchanged frame. */
        shown_valid = false;
        k_timer_start(&tick_timer, K_NO_WAIT, K_MSEC(TICK_MS));
    } else {
        k_timer_stop(&tick_timer);
        k_work_submit_to_queue(zmk_workqueue_lowprio_work_q(), &dark_work);
        if (!state.on) {
            set_ext_power(false);
        }
    }
}

/* ---- settings ---- */

#if IS_ENABLED(CONFIG_SETTINGS)
static int glow_settings_set(const char *name, size_t len, settings_read_cb read_cb,
                             void *cb_arg) {
    const char *next;
    if (!settings_name_steq(name, "state", &next) || next) {
        return -ENOENT;
    }
    if (len != sizeof(state)) {
        return -EINVAL;
    }
    struct glow_state loaded;
    int rc = read_cb(cb_arg, &loaded, sizeof(loaded));
    if (rc < 0) {
        return rc;
    }
    if (loaded.effect >= NUM_EFFECTS) {
        loaded.effect = CONFIG_SOFLE_GLOW_EFF_START;
    }
    state = loaded;
    apply();
    return 0;
}

/* Runs after every saved setting, &ext_power's included, has loaded. */
static int glow_settings_commit(void) {
#if IS_ENABLED(CONFIG_SOFLE_GLOW_VCC_ON_AT_BOOT)
    if (device_is_ready(ext_power)) {
        ext_power_enable(ext_power);
    }
#endif
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(sofle_glow, "rgb/glow", NULL, glow_settings_set,
                               glow_settings_commit, NULL);

static void save_work_cb(struct k_work *work) {
    settings_save_one("rgb/glow/state", &state, sizeof(state));
}
static K_WORK_DELAYABLE_DEFINE(save_work, save_work_cb);
#endif

static int save_state(void) {
#if IS_ENABLED(CONFIG_SETTINGS)
    int ret = k_work_reschedule(&save_work, K_MSEC(CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE));
    return MIN(ret, 0);
#else
    return 0;
#endif
}

/* ---- init ---- */

/* Set out[n - 1] to value for each chain position n in the list. */
static void parse_keys(const char *list, uint8_t *out, uint8_t value) {
    const char *p = list;
    while (*p) {
        if (!isdigit((unsigned char)*p)) {
            p++;
            continue;
        }
        char *end;
        long n = strtol(p, &end, 10);
        if (n >= 1 && n <= NUM_PIXELS) {
            out[n - 1] = value;
        } else {
            LOG_WRN("sofle_glow: LED %ld is not 1-%d", n, NUM_PIXELS);
        }
        p = end;
    }
}

static int glow_init(void) {
    if (!device_is_ready(strip)) {
        LOG_ERR("LED strip not ready");
        return -ENODEV;
    }

    parse_keys(CONFIG_SOFLE_GLOW_ACCENT_KEYS, key_role, ROLE_ACCENT);
    parse_keys(CONFIG_SOFLE_GLOW_RAINBOW_KEYS, key_role, ROLE_RAINBOW);
    parse_keys(CONFIG_SOFLE_GLOW_LAYER_KEYS, layer_key, 1);

    state = (struct glow_state){
        .color = {.h = CONFIG_SOFLE_GLOW_HUE_START,
                  .s = CONFIG_SOFLE_GLOW_SAT_START,
                  .b = CONFIG_SOFLE_GLOW_BRT_START},
        .speed = CONFIG_SOFLE_GLOW_SPD_START,
        .effect = CONFIG_SOFLE_GLOW_EFF_START,
        .on = IS_ENABLED(CONFIG_SOFLE_GLOW_ON_START),
    };

    /* Saved settings, if any, are loaded later and call apply() again. */
    apply();
    return 0;
}

SYS_INIT(glow_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

/* ---- commands ---- */

int glow_get_state(bool *on) {
    *on = state.on;
    return 0;
}

int glow_on(void) {
    state.on = true;
    state.step = 0;
    apply();
    return save_state();
}

int glow_off(void) {
    state.on = false;
    apply();
    return save_state();
}

int glow_toggle(void) { return state.on ? glow_off() : glow_on(); }

int glow_calc_effect(int direction) {
    return (state.effect + NUM_EFFECTS + direction) % NUM_EFFECTS;
}

int glow_select_effect(int effect) {
    if (effect < 0 || effect >= NUM_EFFECTS) {
        return -EINVAL;
    }
    state.effect = effect;
    state.step = 0;
    return save_state();
}

int glow_cycle_effect(int direction) { return glow_select_effect(glow_calc_effect(direction)); }

int glow_set_hsb(struct glow_hsb color) {
    if (color.h > HUE_MAX || color.s > SAT_MAX || color.b > BRT_MAX) {
        return -ENOTSUP;
    }
    state.color = color;
    return save_state();
}

struct glow_hsb glow_calc_hue(int direction) {
    struct glow_hsb c = state.color;
    c.h = (c.h + HUE_MAX + direction * CONFIG_SOFLE_GLOW_HUE_STEP) % HUE_MAX;
    return c;
}

struct glow_hsb glow_calc_sat(int direction) {
    struct glow_hsb c = state.color;
    c.s = CLAMP(c.s + direction * CONFIG_SOFLE_GLOW_SAT_STEP, 0, SAT_MAX);
    return c;
}

struct glow_hsb glow_calc_brt(int direction) {
    struct glow_hsb c = state.color;
    c.b = CLAMP(c.b + direction * CONFIG_SOFLE_GLOW_BRT_STEP, 0, BRT_MAX);
    return c;
}

int glow_change_hue(int direction) { return glow_set_hsb(glow_calc_hue(direction)); }
int glow_change_sat(int direction) { return glow_set_hsb(glow_calc_sat(direction)); }
int glow_change_brt(int direction) { return glow_set_hsb(glow_calc_brt(direction)); }

int glow_change_spd(int direction) {
    state.speed = CLAMP(state.speed + direction, 1, 5);
    return save_state();
}

/* The next tick, at most TICK_MS away, shows it. Not saved. */
int glow_set_layer_active(bool active) {
    layer_active = active;
    return 0;
}

/* ---- idle, like the screen ---- */

#if IS_ENABLED(CONFIG_SOFLE_GLOW_AUTO_OFF_IDLE)
static int glow_activity_listener(const zmk_event_t *eh) {
    bool now_idle = zmk_activity_get_state() != ZMK_ACTIVITY_ACTIVE;
    if (now_idle != idle) {
        idle = now_idle;
        apply();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(sofle_glow, glow_activity_listener);
ZMK_SUBSCRIPTION(sofle_glow, zmk_activity_state_changed);
#endif
