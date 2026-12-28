#include "combat/CombatSystem.h"
#include "expedition/ExpeditionSession.h"
#include <queue>
#include "combat/CombatDriver.h"
#include "combat/SpellRules.h"
#include "core/Bestiary.h"
#include "core/GameStats.h"
#include "entities/EnemyFactory.h"
#include "entities/Player.h"
#include "utils/RNG.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <streambuf>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
enum class Build { Barbarian, Mage, Balanced };
const char* BuildName(Build b) {
    return b == Build::Barbarian ? "barbarian" : b == Build::Mage ? "mage" : "balanced";
}
struct Case { std::string label; int depth; std::vector<EnemyArchetype> species; };
std::vector<Case> Cases() {
    std::vector<Case> cases;
    for (const auto& d : GetEnemyDefinitions())
        cases.push_back({d.name, d.minimumLevel, {d.archetype}});
    using E = EnemyArchetype;
    cases.push_back({"Early pair", 1, {E::Rat, E::Goblin}});
    cases.push_back({"Mid ambush", 4, {E::Bandit, E::Ghost}});
    cases.push_back({"Troll and witch", 6, {E::Troll, E::Witch}});
    cases.push_back({"Apex trio", 9, {E::Giant, E::Demon, E::Dragon}});
    cases.push_back({"Deep hunt", 15, {E::Werewolf, E::Vampire}});
    cases.push_back({"Rank ceiling", 25, {E::Dragon}});
    return cases;
}
Player MakePlayer(Build build, int depth) {
    // At depth 1, use the actual 5-point character-creation budget.
    // Later encounters use explicit snapshots (not simulated level-ups).
    int hp = 0, str = 0, spd = 0, intel = 0;
    const int extra = 3 * std::min(5, (depth - 1) / 2);
    if (build == Build::Barbarian) { hp = 2; str = 3; }
    else if (build == Build::Mage) { hp = 1; intel = 4; }
    else { hp = 1; str = 1; spd = 2; intel = 1; }
    for (int i = 0; i < extra; ++i) {
        if (build == Build::Barbarian) {
            if (i % 3 == 0) ++hp;
#ifdef DUNGEON_BALANCE_BASELINE
            else ++str;
#else
            else if (i % 3 == 1) ++str; else ++spd;
#endif
        } else if (build == Build::Mage) {
            if (i % 3 == 0) ++hp;
#ifdef DUNGEON_BALANCE_BASELINE
            else ++intel;
#else
            else if (i % 3 == 1) ++intel; else ++spd;
#endif
        } else {
            if (i % 4 == 0) ++hp; else if (i % 4 == 1) ++str;
            else if (i % 4 == 2) ++spd; else ++intel;
        }
    }
    Stats stats;
    stats.hp = hp; stats.strength = 2 + str * 2; stats.speed = 2 + spd;
    stats.intelligence = intel; stats.RecalculateDerived();
    Player player(BuildName(build), stats);
    if (intel >= 1) {
        player.LearnSpell(*FindSpell("Magic Missile"));
        player.LearnSpell(*FindSpell("Empower"));
    }
    if (intel >= 2) player.LearnSpell(*FindSpell("Heal"));
    if (depth >= 3) {
        const int gearRank = std::min(8, 1 + depth / 2);
        player.EquipWeapon(Weapon(build == Build::Barbarian ? WeaponArchetype::Claymore
            : build == Build::Mage ? WeaponArchetype::WalkingStick : WeaponArchetype::Sword, gearRank));
        player.EquipApparel(Apparel(build == Build::Barbarian ? ApparelFamily::Knight
            : build == Build::Mage ? ApparelFamily::Mage : ApparelFamily::Thief, ApparelSlot::Torso, gearRank));
        if (intel >= 2) player.LearnSpell(*FindSpell("Fireball"));
        if (intel >= 3) player.LearnSpell(*FindSpell("Thunderbolt"));
        if (intel >= 4) player.LearnSpell(*FindSpell("Inferno"));
        if (intel >= 5) player.LearnSpell(*FindSpell("Blizzard"));
#ifndef DUNGEON_BALANCE_BASELINE
        player.EquipApparel(Apparel(build==Build::Mage?ApparelFamily::Mage:ApparelFamily::Knight,ApparelSlot::Torso,gearRank));
        player.EquipApparel(Apparel(build==Build::Barbarian?ApparelFamily::Thief:ApparelFamily::Mage,ApparelSlot::Hands,gearRank));
        player.EquipApparel(Apparel(build!=Build::Barbarian?ApparelFamily::Thief:ApparelFamily::Knight,ApparelSlot::Feet,gearRank));
        if (intel >= 1) player.LearnSpell(*FindSpell("Frost Bolt"));
        if (intel >= 2) player.LearnSpell(*FindSpell("Ice Shard"));
        player.RestoreMana(player.GetMaxMana());
#endif
    }
    player.GetInventory().AddItem(MakeHealthPotion());
    player.GetInventory().AddItem(MakeManaPotion());
    return player;
}
struct Bot {
    Build build;
    int responseMs;
    int policy; // 0 tactical, 1 attack-only control, 2 guard-heavy stress
    std::mt19937 motor;
    int moves = 0;
    int qteMs = 0;
    bool lastGuard = false;
    bool jitter = true;
    Bot(Build b, int rt, int p, unsigned seed, bool noise = true):
      build(b), responseMs(rt), policy(p), motor(seed), jitter(noise) {}

