# Blocky Arcade changelog


## Upcoming — First Pick duels

- Added a second built-in Lua package, `games/first_pick/`, with four fair (50/50) first-player rituals as menu worlds: **High Card** (cut-the-deck flip, ties redraw), **Coin Clash** (device-assigned faces), **Hot Potato** (seeded fuse; the loser is decided first and the animation performs it) and **Texas Hold'em** (two hole cards per player, flop/turn/river board reveal, best-five-of-seven evaluation with automatic chopped-pot redeals). Any button starts or replays; winner banners read from each player's seat; chords are ignored.
- Added a die menu icon (code 7) for the duel rows and a `first_pick_tests.cpp` regression harness wired into `run_lua_spike.sh`: per-world lifecycle, chord immunity, session round-trip, incompatible-session rejection, Hold'em winner/score consistency and 120-seed fairness sweeps.
- Fixed three bugs found by executing the game on a host Lua 5.4 (lupa) before the fix was flashed: a Hold'em crash when the best five cards held two pair with the singleton between the pairs, a second crash when a full house's pair outranked its trips (the evaluator now classifies runs by count, not position), and a flipped-card mirror bug that drew every red-side suit above its card rectangle. Banner WIN glyphs are now centered in the winning half, and each duel holds its final moment for 1.5-2 seconds before the banner so players can process what happened.
- Synced README, the portal guide and the package README.

## Upcoming — TCG menu branding

- Rebranded the shared game-menu header from BLOCKY / ARCADE to a TCG / TRACKER wordmark (the native reference build shares the header and follows along).
- Replaced the old game-family sprite shown on the tracker's menu row (it previously inherited the bird icon from the package index) with a dedicated two-counter glyph: blue left counter, red right counter. Menu icon codes now come from the manifest's `menu_icon` field instead of the package index; the native menu's six sprites and the generic add-box used for the INSTALL GAMES row are unchanged.
- Synced `docs/MENU_DESIGN.md`, the menu preview checks and the built-in catalog test.
- Extended the idle deep-sleep timeout from 60 seconds to five minutes (a long TCG turn) via `cfg::DeepSleepAfterMs`; the native reference build's sleep follows the same constant while keeping its own 30-second screensaver stage.

## Upcoming — Dedicated TCG point tracker

- Replaced all eleven built-in Lua game packages with a single dedicated utility: the **TCG point tracker** (`games/tcg_tracker/`) — two independent 0-9 counters, one per button, wrapping 9 -> 0; a short both-button tap resets both scores to zero, holding both does nothing.
- Updated the embedded catalog (`tools/embed_games.py`, `GameCatalog` counts) and the reserved package-ID list (`tools/pack_game.py`, `PackageFormat.h`) to `tcg_tracker`; former built-in IDs are now claimable by uploads.
- Removed the obsolete built-in seed priming and blocky-bird NVS score migration from `GameLauncher::begin()`; the native C++ reference build and its six games are unchanged.
- Replaced the Lua-vs-C++ parity, visual-parity, Brick Blaster and Beat Rush test blocks with `test/native/tcg_tracker_tests.cpp` (resume behavior, increments, wrap, chord reset, session export/reload, 3-minute deterministic stress trace) and reworked the package-store fixtures around the `tcg_tracker` ownership and promotion tests.
- Synced README, CONTRIBUTING, the Lua SDK, Wi-Fi portal and verification docs to the single-game catalog, and removed the old games' preview renders from `docs/` (the Oscar screensaver and architecture previews remain).
- Cleaned up the tracker's play screen: no title bar, battery, labels or hint bar while playing — just the two large counters (title and battery stay on the ready card). The blue left counter faces the owner; the red right counter is drawn rotated 180° for the player across the table, matching how TCG opponents sit. Button mapping is inverted to match: the top button scores the red across counter, the bottom button scores the blue owner counter.
- Restyled the digits from seven-segment to a chunky 5x7 dot-matrix scoreboard font — 13px square blocks with a faintly visible unlit grid — which reads more naturally from both sides of the table than mirrored seven-segment shapes.
- Removed the 30-second Oscar screensaver stage from the Lua app: games now run uninterrupted until the 60-second deep sleep. The native reference build keeps its screensaver.

## Upcoming — 3D-printable case and README rewrite

- Added the Blocky Arcade 3D-printable case under `case/`: five-part STL plates (USB-only and 602040 battery bases sharing one top and three buttons), individual part STLs, the parametric OpenSCAD source, renders, validation data and a print/assembly/battery-safety guide (`case/README.md`).
- Renamed all case files to short `blocky-arcade-*` names.
- Rewrote the top-level README around the project description, setup, controls, game development/upload and the case; removed the folder-structure and per-game detail sections.

## Upcoming — Licensing and contributing

- Added the default MIT `LICENSE` (copyright Qing Wei) and a `CONTRIBUTING.md` covering dev setup, the pre-PR test commands, game authoring via the Lua SDK, case changes and the PR workflow.

## Upcoming — Two-button long press as a game action

