#!/usr/bin/env bash
# Translate libMyGame.so to x86-64 objects. Linux x86-64, LLVM 18.
# Usage: tools/translate.sh path/to/libMyGame.so [build-dir]
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
lib="$1"
out="${2:-$root/build}"
mkdir -p "$out"
[ -d "$out/toolchain" ] || python3 "$root/recompiler/linux/build_toolchain.py" --out "$out/toolchain"
python3 "$root/tools/collect_functions.py" "$lib" "$out/heads.txt"
python3 "$root/recompiler/lift_all.py" --lib "$lib" --bias 0x80000000 --heads "$out/heads.txt" \
    --toolchain "$out/toolchain" --poll "$out/toolchain/poll-instrument" \
    --target x86_64-linux-gnu --out "$out/objects" --jobs "$(nproc)"
python3 "$root/tools/complete.py" "$lib" "$out/objects" "$out/heads.txt" "$out/toolchain"