    int Response(bool extraDecision = false) {
        // Fixed nominal response delay, plus a transparent sensitivity model:
        // Gaussian motor variation (SD 28 ms), 0..24 ms delivery/render/poll
        // overhead; extra decision cost for a chord is handled separately.
        if (!jitter) return responseMs;
        return std::max(0, responseMs + static_cast<int>(std::lround(
            std::normal_distribution<double>(0, 28)(motor))) +
            std::uniform_int_distribution<int>(0, 24)(motor) + (extraDecision ? 15 : 0));
    }
    bool Error() {
        return jitter && std::bernoulli_distribution(.025)(motor);
    }
    CombatChoice Choose(const Player& p, const std::vector<Enemy>& enemies,
            const std::vector<std::string>& intents) {
        ++moves;
        int target = -1, count = 0, threats = 0, guardHints = 0;
        for (std::size_t i = 0; i < enemies.size(); ++i) {
            if (!enemies[i].IsAlive()) continue;
            if (target < 0) target = static_cast<int>(i);
            ++count;
            // Only publicly described cues, no planned action enum or hidden
            // enemy HP/weakness/stance. No ability to know the next roll.
            const auto& s = intents[i];
            if (s.find("attack") != std::string::npos || s.find("strike") != std::string::npos
                || s.find("physical") != std::string::npos || s.find("THRUST") != std::string::npos ||
                s.find("SLASH") != std::string::npos || s.find("BASH") != std::string::npos ||
                s.find("spell") != std::string::npos || s.find("magic") != std::string::npos ||
                s.find("Heat gathers") != std::string::npos || s.find("crackles") != std::string::npos)
                ++threats;
            if (s.find("guard") != std::string::npos) ++guardHints;
        }
        CombatChoice c; c.target = target; c.action.type = ActionType::Attack;
        if(policy!=1&&std::any_of(enemies.begin(),enemies.end(),[](const Enemy& e){return e.IsAlive()&&e.IsDamageImmune();})){
            c.action.type=ActionType::Defend;lastGuard=true;return c;
        }
        const int missingHp = p.GetMaxHP() - p.GetHP();
        if (policy != 1 && p.GetHP() * 3 <= p.GetMaxHP()) {
            for (std::size_t i = 0; i < p.GetInventory().Size(); ++i) {
                if (p.GetInventory().GetItem(i).type == ItemType::HealthPotion) {
                    c.action.type = ActionType::UseItem; c.action.itemIndex = static_cast<int>(i);
                    lastGuard = false; return c;
                }
            }
        }
        if (policy != 1 && (build != Build::Barbarian) && missingHp >= 12 &&
            p.GetHP() * 2 < p.GetMaxHP()) {
            for (int i = 0; i < static_cast<int>(p.GetKnownSpells().size()); ++i) {
                const auto& spell = p.GetKnownSpells()[i];
                if (spell.effect == SpellEffect::Heal && p.GetMana() >= p.GetEffectiveManaCost(spell)) {
                    c.action.type = ActionType::CastSpell; c.action.spellIndex = i;
                    lastGuard = false; return c;
                }
            }
        }
        const int rhythm = build == Build::Barbarian ? 3 : build == Build::Mage ? 4 : 2;
        const bool majorThreat = threats >= 2 || (count == 1 && threats > 0 && p.GetHP() * 2 < p.GetMaxHP());
        if (policy == 2 || (policy == 0 && !lastGuard &&
            (majorThreat || (moves % rhythm == 0 && guardHints == 0)))) {
            c.action.type = ActionType::Defend; lastGuard = true; return c;
        }
        lastGuard = false;
        if (build != Build::Barbarian && policy != 1) {
            int best = -1, bestScore = 0;
            const auto& known = p.GetKnownSpells();
            for (int i = 0; i < static_cast<int>(known.size()); ++i) {
                const auto& spell = known[i];
                if (spell.effect != SpellEffect::Damage ||
                     p.GetMana() < p.GetEffectiveManaCost(spell)) continue;
                const int amount = SpellRules::CalculateDamage(spell, p.GetStrength(),
                    p.GetSpeed(), p.GetIntelligence()) + p.GetSpellPowerBonus();
                const int targets = SpellRules::AffectedTargetCount(spell, count);
                // Favor useful AoE; penalize mana cost, never assume a weakness.
                int score = amount * targets * 4 - p.GetEffectiveManaCost(spell) * 3;
                if (score > bestScore) { bestScore = score; best = i; }
            }
            if (best >= 0 && (build == Build::Mage ||
                bestScore > (p.GetWeaponDamage() * 4 + 8))) {
                c.action.type = ActionType::CastSpell; c.action.spellIndex = best; return c;
            }
            if (build == Build::Mage && p.GetMana() <= 1) {
                for (std::size_t i = 0; i < p.GetInventory().Size(); ++i)
                    if (p.GetInventory().GetItem(i).type == ItemType::ManaPotion) {
                        c.action.type = ActionType::UseItem; c.action.itemIndex = static_cast<int>(i); return c;
                    }
            }
        }
        c.action.attackStyle = guardHints > 0 ? AttackStyle::Thrust :
            (build == Build::Barbarian && moves % 4 == 0 ? AttackStyle::Bash : AttackStyle::Slash);
        return c;
    }
    // Same decision rules for all profiles. The only differences derive
    // from their own stats, loadout, public knowledge and response latency.
    CombatChoice ChooseRevised(const Player& p, const std::vector<Enemy>& enemies,
            const std::vector<std::string>& intents, const CombatDriver& observation) {
        if (policy!=0) return Choose(p,enemies,intents);
        ++moves;
        int target=-1, count=0, threats=0, nextRoundPressure=0, lowest=100000;
        auto has=[](const std::string& s,const char* sub){return s.find(sub)!=std::string::npos;};
        for (std::size_t i=0;i<enemies.size();++i) if(enemies[i].IsAlive()) {
            ++count;
            int hp=observation.visibleHp[i].value_or(99999);
            if(target<0||hp<lowest){target=static_cast<int>(i);lowest=hp;}
            const auto& s=intents[i];
            if(s.empty()){++nextRoundPressure;continue;}
            bool safe=has(s,"guard")||has(s,"ward")||has(s,"GUARD")||has(s,"supportive")||
                has(s,"restorative")||has(s,"reaches for")||has(s,"studies you")||
                has(s,"in silence")||has(s,"recovers")||has(s,"recover after")||
                has(s,"one metronomic beat")||has(s,"one pulse")||has(s,"halts at");
            if(!safe)++threats;
        }
        CombatChoice c;c.target=target;c.action.type=ActionType::Attack;
        if(target<0)return c;
        if(std::any_of(enemies.begin(),enemies.end(),[](const Enemy& e){return e.IsAlive()&&e.IsDamageImmune();})){
            c.action.type=ActionType::Defend;lastGuard=true;return c;
        }
        const auto& tell=intents[target];
        bool guarded=has(tell,"guard")||has(tell,"GUARD")||has(tell,"ward")||has(tell,"braces");
        c.action.attackStyle=guarded&&!has(tell,"THRUST")&&!has(tell,"center line")?AttackStyle::Thrust:AttackStyle::Slash;
        auto chooseSpell=[&](int i){c.action.type=ActionType::CastSpell;c.action.spellIndex=i;lastGuard=false;return c;};
        auto chooseItem=[&](int i){c.action.type=ActionType::UseItem;c.action.itemIndex=i;lastGuard=false;return c;};
        int missingHp=p.GetMaxHP()-p.GetHP(),missingMana=p.GetMaxMana()-p.GetMana();
        int hpPotion=-1,manaPotion=-1,hpPotency=0,manaPotency=0,heal=-1,healAmount=0;
        for(std::size_t i=0;i<p.GetInventory().Size();++i){
            auto item=p.GetInventory().GetItem(i);
            if(item.type==ItemType::HealthPotion&&item.potency<=missingHp&&item.potency>hpPotency){
                hpPotion=static_cast<int>(i);hpPotency=item.potency;
            }
            if(item.type==ItemType::ManaPotion&&item.potency<=missingMana&&item.potency>manaPotency){
                manaPotion=static_cast<int>(i);manaPotency=item.potency;
            }
        }
        const auto& known=p.GetKnownSpells();
        for(int i=0;i<static_cast<int>(known.size());++i){
            auto& sp=known[i];
            if(sp.effect==SpellEffect::Heal&&p.GetMana()>=p.GetEffectiveManaCost(sp)){
                int amount=SpellRules::CalculateHealing(sp,p.GetMaxHP(),p.GetIntelligence())+p.GetSpellPowerBonus();
                if(amount<=missingHp&&amount>healAmount){healAmount=amount;heal=i;}
            }
        }
        // Finish a visibly wounded target rather than guarding for an attack
        // that will not occur. Spell estimates use only known information.
        int best=-1;double bestScore=0,bestHit=0;
        for(int i=0;i<static_cast<int>(known.size());++i){
            const auto& sp=known[i];int cost=p.GetEffectiveManaCost(sp);
            if(sp.effect!=SpellEffect::Damage||p.GetMana()<cost)continue;
            double amount=SpellRules::CalculateDamage(sp,p.GetStrength(),p.GetSpeed(),p.GetIntelligence())+p.GetSpellPowerBonus();
            if(observation.visibleWeakness[target]&&*observation.visibleWeakness[target]==sp.element)amount*=1.5;
            if(guarded)amount*=.8;
            double score=amount*(1.0+.72*(SpellRules::AffectedTargetCount(sp,count)-1));
            if(auto status=SpellRules::StatusRule(sp,1);status&&status->type==StatusType::Freeze)
                score+=4.5;
            double penalty=p.GetMana()<=cost+2?2.8:1.75;
            score-=cost*penalty;
            if(score>bestScore){bestScore=score;best=i;bestHit=amount;}
        }
        double weapon=p.GetWeaponDamage()*(guarded?1.0:1.075);
        bool spellBetter=best>=0&&bestScore>weapon;
        if(lowest<=weapon*.9||(best>=0&&lowest<=bestHit*.9&&spellBetter)){
            lastGuard=false;return spellBetter?chooseSpell(best):c;
        }
        // Healing is best in a pause. Never blindly spend successive actions
        // healing while multiple attacks are winding up.
        if(p.GetHP()*2<=p.GetMaxHP()&&(threats==0||!observation.riposteReady||p.GetHP()*4<=p.GetMaxHP())){
            if(heal>=0&&healAmount>=hpPotency&&p.GetMana()>=p.GetEffectiveManaCost(known[heal])+1)return chooseSpell(heal);
            if(hpPotion>=0)return chooseItem(hpPotion);
            if(heal>=0)return chooseSpell(heal);
        }
        if(observation.actionsRemaining==1&&(threats>0||nextRoundPressure>0)&&observation.riposteReady&&!lastGuard){
            c.action.type=ActionType::Defend;lastGuard=true;return c;
        }
        if(threats==0&&missingHp>=p.GetMaxHP()/3){
            if(heal>=0&&healAmount>=hpPotency&&p.GetMana()>=p.GetEffectiveManaCost(known[heal])+1)return chooseSpell(heal);
            if(hpPotion>=0)return chooseItem(hpPotion);
        }
        if(manaPotion>=0&&p.GetIntelligence()>=4&&p.GetMana()<=2&&!spellBetter&&threats==0)return chooseItem(manaPotion);
        if(spellBetter)return chooseSpell(best);
        if(manaPotion>=0&&p.GetIntelligence()>=6&&p.GetMana()==0&&p.GetHP()*2>p.GetMaxHP())return chooseItem(manaPotion);
        lastGuard=false;return c;
    }
    ParryOutcome React(const ParryChallenge& c,bool v4=false) {
        std::vector<DefenseCueGrade> grades;
        for (const auto& beat : c.beats) {
            int t = Response();
            // The public DELAYED label suggests impact after the release.
            // Trained noisy responders aim around 215 ms without reading
            // the actual perfect start. Fixed-latency sensitivity does not wait.
            if (jitter && beat.perfectStartMs > 0) t += std::max(0, 215 - responseMs - 12);
            char key = beat.lane;
            // A feint is explicitly labelled HOLD, not a random lethal trap.
            // A low modelled error rate applies to every release, irrespective of build.
            if (Error()) key = beat.lane == 'A' ? 'D' : 'A';
            grades.push_back(ParryRules::Grade(beat, {key, t}));
            if(!v4)qteMs += beat.windupMs + std::min(t, beat.blockMs) + 160;
        }
        if(v4){qteMs+=ParryRules::DurationMs(c);return ParryRules::Resolve(c,grades);}
        return ParryRules::Resolve(grades);
    }
    DefenseOutcome ReactV2(const DefenseChallenge& c) {
        std::vector<DefenseCueGrade> all;
        qteMs += c.readyDurationMs;
        for (std::size_t n = 0; n < c.cues.size(); ++n) {
            const auto& cue = c.cues[n];
            std::vector<DefenseInput> inputs;
            int arrives = cue.fallDurationMs;
            int chord = 0;
            for (const auto& note : cue.notes) {
                if (note.decoy) continue; // '?' is visible as a fake
                const int arrival = cue.fallDurationMs + note.arrivalOffsetMs;
                arrives = std::max(arrives, arrival);
                // Optimistic skilled tracking: block-open is visible and the
                // bot deliberately waits toward impact if fast enough.
                const int visible = std::max(0, arrival - c.blockRadiusMs);
                const int response = Response(chord > 0);
                const int deliberateWait = std::max(0, c.blockRadiusMs - responseMs - (jitter ? 12 : 0));
                const int t = visible + response + deliberateWait + chord * 45;
                char key = Error() ? (note.key == 'A' ? 'D' : 'A') : note.key;
                if (t <= arrival + c.blockRadiusMs) inputs.push_back({key, t});
                ++chord;
            }
            auto grades = DefenseRules::GradeCueInputs(cue, inputs,
                c.blockRadiusMs, c.perfectRadiusMs, c.chordGraceMs);
            all.insert(all.end(), grades.begin(), grades.end());
            const bool missed = std::all_of(grades.begin(), grades.end(),
                [](auto g) { return g == DefenseCueGrade::Miss; });
            qteMs += arrives + c.blockRadiusMs + (missed ? 260 : 160);
            if (n + 1 < c.cues.size()) qteMs += cue.gapAfterMs;
        }
        return DefenseRules::ResolveOutcome(all);
    }
};
struct NullBuffer : std::streambuf { int overflow(int c) override { return traits_type::not_eof(c); } };
struct Silent { NullBuffer buf; std::streambuf* prev; Silent():prev(std::cout.rdbuf(&buf)){} ~Silent(){std::cout.rdbuf(prev);} };

