// Included in CombatBots.cpp, using the exact same combat driver policy.
// Only View is used to navigate; no World::At, Actors, map seed or truth map.
struct NavBot{
    int w=0,h=0,lastTurn=-1,stage=-1,repeatedWarnings=0,stalled=0;
    Expedition::Point start{};
    std::vector<int> visits;
    using P=Expedition::Point;
    using T=Expedition::Tile;
    using C=Expedition::Command;
    int Index(P p)const{return p.y*w+p.x;}
    bool Inside(P p)const{return p.x>=0&&p.x<w&&p.y>=0&&p.y<h;}
    Expedition::Action Choose(const Expedition::View& v,int currentStage,int policy,bool treasure,bool dragonFought,bool warn){
        bool sneak=policy!=2&&policy!=4;P p=v.pos;
        if(stage!=currentStage||lastTurn>v.turn){
            stage=currentStage;w=v.width;h=v.height;start=p;visits.assign(w*h,0);repeatedWarnings=0;stalled=0;
        }
        if(lastTurn!=v.turn){stalled=visits[Index(p)]?stalled+1:0;++visits[Index(p)];}
        lastTurn=v.turn;
        repeatedWarnings=warn?repeatedWarnings+1:0;
        const bool lair=w==33;const bool greed=lair&&policy==1&&!treasure;
        const bool challenge=lair&&policy==3&&!dragonFought;
        if(v.current==T::Treasure&&greed)return {C::Interact,{},sneak};
        if(v.current==T::Exit&&!greed&&!challenge)return {C::Interact,{},sneak};
        if(v.current==T::Cache||v.current==T::Rest)return {C::Interact,{},sneak};
        auto occupant=[&](P q)->const Expedition::VisibleActor*{
            for(auto& a:v.actors)if(std::find(a.cells.begin(),a.cells.end(),q)!=a.cells.end())return &a;
            return nullptr;
        };
        // If a hunt has repeatedly cornered us, challenge instead of endlessly
        // shuffling back and forth. This decision uses only visible warnings.
        for(auto& a:v.actors)for(auto cell:a.cells)if(Expedition::Distance(p,cell)==1&&
            ((challenge&&a.species==EnemyArchetype::Dragon)||repeatedWarnings>=3||stalled>=5))
            return {C::Move,{cell.x-p.x,cell.y-p.y},sneak};
        if(challenge)for(auto& a:v.actors)if(a.species==EnemyArchetype::Dragon&&a.poised)return {C::Wait,{},sneak};
        // Dijkstra over known, traversable cells. Enemy occupied cells are
        // excluded; nearby danger and revisiting are small soft penalties.
        constexpr int inf=100000;
        std::vector<int> dist(w*h,inf),parent(w*h,-1);
        using N=std::pair<int,int>;std::priority_queue<N,std::vector<N>,std::greater<N>> q;
        int source=Index(p);dist[source]=0;q.push({0,source});
        while(!q.empty()){
            auto [cost,i]=q.top();q.pop();if(cost!=dist[i])continue;
            P cur{i%w,i/w};
            for(auto d:Expedition::Directions){
                P n=cur+d;if(!Inside(n))continue;int j=Index(n);T tile=v.memory[j];
                if(tile==T::Wall||tile==T::Unknown||occupant(n))continue;
                int weight=10+(tile==T::ClosedDoor?7:0)+std::min(40,visits[j])*5;
                if(!challenge&&!greed&&stalled<4)for(auto& a:v.actors)
                    if(a.mood==Expedition::Mood::Pursue&&Expedition::Distance(n,a.pos)<=2)weight+=16;
                if(cost+weight<dist[j]){dist[j]=cost+weight;parent[j]=i;q.push({dist[j],j});}
            }
        }
        int goal=-1,best=inf;
        auto consider=[&](int i,int score){if(i!=source&&dist[i]<inf&&score<best){best=score;goal=i;}};
        for(int i=0;i<w*h;++i){
            T tile=v.memory[i];if(dist[i]>=inf)continue;
            if((greed&&tile==T::Treasure)||(!greed&&!challenge&&tile==T::Exit))consider(i,dist[i]-100000);
        }
        if(challenge){
            for(auto& a:v.actors)if(a.species==EnemyArchetype::Dragon){
                for(auto cell:a.cells)for(auto d:Expedition::Directions){P n=cell+d;if(Inside(n))consider(Index(n),dist[Index(n)]-100000);}
            }
        }
        // Nearby resources are valuable but don't make the entire floor a
        // collection checklist. Only consider them while an exit isn't known.
        if(goal<0)for(int i=0;i<w*h;++i)
            if(v.memory[i]==T::Cache||v.memory[i]==T::Rest)if(dist[i]<=65)consider(i,dist[i]-10000);
        if(goal<0){
            for(int i=0;i<w*h;++i){
                if(i==source||dist[i]>=inf||v.memory[i]==T::Wall||v.memory[i]==T::Unknown)continue;
                P n{i%w,i/w};int unknown=0;
                for(auto d:Expedition::Directions){P u=n+d;if(Inside(u)&&v.memory[Index(u)]==T::Unknown)++unknown;}
                if(!unknown&&v.memory[i]!=T::ClosedDoor)continue;
                int advance=(start.x<w/2?n.x:w-1-n.x);
                int bias=(greed||challenge)?std::abs(n.x-w/2)*3: -advance*2;
                consider(i,dist[i]+visits[i]*45+bias-unknown*5);
            }
        }
        if(goal<0){
            // A visible creature can physically block the only passage.
            for(auto& a:v.actors)for(auto cell:a.cells)if(Expedition::Distance(p,cell)==1)
                return {C::Move,{cell.x-p.x,cell.y-p.y},sneak};
            // Reposition along least visited non-wall neighbour.
            for(auto d:Expedition::Directions){P n=p+d;if(Inside(n)&&dist[Index(n)]<inf)consider(Index(n),visits[Index(n)]*30);}
        }
        if(goal<0)return {C::Wait,{},sneak};
        std::vector<P> route;
        for(int i=goal;i!=source&&i>=0;i=parent[i])route.push_back({i%w,i/w});
        if(route.empty())return {C::Wait,{},sneak};
        P next=route.back(),d{next.x-p.x,next.y-p.y},second=next+d;
        bool run=policy==4&&v.breath>0&&route.size()>=2&&route[route.size()-2]==second&&
            v.memory[Index(next)]==T::Floor&&v.memory[Index(second)]==T::Floor;
        return {C::Move,d,sneak,run};
    }
};
int RunExpeditions(const std::string& output,int repeats,unsigned baseSeed,bool revised){
    if(repeats<1||repeats>500)throw std::runtime_error("repeats out of range");
    std::ofstream out(output);if(!out)throw std::runtime_error("cannot open expedition CSV");
    out<<"build,reaction_ms,scenario,policy,seed,escaped,alive,timeout,stages,turns,encounters,hunter_encounters,dragon_encounters,kills,treasure,supplies,rests,hp,max_hp,mana,perfect,block,miss,ripostes,qte_ms,hunter_pursuit_turns,dragon_stir_turns,dragon_alert_turns,dragon_hunt_turns,warning_turns,heard_turns,rear_ambushes,enemy_openings,player_openings,hunter_investigate_turns,hunter_search_turns\n";
    {
        Silent silence;
        for(int rt=120;rt<=480;rt+=60)for(Build b:{Build::Barbarian,Build::Mage,Build::Balanced})
        for(int scenario=0;scenario<4;++scenario)for(int policy=0;policy<5;++policy){
            if(scenario<2&&policy!=0&&policy!=2&&policy!=4)continue;
            for(int run=0;run<repeats;++run){
                unsigned seed=baseSeed+run;
                using S=Expedition::Scenario;
                std::vector<S> floors=scenario==3?std::vector{S::Catacombs,S::Hunt,S::Lair}:std::vector{static_cast<S>(scenario)};
                Expedition::Session session(floors,seed,static_cast<Expedition::Build>(b));
                Bot bot(b,rt,0,seed^0x73abu);
                CombatDriver driver;
                driver.choose=[&](const Player& p,const std::vector<Enemy>& e,const std::vector<std::string>& i){return revised?bot.ChooseRevised(p,e,i,driver):bot.Choose(p,e,i);};
                driver.parry=[&](const ParryChallenge& c){return bot.React(c,true);};
                NavBot nav;bool warning=false;
                int attempts=0;
                for(;attempts<600&&!session.Finished();++attempts){
                    auto& p=session.Hero();bool drank=false;
                    if(p.GetHP()*2<p.GetMaxHP()){
                        for(std::size_t i=0;i<p.GetInventory().Size();++i)if(p.GetInventory().GetItem(i).type==ItemType::HealthPotion){
                            warning=session.Drink(i,policy!=2&&policy!=4,&driver).warning;drank=true;break;}
                    }
                    if(drank)continue;
                    const auto& m=session.Stats();
                    auto action=nav.Choose(session.Map().Observe(),m.stages,policy,m.treasure>0,m.dragonEncounters>0,warning);
                    auto event=session.Step(action,&driver);warning=event.warning;
                }
                const auto& m=session.Stats();
                bool timeout=!session.Finished()||m.combatTimeout;
                const auto& p=session.Hero();
                out<<BuildName(b)<<','<<rt<<','<<scenario<<','<<policy<<','<<seed<<','<<session.Won()<<','<<p.IsAlive()<<','<<timeout<<','
                    <<m.stages<<','<<m.turns<<','<<m.encounters<<','<<m.hunterEncounters<<','<<m.dragonEncounters<<','<<m.kills<<','<<m.treasure<<','<<m.supplies<<','<<m.rests<<','
                    <<p.GetHP()<<','<<p.GetMaxHP()<<','<<p.GetMana()<<','<<m.perfect<<','<<m.block<<','<<m.miss<<','<<m.ripostes<<','<<bot.qteMs<<','
                    <<m.hunterPursuitTurns<<','<<m.dragonStirTurns<<','<<m.dragonAlertTurns<<','<<m.dragonHuntTurns<<','<<m.warningTurns<<','<<m.heardTurns<<','<<m.rearAmbushes<<','<<m.enemyOpenings<<','<<m.playerOpenings<<','<<m.hunterInvestigateTurns<<','<<m.hunterSearchTurns<<'\n';
            }
        }
    }
    std::cout<<"21 profiles, 16 scenario/policy combinations, "<<repeats<<" seeds. Results: "<<output<<"\n";
    return 0;
}
