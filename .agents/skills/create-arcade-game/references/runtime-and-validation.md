# Runtime and validation reference

Read the current source files listed in SKILL.md first. This reference describes the v1 contract at the time this skill was created.

## Manifest and package limits

```json
{
  "schema_version": 1,
  "id": "my_game",
  "version": 1,
  "api_version": 1,
  "runtime": "lua",
  "entry": "main.lua",
  "worlds": [
    {"id": "classic", "title": "My Game", "variant": 0, "orientation": "landscape", "controls": "action_only"}
  ]
}
```

- Package ID 1–13 characters; world ID 1–15; lowercase ASCII letters, digits, underscores and hyphens. One to four unique world IDs; title 1–24 printable ASCII characters. Version 1–4294967295, variant 0–255. Do not specify legacy_score_key.
- Reserved IDs are exactly the built-in package IDs. Check the current packer (`tools/pack_game.py` `RESERVED`) and installed list for conflicts; as of the TCG-tracker-only catalog it is `tcg_tracker`.
- One nonempty UTF-8 text source, maximum 32768 bytes. No bytecode, ZIP, external assets or dependencies. Package envelope is 241 bytes plus source; SHA-256 covers every byte except the digest field. Digest is not a signature. Device capacity: 16 additional packages, subject to free storage.

## Host input and Lua lifecycle

| Profile | Top | Bottom | Short both-button chord | Held both-button chord |
|---|---|---|---|---|
| action_only | no action | Action | consumed | consumed |
| tetris | Left | Right | Rotate | repeated SoftDrop |
| shooter | Left, repeats on hold | Right, repeats on hold | consumed | consumed |
| racing | Left, slower repeat | Right, slower repeat | consumed | consumed |

Single presses have a 60 ms dispatch window; shooter repeats at 42 ms and racing at 220 ms; a held chord delivers game actions — tetris soft-drop begins at 350 ms with 90 ms repeat, with held mask 3. The host menu opens only on cold boot/reset; games cannot open it. Verify current constants in ArcadeControls.h. The host sends Action when a game is selected (not a physical lower tap); wake initializes READY without that event. No game-controlled sleep, menu or GPIO.

Events: None=0, Action=1, Left=2, Right=3, Rotate=4, SoftDrop=5. Held bitmask: top=1, bottom=2. States: READY=0, PLAYING=1, DYING=2, GAME_OVER=3. Simulation step is 1/60 second. Input callbacks receive the held mask only on dispatched events, not on every tick. Do not rely on release callbacks.

The returned table contains api_version=1 and these plain functions (no implicit self):

| Callback | Contract |
|---|---|
| init(world_id,variant,seed,best,previous_session) | Initialize world; seed and best are uint32; previous_session is a byte string, possibly empty. |
| input(event,held_mask) | Apply an allowed action; handle Action on selection. |
| tick(dt) | Advance simulation by dt; bounded work. |
| render() | Draw current state; no gameplay mutation. |
| snapshot() | Return three integers: state, score, best (scores uint32). |
| take_record() | Return nil or new uint32 best; consume pending record. |
| export_session() | Return byte string of at most 128 bytes, or empty string. |

Session is opaque per package, shared between its worlds and discarded on reboot/portal reset; not a durable save game. Handle incompatible or empty state safely. The host stores high scores by package/world identity. Avoid decreasing best or losing a dirty record when restarting.

## Sandbox and graphics

Allowed base: assert, error, ipairs, next, pairs, select, tonumber, type, tostring (primitive only).
Allowed math: abs, ceil, floor, fmod, max, min, modf, sin, cos, sqrt, atan, pi.
Allowed string: byte, char, len, sub. No math.random, table library, string.format, require, print, io, os, debug, coroutine or pcall. Use ordinary tables, numeric loops, concatenation and local helpers.

Graphics calls (render only): arcade.clear(color), fill_rect(x,y,w,h,color), draw_rect(x,y,w,h,color), line(x1,y1,x2,y2,color), circle(x,y,r,color,filled), pixel(x,y,color), text(x,y,font,alignment,fg,bg,text), battery() returning available,percent. Each graphics function is on arcade. arcade.f32(number) rounds to finite float32 and may be used outside render.

