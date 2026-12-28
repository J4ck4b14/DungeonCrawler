#pragma once
#include "combat/DefenseRules.h"
#include <vector>

// The terminal and the test driver consume the same release events. No wall
// clock or platform I/O is used to calculate an outcome.
struct ParryBeat {
    char lane = 'W';
    int windupMs = 450;
    int perfectMs = 260; // inclusive, measured from confirmed release
    int blockMs = 420;   // inclusive
    bool feint = false;
    int perfectStartMs = 0; // delayed impacts: early correct input still blocks
    int hushBeforeMs = 0;
    int weight = 1;
    bool magical = false;
    std::string phrase;
    std::string tell;
    bool hesitation = false; // Deliberate weighted pause, not a second release.
};
struct ParryChallenge {
    std::string label;
    std::string rhythm;
    std::vector<ParryBeat> beats;
    int readyMs = 0;
    int recoveryMs = 70;
};
struct ParryPress {
    char key = 0;
    int fromReleaseMs = 0;
};
struct ParryOutcome {
    DefenseOutcome defense;
    int ripostePercent = 0;
    int physicalPercent = -1;
    int magicPercent = -1;
};
namespace ParryRules {
inline constexpr int MinWindupMs = 220;
inline constexpr int MinPerfectMs = 180;
inline constexpr int MinBlockMs = 330;
inline constexpr int MaxBeats = 5;
ParryChallenge Build(const TurnAction& action, const Spell* spell,
    EnemyArchetype species, int rank, int enemySpeed, int playerSpeed, int variant, bool chain=false);
ParryChallenge BuildV3(const TurnAction& action, const Spell* spell,
    EnemyArchetype species, int rank, int enemySpeed, int playerSpeed, int variant);
struct WindupFrame {
    int filled = 0;
    const char* phase = "WINDUP ... HOLD";
};
WindupFrame Telegraph(const ParryBeat& beat, int elapsedMs, int width=20);
int DurationMs(const ParryChallenge& challenge);
ParryOutcome Resolve(const ParryChallenge& challenge, const std::vector<DefenseCueGrade>& grades);
DefenseCueGrade Grade(const ParryBeat& beat, ParryPress press);
ParryOutcome Resolve(const std::vector<DefenseCueGrade>& grades);
int CounterDamage(int weaponDamage, int intelligence, bool spell, int percent);
int DamageAfterGuard(int damage, const ParryOutcome& outcome);
}
