# Blocky Arcade Lua — install and test on the original LilyGo T-Display

The default Lua firmware ships one built-in package: the TCG point tracker, a two-player
0-9 counter utility. Audio and Bluetooth are intentionally absent. Wi-Fi is only
used during local installation, then shut down. The old C++ build remains a
separate recovery/reference target, not a hidden fallback for Lua games.

## 1. Build and flash once

Use an original ESP32-D0WD T-Display, not the S3 variant. This project retains
the previous 16 MiB flash configuration and partition table. Before flashing
or initializing storage, verify the physical chip size (for example, with
esptool.py flash_id). If it is smaller than 16 MiB, do not use this partition
configuration: adjust the storage/flash configuration first. Back up any
existing flash contents you need. Do not run an erase-all command.

From an up-to-date master checkout, build with PlatformIO (the project pins Espressif32 6.10.0 and
TFT_eSPI 2.5.43):

    pio run -e lua-arcade
    pio run -e lua-arcade -t upload
    pio device monitor -b 115200

The GitHub Actions hardware-test artifact includes firmware.bin, bootloader.bin,
partitions.bin and a ready-to-upload tap_target.arcade package. Prefer the
PlatformIO upload command, which handles all flash offsets correctly.
The lilygo-t-display target is the original silent C++ reference build.

## 2. Test the built-in tracker

