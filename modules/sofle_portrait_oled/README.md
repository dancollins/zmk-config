# Sofle portrait OLED status screen

A custom ZMK status screen for the Sofle's 128×32 SSD1306 OLED, mounted in
portrait. It draws on a 32 px wide × 128 px tall canvas and rotates the result
onto the panel. The approach is copied from ZMK's own nice!view shield
(`zmk/app/boards/shields/nice_view/widgets/`).

## Layout

| Left half (central) | Right half (peripheral) |
|---|---|
| USB symbol, or Bluetooth + profile number | Bluetooth symbol when linked to the left half, X when not |
| Five profile boxes: filled = connected, outline = paired, dot = empty, line under = selected | |
| Battery icon and percentage (⚡ while on USB power) | Battery icon and percentage |
| Divider | Divider |
| Layer name (`display-name` in the keymap, wraps) | "SOFLE", one letter per line |
| CAPS bar while Caps Lock is on | |

The panel is only 32 px wide. In 12 px Montserrat that fits about 5 lowercase
letters per line, so keep layer `display-name`s short, or they wrap.

## Files

| File | What |
|---|---|
| `zephyr/module.yml`, `CMakeLists.txt`, `Kconfig` | Makes this folder a Zephyr module and defines its options |
| `src/portrait.c/.h` | The portrait canvas, the rotation, and drawing helpers (rect, frame, line, text, battery) |
| `src/central_status.c` | Left-half screen and the ZMK events it listens to |
| `src/peripheral_status.c` | Right-half screen |
| `src/custom_status_screen.c` | `zmk_display_status_screen()`, which ZMK calls to build the screen |

## Options

Turned on in `zmk-config/sofle.conf` by `CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y`.

| Option | Default | |
|---|---|---|
| `CONFIG_SOFLE_PORTRAIT_OLED_ROTATION_90` / `_270` | 270 | Swap them if the screen reads upside down. Set per half in `sofle_left.conf` / `sofle_right.conf` |
| `CONFIG_SOFLE_PORTRAIT_OLED_INVERTED` | n | Lit background with dark text |
| `CONFIG_SOFLE_PORTRAIT_OLED_CAPS_LOCK` | y if `CONFIG_ZMK_HID_INDICATORS` | CAPS bar on the left screen. `sofle_left.conf` turns on HID indicators |

## Building (Linux, uv)

One-time setup, from `~/projects/west-zmk`:

```bash
uv venv --seed --python 3.12 .venv
source .venv/bin/activate
uv pip install west ninja "cmake<4" protobuf grpcio-tools
west update
west zephyr-export
uv pip install -r zephyr/scripts/requirements-base.txt
```

- **CMake below 4:** CMake 4.x fails in Zephyr 4.1's SDK lookup (`FindZephyr-sdk.cmake`).
- **Python 3.12:** the system Python (3.15) is newer than Zephyr's packages support.
- **The old Windows venv** was moved to `.venv-windows`.
- **protobuf, grpcio-tools:** ZMK Studio uses nanopb, whose code generator needs `protoc`.

Each build, from `~/projects/west-zmk` with the venv active:

```bash
export ZEPHYR_SDK_INSTALL_DIR=$HOME/zephyr-sdk/zephyr-sdk-0.16.3
```

```bash
west build -p -s zmk/app -d build-left -b nice_nano//zmk -S studio-rpc-usb-uart -- -DSHIELD=sofle_left -DZMK_CONFIG=$PWD/zmk-config -DZMK_EXTRA_MODULES=$PWD/zmk-config/modules/sofle_portrait_oled
```

```bash
west build -p -s zmk/app -d build-right -b nice_nano//zmk -- -DSHIELD=sofle_right -DZMK_CONFIG=$PWD/zmk-config -DZMK_EXTRA_MODULES=$PWD/zmk-config/modules/sofle_portrait_oled
```

The left build adds `-S studio-rpc-usb-uart`: the USB serial port ZMK Studio
connects to. `nice_nano//zmk` builds nice!nano v2 (the SuperMini is compatible). The
firmware is `build-left/zephyr/zmk.uf2` and `build-right/zephyr/zmk.uf2`. The
screen code changed on both halves, so flash both.

## Not yet checked

Both halves compile with no warnings from this module (Dec 2026), but it
hasn't run on the keyboard yet. Things to check first:

- **Colours.** The Sofle's OLED sets `inversion-on`, and ZMK's mono theme
  draws dark-on-light, so LVGL *black* should be a lit pixel. `OLED_LIT` in
  `portrait.h` assumes that. If the screen comes out as a lit block with dark
  text, set `CONFIG_SOFLE_PORTRAIT_OLED_INVERTED=y`.
- **Rotation direction**, per half (see Options).
- **Text sizes.** The battery percentage and layer names may be a pixel or two
  off, since the font measurements are estimates.
