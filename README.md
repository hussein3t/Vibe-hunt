# Vibe Hunt

An unofficial, private PC port of the Android game Big Hunter (by Kakarod),
built by translating its ARM64 game library to x86-64.

**Status: early.** The translated game library loads and runs its 57 start-up
routines on Linux. It shows nothing on screen yet.
No game files are in this
repository; you need your own copy. Do not share builds without the
developer's permission.

## Source build

Big Hunter 3.1.2: `lib/arm64-v8a/libMyGame.so` from
`split_config.arm64_v8a.apk`. Cocos2d-x 3.17.2, Box2D and Chipmunk, 64-bit
ARM, stripped but with exported C++ names.

## Translate the game library

On x86-64 Linux with LLVM 18, `libgflags-dev` and `libgoogle-glog-dev`:

    pip install -r requirements.txt
    tools/translate.sh path/to/libMyGame.so

Agents: read `AGENTS.md`, then `docs/HANDOFF.md`.

## Plan

1. Translate the game library (done, untested).
2. Provide the Android functions it imports on PC.
3. Show the title screen.
4. Mouse controls, sound, saves. Windows first.

## Credits

`recompiler/` and `runtime/` come from
[reincomp](https://github.com/veritr1x/reincomp) (commit 3b9c7ef), MIT:
see `third_party/reincomp-LICENSE`. `third_party/remill-include/` is from
[Remill](https://github.com/lifting-bits/remill), Apache-2.0.
`runtime/` is copied unchanged from reincomp.

## Run

After `tools/translate.sh`, build with `tools/build.sh`, then run
`build/vibehunt path/to/libMyGame.so`. See `docs/HANDOFF.md` for the state.
