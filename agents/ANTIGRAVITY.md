# Antigravity: the Java (JNI) side

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
Only the repository. `docs/jni.md` holds what was extracted from the game.

## Files you own
- `host/jni.cpp`, `host/jni.h` (new)
- `docs/jni.md` (new)

## Task
Write a minimal fake `JavaVM` and `JNIEnv` for the guest in `host/jni.cpp`,
exposed as `void AddJni(Imports &)`, using `docs/jni.md`. Remember that the
guest reaches JNI through function tables of guest-callable addresses:
`runtime.AddImport` in `host/main.cpp` shows how a fake address is bound to a
host function. Start with `GetEnv`, `FindClass`, `GetStaticMethodID`, string
functions and reference functions. Unhandled calls must print their name and
stop. reincomp's `host/jni_host.cpp` (https://github.com/veritr1x/reincomp) is
a reference; keep its licence notice if you copy code.

## Done when
`tools/check.sh` passes, and your status says what has and has not been run.

## Status
_Not started. Replace this with what you did, what you ran and what happened._

## Requests
_Changes you need in files you do not own._
