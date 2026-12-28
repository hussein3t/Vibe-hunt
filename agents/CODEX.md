# Codex: check the translated code

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
x86-64 Linux or WSL2, and the owner's copy of `libMyGame.so`.

## Files you own
- `tools/translate.sh`, `tools/complete.py`, `tools/resume_points.py`,
  `tools/collect_functions.py`, `tools/build.sh`
- `host/main.cpp`, `host/common.h`, `host/libc.cpp`, `host/threads.cpp`

## Task
1. Run `tools/translate.sh` on a clean folder, fix whatever stops it, and
   check that `build/vibehunt` still runs all 57 initializers.
2. Add `tests/math_test.cpp`: call translated functions that have known
   answers (for example vector and matrix functions exported under
   `cocos2d::`) and compare with the expected values.
3. When another agent asks under "Requests", register its `Add...` function in
   `host/main.cpp`.

## Done when
A clean translation runs the initializers and the test passes.

## Status
Task 3 was done for `AddJni` and `AddAssets` by Antigravity. Tasks 1 and 2 are
not done.

_Claude got the initializers running on 2026-12-28; see "State"
in `docs/HANDOFF.md`._

## Requests
_Changes you need in files you do not own._
