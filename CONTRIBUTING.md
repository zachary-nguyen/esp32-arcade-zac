# Contributing to Blocky Arcade

Thanks for your interest! This repo covers both the ESP32 T-Display firmware and the 3D-printable case, so pick the half you want to work on — the checks differ.

## Development setup

1. Install **VS Code** and the **PlatformIO IDE** extension (or the `pio` CLI), then open this folder (the one containing `platformio.ini`).
2. Build the default Lua firmware or the native C++ reference build:

```sh
pio run -e lua-arcade          # default: the TCG point tracker, Wi-Fi game portal
pio run -e lilygo-t-display    # native C++ reference/recovery build
```

3. Upload to an original ESP32-D0WD T-Display (not the S3) with `pio run -e lua-arcade -t upload`, then `pio device monitor -b 115200`. The partition table assumes 16 MB flash.

## Before you open a PR

Run the checks that cover your change — locally, not via CI:

```sh
bash test/native/run.sh        # native regressions (GCC/Clang host compiler + Bash)
bash test/native/run_lua_spike.sh   # vendored Lua runtime, parity and package tests
                               # (needs GCC, Python 3, Node.js, libmbedtls-dev)
```

For firmware changes, also build both environments with `pio run`. Host-side tests use mock hardware — say explicitly in the PR what was and was not verified on a real board (display, buttons, Wi-Fi install, battery).

## Adding or changing a game

Games are self-contained Lua packages, not firmware patches:

- Read the [engine/SDK architecture and quick API reference](docs/game-api.md) and the [Lua game SDK contract](docs/lua-game-sdk.md).
- Start from `examples/tap_target`; package with `python3 tools/pack_game.py <manifest> out.arcade` and install over the [Wi-Fi portal](docs/wifi-game-portal.md).
- Agent-assisted authoring (design, validation, `.arcade` delivery) is available via the [create-arcade-game skill](.agents/skills/create-arcade-game/SKILL.md).
- Anything that changes the runtime contract (`include/runtime/GameRuntime.h`) needs matching tests in `test/native/` and both docs updated.

## Case and hardware changes

`case/` holds the STLs, the parametric OpenSCAD source and the build guide ([case/README.md](case/README.md)). Keep file names in the `blocky-arcade-*` convention, and rebuild STLs from the SCAD rather than hand-editing meshes. State clearly whether a revised case has been physically printed and test-fitted.

## Pull requests

- Target `master`; use a descriptive branch name (`feature/…`, `fix/…`).
- Keep PRs focused — one topic each — and update `CHANGELOG.md` with a short entry.
- Don't push unrelated work or reformat untouched code.
- The maintainer merges small PRs directly; larger ones may get a review pass first.

## License

By contributing you agree your contributions are licensed under the [MIT License](LICENSE).
