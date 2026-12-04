# Lua game SDK v1 — runtime contract
A UTF-8 Lua source module returns a plain table with api_version=1 and callbacks init(world_id,variant,seed,best,previous_session), input(event,held_mask), tick(dt), render(), snapshot(), take_record(), export_session(). Callbacks are ordinary functions, not methods. Snapshot returns state, score, best (three integers); take_record returns nil or a new uint32 best score. Session export returns a byte string of at most 128 bytes. States/events/orientation/control values are defined in GameRuntime.h. Source is streamed, text-only, and limited to 32 KiB provisionally. Lua is built with 64-bit integers and double; arcade.f32(x) explicitly rounds to native float32 for parity.

Input events come from single buttons or the two-button chord: a short chord
is consumed (rotate in Tetris), while holding both buttons is a game action
the host delivers as repeated events with held_mask 3 (`UpperHeld|LowerHeld`)
— Tetris receives SoftDrop this way. The selection menu opens only on cold
boot/reset; games cannot open or close it.

Only a small allowlist of base, math and string functions is exposed. No I/O, OS, package, debug, load, coroutine, protected calls or unrestricted metatable access. arcade provides clear(color), fill_rect(x,y,w,h,color), draw_rect(x,y,w,h,color), line(x1,y1,x2,y2,color), circle(x,y,r,color,filled), pixel(x,y,color), text(x,y,font,alignment,fg,bg,text), f32(number), battery() (availability and percent during render only). Draw only in render(); colors are RGB565, coordinates integers, font 1/2/4, alignment 0 left / 1 center / 2 right. No drawing outside render. Bounds, draw-call/work quotas and instruction budgets are provisional until measured. A callback error makes the instance unusable until unloaded/reloaded.

Run test/native/run_lua_spike.sh to compile the exact vendored interpreter and run the runtime, behavior, visual and package tests (host prerequisites: GCC, Python 3, Node.js and libmbedtls-dev). The lua-arcade PlatformIO environment embeds the built-in Lua game modules as read-only flash arrays generated directly from their sources; the current catalog is the TCG point tracker under games/tcg_tracker/. The native lilygo-t-display environment is the recovery and parity reference. See [Wi-Fi game installation and hardware test guide](wifi-game-portal.md) for packaging, flashing and loading additional games. The browser studio, BLE and audio are deferred.

## Rhythm input extension (visual only)

Existing event IDs, callbacks and control profiles are unchanged. The new optional manifest control profile `rhythm` has encoded value 4; older firmware rejects it. On that profile only, `input(6, held_mask)` delivers each debounced change of button state: 0 = released, 1 = top, 2 = bottom, 3 = both. No repeats or 60 ms legacy chord delay. Menu selection continues to deliver Action (1, 0), and the first physical input is gated until both buttons are released. Games should resolve chords with a short grace window, check hold continuity from mask changes, and require a release between distinct hits. Timing uses fixed simulation steps (60 Hz); actual latency depends on display, debounce and hardware. No audio capabilities are exposed or required.

## Author a new uploadable game

Use the [create-arcade-game skill](../.agents/skills/create-arcade-game/SKILL.md) for the complete agent-assisted design, implementation, game-specific validation and .arcade delivery workflow. For manual authoring, start from `examples/tap_target` and use `tools/pack_game.py`.

See [game-api.md](game-api.md) for an architecture diagram and a quick reference of the same contract.
