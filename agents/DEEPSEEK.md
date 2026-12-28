# DeepSeek: asset reading

Read `AGENTS.md` and `docs/HANDOFF.md` first. Then read the other files in
`agents/` as `AGENTS.md` describes.

## Needs
No game files. If you cannot reach the repository (for example in a chat
window) and it is not public, ask the owner to paste `AGENTS.md`, `docs/HANDOFF.md`, the three
files in `agents/`, `host/common.h` and `host/libc.cpp`. Reply with whole
files. The owner commits them to your branch.

## Files you own
- `host/assets.cpp` (new)
- `tests/assets_test.cpp` (new)

## Task
Provide the `AAsset...` and `AAssetDir...` imports the library uses, reading
from a normal folder (the extracted `assets/` of the game), as
`void AddAssets(Imports &)`. The imports are `AAssetManager_fromJava`,
`AAssetManager_open`, `AAssetManager_openDir`, `AAsset_close`,
`AAsset_getLength`, `AAsset_openFileDescriptor`, `AAsset_read`,
`AAssetDir_close` and `AAssetDir_getNextFileName`. Follow the Android NDK
documentation for return values. Reject paths that leave the folder. Take the
folder from the `VIBEHUNT_ASSETS` environment variable.

## Done when
A test using made-up files passes, and `tools/check.sh` passes.

## Status
_Not started. Replace this with what you did, what you ran and what happened._

## Requests
_Changes you need in files you do not own._
