#pragma once
#include "combat/ParryRules.h"
#include "combat/Spell.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Player;
class Enemy;

// Optional deterministic, headless adapter. The ordinary game passes nullptr
// and keeps interactive menus, actual input, death saves, XP and profile flow.
struct CombatChoice {
    TurnAction action;
    int target = -1;
};
struct CombatDriver {
    bool legacyV2 = false;
    bool legacyV3 = false;
    int maxRounds = 80;
    int rounds = 0;
    bool timedOut = false;
    std::function<CombatChoice(const Player&, const std::vector<Enemy>&,
        const std::vector<std::string>&)> choose;
    std::function<ParryOutcome(const ParryChallenge&)> parry;
    std::function<DefenseOutcome(const DefenseChallenge&)> legacyParry;
    // The following observations are already present in the player-facing HUD.
    std::vector<std::optional<int>> visibleHp;
    std::vector<std::optional<SpellElement>> visibleWeakness;
    bool riposteReady = true;
    int actionsRemaining = 1;
    int defenseChallenges = 0;
    int perfect = 0;
    int block = 0;
    int miss = 0;
    int fullParries = 0;
    int ripostes = 0;
    int guardedIncoming = 0;
    int guardedTaken = 0;
    int guardActions = 0;
};
