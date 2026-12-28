// Entry point for the native and WebAssembly builds.

#include "core/DevMode.h"
#include "core/Game.h"
#include "combat/ParryRules.h"
#include "presentation/ParryQTE.h"
#include "presentation/ExpeditionMode.h"
#include "entities/EnemyDefinitions.h"
#include "entities/EnemyFactory.h"
#include "entities/Player.h"
#include "combat/CombatSystem.h"
#include "core/GameStats.h"
#include "core/Bestiary.h"
#include "utils/Console.h"
#include <set>
#include "platform/TerminalDisplay.h"
#include "utils/RNG.h"
#include <iostream>
#include <algorithm>
#include <charconv>

#include <string_view>

#ifdef __EMSCRIPTEN__
#include "platform/WebConsole.h"
#endif

namespace {
int ReadInt(std::string_view text, int fallback) {
    int result = fallback;
    const auto parsed = std::from_chars(text.data(), text.data()+text.size(), result);
    return parsed.ec == std::errc{} && parsed.ptr == text.data()+text.size() ? result : fallback;
}
int SlimeLesson(){
    Stats stats;stats.hp=1;stats.strength=4;stats.speed=4;stats.intelligence=1;stats.RecalculateDerived();
    Player player("Adventurer",stats);
    RNG rng(64001);
    std::vector<Enemy> enemies{EnemyFactory::CreateEnemy(GetEnemyDefinitions().front(),1,rng)};
    std::set<std::string> seen;GameStats gs;Bestiary bestiary;
    const bool victory=CombatSystem::ResolveCombat(player,enemies,seen,gs,bestiary,nullptr,false,EncounterInitiative::PlayerFirst,0,-1);
    std::cout<<"\nSLIME LESSON / "<<(victory?"COMPLETE":"TRY AGAIN")<<"\n";
    return 0;
}
int Practice(int argc, char* argv[], int i) {
    const auto& definitions = GetEnemyDefinitions();
    RNG rng;
    auto run = [&](int species, int rank, int move, int variant) {
        const auto& d = definitions[static_cast<std::size_t>(species)];
        TurnAction action; action.type = ActionType::Attack;
        const Spell* spell=nullptr;
        if(move==1)action.attackStyle=AttackStyle::Thrust;
        if(move==2)action.attackStyle=AttackStyle::Bash;
        if(move==3){
            if(d.archetype==EnemyArchetype::Dragon)spell=FindSpell("Inferno");
            else for(auto& n:d.spellNames){const auto* sp=FindSpell(n);if(sp&&sp->effect==SpellEffect::Damage){spell=sp;break;}}
            if(spell)action.type=ActionType::CastSpell;
        }
        const auto challenge = ParryRules::Build(action, spell, d.archetype, rank,
            d.minSpeed + rank / 10, 4, variant,move==3);
        const auto result = ParryQTE::Run(challenge);
        TerminalDisplay::ClearImmediately();
        std::cout << "PARRY LAB / " << d.name << " R" << rank
            << " / PERFECT " << result.defense.perfectCount
            << " | BLOCK " << result.defense.blockCount << " | MISS " << result.defense.missCount
            << "\nIncoming damage: " << result.defense.damagePercent
            << "% | Riposte potential: " << result.ripostePercent << "%\n";
    };
    if (i + 2 < argc) {
        run(std::clamp(ReadInt(argv[i+1],0),0,static_cast<int>(definitions.size())-1),
            std::clamp(ReadInt(argv[i+2],1),1,50),i+3<argc?std::clamp(ReadInt(argv[i+3],0),0,3):0,
            i+4<argc?std::clamp(ReadInt(argv[i+4],0),0,3):0);
        return 0;
    }
    std::cout << "PARRY LAB - no progress or profile changes.\n";
    while (true) {
        for (std::size_t n=0; n<definitions.size(); ++n)
            std::cout << n << ". " << definitions[n].name << "\n";
        std::cout << "Choose species (0-15), or -1 to quit: " << std::flush;
        int species = -1; if (!(std::cin >> species) || species < 0) break;
        if (species >= static_cast<int>(definitions.size())) continue;
        int rank = 1; std::cout << "Rank (1-50): " << std::flush;
        if (!(std::cin >> rank)) break;
        int move=0;std::cout << "Move: 0 sweep / 1 thrust / 2 heavy / 3 spell (dragon chain): " << std::flush;
        if(!(std::cin>>move))break;
        run(species, std::clamp(rank,1,50),std::clamp(move,0,3), rng.NextInt(0,3));
    }
    return 0;
}
}

int main(int argc, char* argv[]) {
#ifdef __EMSCRIPTEN__
	WebConsole::Install();
#endif

	for (int i = 1; i < argc; ++i) {
		if (std::string_view(argv[i]) == "--expedition") {
            return ExpeditionMode::Run(i+1<argc?ReadInt(argv[i+1],0):0,
                i+2<argc?static_cast<unsigned>(std::max(0,ReadInt(argv[i+2],0))):0,i+3<argc?ReadInt(argv[i+3],-1):-1);
        }
        if (std::string_view(argv[i]) == "--slime-lesson") return SlimeLesson();
        if (std::string_view(argv[i]) == "--parry-lab") return Practice(argc,argv,i);
		if (std::string_view(argv[i]) == "--dev") {
			DevMode::Enable();
		}
	}

	Game game;
	game.Run();
	return 0;
}
