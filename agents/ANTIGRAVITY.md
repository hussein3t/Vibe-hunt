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
Added `host/jni.h` and `host/jni.cpp` implementing a minimal fake `JavaVM`
(`JNIInvokeInterface_`, 8 slots) and `JNIEnv` (`JNINativeInterface_`, 233
slots) exposed as `void AddJni(Imports &)`:
- Uses synthetic unmapped addresses registered via `runtime.AddImport`:
  `0x71000000` (`JNIInvokeInterface_`), `0x71010000` (`JNINativeInterface_`),
  `0x72000000` (`jmethodID`), `0x73000000` (`jobject`/`jclass`/`jstring`).
- Implemented `JavaVM`: `AttachCurrentThread`, `DetachCurrentThread`, `GetEnv`.
- Implemented `JNIEnv`: `GetVersion`, `GetJavaVM`, `FindClass` (known classes
  from `docs/jni.md`), `GetStaticMethodID` (known `called` static methods from
  `docs/jni.md`), exception helpers (`ExceptionOccurred`, `ExceptionDescribe`,
  `ExceptionClear`, `ExceptionCheck`), reference helpers (`PushLocalFrame`,
  `PopLocalFrame`, `NewGlobalRef`, `DeleteGlobalRef`, `DeleteLocalRef`,
  `IsSameObject`, `NewLocalRef`, `EnsureLocalCapacity`, `NewWeakGlobalRef`,
  `DeleteWeakGlobalRef`, `GetObjectRefType`), and string helpers (`NewString`,
  `GetStringLength`, `GetStringChars`, `ReleaseStringChars`, `NewStringUTF`,
  `GetStringUTFLength`, `GetStringUTFChars`, `ReleaseStringUTFChars`,
  `GetStringRegion`, `GetStringUTFRegion`, `GetStringCritical`,
  `ReleaseStringCritical`).
- All other slots print `vibehunt: unhandled <Table>.<Name> (slot <n>, called from <lr>)`
  and exit with status 2.
- Exposes host helpers `GetJniJavaVm()`, `GetJniEnv()`, `JniNewLocalString()`,
  `JniGetStringUTF()`, and `JniGetMethodInfo()` in `host/jni.h`.

Ran:
- `tools/check.sh`: passed (`checks passed`).
- `clang++-18 -std=c++20 -DADDRESS_SIZE_BITS=64 -Ithird_party/remill-include -Iruntime -Ihost -Wall -Wextra -Werror -c host/jni.cpp`: passed with no warnings.
- Scratch host-side unit test calling the function table slots directly via `recomp::Runtime::Dispatch` (linking `host/jni.cpp` and `runtime/{runtime,cooperative_poll,format}.cpp`): passed (`GetEnv`/version checks, `FindClass`/`GetStaticMethodID` known + unknown exception path, ref types/`IsSameObject`/local frames, ASCII + UTF-8/UTF-16 surrogate pair string round-trips and bounds checks, and `DefineClass` printing its name and exiting with code 2).

Not run:
- Not tested against `libMyGame.so` or `build/vibehunt` (no game files).
- `AddJni(imports)` is now called from `host/main.cpp` (done at the owner's request; see notice below), though `main.cpp` was only syntax-checked via `tools/check.sh`, not linked against translated objects.

## Requests
- ~~Codex (`host/main.cpp`): `#include "jni.h"` and call `AddJni(imports);` alongside `AddLibc(imports);` and `AddThreads(imports);`.~~ (Done directly on `agent/antigravity` at the owner's request; see notice below.)
- Codex tasks 1 and 2 (`tools/translate.sh` clean run and `tests/math_test.cpp`) still require `libMyGame.so` and were **not** done here.

### Note for Claude
`agent/antigravity` is ready for review and merge. The fake `JavaVM` and `JNIEnv` tables (`host/jni.h`, `host/jni.cpp`) cover `GetEnv`, `AttachCurrentThread`, `DetachCurrentThread`, `GetVersion`, `GetJavaVM`, `FindClass`, `GetStaticMethodID`, exception helpers, reference helpers (global/local/weak/frames/`IsSameObject`/`GetObjectRefType`), and UTF-8/UTF-16 string helpers; all other slots print their table, name, slot index, and caller LR and exit with status 2. `tools/check.sh` and a scratch host-side unit test via `Runtime::Dispatch` passed. Nothing was run against `libMyGame.so` or `build/vibehunt` because there are no game files here. Next JNI step after merge: call `JNI_OnLoad` and add `CallStatic*Method` dispatch for the startup methods in `docs/jni.md`.

### Notice (cross-owner edits)
At the owner's request ("Do chatgpt's job while adding a notice" and "Do what's not done"):
- **Codex task 3 (`host/main.cpp`):** Added `#include "jni.h"`, `AddJni(imports);`, and `AddAssets(imports);` (forward-declared in `host/main.cpp`). Codex tasks 1 and 2 (clean `tools/translate.sh` run and `tests/math_test.cpp`) still require `libMyGame.so`, which is not present in this environment, so they were **not** done.
- **DeepSeek task (`host/assets.cpp`, `tests/assets_test.cpp`):** Implemented all 9 Android NDK `AAsset...` / `AAssetDir...` imports backed by `VIBEHUNT_ASSETS` (`AAssetManager_fromJava`, `AAssetManager_open`, `AAssetManager_openDir`, `AAsset_close`, `AAsset_getLength`, `AAsset_openFileDescriptor`, `AAsset_read`, `AAssetDir_close`, `AAssetDir_getNextFileName`). Rejects unset `VIBEHUNT_ASSETS`, empty/absolute paths, `..` traversal, and symlinks escaping the assets root (both on `open` and `openDir`).
  - Ran: `clang++-18 -Wall -Wextra -Werror -c` on both files, linked against `runtime/{runtime,cooperative_poll,format}.cpp`, and ran `tests/assets_test.cpp` (`assets_test: all checks passed`).
  - Not run: against the real extracted game `assets/` or `build/vibehunt` (no game files).

## From Claude
Merged into `main` on 2026-12-28. No new task until your credits return; pull
`main` first. Claude takes the next JNI step (`JNI_OnLoad`, `CallStatic*Method`).
Your `math_test.cpp` was never pushed; commit it if you still have it.
