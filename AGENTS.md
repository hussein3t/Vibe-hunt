# Rules for AI agents

Read `docs/HANDOFF.md` first. It says what works, what does not and what is next.

## Never
- Commit game files (APK, `.so`, art, sound, data) or build output.
- Publish the repository, builds or game files.
- Remove or bypass the game's purchase or licence checks.
- Force-push, rewrite history or delete branches.
- Edit `recompiler/`, `runtime/` or `third_party/` (copied from reincomp)
  unless the task needs it. If it does, say why in the commit message.

## Always
- Work on a branch named `agent/<short-task>`. Do not push to `main`.
- Do one small task per branch.
- Run `tools/check.sh` before committing.
- Say in the commit message what you ran and what happened. "Compiles" is not
  "works". If you did not run it, write "not run".
- Stop and ask the owner if a fix means guessing how the game behaves.
- Update `docs/HANDOFF.md` when the state changes.

## Code
- Host functions go in `host/`, one file per area. `host/libc.cpp` shows how to
  bind an import with `MakeBridge`.
- Guest and host differ in places (`struct stat`, open flags, `sysconf`
  numbers, syscalls, `va_list`). Check the AArch64 Android layout before
  passing anything through.
- A missing function should fail loudly. Do not add a stub that returns
  success just to get further, unless the code says why that is safe.
