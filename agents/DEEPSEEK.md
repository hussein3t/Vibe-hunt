# DeepSeek: saved settings

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
No game files. If you cannot reach the repository (for example in a chat
window) and it is not public, ask the owner to paste `AGENTS.md`,
`docs/HANDOFF.md`, the three files in `agents/` and `host/common.h`. Reply with
whole files. The owner commits them to your branch.

## Files you own
- `host/prefs.cpp`, `host/prefs.h` (new)
- `tests/prefs_test.cpp` (new)

## Task
The game saves settings and progress through the Java methods
`Cocos2dxHelper.get*ForKey`, `set*ForKey` and `deleteValueForKey` (see
`docs/jni.md`). Write the store behind them as plain C++: typed get (with a
default), set and delete for bool, int, float, double and string, saved to a
file whose path the caller passes in. A save must survive the program being
killed part way (write a temporary file, then rename). Do not touch JNI; Claude
connects it.

## Done when
A test using temporary files passes, and `tools/check.sh` passes.

## Status
_Not started. The earlier asset reading task was done by Antigravity._

## Requests
_Changes you need in files you do not own._
