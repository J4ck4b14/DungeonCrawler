#include "ExpeditionMode.h"
#include "expedition/ExpeditionSession.h"
#include "platform/TerminalDisplay.h"
#include "platform/TimedInput.h"
#include "utils/RNG.h"
#include <iostream>
#include <sstream>
#include <cctype>
#include <cstdlib>
#include <algorithm>
#if defined(_WIN32)
#include <io.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif
namespace {
using namespace Expedition;
Point Direction(char c){
    switch(c){case 'w':return {0,-1};case 'a':return {-1,0};case 's':return {0,1};case 'd':return {1,0};default:return {};}
}
bool Direct(){
    if(std::getenv("DUNGEON_LINE_INPUT"))return false;
#if defined(__EMSCRIPTEN__)
    return false;
#elif defined(_WIN32)
    return _isatty(_fileno(stdin))!=0;
#elif defined(__unix__) || defined(__APPLE__)
    return isatty(STDIN_FILENO)!=0;
#else
    return false;
#endif
}
bool Read(std::string& line,bool direct){
    if(!direct)return static_cast<bool>(std::getline(std::cin,line));
    // Raw session covers only one command; combat can use ordinary menus and
    // its own timed-input sessions without stale raw-mode ownership.
    struct Raw{Raw(){TimedInput::BeginSession();}~Raw(){TimedInput::EndSession();}} raw;
    auto key=[](){int k=0;while(!k)k=TimedInput::WaitForKey(100);return static_cast<char>(std::tolower(static_cast<unsigned char>(k)));};
    line=key();
    if(line[0]=='o'){std::cout<<"\n  Direction WASD > "<<std::flush;line+=key();}
    TimedInput::Flush();
    return true;
}
void Draw(const Session& s,bool sneak,bool run,bool direct,const std::vector<std::string>& log){
    TerminalDisplay::ClearImmediately();
    const auto v=s.Map().Observe();const auto& p=s.Hero();
    std::cout<<" +=========== "<<Name(s.Map().Type())<<" ===========+\n"
      <<" Seed "<<s.Seed()<<" | Turn "<<v.turn<<" | HP "<<p.GetHP()<<"/"<<p.GetMaxHP()
      <<" | Mana "<<p.GetMana()<<"/"<<p.GetMaxMana()<<" | "<<(run?"RUNNING":sneak?"CREEPING":"WALKING")<<" | Breath "<<v.breath<<"/3\n\n";
    for(auto& row:v.map)std::cout<<"  "<<row<<"\n";
    std::cout<<"\n  @ you  # wall  : memory wall  . visible  , remembered\n"
       <<"  + door  / open  > exit  c cache  r rest  $ treasure\n";
    for(auto& a:v.actors)std::cout<<"  ["<<a.id<<"] "<<GetEnemyDefinitions()[static_cast<std::size_t>(a.species)].name
       <<" "<<MoodName(a.mood)<<(a.facing==Point{}?"":a.facing.x==1?" | facing east":a.facing.x==-1?" | facing west":a.facing.y==1?" | facing south":" | facing north")<<(a.poised?" -- STRIKING DISTANCE!":"")<<"\n";
    std::cout<<"  Underfoot: "<<(v.current==Tile::Exit?"exit (E)":v.current==Tile::Cache?"supplies (E)":v.current==Tile::Rest?"rest niche (E)":v.current==Tile::Treasure?"treasure (E)":"stone")<<"\n";
    for(auto& m:log)std::cout<<"  "<<m<<"\n";
    std::cout<<"\n  WASD move/contact | C creep | R run | L listen | E interact | X wait\n"
        <<"  O + direction close | I potions | Q quit\n"
        <<(direct?"  Direct keys: no Enter needed.":"  Type command and Enter.")<<"\n  > "<<std::flush;
}
}
namespace ExpeditionMode {
int Run(int scenario,unsigned seed,int build){
    std::string line;
    if(scenario<1||scenario>4){
        TerminalDisplay::ClearImmediately();
        std::cout<<" EXPEDITION / EXPERIMENTAL\n  1. The Catacombs\n  2. The Hunt\n  3. The Sleeping King\n  4. All three (carry resources)\n  0. Return\n  > "<<std::flush;
        if(!std::getline(std::cin,line))return 0;
        std::istringstream in(line);if(!(in>>scenario)||scenario<1||scenario>4)return 0;
    }
    if(build<0||build>2){
        std::cout<<"  Build: 0 Barbarian / 1 Mage / 2 Balanced\n  > "<<std::flush;
        if(!std::getline(std::cin,line))return 0;
        std::istringstream in(line);if(!(in>>build)||build<0||build>2)return 0;
    }
    if(!seed){RNG rng;seed=static_cast<unsigned>(rng.NextInt(1,1000000000));}
    std::vector<Scenario> stages=scenario==4?std::vector{Scenario::Catacombs,Scenario::Hunt,Scenario::Lair}:std::vector{static_cast<Scenario>(scenario-1)};
    Session s(stages,seed,static_cast<Build>(build));bool sneak=false,run=false,direct=Direct();
    std::vector<std::string> log{"Explore deliberately. Creatures move only when you spend a turn."};
    while(!s.Finished()){
        Draw(s,sneak,run,direct,log);log.clear();
        if(!Read(line,direct)){s.Abort();break;}if(line.empty())continue;
        std::transform(line.begin(),line.end(),line.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        const char k=line[0];Action a;a.sneak=sneak;a.run=run;
        if(k=='q'){s.Abort();break;}
        if(k=='c'){sneak=!sneak;run=false;log={sneak?"Creep: one quiet step; slower, rear strikes possible.":"Walk: one normal step; more audible."};continue;}
        if(k=='r'){run=!run;sneak=false;log={run?"Run: up to two steps; loud. Three bursts; walking or pausing recovers breath.":"Walk: one normal step; more audible."};continue;}
        if(k=='i'){
            s.Hero().GetInventory().ListItems();std::cout<<"  Potion number (0 cancel) > "<<std::flush;
            if(!std::getline(std::cin,line)){s.Abort();break;}
            int n=0;std::istringstream in(line);in>>n;
            if(n>0)log=s.Drink(static_cast<std::size_t>(n-1),sneak).messages;
            continue;
        }
        if(k=='l')a.command=Command::Listen;else if(k=='e')a.command=Command::Interact;else if(k=='x')a.command=Command::Wait;
        else if(k=='o'){
            a.command=Command::CloseDoor;
            auto i=line.find_first_of("wasd",1);if(i==std::string::npos){log={"Specify a direction."};continue;}a.direction=Direction(line[i]);
        }else if(Direction(k)!=Point{}){a.command=Command::Move;a.direction=Direction(k);}
        else {log={"Unknown command."};continue;}
        log=s.Step(a).messages;
        if(!std::cin){s.Abort();break;}
    }
    const auto& m=s.Stats();
    std::cout<<"\n EXPEDITION "<<(s.Won()?"ESCAPED":s.Hero().IsAlive()?"ENDED":"FALLEN")
        <<" | Floors "<<m.stages<<" | Turns "<<m.turns<<" | Encounters "<<m.encounters<<" | Treasure "<<m.treasure<<" | HP "<<s.Hero().GetHP()<<"\n";
    return 0;
}
}
