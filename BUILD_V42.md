# DungeonCrawler: Expedition — V4.2 Feel & Hunt (experimental)

Based on V4.1 Balance. C++20 native candidate. No changes to weapon curves,
apparel, starting build budgets or guard damage percentages in this pass.

## Play

- **Expedition**: launch the executable with `--expedition` or menu option 4.
  Scenarios 1/2/3 are Catacombs, Hunt and Sleeping King; 4 links all three.
  Builds 0 barbarian, 1 mage, 2 balanced. The dragon is optional.
- **Sleeping King**: `--expedition 3`.
- **Parry Lab**: `--parry-lab 15 25 3` (dragon chain).
  `--parry-lab 4 25 0 2` selects the authored goblin feint variant.
- WASD moves; C toggles creep; R toggles run; L listens; E interacts; X waits;
  O then direction closes a door; I uses potions; Q quits.
  No challenge key: bump/contact starts combat. Combat menus use Enter.
- Creep is quiet, one cell, rear openings possible; exposing yourself takes
  longer on even turns. Walk is one cell and audible. Run advances up to two
  cells, is very loud, stops at doors, resources, walls and actor bodies,
  and spends one of three breath charges. Normal committed actions restore
  one; a run with no breath becomes a normal walk. Mode switches are free.
- Visible enemies can show facing. A rear/sleeping unaware contact in creep
  adds up to 15% max HP, capped at 12 and nonlethal; the front contact grants
  player initiative unless the enemy is tracking/poised. An enemy-initiated
  opening grants it first action in round one, but the hero starts braced
  with no charged riposte. No forced unreactable ambush damage.
- Dragon body occupies seven cells; giant/troll occupy four when placed in
  Expedition. Rendering, pathing, collision and vision all use footprints.
  Hidden limbs are not shown. Enemy bodies do not teleport through walls.
- Hunt: line of sight has facing and occlusion; sound travels by paths and
  doors attenuate it. The wolf detects recent footprints left when departing
  a square, with a 12-turn lifetime and eight-cell path range, approaches
  the trace, searches slowly nearby, resumes pursuit on actual sight.
- Combat: 1050 ms ready phase ignores input; first windup gains 420 ms;
  weighted strikes add an authored 180 ms hesitation to their lead.
  The visible target lane stays fixed through the motion. Normal fills,
  feints plateau and recoil, heavy motions hold before release. Full bar
  always marks the sole real STRIKE. The variant cycles with round/species/
  action family, not a random fake. Recovery after each response window
  lasts 280 ms and drains input. Do not hold a key (native terminal
  keyboards cannot reliably expose physical key-up events cross-platform).

## Reproduce

    JOBS=6 ./tools/build-linux.sh build-local
    ./build-local/DungeonCrawlerTests
    ./build-local/DungeonCrawlerExpeditionTests
    python3 tools/test-vertical-pty.py ./build-local/DungeonCrawlerPP
    mkdir -p results-v4
    ./build-local/DungeonCrawlerBots --expedition results-v4/expeditions.csv 32 64001 new
    ./build-local/DungeonCrawlerBots --expedition results-v4/holdout.csv 32 74001 new

Windows target: `CXX=x86_64-w64-mingw32-clang++ ./tools/build-windows-cross.sh build-windows`.
CMake native builds also supported (see BUILD_V41.md). Windows build is
cross-compiled, not executed on Windows. The old checked-in itch-build
WebAssembly files are unchanged: do not deploy them as V4.2.

Matrix: 21 profiles (120–480 ms in 60 ms steps × 3 classes), 16 available
scenario/route combinations. Policy 0 creep exit, 1 treasure, 2 walk exit,
3 deliberate dragon encounter, 4 sprint when a known two-cell route permits.
Bots use only visible map/facing, not hidden world data. Synthetic reactions
cannot judge feel or real-world anticipation/learning; the Linux PTY tests
inject keyboard events in real time. See the accompanying report for evidence.
