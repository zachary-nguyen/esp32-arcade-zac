# Lua migration verification record

> Historical note: this record predates the removal of the eleven built-in Lua
> games. The current firmware ships only the TCG point tracker
> (`games/tcg_tracker/`); the native C++ reference build is unaffected.

## Tower Stack host check

Source revisions: native StackGame.cpp blob a484a58d297c3ed223a5d36129d82a12a8450658 and Lua main.lua blob 2658711a6af6270887867972ed452fef059aba24. Both files plus their native headers were reproduced byte-for-byte from GitHub and their Git blob hashes matched.

A local GCC C++17 native trace generator and the installed system Lua 5.4 shared library (using a float32 conversion and mock graphics API) replayed 18,414 fixed-step/action trace events. State, score, best and record updates matched exactly; 763 render invocations generated 97,451 drawing commands whose types and ranges were validated. This is a script-level differential check, not a run of the complete vendored VM adapter or pixel comparison.

The exact vendored Lua C files were separately checked against upstream Git blob hashes. The host command test/native/run_lua_spike.sh compiles the vendored interpreter, SDK adapter and parity test, but has not been executed in this environment. The ESP32 toolchain and device were unavailable. No physical memory, timing, framebuffer or controls claims are made. The lua-pilot environment remains opt-in and unverified.

Remaining: full native suite after audio removal, exact vendored adapter tests, golden RGB565/text comparison, ESP32 build and physical parity, all other game ports, dynamic catalog/installer and Wi-Fi portal.
