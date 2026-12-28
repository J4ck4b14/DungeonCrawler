#include "ExpeditionWorld.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <random>
#include <limits>
#include <stdexcept>
#include <span>
namespace Expedition {
namespace {
constexpr int Inf=100000;
bool Cardinal(Point p){return std::abs(p.x)+std::abs(p.y)==1;}
std::string Direction(Point a,Point b){
    int dx=b.x-a.x,dy=b.y-a.y;
    if(!dx&&!dy)return "here";
    std::string r=dy<0?"north":dy>0?"south":"";
    if(dx)r+=(r.empty()?"":"-")+std::string(dx<0?"west":"east");
    return r;
}
char Glyph(Tile tile,bool fresh){
    switch(tile){
    case Tile::Unknown:return ' ';
    case Tile::Wall:return fresh?'#':':';
    case Tile::Floor:return fresh?'.':',';
    case Tile::ClosedDoor:return '+';
    case Tile::OpenDoor:return '/';
    case Tile::Exit:return '>';
    case Tile::Cache:return 'c';
    case Tile::Rest:return 'r';
    case Tile::Treasure:return '$';
    }return '?';
}
}
const char* Name(Scenario s){return s==Scenario::Catacombs?"THE CATACOMBS":s==Scenario::Hunt?"THE HUNT":"THE SLEEPING KING";}
const char* MoodName(Mood m){
    switch(m){case Mood::Patrol:return "patrolling";case Mood::Alert:return "alert";case Mood::Pursue:return "hunting";
    case Mood::Sleeping:return "asleep";case Mood::Restless:return "restless";case Mood::Investigate:return "following a trace";case Mood::Search:return "searching";}return "?";
}
int Distance(Point a,Point b){return std::abs(a.x-b.x)+std::abs(a.y-b.y);}
namespace {
std::span<const Point> Offsets(EnemyArchetype species){
    static constexpr Point dragon[]={{0,0},{-1,0},{1,0},{0,-1},{-1,1},{0,1},{1,1}};
    static constexpr Point giant[]={{0,0},{-1,0},{1,0},{0,1}};
    static constexpr Point single[]={{0,0}};
    using E=EnemyArchetype;
    if(species==E::Dragon)return dragon;
    if(species==E::Giant||species==E::Troll)return giant;
    return single;
}
}
std::vector<Point> Footprint(EnemyArchetype species,Point anchor){
    std::vector<Point> result;for(auto d:Offsets(species))result.push_back(anchor+d);return result;
}
Opening ContactOpening(const Actor& a,Point player,bool creep){
    if(a.poised||a.mood==Mood::Pursue)return Opening::EnemyInitiated;
    const int dot=(player.x-a.pos.x)*a.facing.x+(player.y-a.pos.y)*a.facing.y;
    if(creep&&(dot<0||a.mood==Mood::Sleeping))return Opening::RearAmbush;
    return Opening::PlayerInitiated;
}
int AmbushDamage(int hp){return std::clamp(hp*15/100,0,12);}
World::World(Scenario type,unsigned seed):type_(type){
    const auto t=static_cast<int>(type);
    w_=std::array{25,29,33}[t];h_=std::array{13,13,14}[t];
    tiles_.assign(w_*h_,Tile::Wall);memory_.assign(w_*h_,Tile::Unknown);visible_.assign(w_*h_,false);
    std::mt19937 rng(seed);bool alternate=(rng()&1u)!=0;
    using E=EnemyArchetype;
    if(type==Scenario::Catacombs){
        // Connected rooms and a shorter/tighter through-route; walls matter.
        Rect(1,2,6,10);Rect(8,1,13,5);Rect(8,7,13,11);Rect(15,2,23,10);
        Rect(6,4,8,4);Rect(6,8,8,8);Rect(13,4,15,4);Rect(13,8,15,8);
        Rect(10,5,10,7);Rect(18,3,18,9);
        Put({7,4},Tile::ClosedDoor);Put({14,8},Tile::ClosedDoor);
        if(alternate)Put({14,4},Tile::ClosedDoor);
        player_={2,6};Put({22,6},Tile::Exit);Put({3,9},Tile::Cache);Put({11,9},Tile::Rest);
        Add(E::Slime,{4,6});
        Add(E::Goblin,{10,9});Add(E::Orc,alternate?Point{19,8}:Point{20,3});
    }else if(type==Scenario::Hunt){
        Rect(1,2,7,10);Rect(9,1,19,5);Rect(9,7,19,11);Rect(21,2,27,10);
        Rect(7,4,9,4);Rect(7,8,9,8);Rect(19,4,21,4);Rect(19,8,21,8);
        Rect(13,5,13,7);Rect(17,5,17,7);
        Put({8,4},Tile::ClosedDoor);Put({20,8},Tile::ClosedDoor);Put({13,6},Tile::ClosedDoor);
        if(alternate)Put({17,6},Tile::ClosedDoor);
        // Walls hide a hunter that can move through the same actual passages.
        for(int y=2;y<=4;++y)Put({15,y},Tile::Wall);
        for(int y=8;y<=10;++y)Put({11,y},Tile::Wall);
        player_={2,6};Put({26,6},Tile::Exit);Put({4,9},Tile::Cache);Put({23,9},Tile::Rest);
        Add(E::Werewolf,alternate?Point{17,4}:Point{13,8},true);
        Add(E::Spider,{10,2});Add(E::Vampire,{24,8});
    }else{
        Rect(1,2,31,11);Rect(6,1,26,12);
        // Pillars shelter a route on both flanks of the chamber.
        Rect(7,4,9,9);Rect(23,4,25,9);
        for(int y=4;y<=9;++y)for(int x: {7,8,9,23,24,25})Put({x,y},Tile::Wall);
        for(int x=13;x<=19;++x){Put({x,3},Tile::Wall);Put({x,10},Tile::Wall);}
        player_={2,6};Put({30,6},Tile::Exit);
        Put({16,6},Tile::Treasure);Put(alternate?Point{4,9}:Point{4,3},Tile::Cache);
        Add(E::Dragon,{17,8},false,true);
    }
    if(rng()&1u){
        for(int y=0;y<h_;++y)for(int x=0;x<w_/2;++x)
            std::swap(tiles_[Index({x,y})],tiles_[Index({w_-1-x,y})]);
        auto mirror=[&](Point& p){p.x=w_-1-p.x;};
        mirror(player_);for(auto& a:actors_){mirror(a.pos);mirror(a.home);mirror(a.lastKnown);a.facing.x=-a.facing.x;}
    }
    Refresh();
}
void World::Put(Point p,Tile t){if(InBounds(p))tiles_[Index(p)]=t;}
void World::Rect(int x1,int y1,int x2,int y2){for(int y=y1;y<=y2;++y)for(int x=x1;x<=x2;++x)Put({x,y},Tile::Floor);}
void World::Add(EnemyArchetype species,Point p,bool hunter,bool dragon){
    Actor a;a.id=static_cast<int>(actors_.size())+1;a.species=species;a.pos=a.home=a.lastKnown=p;
    a.hunter=hunter;a.dragon=dragon;a.mood=dragon?Mood::Sleeping:Mood::Patrol;actors_.push_back(a);
}
bool World::InBounds(Point p)const{return p.x>=0&&p.x<w_&&p.y>=0&&p.y<h_;}
Tile World::At(Point p)const{return InBounds(p)?tiles_[Index(p)]:Tile::Wall;}
bool World::Opaque(Point p)const{return At(p)==Tile::Wall||At(p)==Tile::ClosedDoor;}
bool World::Pass(Point p)const{return InBounds(p)&&!Opaque(p);}
int World::Occupant(Point p)const{
    for(auto& a:actors_)if(a.alive&&Distance(a.pos,p)<=2){
        for(auto d:Offsets(a.species))if(a.pos+d==p)return a.id;}
    return 0;
}
int World::BodyDistance(const Actor& a,Point p)const{
    int d=Inf;for(auto q:Offsets(a.species))d=std::min(d,Distance(a.pos+q,p));return d;
}
bool World::BodySight(const Actor& a,Point p,int radius)const{
    for(auto q:Offsets(a.species))if(Sight(a.pos+q,p,radius))return true;
    return false;
}
bool World::DetectSight(const Actor& a)const{
    int dot=(player_.x-a.pos.x)*a.facing.x+(player_.y-a.pos.y)*a.facing.y;
    const int side=std::abs((player_.x-a.pos.x)*a.facing.y-(player_.y-a.pos.y)*a.facing.x);
    return (a.dragon||a.mood==Mood::Pursue||dot>=side)&&BodySight(a,player_,a.dragon?8:a.hunter?(a.mood==Mood::Pursue?7:5):4);
}
bool World::CanPlace(const Actor& a,Point anchor,bool path)const{
    auto cells=Offsets(a.species);
    for(auto d:cells){Point p=anchor+d;
        if(!InBounds(p)||At(p)==Tile::Wall||p==player_)return false;
        if(At(p)==Tile::ClosedDoor&&!(path&&cells.size()==1&&a.hunter))return false;
        int occ=Occupant(p);if(occ&&occ!=a.id)return false;
    }
    return true;
}
// Integer supercover: diagonal rays cannot squeeze between touching blockers.
bool World::Sight(Point a,Point b,int radius)const{
    if(!InBounds(a)||!InBounds(b))return false;
    int dx=b.x-a.x,dy=b.y-a.y;
    if(dx*dx+dy*dy>radius*radius)return false;
    int nx=std::abs(dx),ny=std::abs(dy),sx=dx>0?1:-1,sy=dy>0?1:-1,ix=0,iy=0;
    Point p=a;
    while(ix<nx||iy<ny){
        int lhs=(1+2*ix)*ny,rhs=(1+2*iy)*nx;
        if(lhs==rhs){if(Opaque(p+Point{sx,0})||Opaque(p+Point{0,sy}))return false;p=p+Point{sx,sy};++ix;++iy;}
        else if(lhs<rhs){p.x+=sx;++ix;}else{p.y+=sy;++iy;}
        if(p==b)return true;
        if(Opaque(p))return false;
    }return true;
}
int World::SoundCost(Point a,Point b)const{
    if(!InBounds(a)||!InBounds(b)||At(a)==Tile::Wall||At(b)==Tile::Wall)return Inf;
    std::vector<int> d(w_*h_,Inf);using Node=std::pair<int,int>;
    std::priority_queue<Node,std::vector<Node>,std::greater<Node>> q;
    d[Index(a)]=0;q.push({0,Index(a)});
    while(!q.empty()){
        auto [cost,i]=q.top();q.pop();if(cost!=d[i])continue;if(i==Index(b))return cost;
        Point p{i%w_,i/w_};
        for(auto dir:Directions){Point n=p+dir;if(!InBounds(n)||At(n)==Tile::Wall)continue;
            int k=Index(n),v=cost+1+(At(n)==Tile::ClosedDoor?4:0);
            if(v<d[k]){d[k]=v;q.push({v,k});}
        }
    }return Inf;
}
void World::Refresh(){
    std::fill(visible_.begin(),visible_.end(),false);
    for(int y=std::max(0,player_.y-6);y<std::min(h_,player_.y+7);++y)
        for(int x=std::max(0,player_.x-6);x<std::min(w_,player_.x+7);++x){
            Point p{x,y};if(Sight(player_,p)){visible_[Index(p)]=true;memory_[Index(p)]=At(p);}
        }
}
View World::Observe()const{
    View v;v.width=w_;v.height=h_;v.turn=turn_;v.breath=breath_;v.pos=player_;v.current=At(player_);
    v.memory=memory_;v.visible=visible_;v.map.assign(h_,std::string(w_,' '));
    for(int y=0;y<h_;++y)for(int x=0;x<w_;++x){
        Point p{x,y};v.map[y][x]=Glyph(memory_[Index(p)],visible_[Index(p)]);
    }
    for(auto& a:actors_)if(a.alive){
        std::vector<Point> cells;
        for(auto p:Footprint(a.species,a.pos))if(visible_[Index(p)]){
            cells.push_back(p);
            v.map[p.y][p.x]=a.dragon?'D':a.hunter?'H':a.species==EnemyArchetype::Giant?'G':a.species==EnemyArchetype::Troll?'T':'e';
        }
        if(!cells.empty())v.actors.push_back({a.id,a.species,visible_[Index(a.pos)]?a.pos:cells.front(),a.mood,a.poised,cells,visible_[Index(a.pos)]?a.facing:Point{}});
    }
    v.map[player_.y][player_.x]='@';return v;
}
std::optional<Point> World::NextStep(Point from,Point to,int id)const{
    if(from==to)return {};
    auto it=std::find_if(actors_.begin(),actors_.end(),[&](const Actor& a){return a.id==id;});
    if(it==actors_.end())return {};
    const Actor& actor=*it;
    std::queue<Point> q;std::vector<int> parent(w_*h_,-1);
    parent[Index(from)]=Index(from);q.push(from);
    Point best=from;int bestDist=Distance(from,to);
    while(!q.empty()){
        Point p=q.front();q.pop();
        int distance=Distance(p,to);
        if(distance<bestDist){best=p;bestDist=distance;}
        if(p==to||(to==player_&&distance<=1))break;
        for(auto d:Directions){Point n=p+d;if(!InBounds(n)||parent[Index(n)]!=-1||!CanPlace(actor,n,true))continue;
            parent[Index(n)]=Index(p);q.push(n);
        }
    }
    if(best==from)return {};
    int i=Index(best);while(parent[i]!=Index(from))i=parent[i];
    return Point{i%w_,i/w_};
}
void World::Sensor(Actor& a,Point origin,int noise,Event& out){
    bool sees=DetectSight(a);
    int cost=noise>0&&Distance(a.pos,origin)<=(a.dragon?std::max(noise+3,12):noise)?SoundCost(a.pos,origin):Inf;
    bool hears=noise>0&&cost<=noise;
    auto target=[&](Point p,Mood mood){a.lastKnown=p;a.hasTarget=true;a.mood=mood;a.quiet=0;};
    if(a.dragon){
        if(a.mood!=Mood::Pursue){
            int d=BodyDistance(a,player_);
            if(noise>0&&cost<=noise+3)a.pressure+=std::max(1,noise+4-cost);
            if(noise>=7&&cost<=12)a.pressure+=3;
            if(d<=2)a.pressure+=3;
            if(out.treasure)a.pressure+=30;
            if(noise<=2&&d>2&&!out.treasure)a.pressure=std::max(0,a.pressure-1);
            Mood previous=a.mood;
            a.mood=a.pressure>=17?Mood::Pursue:a.pressure>=9?Mood::Alert:a.pressure>=4?Mood::Restless:Mood::Sleeping;
            if(a.mood!=previous){
                if(a.mood==Mood::Pursue)out.messages.push_back("A thunderous breath: the dragon is awake.");
                else if(a.mood==Mood::Alert)out.messages.push_back("The air grows heavy. A massive eye begins to open.");
                else if(a.mood==Mood::Restless)out.messages.push_back("A deep vibration stirs the stone.");
            }
        }
        if(a.mood==Mood::Pursue){
            if(sees)target(player_,Mood::Pursue);
            else if(hears||out.treasure)target(origin,Mood::Pursue);
        }
        return;
    }
    if(sees&&(a.hunter||Distance(a.home,player_)<=5)){target(player_,Mood::Pursue);if(!scent_.empty())a.lastScentTurn=scent_.back().turn;return;}
    if(a.mood==Mood::Pursue)a.mood=Mood::Investigate; // last seen, not live coordinates
    if(hears&&(a.hunter||Distance(a.home,origin)<=5)){
        target(origin,Mood::Investigate);return;
    }
    if(a.hunter){
        // Scent is laid on departed tiles. Only a recent trace within actual
        // travel/scent range is useful; no query of the player's live position.
        for(auto it=scent_.rbegin();it!=scent_.rend();++it){
            if(it->turn<=a.lastScentTurn)break;
            if(turn_-it->turn>12||Distance(a.pos,it->pos)>8)continue;
            if(SoundCost(a.pos,it->pos)<=8){
                a.lastScentTurn=it->turn;
                if(Distance(a.pos,it->pos)<=3){
                    a.mood=Mood::Search;
                    a.lastKnown=it->pos;a.hasTarget=true;a.searchStep=0;a.quiet=0;
                }else target(it->pos,Mood::Investigate);
                break;
            }
        }
    }
}
void World::Advance(Actor& a,Event& out,bool carefulMovement){
    if(a.dragon&&a.mood!=Mood::Pursue)return;
    const int reach=a.dragon?3:1;
    if(a.mood==Mood::Pursue&&BodyDistance(a,player_)<=reach&&BodySight(a,player_,reach))return;
    const auto before=a.pos;
    const bool rushing=a.hunter&&(a.mood==Mood::Pursue||
        (a.mood==Mood::Investigate&&Distance(a.pos,a.lastKnown)>3));
    int steps=rushing?2:1;
    if(carefulMovement&&turn_%2==0&&a.mood!=Mood::Search)steps=2;
    if(a.mood==Mood::Search&&turn_%2!=0){a.facing=Directions[(a.searchStep+a.id)%4];}
    else for(int step=0;step<steps;++step){
        Point destination=a.home;
        if(a.mood==Mood::Pursue||a.mood==Mood::Investigate||a.mood==Mood::Alert){
            if(!a.hasTarget){
                if(!a.dragon)a.mood=Mood::Search;
                break;
            }
            destination=a.lastKnown;
        }else if(a.mood==Mood::Search){
            // Deliberate checking of local cells, rather than pursuit on
            // perfect information. The search origin is the sensed trace.
            destination=a.hasTarget&&a.pos!=a.lastKnown&&a.searchStep==0?a.lastKnown:a.lastKnown+Directions[(a.searchStep+a.id)%4];
            if(!CanPlace(a,destination,true)||a.pos==destination){
                a.facing=Directions[(a.searchStep+a.id)%4];
                ++a.searchStep;if(a.searchStep>=8){a.mood=Mood::Patrol;a.hasTarget=false;}
                break;
            }
        }else{
            const Point offset=Directions[static_cast<std::size_t>((turn_/3+a.id)%4)];
            destination=a.home+offset;
            if(!CanPlace(a,destination,true))destination=a.home;
        }
        auto n=NextStep(a.pos,destination,a.id);
        if(!n){
            if(!a.dragon&&a.mood==Mood::Investigate){a.mood=Mood::Search;a.searchStep=0;a.quiet=0;}
            else if(a.mood==Mood::Search&&++a.searchStep>=8){a.mood=Mood::Patrol;a.hasTarget=false;}
            break;
        }
        a.facing={n->x-a.pos.x,n->y-a.pos.y};
        if(At(*n)==Tile::ClosedDoor){
            if(a.hunter){Put(*n,Tile::OpenDoor);out.messages.push_back("A door creaks "+Direction(player_,*n)+".");}break;
        }
        if(!CanPlace(a,*n))break;
        a.pos=*n;
        if(!a.dragon&&a.mood==Mood::Investigate&&Distance(a.pos,a.lastKnown)<=2){
            a.mood=Mood::Search;a.searchStep=0;a.quiet=0;break;
        }
        if(a.mood==Mood::Search&&a.pos==destination){
            if(++a.searchStep>=8){a.mood=Mood::Patrol;a.hasTarget=false;}
            break;
        }
        if(a.mood==Mood::Pursue||a.mood==Mood::Investigate){
            if(DetectSight(a)){a.mood=Mood::Pursue;a.lastKnown=player_;a.hasTarget=true;}
            else if(!a.dragon&&a.mood==Mood::Pursue){a.mood=Mood::Investigate;break;}
        }
    }
    // A rotating search may reacquire the target only with line of sight.
    if(!a.dragon&&DetectSight(a)&&(a.hunter||Distance(a.home,player_)<=5)){
        a.mood=Mood::Pursue;a.lastKnown=player_;a.hasTarget=true;
    }
    if(a.pos!=before){
        const int sound=a.dragon?13:a.hunter?(rushing?10:5):4;
        if(Distance(a.pos,player_)<=sound&&SoundCost(a.pos,player_)<=sound){
            out.heard=true;out.messages.push_back(std::string(a.dragon?"Heavy stone-shaking movement ":a.hunter&&rushing?"Rapid footsteps ":a.mood==Mood::Search?"Careful footsteps ":"Footsteps ")
                +Direction(player_,a.pos)+(Distance(player_,a.pos)<Distance(player_,before)?" drawing closer.":"."));
        }
    }
}
Event World::Step(Action a,int intelligence){
    Event e;int noise=0;const Point previous=player_;
    // Running is a deliberate burst, not a permanent twice-speed stance.
    // Exhausted movement falls back to walking (no lost input/turn).
    const bool exhausted=a.command==Command::Move&&a.run&&breath_==0;
    if(exhausted){a.run=false;a.sneak=false;e.messages.push_back("Out of breath. You walk to recover.");}
    if(a.command==Command::Move||a.command==Command::CloseDoor||a.command==Command::Challenge){
        if(!Cardinal(a.direction))return e;
        Point n=player_+a.direction;int id=Occupant(n);
        auto contact=[&](int actorId){
            const auto& actor=*std::find_if(actors_.begin(),actors_.end(),[&](const Actor& m){return m.id==actorId;});
            e.encounter.push_back(actorId);
            e.opening=ContactOpening(actor,player_,a.sneak&&!a.run);
            if(e.opening==Opening::RearAmbush){e.ambushId=actorId;e.messages.push_back("You strike from its blind side!");}
            else if(e.opening==Opening::EnemyInitiated)e.messages.push_back("The creature meets your approach with a prepared strike.");
            else e.messages.push_back("You seize the initiative.");
            noise=8;
        };
        if(a.command==Command::Move){
            int count=a.run?2:1;
            for(int i=0;i<count;++i){
                n=player_+a.direction;id=Occupant(n);
                if(id){contact(id);break;}
                if(At(n)==Tile::ClosedDoor){Put(n,Tile::OpenDoor);noise=a.run?11:a.sneak?2:5;break;}
                if(!Pass(n)){if(i==0){e.messages.push_back("Stone blocks the way.");return e;}break;}
                scent_.push_back({player_,turn_+1});player_=n;noise=a.run?13:a.sneak?1:6;
                // Don't sprint through an interactable or doorway unnoticed.
                if(At(n)!=Tile::Floor)break;
            }
        }else if(a.command==Command::CloseDoor){
            if(At(n)!=Tile::OpenDoor||id){e.messages.push_back("No free open door there.");return e;}
            Put(n,Tile::ClosedDoor);noise=a.sneak?2:5;
        }else{
            if(!id){e.messages.push_back("No creature there.");return e;}
            contact(id);
        }
    }else if(a.command==Command::Interact){
        switch(At(player_)){
        case Tile::Exit:e.exit=true;break;
        case Tile::Cache:e.cache=true;Put(player_,Tile::Floor);noise=3;break;
        case Tile::Rest:e.rest=true;Put(player_,Tile::Floor);noise=2;break;
        case Tile::Treasure:e.treasure=true;Put(player_,Tile::Floor);noise=11;break;
        default:e.messages.push_back("Nothing to interact with here.");return e;
        }
    }else if(a.command==Command::Listen){
        e.messages.push_back("You pause to listen.");
        for(auto& m:actors_)if(m.alive){
            int range=5+std::clamp(intelligence,0,9)+(m.dragon?5:m.hunter?2:0);
            if(SoundCost(player_,m.pos)<=range){e.heard=true;e.messages.push_back(std::string(m.dragon?"Slow, enormous breathing ":m.hunter?"A predator's movement ":"Faint movement ")+Direction(player_,m.pos)+".");}
        }
    }
    e.committed=true;++turn_;
    if(a.command==Command::Move&&a.run&&player_!=previous)breath_=std::max(0,breath_-1);
    else breath_=std::min(3,breath_+1);
    scent_.erase(std::remove_if(scent_.begin(),scent_.end(),[&](const ScentMark& mark){return turn_-mark.turn>12;}),scent_.end());
    if(e.exit){Refresh();return e;} // exit is a successful extraction, not a free attack.
    for(auto& m:actors_)if(m.alive){
        if(std::find(e.encounter.begin(),e.encounter.end(),m.id)!=e.encounter.end())continue;
        Sensor(m,player_,noise,e);
        const int reach=m.dragon?3:1;
        auto ready=[&]{return m.mood==Mood::Pursue&&BodyDistance(m,player_)<=reach&&BodySight(m,player_,reach);};
        // A prepared actor must still be in reach after the player's next action.
        if(m.poised&&ready()){
            e.encounter.push_back(m.id);
            if(e.opening==Opening::Even)e.opening=Opening::EnemyInitiated;
        }
        else{
            m.poised=false;
            Advance(m,e,a.sneak&&!a.run&&player_!=previous);
            if(ready()){
                m.poised=true;e.warning=true;
                e.messages.push_back(std::string(m.dragon?"The dragon draws back to strike! ":m.hunter?"The hunter coils to lunge! ":"An enemy readies a blow! ")+"Move away or confront it.");
            }
        }
        e.hunterPursues|=m.hunter&&m.mood==Mood::Pursue;
        e.hunterInvestigates|=m.hunter&&m.mood==Mood::Investigate;
        e.hunterSearches|=m.hunter&&m.mood==Mood::Search;
        e.dragonStirs|=m.dragon&&m.mood==Mood::Restless;
        e.dragonAlert|=m.dragon&&m.mood==Mood::Alert;
        e.dragonHunts|=m.dragon&&m.mood==Mood::Pursue;
    }
    Refresh();return e;
}
void World::Defeat(const std::vector<int>& ids){
    for(auto& a:actors_)if(std::find(ids.begin(),ids.end(),a.id)!=ids.end()){a.alive=false;a.poised=false;}
    Refresh();
}
}
