#include "ParryRules.h"
#include "combat/Spell.h"
#include <algorithm>
#include <array>
#include <cctype>

namespace {
// Design: a short, characteristic *windup*, followed by an unambiguous
// commitment. Each beat accepts ONE direction; what changes is cadence,
// release window, feints and combo length, not keyboard gymnastics.
struct Motif { const char* name; int windup, follow, perfect, block, beats; bool feint; };
constexpr std::array<Motif, 16> motifs {{
    {"Sticky hesitation", 670, 440, 300, 450, 1, false}, // Slime
    {"Quick isolated dart", 320, 260, 225, 390, 1, false}, // Rat
    {"Measured bone cadence", 480, 340, 280, 425, 1, false},
    {"Crossing web lines", 450, 270, 250, 410, 2, false},
    {"Dirty feint", 540, 300, 265, 425, 1, true},
    {"Duelist's false opening", 500, 300, 255, 415, 2, true},
    {"Heavy commitment", 800, 480, 325, 480, 1, false},
    {"Spectral pulse", 540, 320, 265, 430, 2, false},
    {"Serpentine cast", 610, 300, 260, 435, 2, true},
    {"Broad sweeping pressure", 760, 420, 310, 460, 2, false},
    {"Hunting burst", 330, 230, 220, 380, 3, false},
    {"Precise duel", 460, 300, 250, 410, 2, true},
    {"Arcane pulses", 590, 260, 260, 430, 2, false},
    {"Infernal momentum", 550, 265, 235, 400, 3, false},
    {"Catastrophic impact", 920, 550, 340, 490, 1, false},
    {"Apex assault", 710, 300, 250, 420, 3, true}
}};
static_assert(motifs.size() == static_cast<std::size_t>(EnemyArchetype::Count));
}
namespace ParryRules {
ParryChallenge BuildV3(const TurnAction& action, const Spell* spell,
    EnemyArchetype species, int rank, int enemySpeed, int playerSpeed, int variant) {
    auto index = static_cast<std::size_t>(species);
    if (index >= motifs.size()) index = 0;
    const auto& m = motifs[index];
    rank = std::clamp(rank, 1, 50);
    variant = (variant % 4 + 4) % 4;
    ParryChallenge c;
    c.label = action.type == ActionType::CastSpell && spell ? spell->name
        : action.attackStyle == AttackStyle::Bash ? "Crushing bash"
        : action.attackStyle == AttackStyle::Thrust ? "Driving thrust" : "Sweeping slash";
    c.rhythm = m.name;
    int style = action.attackStyle == AttackStyle::Bash ? 35
        : action.attackStyle == AttackStyle::Thrust ? -20 : 0;
    if (action.type == ActionType::CastSpell) style = 0;
    const int pressure = (rank - 1) / 2 + std::clamp(enemySpeed - 3, 0, 10) * 2;
    const int speedHelp = DefenseRules::SpeedBlockBonusMs(playerSpeed);
    const int count = std::min(4, m.beats + (rank >= 18) + (rank >= 38));
    static constexpr char lanes[] = {'A','W','S','D'};
    for (int i = 0; i < count; ++i) {
        const int variation = ((variant * 3 + i * 5 + static_cast<int>(index)) % 5 - 2) * 25;
        int windup = (i == 0 ? m.windup : m.follow) + style * 2 + variation
            - pressure * 2;
        if (species == EnemyArchetype::Skeleton) windup = m.windup - pressure;
        if (species == EnemyArchetype::Demon) windup -= i * 25;
        const int perfect = std::max(MinPerfectMs, m.perfect + 35 + style - pressure
            + (i == 0 ? 0 : -i * 5));
        const int block = std::max({MinBlockMs, perfect + 100, m.block + 20 + style
            - pressure + speedHelp});
        const int lane = (static_cast<int>(index) + variant + i * (1 + variant % 2)) % 4;
        const bool feint = m.feint && (i + variant) % 2 == 0;
        // Slow weight and advanced feints reward timing, not just reflex.
        // The delayed marker is public. Correct early input blocks.
        const bool heavy = species == EnemyArchetype::Giant || species == EnemyArchetype::Orc
            || species == EnemyArchetype::Troll;
        const bool delayed = (heavy && i == 0) || (rank >= 18 && feint) ||
            (rank >= 25 && action.type == ActionType::Attack && action.attackStyle == AttackStyle::Bash);
        const int perfectStart = delayed ? std::max(0, std::min(perfect - 80, 175 + rank / 3)) : 0;
        c.beats.push_back({lanes[lane], std::max(MinWindupMs, windup), perfect, block, feint, perfectStart, 0,1,false,"",""});
    }
    return c;
}

DefenseCueGrade Grade(const ParryBeat& beat, ParryPress press) {
    if (press.fromReleaseMs < 0 || !press.key ||
        std::toupper(static_cast<unsigned char>(press.key)) != beat.lane ||
        press.fromReleaseMs > beat.blockMs) return DefenseCueGrade::Miss;
    return press.fromReleaseMs >= beat.perfectStartMs && press.fromReleaseMs <= beat.perfectMs
        ? DefenseCueGrade::Perfect : DefenseCueGrade::Block;
}
ParryOutcome Resolve(const std::vector<DefenseCueGrade>& grades) {
    ParryOutcome out;
    out.defense = DefenseRules::ResolveOutcome(grades);
    if (grades.empty()) return out;
    // A prepared guard still braces against a missed reaction. A correct
    // but late strike is materially safer; perfect deflections remain free.
    const int n = static_cast<int>(grades.size());
    out.defense.damagePercent = (out.defense.blockCount * 38 +
        out.defense.missCount * 85 + n - 1) / n;
    if (out.defense.perfectCount == n) out.ripostePercent = 100;
    else if (!out.defense.missCount && out.defense.perfectCount * 2 >= n)
        out.ripostePercent = 45;
    return out;
}
int CounterDamage(int weaponDamage, int intelligence, bool spell, int percent) {
    // Physical riposte scales with equipment. Magic reflection supports INT
    // builds without granting a free full spell or consuming mana.
    const int base = spell ? std::max(weaponDamage * 7 / 10, 2 + intelligence * 2)
        : std::max(1, weaponDamage * 11 / 10);
    return percent <= 0 ? 0 : std::max(1, base * percent / 100);
}
int DamageAfterGuard(int damage, const ParryOutcome& outcome) {
    if (damage <= 0 || outcome.defense.damagePercent <= 0) return 0;
    return std::max(1, (damage * outcome.defense.damagePercent + 99) / 100);
}
}

