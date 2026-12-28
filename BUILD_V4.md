# DungeonCrawler: Expedition — V4 reconstruction

This candidate derives from the saved V3 C++20 project. Separate experimental
Expedition mode; classic descent continues to use the original procedural
generation/progression. Both use V4 attack phrases. Nothing published online.

## Controls
Main menu 4 or `--expedition`. Direct native WASD keys move; C toggles creep,
L listens, E interacts, X waits, O + direction closes an open door, F + direction
challenges an adjacent creature, I opens potions, Q quits. Set
DUNGEON_LINE_INPUT=1 for line commands. Combat menus use original Enter prompts.
`--expedition 3 64001 2` opens scenario 3, seed 64001, balanced build.
Scenario 1 Catacombs, 2 Hunt, 3 Sleeping King, 4 all three; build 0 barbarian,
1 mage, 2 balanced. No XP or Legacy in Expedition, resource carry between stages.
`--parry-lab 15 25 3` practices the dragon chain.
During Defend, read the tell and hold until STRIKE. Delayed: aim at IMPACT.
Wait through silences. One valid press per strike.
## Native build
C++20 and CMake 3.21+:
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure

Linux alternate: ./tools/build-linux.sh
Windows: build with CMake and Visual Studio or LLVM-MinGW; Windows runtime
verification is separate. Original browser template included, V4 WebAssembly
not built/tested. Do not upload it as-is.

## Verification and reproduced matrices
```sh
./build-local/DungeonCrawlerTests
./build-local/DungeonCrawlerExpeditionTests
./build-local/DungeonCrawlerBots results/combat.csv 32
./build-local/DungeonCrawlerBots --expedition results/expeditions.csv 32
python3 research/generate_report.py
python3 -m pip install pexpect
python3 tools/test-vertical-pty.py ./build-local/DungeonCrawlerPP
```
32 seeds, 21 profiles, V2/V3/V4; combat CSV 63,360 rows, timing CSV
258,048 rows, expeditions CSV 6,720 rows. Source-and-tests contains raw
CSV, summaries, real terminal test logs. Read report for methodology and
class-balance limitations. The historical V2/V3 42,240 encounter rows match
the preceding V3 data byte for byte. Windows cross script requires LLVM-MinGW
and target-prefixed x86_64-w64-mingw32-clang++; use the symlink, not its resolved name.
