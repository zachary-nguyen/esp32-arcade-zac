# TCG Tracker

A two-player point tracker for trading card games, built for the Blocky Arcade
original ESP32 T-Display. Two independent counters, each counting 0-9 and
overflowing back to 0 — one button per player.

## Objective

Replace pen-and-paper life or point counting during a TCG match. The two
players sit facing each other: the **blue** counter on the left is upright
for the device's owner, and the **red** counter on the right is drawn
rotated 180° so the player across the table reads it right-side-up. During
play the screen is nothing but the two large dot-matrix counters
(LED-scoreboard style).

## Controls

| Input | Effect |
|---|---|
| **Top button (A)** | +1 point to the **red** counter (right, rotated to face your opponent); wraps 9 → 0 |
| **Bottom button (B)** | +1 point to the **blue** counter (left, upright — yours); wraps 9 → 0 |
| **Short both-button tap** | Resets both counters to 0 (new match) |
| Hold both buttons | Nothing (the held chord is deliberately ignored) |

Pressing either single button from the ready screen starts the tracker without
scoring; the reset chord is ignored until the tracker is running, so a stray
both-tap cannot wipe scores from the ready screen.

## Scoring

There is no score, best score or game over — this is a utility, not a game.
The host's high-score slot stays at 0 and no record is ever reported. Counter
values persist for the power session (they survive a menu round trip and are
restored from the package session when reselected) but not a reboot or deep
sleep: the board sleeps after five minutes without a button press, and counters
restart at 0-0 on wake. Pressing either button during a match keeps the board
awake.

## Difficulty

None. Both counters always count 0-9 with wraparound.

## Install

This package is a firmware built-in: `tools/embed_games.py` bakes it into the
`lua-arcade` build, so a normal `pio run -e lua-arcade -t upload` install
includes it. To build a standalone uploadable copy instead:

```sh
python3 tools/pack_game.py games/tcg_tracker/manifest.json tcg-tracker-v1.arcade
```

Version 1.

## Test status

- `test/native/tcg_tracker_tests.cpp` exercises the exact shipped source bytes
  through the production Lua runtime and vendored interpreter: ready-screen
  resume behavior, per-player increments, 9 → 0 wrap, chord reset, ignored
  held chord, session export/reload, multi-minute deterministic traces and
  clean unload with zero retained VM allocation.
- Rendering was checked against the host graphics stub (draw-call counts and
  bounds), not a photograph of the physical LCD; on-device appearance, button
  feel and deep-sleep wake behavior remain unverified on hardware.
