#pragma once
#include "ExpeditionWorld.h"
#include "entities/Player.h"
#include "core/Bestiary.h"
#include "core/GameStats.h"
#include "combat/CombatDriver.h"
#include <set>
namespace Expedition {
enum class Build {Barbarian,Mage,Balanced};
const char* BuildName(Build b);
Player CreateHero(Build b);
struct Metrics{
    int stages=0,turns=0,encounters=0,hunterEncounters=0,dragonEncounters=0,kills=0,treasure=0,supplies=0,rests=0;
    int warningTurns=0,heardTurns=0,hunterPursuitTurns=0,dragonStirTurns=0,dragonAlertTurns=0,dragonHuntTurns=0;
    int perfect=0,block=0,miss=0,ripostes=0;
    int rearAmbushes=0,enemyOpenings=0,playerOpenings=0,hunterInvestigateTurns=0,hunterSearchTurns=0;
    bool combatTimeout=false;
};
class Session{
public:
    Session(std::vector<Scenario> stages,unsigned seed,Build build);
    const World& Map()const{return world_;}
    Player& Hero(){return player_;}const Player& Hero()const{return player_;}
    const Metrics& Stats()const{return metrics_;}
    unsigned Seed()const{return seed_;}
    bool Finished()const{return finished_;}
    bool Won()const{return won_;}
    void Abort(){finished_=true;}
    Event Step(Action a,CombatDriver* driver=nullptr);
    Event Drink(std::size_t n,bool sneak,CombatDriver* driver=nullptr);
private:
    std::vector<Scenario> stages_;unsigned seed_;
    std::size_t stage_=0;
    World world_;
    Player player_;
    Bestiary bestiary_;
    GameStats gameStats_;
    std::set<std::string> seen_;
    Metrics metrics_;
    bool finished_=false,won_=false;
};
}
