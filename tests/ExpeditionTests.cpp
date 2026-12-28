#include "expedition/ExpeditionSession.h"
#include "combat/CombatSystem.h"
#include "entities/Enemy.h"
#include "utils/RNG.h"
#include "core/GameStats.h"
#include "core/Bestiary.h"
#include "combat/ParryRules.h"
#include <iostream>
#include <queue>
#include <random>
#include <set>
#include <algorithm>
#include <cmath>
using namespace Expedition;
namespace {
int assertions=0,failures=0;
void Check(bool ok,const char* name){++assertions;if(!ok){if(failures<30)std::cerr<<"FAIL: "<<name<<"\n";++failures;}}
bool Walk(Tile t){return t!=Tile::Wall&&t!=Tile::Unknown;}
const Actor* Find(const World& w,int id){
    for(auto& a:w.Actors())if(a.id==id)return &a;
    return nullptr;
}
std::vector<Point> Route(const World& w,Point start,Point end){
    int W=w.Width(),H=w.Height();auto index=[&](Point p){return p.y*W+p.x;};
    std::vector<int> parent(W*H,-1);parent[index(start)]=index(start);
    std::queue<Point> q;q.push(start);
    while(!q.empty()){
        Point p=q.front();q.pop();if(p==end)break;
        for(auto d:Directions){Point n=p+d;if(w.InBounds(n)&&Walk(w.At(n))&&parent[index(n)]<0){parent[index(n)]=index(p);q.push(n);}}
    }
    std::vector<Point> route;if(parent[index(end)]<0)return route;
    for(int i=index(end);i!=index(start);i=parent[i])route.push_back({i%W,i/W});
    std::reverse(route.begin(),route.end());return route;
}
Point GetTile(const World& w,Tile t){for(int y=0;y<w.Height();++y)for(int x=0;x<w.Width();++x)if(w.At({x,y})==t)return {x,y};return {-1,-1};}
void CheckView(const World& w){
    const auto v=w.Observe();Check(v.map[v.pos.y][v.pos.x]=='@',"position is rendered");
    for(auto& a:w.Actors()){
        bool present=std::any_of(v.actors.begin(),v.actors.end(),[&](const VisibleActor& b){return b.id==a.id;});
        bool any=false;
        for(auto cell:Footprint(a.species,a.pos)){
            any|=w.Sight(v.pos,cell);
            Check(!a.alive||(Walk(w.At(cell))&&cell!=v.pos),"whole footprint obeys terrain and player collision");
        }
        Check(present==(a.alive&&any),"visibility does not leak actor truth");
        Check(!a.alive||Walk(w.At(a.pos)),"living actor traversable");
        Check(!a.alive||a.pos!=v.pos,"actor not on player's tile");
    }
    for(int y=0;y<v.height;++y)for(int x=0;x<v.width;++x){
        int i=y*v.width+x;Point p{x,y};
        if(v.visible[i])Check(v.memory[i]==w.At(p),"all seen terrain current");
        else if(v.memory[i]==Tile::Unknown)Check(v.map[y][x]==' ',"unknown rendered blank");
        if(v.map[y][x]=='D'||v.map[y][x]=='e'||v.map[y][x]=='H')
            Check(v.visible[i],"not remembering stale actors");
    }
}
void Choreography(){
    using G=DefenseCueGrade;
    for(auto& def:GetEnemyDefinitions())for(int rank=1;rank<=50;++rank)for(int variant=0;variant<4;++variant){
        TurnAction a;a.type=ActionType::Attack;
        auto light=ParryRules::Build(a,nullptr,def.archetype,rank,12,4,variant);
        a.attackStyle=AttackStyle::Thrust;
        auto thrust=ParryRules::Build(a,nullptr,def.archetype,rank,12,4,variant);
        a.attackStyle=AttackStyle::Bash;
        auto heavy=ParryRules::Build(a,nullptr,def.archetype,rank,12,4,variant);
        if(def.archetype==EnemyArchetype::Slime){
            for(auto* c:{&light,&thrust,&heavy}){
                const auto& b=c->beats.front();
                Check(c->beats.size()==1&&b.lane=='W'&&b.windupMs==1400&&b.perfectMs==700&&b.blockMs==1000
                    &&!b.feint&&!b.hesitation&&b.hushBeforeMs==0,"slime fixed accessible lesson across ranks and variants");
                Check(ParryRules::Grade(b,{'W',480})==G::Perfect&&ParryRules::Grade(b,{'W',750})==G::Block
                    &&ParryRules::Grade(b,{'A',120})==G::Miss,"slime three outcomes");
            }
        }else Check(heavy.beats[0].windupMs>light.beats[0].windupMs&&heavy.beats[0].windupMs>thrust.beats[0].windupMs,"heavy has greater lead within species");
        for(auto* c:{&light,&thrust,&heavy}){
            int duration=c->readyMs;
            Check(c->readyMs>=1000&&c->recoveryMs>=250,"readiness and recovery periods");
            for(auto& b:c->beats){
                Check(!b.tell.empty()&&!b.phrase.empty()&&DefenseRules::IsValidLane(b.lane),"authored readable tell");
                Check(b.windupMs>=ParryRules::MinWindupMs&&b.blockMs>b.perfectMs&&b.perfectStartMs<=b.perfectMs-80,"valid timing bounds");
                Check(ParryRules::Grade(b,{b.lane,-1})==G::Miss&&ParryRules::Grade(b,{b.lane,b.perfectMs})==G::Perfect&&ParryRules::Grade(b,{b.lane,b.blockMs+1})==G::Miss,"boundary contract");
                duration+=b.hushBeforeMs+b.windupMs+b.blockMs+c->recoveryMs;
                Check(ParryRules::Telegraph(b,b.windupMs-1).filled<20&&ParryRules::Telegraph(b,b.windupMs).filled==20,"only real strike fills bar");
                Check(ParryRules::Telegraph(b,b.windupMs-1,56).filled<56&&ParryRules::Telegraph(b,b.windupMs,56).filled==56,"wide bar never falsely fills");
            }
            Check(duration==ParryRules::DurationMs(*c),"cadence independent of response");
            Check(ParryRules::Resolve(*c,std::vector<G>(c->beats.size(),G::Perfect)).defense.damagePercent==0,"all perfect zero chip");
            Check(ParryRules::Resolve(*c,{}).defense.damagePercent==85,"missing grades are misses");
        }
    }
    TurnAction cast;cast.type=ActionType::CastSpell;
    const auto chain=ParryRules::Build(cast,FindSpell("Inferno"),EnemyArchetype::Dragon,25,5,4,0,true);
    Check(chain.beats.size()==5,"dragon five impacts");
    Check(chain.beats[0].windupMs==850&&chain.beats[1].windupMs==240,"long first preparation, fast chain");
    ParryBeat feint;feint.windupMs=1000;feint.feint=true;
    Check(ParryRules::Telegraph(feint,400).filled>ParryRules::Telegraph(feint,650).filled,"false motion retreats deterministically");
    feint.feint=false;feint.hesitation=true;
    Check(ParryRules::Telegraph(feint,500).filled==ParryRules::Telegraph(feint,650).filled,"weighted hesitation holds");
    Check(Footprint(EnemyArchetype::Dragon,{8,8}).size()==7&&Footprint(EnemyArchetype::Giant,{8,8}).size()==4,"colossal occupied footprints");
    Actor dummy;dummy.pos={5,5};dummy.facing={1,0};
    Check(ContactOpening(dummy,{4,5},true)==Opening::RearAmbush&&ContactOpening(dummy,{6,5},true)==Opening::PlayerInitiated,"rear creep advantage with frontal distinction");
    dummy.poised=true;Check(ContactOpening(dummy,{4,5},true)==Opening::EnemyInitiated,"prepared enemy opening");
    Check(AmbushDamage(100)==12&&AmbushDamage(40)==6,"bounded class-independent bonus");
    Check(chain.beats[2].hushBeforeMs==440&&chain.beats[2].windupMs==1120,"breath silence and tell");
    Check(chain.beats[2].lane=='W'&&chain.beats[3].lane=='W'&&chain.beats[4].lane=='W',"fire follows straight line");
    Check(chain.beats[0].magical==false&&chain.beats[2].magical,"mixed damage classification");
    auto r=ParryRules::Resolve(chain,{G::Miss,G::Miss,G::Perfect,G::Perfect,G::Perfect});
    Check(r.physicalPercent==85&&r.magicPercent==0&&r.defense.damagePercent==34,"physical miss does not leak magic status");
    auto blocked=ParryRules::Resolve(chain,std::vector<G>(chain.beats.size(),G::Block));
    Check(blocked.defense.damagePercent==30&&blocked.physicalPercent==30&&blocked.magicPercent==30
        &&blocked.ripostePercent==25,"all correct late impacts grant small charged riposte and 30 percent chip");
    auto half=ParryRules::Resolve(chain,{G::Perfect,G::Perfect,G::Perfect,G::Block,G::Block});
    Check(half.ripostePercent==45&&half.defense.damagePercent==12,"mixed perfect and late impacts keep 45 percent riposte");
    Check(r.ripostePercent==0,"any missed cue prevents a late-guard riposte");
    auto wolf=ParryRules::Build(TurnAction{ActionType::Attack},nullptr,EnemyArchetype::Werewolf,25,8,4,0);
    Check(wolf.beats.size()==3&&wolf.beats.back().hushBeforeMs==420&&wolf.beats.back().weight==3,"weighted wolf finisher");
    Check(ParryRules::Resolve(wolf,{G::Perfect,G::Perfect,G::Miss}).defense.damagePercent>
          ParryRules::Resolve(wolf,{G::Miss,G::Perfect,G::Perfect}).defense.damagePercent,"a finisher matters more than a jab");
}
void SlimeLessonRules(){
    using G=DefenseCueGrade;
    Stats stats;stats.maxHp=12;stats.strength=2;stats.speed=1;
    Enemy slime("Slime",stats,{},1,SpellElement::Fire,1,EnemyArchetype::Slime);
    slime.BeginParryLesson();
    Entity& base=slime;
    base.ReceiveDamage(999);
    base.GetStatuses().ApplyBurn(20,3);
    base.GetStatuses().ApplyPoison(25);
    base.GetStatuses().ApplyBleed(25);
    base.GetStatuses().ApplyFreeze(3);
    auto dot=base.ProcessStatusTurn();
    Check(base.GetHP()==12&&dot.TotalDamage()==0&&!dot.skipAction,"sealed slime immune to damage, status and freeze");
    RNG rng(12);
    for(int i=0;i<20;++i){auto a=slime.DecideTurn(rng);Check(a.type==ActionType::Attack&&a.attackStyle==AttackStyle::Slash,"only one slime attack");}
    Check(slime.BreakParrySeal()&&!slime.BreakParrySeal(),"one permanent opening per encounter");
    base.ReceiveDamage(3);Check(slime.GetHP()==9,"exposed slime receives ordinary damage");
    // All outcomes pass through the real CombatSystem, not a separate demo.
    for(auto g:{G::Perfect,G::Block,G::Miss}){
        auto hero=CreateHero(Build::Balanced);
        std::vector<Enemy> group{Enemy("Slime",stats,{},1,SpellElement::Fire,1,EnemyArchetype::Slime)};
        GameStats gs;Bestiary bestiary;std::set<std::string> seen;
        CombatDriver driver;driver.maxRounds=1;
        driver.choose=[](const Player&,const std::vector<Enemy>&,const std::vector<std::string>&){CombatChoice c;c.action.type=ActionType::Defend;return c;};
        driver.parry=[g](const ParryChallenge& c){return ParryRules::Resolve(c,{g});};
        bool won=CombatSystem::ResolveCombat(hero,group,seen,gs,bestiary,&driver,false,EncounterInitiative::PlayerFirst,12,0);
        if(g==G::Perfect)Check(!group[0].IsDamageImmune()&&group[0].GetHP()<12&&driver.fullParries==1,"perfect opens before riposte");
        else Check(!won&&group[0].IsDamageImmune()&&group[0].GetHP()==12&&gs.totalDamageDealt==0,"block miss and ambush cannot open or damage sealed core");
        Check(gs.totalDamageTaken<=2,"tutorial strike damage capped");
    }
    {
        auto hero=CreateHero(Build::Balanced);
        std::vector<Enemy> group{Enemy("Slime",stats,{},1,SpellElement::Fire,1,EnemyArchetype::Slime)};
        GameStats gs;Bestiary bestiary;std::set<std::string> seen;CombatDriver driver;driver.maxRounds=2;
        driver.choose=[](const Player&,const std::vector<Enemy>&,const std::vector<std::string>&){CombatChoice c;c.action.type=ActionType::Defend;return c;};
        int attempts=0;
        driver.parry=[&](const ParryChallenge& c){return ParryRules::Resolve(c,{attempts++==0?G::Block:G::Perfect});};
        CombatSystem::ResolveCombat(hero,group,seen,gs,bestiary,&driver,false);
        Check(driver.block==1&&driver.fullParries==1&&driver.ripostes==1&&group[0].GetHP()<12,
            "a blocked sealed core does not steal the perfect parry counter");
    }
    // Ordinary attack and real offensive spell cannot bypass the seal.
    for(auto type:{ActionType::Attack,ActionType::CastSpell}){
        auto hero=CreateHero(Build::Mage);
        std::vector<Enemy> group{Enemy("Slime",stats,{},1,SpellElement::Fire,1,EnemyArchetype::Slime)};
        GameStats gs;Bestiary bestiary;std::set<std::string> seen;CombatDriver driver;driver.maxRounds=1;
        driver.choose=[type](const Player&,const std::vector<Enemy>&,const std::vector<std::string>&){CombatChoice c;c.action.type=type;c.action.spellIndex=0;return c;};
        driver.parry=[](const ParryChallenge& c){return ParryRules::Resolve(c,{G::Perfect});};
        bool won=CombatSystem::ResolveCombat(hero,group,seen,gs,bestiary,&driver,false);
        Check(!won&&group[0].GetHP()==12&&group[0].IsDamageImmune()&&gs.totalDamageDealt==0,"normal offense cannot substitute for a parry");
    }
}
void Loadouts(){
    for(auto b:{Build::Barbarian,Build::Mage,Build::Balanced}){
        auto p=CreateHero(b);
        int pieces=0; for(auto slot:{ApparelSlot::Head,ApparelSlot::Torso,ApparelSlot::Hands,ApparelSlot::Legs,ApparelSlot::Feet}){
            const auto& item=p.GetEquipment().GetApparel(slot);
            if(item){++pieces;Check(item->GetItemRank()==4,"identical apparel rank");}
        }
        Check(pieces==3&&p.GetEquipment().GetWeapon()->GetWeaponRank()==4,"equal gear budget");
        int baseSpeed=p.GetSpeed()-p.GetEquipment().GetTotalApparelEffects().speed;
        int points=(p.GetMaxHP()-20)/5+(p.GetStrength()-2)/2+(baseSpeed-2)+p.GetIntelligence();
        Check(points==20,"identical attribute point budget");
        Check(p.GetMana()==p.GetMaxMana(),"starts at actual full mana after equipment");
        Check(p.GetInventory().Size()==2,"identical starting consumables");
    }
}
void MovementAndHunt(){
    int scentTurns=0,searchTurns=0,visualTurns=0;
    for(unsigned seed=64001;seed<64017;++seed){
        World walk(Scenario::Lair,seed),run(Scenario::Lair,seed),creep(Scenario::Lair,seed);
        Point start=run.Position();Point inward={start.x<run.Width()/2?1:-1,0};
        Check(walk.Step({Command::Move,inward,false,false}).committed,"walk commits");
        Check(run.Step({Command::Move,inward,false,true}).committed,"run commits");
        Check(creep.Step({Command::Move,inward,true,false}).committed,"creep commits");
        Check(Distance(walk.Position(),start)==1&&Distance(creep.Position(),start)==1&&Distance(run.Position(),start)==2,"gaits have distinct traversal");
        Check(run.Turn()==1&&walk.Turn()==1,"run spends one turn for two steps");
        Check(run.Observe().breath==2&&walk.Observe().breath==3,"run consumes breath; walk does not");
        auto wait=run.Step({Command::Wait,{},false,false});
        Check(wait.committed&&run.Observe().breath==3,"one normal action restores breath");
        // Sprint along a clear vertical lane. At exhaustion a command becomes
        // a normal one-tile walk rather than swallowing the player's input.
        World burst(Scenario::Lair,seed);
        burst.Step({Command::Move,{0,-1},false,true});
        burst.Step({Command::Move,{0,1},false,true});
        burst.Step({Command::Move,{0,1},false,true});
        Check(burst.Observe().breath==0,"three running bursts exhaust breath");
        Point before=burst.Position();auto e=burst.Step({Command::Move,{0,-1},false,true});
        Check(e.committed&&Distance(before,burst.Position())==1&&burst.Observe().breath==1,"exhausted run becomes walk");
        World w(Scenario::Hunt,seed);
        auto goal=GetTile(w,Tile::Exit);
        for(int t=0;t<100&&w.Position()!=goal;++t){
            auto route=Route(w,w.Position(),goal);if(route.empty())break;
            Point d{route[0].x-w.Position().x,route[0].y-w.Position().y};
            auto e=w.Step({Command::Move,d,true,false});
            for(auto& actor:w.Actors())if(actor.hunter&&actor.alive){
                if(actor.mood==Mood::Pursue){
                    ++visualTurns;Check(w.Sight(actor.pos,w.Position(),7),"hunter pursuit requires real visual contact");
                }
                if(actor.mood==Mood::Investigate)++scentTurns;
                if(actor.mood==Mood::Search)++searchTurns;
            }
            if(!e.encounter.empty())w.Defeat(e.encounter);
        }
    }
    Check(scentTurns>0,"quiet route creates trace investigations");
    Check(searchTurns>0,"hunter transitions to cautious local search");
    Check(visualTurns>0,"hunter can legitimately reacquire visually");
    std::cout<<"Hunter observations: "<<scentTurns<<" trace, "<<searchTurns<<" search, "<<visualTurns<<" visual pursuit.\n";
}
void WorldRules(){
    for(unsigned seed=64001;seed<64033;++seed)for(Scenario type:{Scenario::Catacombs,Scenario::Hunt,Scenario::Lair}){
        World w(type,seed),clone(type,seed);
        auto v=w.Observe();Check(v.map==clone.Observe().map&&w.Position()==clone.Position(),"same seed same view");
        Check(w.Actors().size()==(type==Scenario::Lair?1u:3u),"actor cap");
        if(type==Scenario::Catacombs)Check(w.Actors().front().species==EnemyArchetype::Slime&&
            w.Sight(v.pos,w.Actors().front().pos),"catacomb slime lesson visible at entrance");
        Point exit=GetTile(w,Tile::Exit);
        Check(w.InBounds(exit)&&!Route(w,w.Position(),exit).empty(),"reachable exit");
        if(type==Scenario::Lair)Check(w.Actors()[0].mood==Mood::Sleeping&&!Route(w,w.Position(),GetTile(w,Tile::Treasure)).empty(),"sleeping dragon and accessible treasure");
        CheckView(w);
        const auto initial=w.Turn();
        Check(!w.Step({Command::Move,{0,0},false}).committed&&w.Turn()==initial,"invalid command spends no turn");
        std::mt19937 rng(seed);
        for(int t=0;t<45;++t){
            auto old=w.Actors();
            Point before=w.Position();
            Action a{static_cast<Command>(rng()%6),Directions[rng()%4],(rng()%2)!=0};a.run=!a.sneak&&(rng()%2)!=0;
            const int turn=w.Turn();auto e=w.Step(a,4);
            Check(w.Turn()==turn+e.committed,"exactly one turn per committed action");
            Check(Walk(w.At(w.Position()))&&Distance(before,w.Position())<=(a.run?2:1),"legal player move");
            for(auto id:e.encounter){
                auto prev=std::find_if(old.begin(),old.end(),[&](auto& b){return b.id==id;});
                Check(prev!=old.end()&&(prev->poised||a.command==Command::Challenge||a.command==Command::Move),"no untelegraphed forced encounter");
                w.Defeat({id});
                Check(Find(w,id)&&!Find(w,id)->alive,"encounter resolution persists");
            }
            for(auto& b:w.Actors())if(b.alive){
                auto prev=std::find_if(old.begin(),old.end(),[&](auto& a){return a.id==b.id;});
                if(prev!=old.end())Check(Distance(prev->pos,b.pos)<=2,"bounded enemy movement");
            }
            if(t%9==0)CheckView(w);
        }
    }
    // A concrete chamber route: walk quietly along the wall, then through
    // the same layout noisily. No hidden map API is exposed through View.
    for(unsigned seed:{64001u,64002u,64003u,64004u}){
        World w(Scenario::Lair,seed);
        auto exit=GetTile(w,Tile::Exit);
        int sx=w.Position().x,ex=exit.x,dir=ex>sx?1:-1;
        auto step=[&](Point d){return w.Step({Command::Move,d,true});};
        bool clean=true;
        while(w.Position().y>2){auto e=step({0,-1});if(!e.committed){clean=false;break;}clean&=e.encounter.empty();}
        while(w.Position().x!=ex){auto e=step({dir,0});if(!e.committed){clean=false;break;}clean&=e.encounter.empty();}
        while(w.Position().y<exit.y){auto e=step({0,1});if(!e.committed){clean=false;break;}clean&=e.encounter.empty();}
        Check(clean&&w.Position()==exit&&w.Actors()[0].mood==Mood::Sleeping,"quiet peripheral path can bypass sleeping dragon");
        auto e=w.Step({Command::Interact,{},true});Check(e.exit,"valid extraction without killing dragon");
    }
    // Closed doors muffle sound vs opening the same door. Search actual map
    // for a reachable door and use the exact neighbouring endpoints.
    World w(Scenario::Catacombs,64001);Point door=GetTile(w,Tile::ClosedDoor);
    auto route=Route(w,w.Position(),door);
    for(auto n:route){
        Point d{n.x-w.Position().x,n.y-w.Position().y};
        if(n==door){
            int before=w.SoundCost(w.Position(),door);
            auto e=w.Step({Command::Move,d,true});
            Check(e.committed&&w.At(door)==Tile::OpenDoor&&w.SoundCost(w.Position(),door)<before,"door opening reduces sound cost");
            int opened=w.SoundCost(w.Position(),door);
            e=w.Step({Command::CloseDoor,d,true});
            Check(e.committed&&w.At(door)==Tile::ClosedDoor&&w.SoundCost(w.Position(),door)>opened,"closing attenuates noise");
            break;
        }
        auto e=w.Step({Command::Move,d,true});if(!e.encounter.empty())w.Defeat(e.encounter);
        if(w.Position()!=n)break;
    }
}
}
int main(){Choreography();SlimeLessonRules();Loadouts();MovementAndHunt();WorldRules();std::cout<<"Expedition and choreography: "<<assertions<<" assertions; "<<failures<<" failed.\n";return failures?1:0;}
