#!/usr/bin/env bash
# Portable local build when CMake is unavailable. Use CMake normally in CI.
set -euo pipefail
cd "$(dirname "$0")/.."
build="${1:-build-local}"
mkdir -p "$build/objects"
CXX="${CXX:-g++}"
flags=(-std=c++20 -O2 -Wall -Wextra -Wpedantic -Isrc)
if [[ "${BALANCE_BASELINE:-0}" == 1 ]]; then flags+=(-DDUNGEON_BALANCE_BASELINE); fi
if [[ "${SANITIZE:-0}" == 1 ]]; then flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer); fi
objects=()
pids=()
wait_batch() {
  for pid in "${pids[@]}"; do wait "$pid"; done
  pids=()
}
while IFS= read -r source; do
  object="$build/objects/${source//\//_}.o"
  ("$CXX" "${flags[@]}" -c "$source" -o "$object.tmp" && mv "$object.tmp" "$object") &
  pids+=("$!")
  objects+=("$object")
  if [[ ${#pids[@]} -ge "${JOBS:-3}" ]]; then wait_batch; fi
done < <(find src -name '*.cpp' ! -name main.cpp ! -path '*/out/*' | sort)
wait_batch
"$CXX" "${flags[@]}" src/main.cpp "${objects[@]}" -o "$build/DungeonCrawlerPP"
"$CXX" "${flags[@]}" tests/RulesTests.cpp "${objects[@]}" -o "$build/DungeonCrawlerTests"
"$CXX" "${flags[@]}" tests/CombatBots.cpp "${objects[@]}" -o "$build/DungeonCrawlerBots"

"$CXX" "${flags[@]}" tests/ExpeditionTests.cpp "${objects[@]}" -o "$build/DungeonCrawlerExpeditionTests"
