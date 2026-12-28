// CombatSystem.h
// ---------------
// Static class that resolves turn-based combat between a Player and an enemy group.
// Tracks enemy knowledge (None/Approximate/Partial/Full) and game statistics.
// The Bestiary provides persistent cross-floor enemy knowledge.

#pragma once
#include <string>
#include <set>
#include <vector>

class Player;
class Enemy;
struct GameStats;
class Bestiary;
struct CombatDriver;

enum class EncounterInitiative {Normal, PlayerFirst, EnemyFirst};

class CombatSystem {
public:
	// Returns true if player defeats the encounter, false if the player dies.
	static bool ResolveCombat(Player& player, std::vector<Enemy>& enemies,
		std::set<std::string>& seenEnemyTypes, GameStats& stats,
		Bestiary& bestiary, CombatDriver* driver = nullptr, bool awardProgress = true,
        EncounterInitiative opening = EncounterInitiative::Normal, int ambushDamage = 0, int ambushIndex = -1);
};