void Micro(std::ostream& out, int samples) {
    out << "version,build,reaction_ms,noise,enemy,rank,variant,perfect,block,miss,full,riposte,damage_pct,qte_ms\n";
    for (int version = 2; version <= 4; ++version)
    for (int rt = 120; rt <= 480; rt += 60)
    for (Build b : {Build::Barbarian, Build::Mage, Build::Balanced})
    for (bool noise : {false,true})
    for (const auto& d : GetEnemyDefinitions())
    for (int rank : {1, 10, 25, 50})
    for (int sample = 0; sample < samples; ++sample) {
        Bot bot(b, rt, 0, 7003 + rank * 17 + sample * 31 + static_cast<int>(d.archetype)*67, noise);
        auto p = MakePlayer(b, (rank + 1)/2);
        TurnAction action; action.type = ActionType::Attack;
        action.attackStyle = static_cast<AttackStyle>(sample % 3);
        const Spell* spell = nullptr;
        if (!d.spellNames.empty() && sample % 4 == 0) {
            spell = FindSpell(d.spellNames.front());
            if (spell && spell->effect == SpellEffect::Damage) action.type = ActionType::CastSpell;
            else spell = nullptr;
        }
        const int speed = d.minSpeed + rank / 10;
        ParryOutcome result;
        if (version == 2) {
            result.defense = bot.ReactV2(DefenseRules::BuildChallenge(action, spell, d.archetype,
                rank, speed, d.maxStrength+rank/5, p.GetSpeed(), sample%4));
            result.ripostePercent = result.defense.result == DefenseResult::PerfectParry ? 100 : 0;
        } else if(version==3)result=bot.React(ParryRules::BuildV3(action,spell,d.archetype,rank,speed,p.GetSpeed(),sample%4));
        else result=bot.React(ParryRules::Build(action,spell,d.archetype,rank,speed,p.GetSpeed(),sample%4,sample%4==0),true);
        const auto& o = result.defense;
        out << version << ',' << BuildName(b) << ',' << rt << ',' << noise << ',' << d.name << ','
            << rank << ',' << sample%4 << ',' << o.perfectCount << ',' << o.blockCount << ','
            << o.missCount << ',' << (o.result == DefenseResult::PerfectParry) << ','
            << result.ripostePercent << ',' << o.damagePercent << ',' << bot.qteMs << '\n';
    }
}
#include "ExpeditionBotPolicy.inc"
}
int main(int argc, char** argv) {
    try {
        if(argc>1&&std::string(argv[1])=="--expedition")return RunExpeditions(argc>2?argv[2]:"expeditions.csv",argc>3?std::stoi(argv[3]):32,argc>4?static_cast<unsigned>(std::stoul(argv[4])):64001u,argc<=5||std::string(argv[5])!="old");
        const bool balanceOnly=argc>1&&std::string(argv[1])=="--balance-combat";
        if(balanceOnly){--argc;++argv;}
        const unsigned baseSeed=balanceOnly&&argc>3?static_cast<unsigned>(std::stoul(argv[3])):12001u;
        const bool revised=balanceOnly&&(argc<=4||std::string(argv[4])!="old");
        const std::string output = argc > 1 ? argv[1] : "combat-results.csv";
        const int repeats = argc > 2 ? std::stoi(argv[2]) : 32;
        if (repeats < 1 || repeats > 500) throw std::runtime_error("repeats out of range");
        std::ofstream out(output), micro(output + ".timing.csv");
        if (!out || !micro) throw std::runtime_error("cannot open output files");
        out << "version,build,reaction_ms,policy,scenario,depth,seed,win,timeout,rounds,hp,max_hp,mana,attacks,spells,guard_actions,guard_challenges,perfect,block,miss,full_parries,ripostes,guard_incoming,guard_taken,damage_taken,damage_dealt,qte_ms\n";
        const auto cases = Cases();
        {
            Silent silence;
            if(!balanceOnly)Micro(micro, repeats);
            for (int version = balanceOnly?4:2; version <= 4; ++version)
            for (int rt = 120; rt <= 480; rt += 60)
            for (Build b : {Build::Barbarian, Build::Mage, Build::Balanced})
            for (int policy = 0; policy <= 2; ++policy)
            for (std::size_t ci = 0; ci < cases.size(); ++ci)
            for (int run = 0; run < repeats; ++run) {
                // Controls run once per class at the target middle response,
                // plus guard-heavy at the expert extreme (same bot policies).
                if (policy == 1 && rt != 240) continue;
                if (policy == 2 && rt != 120 && rt != 240) continue;
                const auto& scenario = cases[ci];
                unsigned seed = baseSeed + static_cast<unsigned>(ci)*1009 + run;
                RNG factory(seed);
                std::vector<Enemy> enemies;
                for (auto species : scenario.species)
                    enemies.push_back(EnemyFactory::CreateEnemy(
                        GetEnemyDefinitions()[static_cast<std::size_t>(species)], scenario.depth, factory));
                Player player = MakePlayer(b, scenario.depth);
                Bestiary bestiary;
                std::set<std::string> seen;
                GameStats stats;
                Bot bot(b, rt, policy, seed ^ 0x7f31u);
                CombatDriver driver;
                driver.legacyV2 = version == 2;
                driver.legacyV3 = version == 3;
                driver.choose = [&](const Player& p, const std::vector<Enemy>& e, const std::vector<std::string>& i) {
                    return revised?bot.ChooseRevised(p,e,i,driver):bot.Choose(p,e,i);
                };
                driver.parry = [&](const ParryChallenge& c) { return bot.React(c,version==4); };
                driver.legacyParry = [&](const DefenseChallenge& c) { return bot.ReactV2(c); };
                ScopedSimulationSeed rng(seed ^ 0x1234u);
                bool win = CombatSystem::ResolveCombat(player, enemies, seen, stats, bestiary, &driver);
                out << version << ',' << BuildName(b) << ',' << rt << ',' << policy << ','
                    << scenario.label << ',' << scenario.depth << ',' << seed << ','
                    << win << ',' << driver.timedOut << ',' << driver.rounds << ',' << player.GetHP()
                    << ',' << player.GetMaxHP() << ',' << player.GetMana() << ',' << stats.physicalAttacks
                    << ',' << stats.spellsCast << ',' << driver.guardActions << ',' << driver.defenseChallenges
                    << ',' << driver.perfect << ',' << driver.block << ',' << driver.miss << ','
                    << driver.fullParries << ',' << driver.ripostes << ',' << driver.guardedIncoming << ','
                    << driver.guardedTaken << ',' << stats.totalDamageTaken << ',' << stats.totalDamageDealt
                    << ',' << bot.qteMs << '\n';
            }
        }
        std::cout << "21 profiles, " << cases.size() << " encounters, " << repeats
            << " seeds, V2/V3/V4 + controls. Results: " << output << "\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
