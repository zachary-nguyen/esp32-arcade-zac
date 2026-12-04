# Blocky Arcade

A pocket arcade for the **original ESP32 T-Display** (ESP32-D0WD / CH9102 board, 1.14-inch ST7789 screen, two physical buttons). This repository contains both halves of the project:

- **Firmware** — the default `lua-arcade` build ships two built-in Lua packages: the TCG point tracker (two 0-9 counters; top scores your opponent's red counter, bottom scores your blue counter, short both-tap resets) and **First Pick duels** — four fair 50/50 "who goes first" rituals (High Card, Coin Clash, Hot Potato, Texas Hold'em) — plus a local Wi-Fi game library for installing more. The `lilygo-t-display` environment is the native C++ reference build with the original six games. No audio or Bluetooth in either build.
- **A matching 3D-printable case** (`case/`) with a slim USB-only base and a 602040 LiPo battery base sharing one top cover and three buttons.

## Setup

1. Install **VS Code** and the **PlatformIO IDE** extension, then open this folder (the one containing `platformio.ini`).
2. Connect the T-Display with a data-capable USB-C cable. The project pins Arduino-ESP32, TFT_eSPI and the ST7789 pins; PlatformIO fetches dependencies on first build.
3. Build and flash the Lua firmware, then watch the serial console:

```sh
pio run -e lua-arcade
pio run -e lua-arcade -t upload
pio device monitor -b 115200
```

The native C++ reference/recovery build works the same way with `-e lilygo-t-display`. The included partition table assumes a **16 MB** flash module — verify your chip (e.g. `esptool.py flash_id`) and adjust `partitions.csv` for smaller modules. Optional serial diagnostics: `pio run -e diagnostic -t upload`.

Board-specific behavior (deep sleep, battery sensing, orientation) is configured in `include/Config.h`.

## How to use

- **Cold boot or reset** opens the game menu: press **top** to cycle options, **bottom** to start the highlighted one. Deep-sleep wake skips the menu and restores the last game's READY screen.
- **TCG point tracker**: two independent counters, 0-9 each, wrapping back to 0 — **top** adds a point to the **red** counter (right, drawn rotated 180° so the opponent across the table reads it upright), **bottom** adds a point to the **blue** counter (left, upright, yours), and a short **both-button tap** resets both scores to zero (new match). Holding both does nothing. In play the screen is just the two digits — no title, battery, labels or hints. Counter values persist for the power session; after a reboot or deep sleep they restart at 0-0.
- **First Pick duels** (High Card, Coin Clash, Hot Potato, Texas Hold'em): any button runs the duel, the device rolls, and the winner's half lights up with a big readable WIN — exactly dice-roll odds, ties redeal automatically. Use them to decide who goes first.
- **Inactivity**: five minutes without a button press turns the display off and the board enters deep sleep — there is no screensaver stage, the game simply runs until then. Press **top (GPIO0)** to wake.
- **Battery gauge** is an approximation from battery voltage (GPIO34, divider on GPIO14, refreshed ~every 10 s); it shows `--` when no valid reading is available.

Uploaded games keep per-world high scores in NVS across resets and deep sleep.

## Develop and upload new games

Games are self-contained Lua packages; the firmware streams them from flash.

![Game engine and SDK architecture](docs/game-api-architecture.svg)

1. Read the [Lua game SDK contract](docs/lua-game-sdk.md) — a UTF-8 Lua module returning a table with `init`, `input`, `tick`, `render`, `snapshot`, `take_record` and `export_session` callbacks, drawn through the sandboxed `arcade` API. For the big picture, see the [engine/SDK architecture diagram and quick API reference](docs/game-api.md).
2. Start from `examples/tap_target` (or use the agent-assisted [create-arcade-game skill](.agents/skills/create-arcade-game/SKILL.md) for design, validation and `.arcade` delivery), then package it:

```sh
python3 tools/pack_game.py examples/tap_target/manifest.json tap_target.arcade
```

3. Install the package on the device over local Wi-Fi — the full hardware walkthrough is in [docs/wifi-game-portal.md](docs/wifi-game-portal.md).

Run the native regression suite and the Lua runtime tests before flashing:

```sh
bash test/native/run.sh
bash test/native/run_lua_spike.sh
```

Host-side tests and renderer previews use mock hardware; they do not replace an actual ESP32 build and flash.

## 3D-printable case

The `case/` folder contains everything needed to house the board: printable STLs (five-part plates or individual parts), the parametric OpenSCAD source, renders, and the build guide — see [case/README.md](case/README.md).

![Both case variants](case/renders/blocky-arcade-cover-variants.png)

Print either the USB-only plate or the 602040 battery plate in PLA at 0.12–0.16 mm layers, then assemble with three M2 self-tapping screws. For the battery variant, dry-fit unpowered first and never compress the cell — see the battery safety notes in the case guide.

## Hardware

| Connection | GPIO |
|---|---:|
| ST7789 MOSI / CLK / CS | 19 / 18 / 5 |
| ST7789 DC / Reset / Backlight | 16 / 23 / 4 |
| Top A / wake | 0 |
| Bottom B | 35 |
| Battery ADC / enable | 34 / 14 |

GPIO35 is input-only with no internal pull-up and relies on the board's physical pull-up. All visuals are original pixel graphics; the games need no network access.
