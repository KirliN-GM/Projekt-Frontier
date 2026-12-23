// Deterministic mission regression. Assumes perfect aim and uninterrupted avoidance.
// This tests legal progression and finite, damaging loadouts, not survival or spatial AI.
#include "../Source/Frontier/FrontierEncounterRules.h"
#include "../Source/Frontier/FrontierBalance.h"
#include "../Source/Frontier/FrontierRangeRules.h"
#include "../Source/Frontier/FrontierShipRules.h"
#include "../Source/Frontier/FrontierShipRegent.h"
#include "../Source/Frontier/FrontierDuel.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace FrontierEncounters;
int mapId,role,completed,downs,panels,goals,volleys,bullets,bosses;
#define CHECK(X) do { if(!(X)){std::cerr<<"map "<<mapId<<" role "<<role<<" line "<<__LINE__<<" failed "<<#X<<'\n';std::exit(1);} } while(0)

struct Kit
{
    int id,capacity,rounds;
    float hit,rate,reload;
    double clock;
    float fire()
    {
        if(!rounds){clock+=reload;rounds=capacity;}
        CHECK(rounds>0&&clock<7200);
        --rounds;++bullets;clock+=1./rate;
        return hit;
    }
    void clear(FrontierRangeRules::FShield shield)
    {
        CHECK(shield.Life>0);
        while(shield.Life>0)CHECK(shield.Hit(fire())>0);
        CHECK(shield.Armor==0);++downs;
    }
};
struct Job{int code;double hold,x;};
struct Post{double x,z;};
struct Map
{
    int sectors,boss,budget;
    float hp,armor;
    double gate,spawn,exit;
    std::vector<Job> jobs;
    std::vector<Post> posts;
};

void solve(Job job,int index,Kit& gun)
{
    CHECK(job.code==Circuits[mapId-1][index]&&job.hold>=0&&job.hold<60);
    if(job.code>0)
    {
        FrontierShip::FCircuit c;c.Open(job.code);
        while(c.Optimal){CHECK(c.Turns<48&&c.Turn(c.Next));}
        CHECK(c.Turns>0&&c.Powered);++panels;
    }
    else if(job.code<0)
    {
        FrontierShip::FReceiver receiver;receiver.Open(-job.code);
        int error=receiver.Error();CHECK(error>0);
        while(error>0){CHECK(receiver.Step(receiver.Assist()));--error;CHECK(receiver.Error()==error);}
        ++panels;
    }
    else if(mapId<=3)
    {
        float device=mapId==2?390.f:840.f;
        while(device>0)device-=gun.fire();
    }
    else
    {
        double hold=0;
        while(hold<job.hold){hold+=.05;gun.clock+=.05;}
    }
    ++goals;
}

void duel(const Map& m,Kit& gun)
{
    FFrontierDuel d;d.Reset(m.hp,m.armor);
    d.Hit(gun.hit);CHECK(d.HP==m.hp&&d.Armor==m.armor);
    d.bActive=true;
    int mask=0,steps=0,last=0;
    double action=gun.clock;
    FrontierShip::FRegent regent;
    while(d.bActive)
    {
        const double before=gun.clock;
        const float damage=gun.fire();
        const int phase=PhaseFor((d.HP+d.Armor)/(m.hp+m.armor));
        if(phase!=last){last=phase;steps=0;action=before;}
        mask|=1<<(phase-1);
        if(mapId==16)
        {
            double elapsed=gun.clock-before;
            while(elapsed>0)
            {
                const double dt=std::min(.05,elapsed);
                d.Step(float(dt),0,565);
                CHECK(d.TellCount>=0&&d.TellCount<=9&&d.ShotCount>=0&&d.ShotCount<=9);
                if(d.TellCount||d.ShotCount)++steps;
                elapsed-=dt;
            }
        }
        else if(mapId==1)
        {
            regent.Tick(float(gun.clock-before),(d.HP+d.Armor)/(m.hp+m.armor));
            if(regent.Begin({0,0},{280,0}))++steps;
            if(regent.Delay<=0)
            {
                if(regent.Attack==FrontierShip::FRegent::Ram)regent.Finish();
                else regent.Release();
                // Outgoing bolts have left the training line without hitting the pilot.
                regent.ShotCount=0;
            }
        }
        else if(gun.clock>=action)
        {
            const auto& attack=Finals[mapId-1].Actions[Technique(phase,steps++)];
            CHECK(attack.Power>0&&attack.Count>0&&attack.Delay>0);
            int cells=0;
            Zones(mapId,attack.Cells,[&](double x,double y){CHECK(std::isfinite(x+y));++cells;});
            CHECK(cells>0&&cells<=9);
            action=gun.clock+attack.Delay+attack.Interval*(attack.Count-1)+1.15-.17*phase;
        }
        d.Hit(damage);
    }
    CHECK(steps>0&&mask==7&&d.HP==0&&d.Armor==0);
    if(mapId==16)CHECK(d.Phase==3);
    if(mapId==1)CHECK(regent.Phase==3);
    ++bosses;
}