namespace ParryRules {
namespace {
struct Phrase {
    const char* name;
    const char* tell;
    int windup;
    int heavy;
    int follow;
    int perfect;
    int block;
    const char* lanes;
    bool feint;
};
// The attack family, not damage, defines the length and rhythm of a tell.
// A slime's full body slam takes longer than its own lash, regardless of rank.
constexpr Phrase phrases[] = {
    {"Pseudopod","The slime gathers its mass",590,970,360,315,470,"A",false},
    {"Snap","Claws scrape against stone",340,670,240,255,410,"D",false},
    {"Bone cadence","The skeleton raises its arm",470,850,340,290,450,"AD",false},
    {"Web crossing","Two legs lift from the ground",460,825,245,275,430,"AD",false},
    {"False opening","The goblin shifts its weight",490,840,270,280,435,"D",true},
    {"Duelist","A shoulder dips behind the blade",480,870,270,270,430,"AW",true},
    {"Iron weight","The orc plants both feet",690,1090,400,320,480,"S",false},
    {"Spectral pulse","The apparition draws inward",550,900,300,285,440,"WA",false},
    {"Serpentine","The witch's staff tilts",570,945,300,280,445,"AW",true},
    {"Broad sweep","The troll shifts its enormous weight",730,1160,360,320,480,"DA",false},
    {"Hunting burst","The beast lowers its shoulders",340,800,230,245,405,"AD",false},
    {"Duelist's tempo","The vampire tilts its blade",430,830,255,275,430,"DA",true},
    {"Arcane cadence","The mage lifts a hand",560,950,290,280,440,"WA",true},
    {"Infernal rhythm","The demon coils its limbs",500,1000,250,265,430,"AD",false},
    {"Catastrophic weight","The giant gathers its entire weight",870,1370,500,335,505,"S",false},
    {"Tail sweep","The dragon's tail tightens",430,1150,240,250,430,"AD",false}
};
static_assert(std::size(phrases)==static_cast<std::size_t>(EnemyArchetype::Count));
}
ParryChallenge Build(const TurnAction& action,const Spell* spell,EnemyArchetype species,
    int rank,int enemySpeed,int playerSpeed,int variant,bool chain) {
    auto idx=static_cast<std::size_t>(species);
    if(idx>=std::size(phrases))idx=0;
    const auto& p=phrases[idx];
    rank=std::clamp(rank,1,50);variant=(variant%4+4)%4;
    int pressure=(rank-1)/3+std::clamp(enemySpeed-3,0,10);
    const int speedHelp=DefenseRules::SpeedBlockBonusMs(playerSpeed);
    ParryChallenge c;
    c.readyMs=1050; c.recoveryMs=280;
    if(species==EnemyArchetype::Slime){
        // A deliberately uniform lesson: the core is opened by one real parry,
        // never by guessing a direction or reading a deceptive animation.
        c.label="Slime"; c.rhythm="Single pulse";
        c.beats.push_back({'W',1400,700,1000,false,0,0,1,false,"Pulse","The slime gathers itself",false});
        return c;
    }
    const bool cast=action.type==ActionType::CastSpell && spell;
    const bool heavy=!cast && action.attackStyle==AttackStyle::Bash;
    const bool thrust=!cast && action.attackStyle==AttackStyle::Thrust;
    chain=chain&&cast&&species==EnemyArchetype::Dragon&&spell->element==SpellElement::Fire;
    auto add=[&](char lane,int windup,int perfect,int block,bool delay,bool feint,int hush,int weight,bool magic,const char* phrase,const char* tell){
        if(variant%2){if(lane=='A')lane='D';else if(lane=='D')lane='A';}
        perfect=std::max(MinPerfectMs,perfect-pressure);
        block=std::max({MinBlockMs,perfect+100,block-pressure+speedHelp});
        // Full bar means the one real impact. Weighted windups hold before it;
        // the first beat of each phrase has extra readable preparation.
        const int lead=windup+(c.beats.empty()?420:0)+(delay?180:0);
        c.beats.push_back({lane,std::max(MinWindupMs,lead),perfect,block,feint,
            0,hush,weight,magic,phrase,tell,delay});
    };
    c.label=cast?spell->name:heavy?"Heavy impact":thrust?"Driving thrust":"Sweeping strike";
    c.rhythm=p.name;
    if(cast){
        c.rhythm=spell->GetElementName()+" cadence";
        if(chain){
            c.label="Tail flurry / "+spell->name;c.rhythm="The dragon changes register";
            add('A',430,255,410,false,false,0,1,false,"Tail flurry","The tail snaps to one side");
            add('D',240,245,405,false,false,0,1,false,"Tail flurry","The tail recoils");
            for(int i=0;i<3;++i)
                add('W',i==0?1120:220,263,415,false,false,i==0?440:0,1,true,"Flame breath",i==0?"The dragon draws a deep breath":"Fire continues in a straight line");
            return c;
        }
        const char* keys="WA";int windup=620,follow=275;
        const char* tell="Light gathers at the caster's hands";
        switch(spell->element){
        case SpellElement::Fire:keys=species==EnemyArchetype::Dragon?"WWW":"W";windup=species==EnemyArchetype::Dragon?1120:700;follow=220;tell="Heat gathers; the fire holds its line";break;
        case SpellElement::Ice:keys="SA";windup=740;follow=330;tell="Frost crystallises in the air";break;
        case SpellElement::Lightning:keys="DW";windup=510;follow=220;tell="Static builds at the caster's fingertips";break;
        case SpellElement::Shadow:keys="AS";windup=790;follow=320;tell="Shadows pull inward";break;
        default:break;
        }
        for(int i=0;keys[i];++i)
            add(keys[i],i?follow:windup,p.perfect,p.block,false,false,0,1,true,"Spell release",tell);
        return c;
    }
    if(heavy){
        add('S',p.heavy,std::max(320,p.perfect+35),std::max(475,p.block),true,false,0,3,false,
            "Weighted finish",p.tell);
    }else if(thrust){
        add('W',std::max(MinWindupMs,p.windup-70),p.perfect-5,p.block,false,
            p.feint&&variant>=2,0,1,false,"Thrust",p.tell);
    }else{
        for(int i=0;p.lanes[i];++i)
            add(p.lanes[i],i?p.follow:p.windup,p.perfect,p.block,false,
                p.feint&&variant>=2&&i==0,0,1,false,p.name,p.tell);
        if(species==EnemyArchetype::Werewolf)
            add('S',800,325,475,true,false,420,3,false,"Pounce","The beast becomes perfectly still, then coils");
    }
    return c;
}
WindupFrame Telegraph(const ParryBeat& beat,int elapsedMs,int width){
    width=std::max(1,width);
    if(elapsedMs>=beat.windupMs)return {width,"IMPACT"};
    const int t=std::clamp(elapsedMs*1000/std::max(1,beat.windupMs),0,999);
    // Evaluate at display resolution, preserving exactly the authored curves.
    // Even the final pre-impact frame cannot fill the whole bar.
    auto lerp=[](int t,int a,int b,int x,int y){return x+(y-x)*(t-a)/(b-a);};
    auto frame=[&](int fraction,const char* phase){return WindupFrame{std::min(width-1,fraction*width/1000),phase};};
    if(beat.feint){
        if(t<350)return frame(lerp(t,0,350,0,650),"WINDUP ... HOLD");
        if(t<500)return frame(650,"FALSE MOTION - HOLD");
        if(t<650)return frame(lerp(t,500,650,650,350),"RECOIL - HOLD");
        return frame(lerp(t,650,1000,350,1000),"COMMIT - HOLD");
    }
    if(beat.hesitation){
        if(t<460)return frame(lerp(t,0,460,0,600),"WEIGHT GATHERS - HOLD");
        if(t<700)return frame(600,"SUSPENDED - HOLD");
        return frame(lerp(t,700,1000,600,1000),"COMMIT - HOLD");
    }
    return frame(t,"WINDUP ... HOLD");
}
int DurationMs(const ParryChallenge& c){
    int ms=c.readyMs;for(auto& b:c.beats)ms+=b.hushBeforeMs+b.windupMs+b.blockMs+c.recoveryMs;return ms;
}
ParryOutcome Resolve(const ParryChallenge& c,const std::vector<DefenseCueGrade>& grades){
    // Missing inputs count as misses; excess grades cannot damage twice.
    std::vector<DefenseCueGrade> normalized(c.beats.size(),DefenseCueGrade::Miss);
    for(std::size_t i=0;i<std::min(grades.size(),normalized.size());++i)normalized[i]=grades[i];
    auto out=Resolve(normalized);
#ifndef DUNGEON_BALANCE_BASELINE
    // A wholly correct but late phrase opens a small counter. The charge
    // still requires an attack to refresh; perfect rhythm remains 4x stronger.
    if(!normalized.empty() && out.defense.missCount==0 && out.ripostePercent==0)
        out.ripostePercent=25;
#endif
    int w=0,chip=0,pw=0,pc=0,mw=0,mc=0;
    for(std::size_t i=0;i<c.beats.size();++i){
        auto& b=c.beats[i];const int n=std::max(1,b.weight);
        #ifdef DUNGEON_BALANCE_BASELINE
        constexpr int blockChip=38;
#else
        constexpr int blockChip=30;
#endif
        const int d=normalized[i]==DefenseCueGrade::Perfect?0:normalized[i]==DefenseCueGrade::Block?blockChip:85;
        w+=n;chip+=n*d;
        if(b.magical){mw+=n;mc+=n*d;}else{pw+=n;pc+=n*d;}
    }
    if(w)out.defense.damagePercent=(chip+w-1)/w;
    if(pw&&mw){
        out.physicalPercent=(pc+pw-1)/pw;out.magicPercent=(mc+mw-1)/mw;
    }
    return out;
}
}
