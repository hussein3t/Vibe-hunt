# Antigravity: the Java (JNI) side

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
The repository. The owner's APK helps, for finding which Java methods the
game calls.

## Files you own
- `host/jni.cpp`, `host/jni.h` (new)
- `docs/jni.md` (new)

## Task
1. In `docs/jni.md`, list the `Java_...` functions and `JNI_OnLoad` the library
   exports, and the Java classes and methods it asks for. Mark anything you
   could not confirm.
2. Then write a minimal fake `JavaVM` and `JNIEnv` for the guest in
   `host/jni.cpp`, exposed as `void AddJni(Imports &)`. Unhandled calls must
   print their name and stop. reincomp's `host/jni_host.cpp`
   (https://github.com/veritr1x/reincomp) is a reference; keep its licence
   notice if you copy code.

## Done when
The list is checked against the library, and `tools/check.sh` passes.

## Status
_Not started. Replace this with what you did, what you ran and what happened._

## Requests
_Changes you need in files you do not own._