Cold boot highlights option 1 (TCG Tracker) at the top of page 1, with the
four First Pick duels below it. Top cycles,
bottom selects and starts; press reset to return to the menu. The tracker is
landscape: top adds one point to the red counter (right, drawn rotated
180° so the player across the table reads it upright), bottom adds one
point to the blue counter (left, upright — the owner's), each counter
wraps 9 -> 0, and a short both-button tap resets both to zero. While
playing, the
screen shows only the two digits — no title, battery, labels or hint bar
(those live on the ready card). The
battery gauge and the five-minute inactivity deep sleep are retained; the
Oscar screensaver stage is removed, so the game runs uninterrupted until
sleep. The normal screen uses the same 16-bit framebuffer, with the previous
8-bit fallback if allocation fails.

The firmware shows a recoverable game error instead of silently switching
to the C++ game if a Lua module fails. Capture the serial diagnostic if this
happens.

## 3. Prepare a game package

Build the independent sample game without compiling firmware:

    python3 tools/pack_game.py examples/tap_target/manifest.json tap_target.arcade

Or use the package from the Actions artifact. Tap Target is a small
independently authored Lua game: lower button moves the target and increments
the score. To author another game, copy the sample directory, change the
package ID and world ID in its manifest, edit main.lua and use the same packer.

Manifest v1 contains a positive integer version, schema_version=1,
api_version=1, runtime=lua, entry filename, and one to four unique worlds
(variant, orientation, control profile, title and world ID). ID limits:
package 13 chars, world 15 chars, lowercase ASCII letters/digits/-/_.
Titles are printable ASCII up to 24 characters; long labels are clipped
on the small physical menu. Built-in IDs are reserved. Source is UTF-8,
at most 32 KiB. The envelope is 241 bytes plus the source and contains a
SHA-256 covering the metadata and Lua payload. No ZIP, bytecode, extra
assets or external code dependencies in this version. The digest detects
corruption; it is not a signature.

## 4. Connect and upload

1. In the arcade menu, cycle to INSTALL GAMES and press bottom.
2. If storage is not initialized, the device asks whether to format the
   game storage partition. Confirm with bottom only after checking physical
   flash capacity and backing up storage contents. Top cancels. No automatic
   format occurs. Firmware and NVS scores are separate partitions.
3. The display shows a Wi-Fi QR code, the temporary Blocky-xxxx network, and
   its eight-character, case-sensitive password. Scan the code with your phone
   to join, or enter the shown credentials manually. There is no internet on
   this hotspot; stay connected when prompted. If QR generation fails, the
   manual credentials remain visible.
4. A captive-portal popup may appear. If it does not, open Safari/Chrome
   and enter http://192.168.4.1/ directly. If a phone's captive mini-browser
   cannot open the file picker, use the full browser instead.
5. Choose tap_target.arcade using the file picker (or drag/drop on a
   laptop), then Upload game. Transfer progress is followed by validation.
   Success is shown only after a verified flash commit.
6. The installed-games list shows the additional package. Select Disconnect
   on the webpage, or press either arcade button after releasing the
   entry press. The hotspot shuts down and the menu refreshes.
7. Navigate to TAP TARGET and play it. The device does not need a reboot
   or another firmware flash. Additional packages remain across reboot/sleep.

To update a game, increase its manifest version, repack and upload. A previous
verified generation is retained for rollback. Rollback restores that
generation; **Delete** in Uploaded games deletes the package (both versions)
but leaves its NVS scores. The built-in package (tcg_tracker) cannot be overwritten
or deleted. On firmware upgrade, a verified old upload with a built-in ID
is removed; the tracker keeps its package/world score identity.
Duplicate uploaded IDs reconcile to the highest verified version (tie:
lower slot). One previous version within a slot remains for rollback,
not as a second playable game. Different IDs are independent games, even
if their titles match. If cleanup fails, the library remains read-only
until a restart retries cleanup. Installed games are restricted to 16
packages, four worlds each.

This is deliberate local developer mode: unsigned Lua packages from the
owner, one WPA2-connected client, random session token, ten-minute maximum
session, no LAN/internet listener. A quota-limited Lua loader checks the
source and API before committing; game initialization/rendering occurs
when selected. A script that fails at runtime is stopped and displays an
error. The session is not intended as a public distribution service.

## 5. Physical acceptance checklist

- [ ] Verify physical flash/PSRAM and boot the lua-arcade build.
- [ ] Play the built-in TCG tracker: per-player increments, 9 -> 0 wrap,
  both-button reset chord, ignored held chord, resume-from-ready behavior.
- [ ] Play all four first-pick duels (High Card, Coin Clash, Hot Potato,
  Texas Hold'em): start/replay on either button, chord immunity, winner
  banner readable from the winning player's seat, automatic tie redeals.
- [ ] Check the five-minute inactivity deep sleep, wake-to-READY, the both-button reset chord, and reset-to-menu behavior.
- [ ] Test Wi-Fi session on laptop and iPhone: captive popup and direct URL,
  file picker, success/error messages, disconnect, re-entry.
- [ ] Upload Tap Target, play, reboot, verify game and best score persist.
- [ ] Upload a newer version, roll back, delete, then reinstall; verify scores.
- [ ] Upgrade with a previously uploaded tcg_tracker package: one menu
  entry, old upload reclaimed. Attempt to upload/delete its built-in ID.
- [ ] Test a truncated/corrupt file, interrupted upload, duplicate version,
  invalid script and low-storage condition; existing games should remain.
- [ ] Verify physical power interruption during upload/commit/remove and
  recovery. Host filesystem tests do not establish real flash atomicity.
- [ ] Measure serial FPS, free/minimum heap, largest block, Lua allocator
  current/peak and loop-task stack high-water mark in every game and upload
  mode. Target 60 Hz simulation, roughly 30 FPS display and at least 20 KiB
  free internal heap, with no resets or repeated load/unload leak.
- [ ] Repeat at least 100 selection and portal cycles. Capture serial logs
  if the 16-bit framebuffer falls back, a Lua game fails or Wi-Fi stalls.

## Verification boundary

Host CI compares native C++ and the vendored Lua interpreter for the original
games and RGB565 framebuffers plus text commands. It also exercises the
production package store against a host filesystem with injected errors and
plays a newly installed Lua module. Both ESP32 firmware targets compile.
Actual captive-portal behavior, flash power-cut behavior, memory/GC timing,
display transfer and physical buttons still require the board test above.
BLE, audio, browser Lua simulation/studio and signed public packages are
deferred. Do not merge or deploy to a production device until accepted.
