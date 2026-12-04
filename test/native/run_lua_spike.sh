#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
lua="$root/lib/arcade_lua/src"
for source in "$lua"/*.c; do
  "${CC:-cc}" -std=c99 -O2 -I"$lua" -c "$source" -o "$tmp/$(basename "$source" .c).o"
done
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$root/include" "$root/test/native/rhythm_buttons_tests.cpp" -o "$tmp/rhythm_buttons"
"$tmp/rhythm_buttons"
for test in lua_vm_spike lua_game_runtime_tests; do
  "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$lua" -I"$root/include" \
    "$root/src/runtime/LuaGameRuntime.cpp" "$root/test/native/$test.cpp" "$tmp"/*.o -lm -o "$tmp/$test"
  "$tmp/$test"
done

"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$root/include" "$root/test/native/package_format_tests.cpp" -o "$tmp/package_format"
"$tmp/package_format"

# Build the manifest-generated catalog on host and verify native menu metadata.
python3 "$root/tools/embed_games.py" "$root" "$tmp/ArcadeBuiltinSources.h"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -DARCADE_LUA_ARCADE \
  -I"$root/include" -I"$tmp" "$root/src/runtime/GameCatalog.cpp" \
  "$root/test/native/builtin_catalog_tests.cpp" -o "$tmp/builtin_catalog"

# Exercise the promoted flash-resident game through the production VM.
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -DARCADE_LUA_ARCADE \
  -I"$lua" -I"$root/include" -I"$tmp" "$root/src/runtime/GameCatalog.cpp" \
  "$root/src/runtime/LuaGameRuntime.cpp" "$root/test/native/builtin_runtime_tests.cpp" "$tmp"/*.o -lm -o "$tmp/builtin_runtime"
"$tmp/builtin_runtime"
"$tmp/builtin_catalog"

# TCG point tracker: run the exact shipped source bytes against every SDK
# contract — resume behavior, increments, wrap, chord reset, session reload.
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$lua" -I"$root/include" \
  "$root/src/runtime/LuaGameRuntime.cpp" "$root/test/native/tcg_tracker_tests.cpp" "$tmp"/*.o -lm -o "$tmp/tcg_tracker"
"$tmp/tcg_tracker" "$root/games/tcg_tracker/main.lua"

# First-pick duels: every world's lifecycle, chord immunity, session export
# round-trip, Hold'em winner/score consistency and a 120-seed fairness sweep.
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$lua" -I"$root/include" \
  "$root/src/runtime/LuaGameRuntime.cpp" "$root/test/native/first_pick_tests.cpp" "$tmp"/*.o -lm -o "$tmp/first_pick"
"$tmp/first_pick" "$root/games/first_pick/main.lua"

# Generate package fixtures with the actual developer tool.
python3 "$root/tools/pack_game.py" "$root/examples/tap_target/manifest.json" "$tmp/v1.arcade"
python3 - "$root" "$tmp" <<'PY'
import importlib.util, json, pathlib, sys
root, tmp = map(pathlib.Path, sys.argv[1:])
spec = importlib.util.spec_from_file_location("packer", root/"tools/pack_game.py")
packer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packer)
manifest = json.loads((root/"examples/tap_target/manifest.json").read_text())
source = (root/"examples/tap_target/main.lua").read_bytes()
manifest["version"] = 2
(tmp/"v2.arcade").write_bytes(packer.build(manifest, source))
(tmp/"invalid.arcade").write_bytes(packer.build(manifest, b"return +"))
# The tracker's built-in package ID must stay exclusive to the firmware.
tracker = json.loads((root/"games/tcg_tracker/manifest.json").read_text())
tracker_source = (root/"games/tcg_tracker/main.lua").read_bytes()
try:
    packer.build(tracker, tracker_source)
except ValueError as exc:
    assert "reserved built-in ID" in str(exc)
else:
    raise AssertionError("tcg_tracker was not reserved")
# Test-only: simulate a previously uploaded copy from before promotion.
packer.RESERVED.remove("tcg_tracker")
(tmp/"old_tracker.arcade").write_bytes(packer.build(tracker, tracker_source))
PY
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -DARCADE_LUA_ARCADE \
  -I"$lua" -I"$root/include" -I"$root/test/native/fs_stubs" \
  "$root/src/runtime/PackageStore.cpp" "$root/src/runtime/LuaGameRuntime.cpp" \
  "$root/test/native/package_store_tests.cpp" "$tmp"/*.o -lm -lmbedcrypto -o "$tmp/package_store"
"$tmp/package_store" "$tmp/flash" "$tmp/v1.arcade" "$tmp/v2.arcade" "$tmp/invalid.arcade" "$tmp/old_tracker.arcade"
# Validate syntax of the exact JS embedded in the device portal.
python3 - "$root" "$tmp" <<'PY'
import pathlib, sys
root, tmp = map(pathlib.Path, sys.argv[1:])
html = (root/"include/runtime/PortalPage.h").read_text()
(tmp/"portal.js").write_text(html.split("<script>", 1)[1].split("</script>", 1)[0])
PY
node --check "$tmp/portal.js"
node "$root/test/native/portal_state_tests.js" "$tmp/portal.js"
