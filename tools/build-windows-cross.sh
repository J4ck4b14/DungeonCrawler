#!/usr/bin/env bash
# Linux host with llvm-mingw installed; pass its x86_64-w64-mingw32-clang++ as CXX.
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${CXX:-x86_64-w64-mingw32-clang++}"
build="${1:-build-windows}"
mkdir -p "$build/objects"
flags=(-std=c++20 -O2 -Wall -Wextra -Wpedantic -Isrc)
objects=();pids=()
batch(){ for pid in "${pids[@]}"; do wait "$pid"; done;pids=(); }
while IFS= read -r source;do
  object="$build/objects/${source//\//_}.o"
  ("$CXX" "${flags[@]}" -c "$source" -o "$object.tmp" && mv "$object.tmp" "$object") &
  pids+=("$!");objects+=("$object")
  if [[ ${#pids[@]} -ge "${JOBS:-4}" ]];then batch;fi
done < <(find src -name '*.cpp' ! -name main.cpp |sort)
batch
"$CXX" "${flags[@]}" src/main.cpp "${objects[@]}" -static -lwinmm -o "$build/DungeonCrawlerPP.exe"
