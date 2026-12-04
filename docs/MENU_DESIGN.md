# Game selection — UX specification (v6.10)

The original ST7789 has only 240×135 pixels. The v6.10 menu uses the full landscape panel while keeping the entire list visible within two pages.

- Header (y=0–21): TCG TRACKER wordmark, battery capacity, page-progress strip.
- Five option rows (y=23–112): each 18 pixels tall, each with number, game-type icon, **14-pixel-high custom bitmap text**, and a distinct accent color. Selected row has a brighter outline and right-side selection glyph.
- Footer (y=115–134): button hints A NEXT, B PLAY, two page lights, numeric page indicator.
- Page 1: BIRD MEADOW, BIRD NETHER, DINO BADLANDS, DINO MOONBASE, TOWER FOUNDRY.
- Page 2: TETRIS, SPACE SHOOTER, TRAFFIC RACER.
- Cold boot selection: TOWER FOUNDRY (entry 5, page 1).

## Interaction

- Top button in menu: highlight next item, advancing page automatically; item 8 wraps to 1.
- Bottom button in menu: start a fresh run of the highlighted game.
- The menu opens on cold boot/reset only; a held two-button chord is a game action, not a menu shortcut.
- On three legacy games top alone is a no-op during gameplay, bottom operates as before. Tetris/Shooter/Racing retain their dedicated two-button controls.
- The Oscar screensaver begins after 30 seconds without physical button activity, irrespective of game/menu; deep sleep begins at 60 seconds, restoring the previous selection on GPIO0 wake.

These PNG previews come from the production C++ drawing functions with a native framebuffer stub; legacy TFT_eSPI text is approximately overlaid for the preview but custom 14px menu labels and colored icons are rasterized directly.
