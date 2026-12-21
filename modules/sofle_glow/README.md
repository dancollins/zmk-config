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
| 4 | keys     | only the LEDs in `CONFIG_SOFLE_GLOW_KEYS`, in the current colour |

The LEDs go dark when ZMK goes idle (the same timeout that blanks the OLED)
and come back with the next key press (`CONFIG_SOFLE_GLOW_AUTO_OFF_IDLE`).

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
| `CONFIG_SOFLE_GLOW_KEYS` | `"29"` | positions lit by "keys", e.g. `"29 26"` |
| `CONFIG_SOFLE_GLOW_EFF_START` | `4` | effect at first boot |
| `CONFIG_SOFLE_GLOW_ON_START` | `n` | LEDs on at first boot |
| `CONFIG_SOFLE_GLOW_AUTO_OFF_IDLE` | `y` | dark while idle |
| `CONFIG_SOFLE_GLOW_EXT_POWER` | `y` | on/off also switches external power |
| `CONFIG_SOFLE_GLOW_BRT_MIN` / `_MAX` | `0` / `100` | brightness limits, percent |
| `CONFIG_SOFLE_GLOW_HUE_STEP`, `_SAT_STEP`, `_BRT_STEP` | `10` | step per key press |
| `CONFIG_SOFLE_GLOW_HUE_START`, `_SAT_START`, `_BRT_START`, `_SPD_START` | `0`, `100`, max, `3` | first-boot colour and speed |

`CONFIG_ZMK_RGB_UNDERGLOW` must be off; the two would fight over the chain.

## Building

Add this module next to the OLED one:

    -DZMK_EXTRA_MODULES="<zmk-config>/modules/sofle_portrait_oled;<zmk-config>/modules/sofle_glow"