void ship(const Map& m,Kit& gun)
{
    FrontierShip::FProgress mission;
    CHECK(!mission.Extract(true,2)&&!mission.EnterBridge()&&!mission.Defeat(4));
    for(int s=0;s<4;++s)
    {
        CHECK(!mission.Open(s));
        for(auto post:FrontierRangeRules::Posts)if(post.Sector==s)
        {
            gun.clear({Levels[post.Id][0].Integrity,0});
            CHECK(mission.Defeat(s));
        }
        if(s==2)
        {
            CHECK(!mission.Open(2));
            solve(m.jobs.at(0),0,gun);
            CHECK(mission.Complete(false));
        }
        CHECK(mission.Open(s));++volleys;
    }
    CHECK(mission.EnterBridge()&&!mission.Extract(true,2));
    duel(m,gun);
    CHECK(mission.Defeat(4)&&!mission.Extract(true,1));
    CHECK(!mission.Extract(false,.25f)&&!mission.Extract(true,1));
    CHECK(mission.Extract(true,.5f)&&!mission.Extract(true,2));
}

void field(const Map& m,Kit& gun)
{
    CHECK(m.gate>0&&m.gate<m.spawn&&m.spawn<m.exit);
    FPopulation population(mapId);
    int total=0,killed=0,job=0,canyon=0,guards=0;
    double position=0;
    for(int s=0;s<m.sectors-1;++s)
    {
        const auto sector=[&](double x){
            if(mapId==2)return x<44?0:x<94?1:x<155?2:x<207?3:4;
            return int(x/50);
        };
        std::vector<int> wave;
        const int count=int(std::count_if(m.posts.begin(),m.posts.end(),[&](Post p){return sector(p.x)==s;}));
        for(Post post:m.posts)if(sector(post.x)==s)
        {
            const int pick=mapId==2?Canyon[std::min(canyon++,27)][0]:Preferred(mapId,s+1,int(wave.size()),count);
            const int type=population.Select(pick,mapId>=12&&post.z>2.2);
            CHECK(type>=0&&type<26&&Species[type].Rank<3);
            total+=Species[type].XP;wave.push_back(type);
        }
        if(!wave.empty())++volleys;
        for(int type:wave)
        {
            const auto& level=Levels[type][mapId-1];
            CHECK(level.Speed>0);
            gun.clear({level.Integrity,0});
            killed+=Species[type].XP;++guards;
        }
        while(job<int(m.jobs.size())&&sector(m.jobs[job].x)==s)
        {
            const auto& target=m.jobs[job];
            CHECK(target.x>0&&target.x<m.gate);
            position=target.x;solve(target,job,gun);++job;
        }
    }
    CHECK(guards==int(m.posts.size())&&job==int(m.jobs.size()));
    CHECK(XP(m.budget,total,killed)==m.budget);
    const auto through=[&](){return job==int(m.jobs.size())&&position>m.gate+1.45;};
    CHECK(!through());
    while(!through()){position+=.5;CHECK(position<m.spawn);}
    const int prior=bosses;
    duel(m,gun);
    CHECK(bosses==prior+1);
    while(position<m.exit-2.5)position+=.5;
    CHECK(std::abs(m.exit-position)<=2.5);
}

int main()
{
    Kit kits[5]{};
    for(int i=0;i<5;i++)
    {
        auto& k=kits[i];
        CHECK(std::cin>>k.id>>k.hit>>k.rate>>k.capacity>>k.reload);
        CHECK(k.id==i&&k.hit>0&&k.rate>0&&k.capacity>0&&k.reload>0);
        k.hit=FrontierBalance::StarterHit(i,k.hit);
        const float dps=FrontierBalance::Sustained(k.hit,k.rate,k.capacity,k.reload);
        CHECK(dps>=160 && dps<=175);
    }
    for(mapId=1;mapId<=16;mapId++)
    {
        Map m;int id,njobs,nposts;
        CHECK(std::cin>>id>>m.sectors>>m.boss>>m.hp>>m.armor>>m.budget>>m.gate>>m.spawn>>m.exit>>njobs>>nposts);
        CHECK(id==mapId&&m.sectors==Finals[id-1].Sectors&&m.boss==Finals[id-1].Boss);
        CHECK(njobs>=1&&njobs<=14&&nposts>=0&&nposts<100&&m.hp>0&&m.armor>0);
        FrontierBalance::SoloBoss(id,m.hp,m.armor);
        m.jobs.resize(njobs);m.posts.resize(nposts);
        for(auto& j:m.jobs)CHECK(std::cin>>j.code>>j.hold>>j.x);
        for(auto& p:m.posts)CHECK(std::cin>>p.x>>p.z);
        for(role=0;role<5;role++)
        {
            Kit gun=kits[role];gun.rounds=gun.capacity;
            if(id==1)ship(m,gun);else field(m,gun);
            ++completed;
        }
    }
    CHECK(completed==80&&bosses==completed);
    std::cout<<"PASS "<<completed<<"/80 offline sorties, "<<volleys<<" waves, "<<downs<<" enemies, "
             <<goals<<" main objectives, "<<panels<<" panels, "<<bosses<<" bosses, "<<bullets<<" shots.\n";
}
