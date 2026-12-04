# First Pick Duels

Four short rituals that decide which player goes first in a TCG match, built
for the Blocky Arcade original ESP32 T-Display. Every duel is exactly as
fair as the traditional dice roll: all results come from the launch-seeded
device RNG, no skill, timing or mashing can influence them, and ties
re-deal automatically. Each player reads their own side of the screen —
blue upright on the left (the device owner), red rotated 180 degrees on
the right (the player across the table).

## The duels

| World | Title | How it decides |
|---|---|---|
| `high_card` | **High Card** | Cut-the-deck classic: two cards flip, ace high, low ties redraw |
| `coin_clash` | **Coin Clash** | A spinning coin slams down; blue owns heads, red owns tails |
| `hot_potato` | **Hot Potato** | A sparking potato rockets between the halves until it detonates on one side; the survivor goes first |
| `holdem` | **Texas Hold'em** | Each player is dealt two hole cards, then the board reveals flop, turn and river; the best five-card hand wins, chopped pots redeal |

## Controls

| Input | Effect |
|---|---|
| **Either button (A or B)** | Starts the duel from the ready card; replays it from the result screen |
| Both-button chord / hold | Deliberately ignored |

The duel runs itself once started — there is nothing to press during the
animation. The winner's half lights up in their color with a big WIN glyph
readable from their own seat, plus "winner goes first" at the bottom.

## Odds

Every duel is a symmetric 50/50. High Card and Hold'em are fair by deal
symmetry (independent uniform cards); Coin Clash is a uniform coin bit; Hot
Potato picks the losing side first and lets a cosmetic animation perform
it, so bounce patterns cannot skew the odds. The RNG is seeded fresh from
hardware entropy at every game launch.

## Scoring

None. This package keeps no best score and exports no records; the session
bytes it exports are a diagnostic trail (world, winner, and for Hold'em
both packed hand scores) used by the host-side regression tests.

## Install

This package is a firmware built-in: `tools/embed_games.py` bakes it into
the `lua-arcade` build. Each world appears as its own menu row with the die
icon. A standalone copy can be packed with:

```sh
python3 tools/pack_game.py games/first_pick/manifest.json first-pick-v1.arcade
```

Version 1.

## Test status

- `test/native/first_pick_tests.cpp` exercises the exact shipped source
  bytes through the production Lua runtime and vendored interpreter: every
  world's ready/start/tick/render/result/replay lifecycle, chord immunity,
  session export round-trip and rejection of incompatible sessions,
  Hold'em winner/score consistency (the winner's packed score must strictly
  exceed the loser's, including flush-over-straight and wheel straights),
  and a 120-seed fairness sweep per world with balanced win counts.
- The shipped source has also been executed on the host against a real Lua
  5.4 interpreter (lupa) with a mock `arcade` API: 25 seeds x 8 rematches
  per world with the same winner/score consistency assertions, plus a
  draw-call containment audit proving every rank and suit glyph stays
  inside its card rectangle in both orientations. Two evaluator crashes
  (two-pair with an interleaved singleton; full house with the pair above
  the trips) and a flipped-card mirroring bug were found and fixed this
  way before the first hardware flash of the fix.
- On-device appearance and timing feel (including the linger pacing) were
  tuned against the physical screen; the five-minute idle window remains
  unverified on hardware.
