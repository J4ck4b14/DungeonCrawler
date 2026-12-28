#pragma once
#include "entities/EnemyDefinitions.h"
#include <string>
#include <vector>
#include <optional>

namespace Expedition {
struct Point {
    int x=0,y=0;
    bool operator==(const Point&)const=default;
    Point operator+(Point q)const{return {x+q.x,y+q.y};}
};
inline constexpr Point Directions[]={{0,-1},{1,0},{0,1},{-1,0}};
enum class Tile {Unknown,Wall,Floor,ClosedDoor,OpenDoor,Exit,Cache,Rest,Treasure};
enum class Scenario {Catacombs,Hunt,Lair};
enum class Mood {Patrol,Alert,Pursue,Sleeping,Restless,Investigate,Search};
enum class Command {Move,Listen,Interact,Wait,CloseDoor,Challenge};
struct Action {Command command=Command::Wait;Point direction{};bool sneak=false;bool run=false;};
struct Actor {
    int id=0;EnemyArchetype species=EnemyArchetype::Slime;
    Point pos{},home{},lastKnown{},facing{1,0};
    Mood mood=Mood::Patrol;bool hunter=false,dragon=false,alive=true,poised=false,hasTarget=false;
    int patrol=0,pressure=0,quiet=0,lastScentTurn=-1,searchStep=0;
};
struct VisibleActor {int id;EnemyArchetype species;Point pos;Mood mood;bool poised;std::vector<Point> cells;Point facing;};
struct View {
    int width=0,height=0,turn=0,breath=3;Point pos{};
    Tile current=Tile::Unknown;
    std::vector<Tile> memory;
    std::vector<bool> visible;
    std::vector<VisibleActor> actors;
    std::vector<std::string> map;
};
enum class Opening {Even, PlayerInitiated, RearAmbush, EnemyInitiated};
struct Event {
    bool committed=false,exit=false,cache=false,rest=false,treasure=false;
    bool heard=false,hunterPursues=false,dragonStirs=false,dragonAlert=false,dragonHunts=false,warning=false;
    std::vector<int> encounter;
    Opening opening=Opening::Even;int ambushId=0;
    bool hunterInvestigates=false,hunterSearches=false;
    std::vector<std::string> messages;
};
const char* Name(Scenario s);
const char* MoodName(Mood m);
int Distance(Point a,Point b);
std::vector<Point> Footprint(EnemyArchetype species,Point anchor);
Opening ContactOpening(const Actor& actor,Point player,bool creep);
int AmbushDamage(int maxHp);
class World {
public:
    World(Scenario type,unsigned seed);
    int Width()const{return w_;}int Height()const{return h_;}
    int Turn()const{return turn_;}
    Scenario Type()const{return type_;}
    Point Position()const{return player_;}
    Tile At(Point p)const;
    bool InBounds(Point p)const;
    bool Sight(Point a,Point b,int radius=6)const;
    int SoundCost(Point a,Point b)const;
    const std::vector<Actor>& Actors()const{return actors_;} // Monitor/tests only; bots use View.
    View Observe()const;
    Event Step(Action a,int intelligence=0);
    void Defeat(const std::vector<int>& ids);
private:
    Scenario type_;int w_=0,h_=0,turn_=0,breath_=3;
    Point player_{};
    std::vector<Tile> tiles_,memory_;
    std::vector<bool> visible_;
    std::vector<Actor> actors_;
    struct ScentMark{Point pos;int turn;};
    std::vector<ScentMark> scent_;
    bool CanPlace(const Actor& a,Point anchor,bool path=false)const;
    bool DetectSight(const Actor& a)const;
    int BodyDistance(const Actor& a,Point p)const;
    bool BodySight(const Actor& a,Point p,int radius)const;
    int Index(Point p)const{return p.y*w_+p.x;}
    void Put(Point p,Tile t);
    bool Opaque(Point p)const;
    bool Pass(Point p)const;
    int Occupant(Point p)const;
    void Refresh();
    std::optional<Point> NextStep(Point from,Point to,int id)const;
    void Rect(int x1,int y1,int x2,int y2);
    void Add(EnemyArchetype species,Point p,bool hunter=false,bool dragon=false);
    void Sensor(Actor& a,Point origin,int noise,Event& out);
    void Advance(Actor& a,Event& out,bool carefulMovement);
};
}
