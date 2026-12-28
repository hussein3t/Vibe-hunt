#!/usr/bin/env bash
# Link the translated objects with the runtime and host code.
# Usage: tools/build.sh [build-dir]   (after tools/translate.sh)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
out="${1:-$root/build}"
cxx="${CXX:-clang++-18}"
flags=(-std=c++20 -O2 -pthread -DADDRESS_SIZE_BITS=64 -I"$root/third_party/remill-include" -I"$root/runtime" -I"$root/host")
mkdir -p "$out/host"
{
  echo '#include "runtime.h"'
  echo 'extern "C" {'
  nm --defined-only "$out"/objects/*.o | awk '$2 ~ /^[Tt]$/ && $3 ~ /^sub_[0-9a-f]+$/ {print $3}' | sort -u > "$out/host/symbols"
  sed 's/.*/Memory *&(State \&, addr_t, Memory *);/' "$out/host/symbols"
  echo '}'
  echo 'extern const recomp::Trace kTraces[] = {'
  sed 's/^sub_\(.*\)$/{0x\1, sub_\1},/' "$out/host/symbols"
  echo '};'
  echo 'extern const size_t kTraceCount = sizeof(kTraces) / sizeof(kTraces[0]);'
} > "$out/host/traces.cpp"
pids=()
for src in "$root"/runtime/{runtime,cooperative_poll,format}.cpp "$root"/host/*.cpp "$out/host/traces.cpp"; do
  "$cxx" "${flags[@]}" -c "$src" -o "$out/host/$(basename "${src%.cpp}").o" &
  pids+=($!)
done
for pid in "${pids[@]}"; do wait "$pid"; done
"$cxx" -pthread "$out"/host/*.o "$out"/objects/shard-*.o -o "$out/vibehunt" -lm -latomic -ldl
echo "built $out/vibehunt"