- Changed the cold-boot menu highlight from Tower Stack — Foundry (option 5) to option 1 at the top of page 1, in both the native firmware and the Lua runtime; deep-sleep wake still restores the last played game.
- Reassigned the two-button long press as a game action: holding both buttons in Tetris repeats soft drop, replacing the bottom-button hold.
- Documented the held two-button chord in the game API (`GameRuntime.h` held mask) and the Lua game SDK (input events with held mask 3).
- Updated native and Lua ready-screen hints and the chord/menu regression tests.

## Upcoming — Portrait Space Shooter and bouncing Oscar (PR)

- Added Bluetooth Classic audio discovery, saved device and volume settings, and game sound effects.
- Show discoverable Bluetooth Classic devices even when their inquiry metadata omits audio identification; display scan-start failures.
- Matched Bluetooth settings row text to the large pixel font in the game menu.
- Removed the GitHub Actions workflow; native regression tests remain available locally.
- Simplified game dispatch and button-control flow without changing the game controls.
- Avoid spawning racing traffic in an already occupied lane near the spawn; skip the spawn if all lanes are occupied.
- Converted Space Shooter from landscape 240×135 to portrait 135×240, with a narrower alien formation, adjusted descent and projectile bounds, and a portrait-specific HUD.
- Replaced the near-static Oscar display with two-axis bouncing motion. The larger-font word stays completely on screen, in portrait and landscape.
- Preserved Tetris controls: short two-button tap rotates, bottom hold soft-drops, and a one-second two-button hold opens the menu; no hard drop.
- Added tests for portrait shooter geometry, gameplay/menu orientation, and Oscar motion and boundaries.


## v6.10 — Five-row menu, original arcade styling retained

- Restore **five items per page** (first page options 1–5; second page 6–8) with 14px high, 2x-scaled original pixel glyphs fitted to 18px menu rows.
- Retain game icons, per-game accent colors, selected-row border/chevron, progress strip, page markers, battery status and A/B footer hints.
- Keep Tower Stack — Foundry as the cold-start highlight, now at the end of page 1.
- No gameplay, controls, saved scores, or universal Oscar sleep policy changes.


## v6.9 — Large-font, four-row game menu

- Redesigned the 240×135 game-selection screen around **four rows per page** (eight choices across two pages), replacing the earlier five/three split.
- Added **original 21-pixel-high rasterized pixel lettering** for game labels, with no external font assets or dependence on TFT_eSPI font availability.
- Added per-game family icons, brighter selected-card framing, page progress strips/dots, top branding, battery status and labeled A/B footer controls.
- Foundry remains the cold-boot selection, now highlighted on page 2. Top advances through all eight options; bottom selects/starts; simultaneous hold for one second opens the menu.
- Added explicit `MenuLayout.h` page-boundary assertions and updated native renderer previews for both pages. No gameplay, button timing or 30/60-second Oscar idle behavior changed.

## v6.8 — Eight options + universal Oscar idle behavior

- Added **Traffic Racer**, a portrait three-lane dodge game: top steering left, bottom steering right, automatic forward travel, distance scores and separate NVS record `rc0`.
- Added **Space Shooter**, a landscape left/right-only alien defense game with autonomous firing, three lives, enemy waves and separate NVS record `sh0`.
- Added portrait **Tetris** with seven tetromino kinds, rotations/wall kicks, line clearing, ghost landing guide, progressive gravity, bottom-hold soft drop and NVS record `tet`. Short both-button press rotates; hold both for one second opens the menu.
- Removed **Tower Stack — Solar Temple**. Clockwork Foundry remains as the only Tower theme. Bird and Dino retain their two biomes each; Zigzag stays removed.
- Increased menu row text to **font 2**, displaying **five selections per page** with two pages (5+3), battery gauge and current selection highlighting.
- Corrected Oscar idle semantics: **only physical button input** resets the timer. Active gameplay, auto-firing, gravity, racing and animations no longer count as activity. After **30 seconds** Oscar overlays/pauses *any* game or menu; after **60 seconds total** the board enters deep sleep. Pressing any button dismisses Oscar and resumes the paused game without leaking an action. Wake from deep sleep by top GPIO0; the prior game is restored to READY state.
- Added integration tests for Bird, Dino, Tower, Tetris, Shooter and Racer inactivity, no-op top resetting idle, screensaver dismissal and phase thresholds; previews generated from the actual C++ Renderer in landscape/portrait.

## v6.4 — Game selection menu

- Added one-second two-button chord to open the menu; top cycles selections and bottom starts the selected game. Gameplay remains one-button in Bird/Dino/Tower.
- Default cold-boot menu selection: Tower Stack — Foundry; separate highlighted cursor and active game.

## v6.3 — Oscar screensaver and deep sleep

- Added 30-second Oscar screen, 60-second deep sleep, GPIO0 active-low wake and battery divider shutoff.
- Introduced independent HUD/RTC power state functionality. (The old active-game sleep exemption was corrected in v6.8.)

## v6.2 — Battery gauge

- Added optional GPIO34/GPIO14 voltage sampling, filtering, estimated percentage and low-battery coloring.

## Earlier versions

- Established the original Blocky Bird and Dino Dash engine, multiple biomes, corrected TFT rotation 3, progressive Bird difficulty, Dino double jump/obstacle landing and slow arcing projectiles.
- Added Tower Stack physics, score recording and theme rendering.
