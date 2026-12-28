# DungeonCrawler: Expedition — V4.3 Combat Readability (experimental)

Based on V4.2 Feel & Hunt. No changes to the weapons, apparel, health budgets,
dragon choreography, pursuit AI, or exploration movement rules.

## Try it

- `SlimeLesson.bat` / `--slime-lesson`: real isolated encounter from the native
  combat engine, using a level-one hero. No XP/profile changes. Try attacking
  the sealed core, choose Defend (2), and press W when the bar fills.
- `DragonChain.bat`: five-hit dragon sequence.
- `GoblinFeint.bat`: authored recoil test.
- `SleepingKing.bat`: lair from V4.2.
- `Expedition.bat`: full expedition selection, including the revised Catacombs.
- Classic mode: first actual encounter of each run is a single beginner slime.
  In Expedition a slime replaces the skeleton near the Catacombs entrance;
  it is visible immediately, but the optional no-combat route is preserved.

## Focus UI

One fixed, centered three-row canvas: the active key and a two-line bar
(up to 56 cells; adapts to native terminal width). No lane legend, combo
counter, intent paragraph, instructions, or status history during a QTE.
The same deterministic feint/hesitation and hush timing remains. Full white
bar and chevrons around the active key mark impact. Amber marks the late-block
window; the player should aim for the white release.

Perfect -> green full spark/settle, clear metallic deflection.
Block -> amber half-bar, short muted contact.
Miss -> red fractured bar, heavier low impact (early/wrong-key reason if known).
These shapes and labels work without color. Effects are original generated
one-shot non-musical percussion in memory, played asynchronously on Windows
via WinMM and controlled by the existing mute/volume setting. Linux and
other platforms have the same visual feedback but no new audio backend.
There are no new audio asset dependencies.

## Slime

- One W, one linear 1400ms anticipation; 1050ms preparation; perfect window
  700ms; late block ends at 1000ms. 280ms between impacts.
- No feints, multi-hit attacks, spell attacks, crits or multiple actions;
  max 2 HP threatened damage per strike, including high ranks.
- Its core is sealed at encounter entry. No direct or status damage, freeze,
  preemptive attack or late riposte can bypass the seal. A true perfect parry
  exposes the core before applying a charged counter. A block never consumes
  the riposte charge on a still-sealed core. The opening persists for that
  fight; ordinary offense then works again. Choose Defend, don't simply wait.
- A guard-only strategy can open the core but stall if it never attacks to
  recharge or finish the enemy. This is intentional: it teaches both sides
  of the combat loop, not infinitely repeated free counterattacks.

## Reproduce

    JOBS=6 ./tools/build-linux.sh build-local
    ./build-local/DungeonCrawlerTests
    ./build-local/DungeonCrawlerExpeditionTests
    mkdir -p results-v4
    ./build-local/DungeonCrawlerBots --balance-combat results-v4/combat.csv 32 22001 new
    ./build-local/DungeonCrawlerBots --expedition results-v4/expeditions.csv 32 74001 new
    python3 tools/test-vertical-pty.py ./build-local/DungeonCrawlerPP results-v4/frames.json
    python3 research/generate_readability_report.py

Windows cross-compile: same LLVM-MinGW route as BUILD_V42.md.
The native Windows binary has been cross-compiled but not run or listened
to on Windows in this environment. Linux PTY tests exercise timed key events,
the actual frame output at wide/narrow terminal sizes, and the complete
interactive tutorial. Human feel is not a metric a bot can validate. The
tracked historic itch-build WASM files are not updated and must not be
published as this revision.
