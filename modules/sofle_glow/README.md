# sofle_glow: per-key RGB for the Sofle Choc

Each switch footprint on this PCB has its own SK6812 Mini-E, 29 per half,
on one data chain. ZMK's `rgb_ug` can only paint the whole chain with one
effect; this module replaces it and can light single keys.

Bind it as `&glow` with the usual commands from `<dt-bindings/zmk/rgb.h>`
(`RGB_TOG`, `RGB_EFF`, `RGB_HUI`, `RGB_BRI`, ...). Like `rgb_ug` it runs on
both halves and keeps its state across reboots.

## Effects (`RGB_EFF` cycles them)

| # | Effect   | What it does |
|---|----------|--------------|
| 0 | solid    | every LED in the current colour |
| 1 | breathe  | every LED fading in and out |
| 2 | spectrum | every LED cycling through hues |
| 3 | swirl    | a rainbow moving along the chain |
| 4 | keys     | per-key colours: rainbow keys, accent keys, the rest dark (or a base colour) |

In "keys", the brightness and speed commands work as usual; the colours come
from the options below, so hue and saturation commands only change the other
effects. Put a key list in `sofle_left.conf` or `sofle_right.conf` to make the
halves differ (this config makes ESC a rainbow on the left only).

Over any effect, `CONFIG_SOFLE_GLOW_LAYER_KEYS` light up while one layer is
active (this config makes the Claude key orange on raise). ZMK tracks layers on
the left half only, so the left half tells the right one over the split link.

The LEDs go dark when ZMK goes idle (the same timeout that blanks the OLED)
and come back with the next key press (`CONFIG_SOFLE_GLOW_AUTO_OFF_IDLE`).
Idle only sends black: the OLED and the LEDs share the controller's switched
VCC pin, so the module never cuts that rail for idle.

To add an effect, write a function in `src/glow.c` that fills `pixels[]`,
add it to `effects[]`, and widen `SOFLE_GLOW_EFF_START`'s range in `Kconfig`.

## Chain order

Traced from the KiCad board. Data enters at the inner top key, next to the
controller, and snakes outwards. The same copper serves both halves, so a
position is the same key mirrored: 29 is ESC on the left half and the
top-right key on the right half.

Columns are counted from the outer edge (0) to the inner edge (5); thumbs
from the outer thumb (T0) to the angled inner thumb (T4).

| LED | Col, row | Left key | | LED | Col, row | Left key |
|----:|----------|----------|-|----:|----------|----------|
|  1  | 5, 0 | 5      | | 16 | T1   | LALT   |
|  2  | 5, 1 | T      | | 17 | T0   | LCTRL  |
|  3  | 5, 2 | G      | | 18 | 2, 3 | X      |
|  4  | 5, 3 | B      | | 19 | 2, 2 | S      |
|  5  | T4   | RET    | | 20 | 2, 1 | W      |
|  6  | T3   | LOWER  | | 21 | 2, 0 | 2      |
|  7  | T2   | LSHIFT | | 22 | 1, 0 | 1      |
|  8  | 4, 3 | V      | | 23 | 1, 1 | Q      |
|  9  | 4, 2 | F      | | 24 | 1, 2 | A      |
| 10  | 4, 1 | R      | | 25 | 1, 3 | Z      |
| 11  | 4, 0 | 4      | | 26 | 0, 3 | LGUI   |
| 12  | 3, 0 | 3      | | 27 | 0, 2 | TAB    |
| 13  | 3, 1 | E      | | 28 | 0, 1 | GRAVE  |
| 14  | 3, 2 | D      | | 29 | 0, 0 | ESC    |
| 15  | 3, 3 | C      | |    |      |        |

## Options

| Option | Default | |
|---|---|---|
| `CONFIG_SOFLE_GLOW_RAINBOW_KEYS` | `""` | "keys": positions cycling through the rainbow, e.g. `"29 26"` |
| `CONFIG_SOFLE_GLOW_ACCENT_KEYS` | `""` | "keys": positions in the accent colour |
| `CONFIG_SOFLE_GLOW_ACCENT_HUE`, `_ACCENT_SAT` | `280`, `100` | "keys": accent colour (purple) |
| `CONFIG_SOFLE_GLOW_BASE_LIT` | `n` | "keys": light every other key too (all 29 lit can draw nearly 1 A) |
| `CONFIG_SOFLE_GLOW_BASE_HUE`, `_BASE_SAT` | `0`, `0` | "keys": colour of every other key, if lit (white) |
| `CONFIG_SOFLE_GLOW_LAYER` | `2` | layer that lights the layer keys (raise) |
| `CONFIG_SOFLE_GLOW_LAYER_KEYS` | `""` | positions lit while that layer is active |
| `CONFIG_SOFLE_GLOW_LAYER_HUE`, `_LAYER_SAT` | `10`, `90` | layer key colour (Claude orange) |
| `CONFIG_SOFLE_GLOW_EFF_START` | `4` | effect at first boot |
| `CONFIG_SOFLE_GLOW_ON_START` | `n` | LEDs on at first boot |
| `CONFIG_SOFLE_GLOW_AUTO_OFF_IDLE` | `y` | dark while idle |
| `CONFIG_SOFLE_GLOW_EXT_POWER` | `n` | on/off also switches external power (blanks the OLED, which shares VCC) |
| `CONFIG_SOFLE_GLOW_VCC_ON_AT_BOOT` | `y` | switch external power on at every boot, so the OLED has VCC |
| `CONFIG_SOFLE_GLOW_BRT_MIN` / `_MAX` | `0` / `100` | brightness limits, percent |
| `CONFIG_SOFLE_GLOW_HUE_STEP`, `_SAT_STEP`, `_BRT_STEP` | `10` | step per key press |
| `CONFIG_SOFLE_GLOW_HUE_START`, `_SAT_START`, `_BRT_START`, `_SPD_START` | `0`, `100`, max, `3` | first-boot colour and speed |

`CONFIG_ZMK_RGB_UNDERGLOW` must be off; the two would fight over the chain.

## Building

Add this module next to the OLED one:

    -DZMK_EXTRA_MODULES="<zmk-config>/modules/sofle_portrait_oled;<zmk-config>/modules/sofle_glow"
