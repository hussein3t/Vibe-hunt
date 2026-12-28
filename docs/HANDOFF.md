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
Worked:
- First-pass translation of 37,478 functions, no compile failures.
- Loader mapped, relocated and began running initializers. It stopped at an
  address with no translated entry (`0x80892128`), the reason
  `tools/complete.py` exists.

Not verified:
- `tools/complete.py` has still not finished. It reached round 29 or later,
  adding one entry per round. The cause was a chain of `st3 {..}[n]` lane
  stores, each lane number counted as a new instruction kind. The script now
  groups lane numbers together; **that change has not been run**.
- No build has included the output of `complete.py`.
- `tools/translate.sh` has never been run end to end.
- Nothing about whether translated code computes correct results.

Timing seen on a 2-core machine: first pass about 25 minutes, completion
longer than that. Finished pieces are kept, so an interrupted run resumes.

Known gaps:
- `runtime/aarch64_fallback.h` emulates multiple-structure loads and stores
  only. Single-lane forms such as `st3 {..}[n]` are not handled there and will
  stop the program if reached.
- `resume_points.py` cannot read the address at some `__remill_error` calls
  (451 at the last count). Those may show up as
  `unresolved indirect target`.
- About half the imports are missing: OpenGL ES, EGL, OpenSL ES, AAssetManager,
  sockets, `setjmp`/`longjmp`, `dl_iterate_phdr` and others.
- No JNI yet. The game is started by Java through `JNI_OnLoad` and
  Cocos2d-x native methods.
- C++ exceptions thrown by the game are probably not supported.
- pthread key destructors are not run.

## Next tasks, in order
1. Run `tools/complete.py` to the end. If it is slow to settle, look at what
   each round adds (`extra-N/heads.txt` beside the object folder).
2. Run `build/vibehunt` and add the imports it reports, until all initializers
   finish.
3. Test translated functions against known results.
4. JNI environment and the calls `AppActivity` makes at start.
5. Window, OpenGL ES, asset reading: title screen.
