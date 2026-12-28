#include "ExpeditionSession.h"
#include "combat/CombatSystem.h"
#include "entities/EnemyFactory.h"
#include "utils/RNG.h"
#include <algorithm>
#include <stdexcept>
namespace Expedition {
const char* BuildName(Build b){return b==Build::Barbarian?"barbarian":b==Build::Mage?"mage":"balanced";}
Player CreateHero(Build b){
    // Deliberate mid-run snapshots. A linked expedition starts with resources
    // suitable for testing the route, not an uncalibrated level-one hero.
    Stats s;
#ifdef DUNGEON_BALANCE_BASELINE
    if(b==Build::Barbarian){s.hp=8;s.strength=16;s.speed=4;s.intelligence=1;}
    else if(b==Build::Mage){s.hp=7;s.strength=4;s.speed=4;s.intelligence=8;}
    else{s.hp=8;s.strength=10;s.speed=6;s.intelligence=4;}
#else
    // Identical 20-point budget: hp + (strength-2)/2 + (speed-2) + intelligence.
    if(b==Build::Barbarian){s.hp=8;s.strength=16;s.speed=6;s.intelligence=1;}
    else if(b==Build::Mage){s.hp=8;s.strength=4;s.speed=5;s.intelligence=8;}
    else{s.hp=8;s.strength=10;s.speed=6;s.intelligence=4;}
#endif
    s.RecalculateDerived();
    Player p(BuildName(b),s);
    p.EquipWeapon(Weapon(b==Build::Barbarian?WeaponArchetype::Claymore:b==Build::Mage?WeaponArchetype::WalkingStick:WeaponArchetype::Sword,4));
#ifdef DUNGEON_BALANCE_BASELINE
    p.EquipApparel(Apparel(b==Build::Barbarian?ApparelFamily::Knight:b==Build::Mage?ApparelFamily::Mage:ApparelFamily::Thief,ApparelSlot::Torso,4));
    for(auto name:{"Magic Missile","Heal","Fireball","Thunderbolt","Inferno","Blizzard","Empower"}){
        auto sp=FindSpell(name);if(sp&&sp->requiredIntelligence<=s.intelligence)p.LearnSpell(*sp);
    }
#else
    // Three rank-IV apparel pieces per profile; specialist strengths, not
    // unequal equipment budgets. Start with the mana shown in the HUD.
    p.EquipApparel(Apparel(b==Build::Mage?ApparelFamily::Mage:ApparelFamily::Knight,ApparelSlot::Torso,4));
    p.EquipApparel(Apparel(b==Build::Barbarian?ApparelFamily::Thief:ApparelFamily::Mage,ApparelSlot::Hands,4));
    p.EquipApparel(Apparel(b!=Build::Barbarian?ApparelFamily::Thief:ApparelFamily::Knight,ApparelSlot::Feet,4));
    for(auto name:{"Magic Missile","Heal","Fireball","Thunderbolt","Inferno","Blizzard","Empower","Frost Bolt","Ice Shard"}){
        auto sp=FindSpell(name);if(sp&&sp->requiredIntelligence<=s.intelligence)p.LearnSpell(*sp);
    }
    p.RestoreMana(p.GetMaxMana());
#endif
    p.GetInventory().AddItem(MakeLargeHealthPotion());p.GetInventory().AddItem(MakeManaPotion());
    return p;
}
Session::Session(std::vector<Scenario> stages,unsigned seed,Build build)
    :stages_(std::move(stages)),seed_(seed),world_(stages_.empty()?Scenario::Catacombs:stages_[0],seed),player_(CreateHero(build)){
    if(stages_.empty())throw std::invalid_argument("Expedition needs a floor.");
}
Event Session::Step(Action a,CombatDriver* driver){
    if(finished_)return {};
    Event e=world_.Step(a,player_.GetIntelligence());
    if(!e.committed)return e;
    ++metrics_.turns;
    metrics_.heardTurns+=e.heard;metrics_.warningTurns+=e.warning;
    metrics_.hunterInvestigateTurns+=e.hunterInvestigates;metrics_.hunterSearchTurns+=e.hunterSearches;
    metrics_.hunterPursuitTurns+=e.hunterPursues;metrics_.dragonStirTurns+=e.dragonStirs;
    metrics_.dragonAlertTurns+=e.dragonAlert;metrics_.dragonHuntTurns+=e.dragonHunts;
    if(e.cache){++metrics_.supplies;player_.GetInventory().AddItem(MakeHealthPotion());player_.GetInventory().AddItem(MakeManaPotion());e.messages.push_back("You recover a health and a mana potion.");}
    if(e.rest){++metrics_.rests;player_.Heal(12);player_.RestoreMana(5);e.messages.push_back("The sheltered niche grants 12 HP and 5 mana.");}
    if(e.treasure){++metrics_.treasure;player_.GetInventory().AddItem(MakeLargeHealthPotion());player_.GetInventory().AddItem(MakeLargeHealthPotion());e.messages.push_back("You take the treasure and two large potions. GET OUT.");}
    if(!e.encounter.empty()){
        ++metrics_.encounters;
        std::vector<Enemy> enemies;
        int ambushIndex=-1,ambushDamage=0;
        metrics_.rearAmbushes+=e.opening==Opening::RearAmbush;
        metrics_.enemyOpenings+=e.opening==Opening::EnemyInitiated;
        metrics_.playerOpenings+=e.opening==Opening::PlayerInitiated;
        for(int id:e.encounter){
            auto it=std::find_if(world_.Actors().begin(),world_.Actors().end(),[&](const Actor& m){return m.id==id&&m.alive;});
            if(it==world_.Actors().end())throw std::logic_error("Invalid encounter ID");
            const auto& d=GetEnemyDefinitions()[static_cast<std::size_t>(it->species)];
            int depth=it->species==EnemyArchetype::Slime?1:world_.Type()==Scenario::Catacombs?3:world_.Type()==Scenario::Hunt?6:11;
            RNG specimen(seed_+static_cast<unsigned>(stage_)*50021u+static_cast<unsigned>(id)*331u);
            enemies.push_back(EnemyFactory::CreateEnemy(d,depth,specimen));
            if(id==e.ambushId){ambushIndex=static_cast<int>(enemies.size())-1;ambushDamage=AmbushDamage(enemies.back().GetMaxHP());}
            metrics_.hunterEncounters+=it->hunter;metrics_.dragonEncounters+=it->dragon;
        }
        // World is frozen until real combat returns. Stats and statuses carry.
        int perfect=driver?driver->perfect:0,block=driver?driver->block:0,miss=driver?driver->miss:0,ripostes=driver?driver->ripostes:0;
        ScopedSimulationSeed rng(seed_^static_cast<unsigned>(metrics_.encounters)*0x9e3779b9u);
        bool victory=CombatSystem::ResolveCombat(player_,enemies,seen_,gameStats_,bestiary_,driver,false,
            e.opening==Opening::EnemyInitiated?EncounterInitiative::EnemyFirst:
            e.opening==Opening::Even?EncounterInitiative::Normal:EncounterInitiative::PlayerFirst,
            ambushDamage,ambushIndex);
        if(driver){metrics_.perfect+=driver->perfect-perfect;metrics_.block+=driver->block-block;metrics_.miss+=driver->miss-miss;metrics_.ripostes+=driver->ripostes-ripostes;metrics_.combatTimeout|=driver->timedOut;}
        if(!victory){finished_=true;return e;}
        metrics_.kills+=static_cast<int>(e.encounter.size());world_.Defeat(e.encounter);
        e.messages.push_back("The defeated creatures do not return.");
    }
    if(e.exit){
        ++metrics_.stages;
        if(++stage_==stages_.size()){won_=true;finished_=true;}
        else{world_=World(stages_[stage_],seed_+static_cast<unsigned>(stage_)*1009u);player_.Heal(8);player_.RestoreMana(4);e.messages.push_back("You descend. Recover up to 8 HP and 4 mana.");}
    }
    return e;
}
Event Session::Drink(std::size_t n,bool sneak,CombatDriver* driver){
    if(finished_||n>=player_.GetInventory().Size())return {};
    int hp=player_.GetHP(),mana=player_.GetMana();
    if(!player_.GetInventory().UseItem(n,hp,player_.GetMaxHP(),mana,player_.GetMaxMana()))return {};
    player_.Heal(hp-player_.GetHP());player_.RestoreMana(mana-player_.GetMana());
    auto e=Step({Command::Wait,{},sneak},driver);
    e.messages.insert(e.messages.begin(),"You drink the potion.");return e;
}
}
