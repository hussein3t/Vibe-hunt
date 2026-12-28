#!/usr/bin/env bash
# Run before every commit. Needs no game files.
set -euo pipefail
cd "$(dirname "$0")/.."
bad=$(git ls-files | grep -Ei '\.(apk|apks|xapk|so|o|bc|7z(\.[0-9]+)?|png|mp3|plist|ttf)$' || true)
[ -z "$bad" ] || { echo "Game or build files are tracked:"; echo "$bad"; exit 1; }
for f in tools/*.py recompiler/lift_all.py; do
  python3 -c 'import ast,sys; ast.parse(open(sys.argv[1]).read(), sys.argv[1])' "$f"
done
for f in tools/*.sh; do bash -n "$f"; done
for f in runtime/{runtime,cooperative_poll,format}.cpp host/*.cpp; do
  "${CXX:-clang++-18}" -std=c++20 -DADDRESS_SIZE_BITS=64 -Ithird_party/remill-include -Iruntime -Ihost \
    -fsyntax-only -w "$f"
done
echo "checks passed"
