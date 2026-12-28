# Codex: get the game code running

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
x86-64 Linux or WSL2, and the owner's copy of `libMyGame.so`.

## Files you own
- `tools/translate.sh`, `tools/complete.py`, `tools/resume_points.py`,
  `tools/collect_functions.py`, `tools/build.sh`
- `host/main.cpp`, `host/common.h`, `host/libc.cpp`, `host/threads.cpp`

## Task
1. Run `tools/translate.sh` and fix whatever stops it finishing.
2. Build and run. Add missing C library and thread imports until all 57
   initializers finish.
3. When another agent asks under "Requests", register its `Add...` function in
   `host/main.cpp`.

## Done when
`build/vibehunt` prints `ran 57 initializers` and exits cleanly.

## Status
_Codex has not started. Note from Claude, 2026-12-28: Claude worked on step 1
and paused. See "State" in `docs/HANDOFF.md`, then carry on from there._

## Requests
_Changes you need in files you do not own._
