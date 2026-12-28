# DungeonCrawler: Expedition — V4.1 Balance

This is a native C++20 balancing pass on the V4 vertical slice. Both classic and
Expedition use the new weapon curves, robe potency and V4 guard/recovery rules.
Expedition has equal 20-point mid-run character budgets, three rank-IV apparel
pieces and common starting consumables. V4 authored choreography, exploration
and navigation remain intact. Not published to GitHub or itch.

## Play
Main menu 4 or `--expedition`. Native WASD moves; C toggles creep, L listens,
E interacts, X waits, O + direction closes a door, F + direction challenges a
creature, I potions, Q quits. Set DUNGEON_LINE_INPUT=1 for line commands.
Combat menus use Enter. `--expedition 4 74001 1` starts the three-floor route
with the mage. Scenarios 1 Catacombs, 2 Hunt, 3 Sleeping King, 4 linked route;
build 0 Barbarian, 1 Mage, 2 Balanced. The dragon is optional.

`--parry-lab 15 25 3` practices the dragon chain. Wait through windup/feints and
silence; one press per STRIKE. Full perfect: no damage, charged 100% counter,
1–3 mana focus (INT > 0). All correct but late: 30% damage, charged 25% counter;
at least half perfect and no misses: 45% counter. Any miss prevents a counter.
Attack or damaging spell recharges; no extra riposte in a round. A miss remains
85% chip. These damage values are weighted per authored beat.

## Build
CMake 3.21+ / C++20 compiler:
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure

Linux alternate: JOBS=4 ./tools/build-linux.sh build-local
Windows: CMake and Visual Studio, or LLVM-MinGW with the target-prefixed
x86_64-w64-mingw32-clang++ (do not resolve the symlink). Windows cross-build
was compiled but not executed on Windows. The browser HTML template includes the V4 input changes; the tracked
WASM/JS/data binaries are from the published original and are unchanged.
Do not publish this branch as a web build; no new WASM compilation or browser
runtime verification.

## Reproduce the final matrices
The historical benchmark switch is test-only. Never ship it as the game.
It restores V4 damage, equipment, spellbook, focus, block/riposte and old
isolated snapshots while preserving read-only observation fields for bots.
Build it separately: BALANCE_BASELINE=1 JOBS=4 ./tools/build-linux.sh build-v4-baseline
Historical tests have V4.1 expected values and must not be used to judge
the baseline compiler configuration. The paired old-policy expedition CSV
matches the archived V4 CSV byte for byte.

    mkdir -p results/final
    build-v4-baseline/DungeonCrawlerBots --expedition results/final/v4_old.csv 32 64001 old
    build-v4-baseline/DungeonCrawlerBots --expedition results/final/v4_revised.csv 32 64001 new
    build-local/DungeonCrawlerBots --expedition results/final/v41_old.csv 32 64001 old
    build-local/DungeonCrawlerBots --expedition results/final/v41_revised.csv 32 64001 new
    build-local/DungeonCrawlerBots --expedition results/final/v41_holdout.csv 64 74001 new
    build-v4-baseline/DungeonCrawlerBots --balance-combat results/final/v4_combat_revised.csv 32 12001 new
    build-local/DungeonCrawlerBots --balance-combat results/final/v41_combat.csv 32 12001 new
    build-local/DungeonCrawlerBots --balance-combat results/final/v41_combat_holdout.csv 64 22001 new
    python3 research/generate_balance_report.py
    python3 -m pip install pexpect
    python3 tools/test-vertical-pty.py ./build-local/DungeonCrawlerPP

Combat CSV version=4 denotes the unchanged V4 choreography. Ruleset and bot
policy are identified by each filename. Route policy: 0 quiet exit, 1 treasure,
2 noisy exit, 3 deliberate dragon challenge. Combat policy: 0 tactical bot,
1 attacks only, 2 defend-only stress. The fourth and fifth expedition matrices
are the candidate, not historical V4. The revised policy never sees hidden
HP or weakness, enemy planned action enums or the true map. Real terminal
tests are separate from synthetic response-delay modelling.

The delivered V4.1 source-and-tests ZIP contains the raw CSVs and test/build
logs under `results/final`. They are intentionally not versioned in Git;
use the commands above to regenerate the matrices. The previous V4 report
is archived separately. There is no human playtest, exhaustive relic/gear
search, complete classic descent benchmark or Windows runtime verification.
