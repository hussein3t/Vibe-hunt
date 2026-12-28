# Handoff (last updated 2026-12-28)

## Goal
Run Big Hunter 3.1.2 on PC. Linux x86-64 first (for testing), then Windows,
with mouse controls, sound and saves.

## The input
Not in this repository. The owner has an `.apks` export of the game. The only
file needed so far is `lib/arm64-v8a/libMyGame.so`, inside
`split_config.arm64_v8a.apk`. Art and sound are in `base.apk` under `assets/`.

Cocos2d-x 3.17.2, plain C++, with Box2D and Chipmunk. AArch64, stripped, with
exported C++ names. 57 initializers. 352 function imports besides data ones.

## Layout
| Path | What it is |
| --- | --- |
| `recompiler/` | ARM64 to x86-64 translator (from reincomp) |
| `runtime/` | Runs translated code (from reincomp) |
| `host/` | Ours: loader and Android functions |
| `tools/` | Ours: translate, complete, build, check |

## Build (x86-64 Linux, or WSL2 on Windows)
Needs LLVM 18 (with `llvm-18-dev`), `libgflags-dev`, `libgoogle-glog-dev`,
cmake, git, Python 3 and `pip install -r requirements.txt`.

    tools/translate.sh path/to/libMyGame.so
    tools/build.sh
    build/vibehunt path/to/libMyGame.so

The library is mapped at `0x80000000`; guest and host addresses are the same.
Imports get fake addresses from `0x70000000` that dispatch to host functions.

## State
Worked (2026-12-28, on a 2-core Linux machine):
- Translation and `tools/complete.py` finished: 42,897 entries.
- `build/vibehunt` loads the library, runs all 57 initializers and exits
  with status 0. That is all it does so far: no window or sound.
- `host/jni.cpp` provides a fake `JavaVM` and `JNIEnv`, and `host/assets.cpp`
  reads game assets from `VIBEHUNT_ASSETS` (both written by Antigravity,
  merged by Claude). With them the initializers still run; 158 imports are
  missing. `tests/assets_test.cpp` passes. The game does not call either yet.

Not verified:
- `tools/translate.sh` has never been run end to end on a clean folder. The
  working objects came from several resumed runs while the scripts changed.
- Nothing about whether translated code computes correct results, beyond the
  initializers not crashing.

Timing: first pass about 25 minutes, completion longer than that. Finished
pieces are kept, so an interrupted run resumes.

Known gaps:
- `runtime/aarch64_fallback.h` emulates multiple-structure loads and stores
  only. Single-lane forms such as `st3 {..}[n]` are not handled there and will
  stop the program if reached.
- `resume_points.py` cannot read the address at some `__remill_error` calls
  (451 at the last count). Those may show up as
  `unresolved indirect target`.
- About half the imports are missing: OpenGL ES, EGL, OpenSL ES,
  sockets, `setjmp`/`longjmp`, `dl_iterate_phdr` and others.
- `host/app.cpp` calls `JNI_OnLoad`, `nativeSetContext` and
  `nativeSetAudioDeviceInfo`, and all three return with the real library.
- `host/jni.cpp` handles `GetMethodID` and `Call[Static]<Type>Method` (all
  three argument forms). Each Java method is provided with `DefineJava`; a
  missing one stops the program and prints its name. Only the float and
  stack-argument paths the start-up uses have run; the rest is untested.
- Next: a window with OpenGL ES, then `Cocos2dxRenderer.nativeInit`.
- C++ exceptions thrown by the game are probably not supported.
- pthread key destructors are not run.

## Next tasks, in order
1. Run `tools/translate.sh` on a clean folder and fix what it trips on.
2. Test translated functions against known results.
3. JNI environment and the calls `AppActivity` makes at start.
4. Asset reading.
5. Window and OpenGL ES: title screen.