RGB565 color integers 0–65535. Use integer coordinates (math.floor or math.modf, not raw fractional positions); coordinate range -1024..1024, extents 0..512, radius 0..256, font 1/2/4, alignment 0 left/1 center/2 right. Text <=64 bytes without NUL, favor ASCII. Actual display is smaller than the coordinate bounds. Clip/suppress offscreen objects and avoid negative sizes. Use fixed-size tables and reuse them; avoid full-frame pixel loops, repeated string growth and expensive render work. Current provisional limits: 80 KiB VM cap on device, 200000 instructions per callback/load, 4096 draw calls and 1000000 work units per render. These are limits, not target budgets; aim comfortably below them. Host heap measurements do not establish real ESP32 memory/FPS.

## Game-specific native validation

The SDK regression suite does not automatically run a newly authored game. Build a targeted harness based on `test/native/lua_game_runtime_tests.cpp` (its Source and Graphics classes and callback lifecycle are usable examples). For source loaded from a file, read the exact bytes, not a manually copied or modified string. Use a file-backed or bounded memory ISource; feed the source as a sequential stream. Create a fresh LuaGameRuntime(80*1024) and set StartContext.world.id, variant, orientation, controls, seed and best according to the manifest. Check each Result explicitly.

For each world, run fresh load/init, READY render/snapshot, Action on selection, deterministic profile-specific input events (with valid held masks), 60 Hz ticks, repeated renders with an IGraphics stub, snapshot and record checks, game-over/retry traces, saved best and session export/re-init, and unload with zero retained VM allocation. Also test both available and unavailable battery rendering if used. Use at least one multi-minute simulation trace and repeated reloads; add specific assertions for scoring, collision, difficulty caps and restart behavior rather than just checking Result::Ok. Test render twice without ticks and verify gameplay snapshot and session do not change. For multi-world packages test switching with exported prior-world session. If a title has no game-over or session, document and test the applicable behavior instead. Report peak memory, test trace lengths and failures. The existing host Graphics stub checks calls, not visual composition: inspect a rendered preview if possible, and disclose if actual LCD visual testing remains outstanding.

Compile the new game test (replace /absolute/path/game_test.cpp with the authored harness) against the exact runtime and vendored Lua:

```sh
set -eu
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
lua="$PWD/lib/arcade_lua/src"
for source in "$lua"/*.c; do
  "${CC:-cc}" -std=c99 -O2 -I"$lua" -c "$source" -o "$tmp/$(basename "$source" .c).o"
done
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$lua" -I"$PWD/include" \
  "$PWD/src/runtime/LuaGameRuntime.cpp" /absolute/path/game_test.cpp "$tmp"/*.o -lm -o "$tmp/game_test"
"$tmp/game_test"
```

Use the repo root as working directory. Adapt the test invocation for fixture paths. The full existing suite is `bash test/native/run_lua_spike.sh` (GCC, Python 3, Node.js, libmbedtls-dev); run if shared code changed, or as additional regression coverage. Do not modify firmware just to test an independently installable game.

## Verify final bytes

From the root, after building with tools/pack_game.py, use this reproducible check (replace both paths). It compares the actual artifact to the canonical builder, verifies the embedded digest and checks source identity. It does not validate Lua callbacks; run the targeted harness above.

```sh
python3 - path/to/manifest.json path/to/game.arcade <<'PY'
import hashlib
import json
import pathlib
import sys
sys.path.insert(0, str(pathlib.Path("tools").resolve()))
import pack_game as p

manifest_path, package_path = map(pathlib.Path, sys.argv[1:])
manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
source = (manifest_path.parent / manifest.get("entry", "main.lua")).read_bytes()
data = package_path.read_bytes()
assert data == p.build(manifest, source), "Not the canonical package"
assert data[p.HEADER_BYTES:] == source, "Source mismatch"
i = p.DIGEST_OFFSET
assert data[i:i+32] == hashlib.sha256(data[:i] + data[i+32:]).digest(), "Digest mismatch"
print(f"PASS {package_path}: {len(data)} bytes, SHA-256 {hashlib.sha256(data).hexdigest()}")
PY
```

A successful pack/host test is not a physical installation guarantee. See docs/wifi-game-portal.md for device acceptance, including flash size, storage initialization, upload and actual gameplay.
