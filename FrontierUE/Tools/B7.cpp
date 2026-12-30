// Standalone paired encounter model, run via Tools/B7.cjs. It reads UE's
// approved loadouts. This is not a map traversal bot or a renderer.
#include "../Source/Frontier/FrontierB7Model.h"
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

using namespace FrontierB7;
#define REQUIRE(X) do { if(!(X)) {std::cerr << "B7 line " << __LINE__ << " failed " << #X << '\n';std::exit(1);} } while(0)

// Optional sensitivity arm only. Add tracking downtime and poor evasion
// under pressure without changing the map, stats, gear, rolls or medkit policy.
bool stressed=false,oldMedic=false;
constexpr int Maps=15;
Kit loadouts[2][Roles];
Mission maps[Maps];

void read()
{
    for(int tier:{0,1}) for(int role=0;role<Roles;++role)
    {
        auto& k=loadouts[tier][role];
        int t,grade,weight,pieces,modules;
        std::string weapon;
        REQUIRE(std::cin>>t>>k.role>>k.level>>k.talents>>weapon>>grade>>weight>>pieces>>modules
            >>k.hp>>k.armor>>k.hit>>k.rate>>k.capacity>>k.reload>>k.range>>k.speed>>k.duration>>k.cooldown);
        REQUIRE(tier==t && role==k.role && k.level==(tier?15:1) && grade==2*tier &&
            FrontierTraining::Valid(k.level,k.talents) && FrontierTraining::Free(k.level,k.talents)==0 &&
            FrontierStash::ArmorWeights[role]==weight && pieces==(tier?6:2) && modules==2*tier &&
            FrontierWeaponClock::Permitted(role,role,weapon.c_str()) &&
            FrontierWeaponClock::Timing(k.capacity,k.rate,k.reload) &&
            k.hp>0 && k.hit>0 && k.armor>=0 && k.armor<100 && k.range>0 && k.speed>0 &&
            k.duration>0 && k.cooldown>=k.duration);
    }
    bool appeared[CatalogCount]{};
    for(int id=1;id<=Maps;++id)
    {
        auto& m=maps[id-1];
        int n,jobs;
        REQUIRE(std::cin>>m.id>>m.life>>m.armor>>n>>jobs);
        REQUIRE(m.id==id && m.life+m.armor==Levels[Finals[id-1].Boss][id-1].Integrity && jobs>0);
        FrontierBalance::SoloBoss(m.id,m.life,m.armor);
        for(int i=0;i<jobs;++i)
        {
            float hold;
            REQUIRE(std::cin>>hold && hold>=0);
            m.objectives.push_back(hold);
        }
        if(id==1)
        {
            REQUIRE(n==0);
            for(auto p:FrontierRangeRules::Posts)
                if(p.Sector<4) m.solo.push_back({p.Id,p.Sector,int(m.solo.size()),float(p.East),false});
        }
        else
        {
            FPopulation roster(id);
            std::vector<std::vector<Post>> groups(Finals[id-1].Sectors-1);
            for(int i=0;i<n;++i)
            {
                int sector;float x;bool high;
                REQUIRE(std::cin>>sector>>x>>high);
                groups.at(sector).push_back({-1,sector,-1,x,high});
            }
            for(auto& wave:groups)
            {
                int i=0;
                for(auto& p:wave)
                {
                    p.index=int(m.solo.size());
                    const int desired=id==2?Canyon[std::min(p.index,27)][0]:Preferred(id,p.sector+1,i++,int(wave.size()));
                    p.id=roster.Select(desired,id>=12 && p.high);
                    m.solo.push_back(p);
                }
            }
        }
        using namespace FrontierCoopStages;
        m.crew=m.solo;
        for(int stage=1;stage<=Count;++stage)
        {
            FLine line;
            for(const auto& p:m.solo)
            {
                REQUIRE(p.id>=0 && p.id<26 && Species[p.id].Rank<3);
                if(id==1)
                {
                    const int slot=ShipSlot(p.index);
                    if(slot>=0 && p.sector==stage) line.Post[slot]=p.index;
                }
                else if(p.x>Boundary(id,stage-1)) line.Include(p.index,p.x,Boundary(id,stage));
            }
            REQUIRE(line.Complete());
            for(int slot=0;slot<Members;++slot)
            {
                auto& p=m.crew.at(line.Post[slot]);
                p.id=SpeciesFor(id,stage,slot);
                p.captain=slot==0;
            }
        }
        for(const auto* roster:{&m.solo,&m.crew})
        {
            int ordinal[26]{};
            for(auto p:*roster)
            {
                REQUIRE(IsDrop(p.id) && p.id<26);
                const int visual=id==1?p.id:VariantId(p.id,ordinal[p.id]++);
                REQUIRE(BaseId(visual)==p.id && &Unit(visual)==&Species[p.id]);
                appeared[visual]=true;
            }
        }
        REQUIRE(std::count_if(m.crew.begin(),m.crew.end(),[](auto p){return p.captain;})==3);
    }
    for(int id=FirstVariant;id<CatalogCount;++id) REQUIRE(appeared[id]);
}

void emit(const Run& r,int sample,int tier,int mode,bool won)
{
    const auto& a=r.a;
    const auto& map=r.map;
    const auto size=r.size;
    const bool assist=r.assist,kits=r.kits,aid=r.aid;
    for(int i=0;i<size;++i) REQUIRE(a[i].valid);
    REQUIRE(won || (size==1 && a[0].m.deaths()==ResearchLimit) ||
        (size==3 && std::all_of(a,a+size,[](const Actor& p){return p.m.deaths()==3;})));
    double totalBoss=0;
    int objectives=0;
    for(int i=0;i<size;++i)
    {
        const auto& p=a[i];
        const auto& m=p.m;
        REQUIRE(m.small+m.large==p.initial-p.stock[0]-p.stock[1]-p.stock[2]);
        REQUIRE(kits || (!m.small && !m.large && m.healed==0));
        REQUIRE(std::abs(m.healed+m.overflow-p.k.hp*(m.small*.5f+m.large*.8f))<.01f);
        REQUIRE(m.bossKits<=m.small+m.large && m.hits<=m.shots && m.given>=0 && m.prevented>=0);
        REQUIRE(aid || (m.given==0 && m.prevented==0));
        REQUIRE(m.deaths()<=(size==3?3:ResearchLimit));
        totalBoss+=m.bossDmg;objectives+=m.jobs;
        std::cout<<mode<<','<<sample<<','<<map.id<<','<<tier<<','<<int(assist)<<','<<a[0].k.role
            <<','<<p.k.role<<','<<int(won)<<','<<m.field<<','<<m.boss<<','<<m.shots<<','<<m.hits
            <<','<<m.small<<','<<m.large<<','<<m.bossKits<<','<<m.kills<<','<<m.jobs<<','<<m.elapsed
            <<','<<m.arena<<','<<m.useful<<','<<m.bossDmg<<','<<m.healed<<','<<m.overflow
            <<','<<m.self<<','<<m.given<<','<<m.prevented<<','<<m.hurt<<'\n';
    }
    if(won)
    {
        REQUIRE(std::abs(totalBoss-(map.life+map.armor)*FrontierCoopStages::Scale(size))<1.f);
        REQUIRE(objectives==int(map.objectives.size()));
    }
}

// A stationary target in open space isolates range, spread and reload
// from movement, enemy RNG, powers and pathfinding in a mission.
void rangeTest(uint32_t seed)
{
    constexpr int repeats=64, ticks=1200;
    constexpr float seconds=dt*ticks;
    for(int tier:{0,1}) for(int assist:{0,1}) for(int role=0;role<Roles;++role)
    for(float distance:{4.f,9.f,12.f,20.f,28.f,40.f})
    {
        double total=0;
        const Body target{{},56.,198.};
        for(int i=1;i<=repeats;++i)
        {
            RNG random(seed^(0x9E3779B9u*uint32_t(i)));
            Actor actor;
            const float accuracy=.08f+.9f*random.unit();
            actor.start(loadouts[tier][role],accuracy,random.next());
            actor.aim=0;
            for(int step=0;step<ticks;++step)
                total+=actor.shoot(distance,target,assist!=0,false,true);
        }
        REQUIRE(std::isfinite(total) && (distance>loadouts[tier][role].range?total==0:total>0));
        std::cout<<tier<<','<<assist<<','<<role<<','<<distance<<','<<total/(repeats*seconds)<<'\n';
    }
}

int main(int argc,char** argv)
{
    bool rangeOnly=false;
    for(int i=1;i<argc;++i)
    {
        if(std::string(argv[i])=="--exposed") stressed=true;
        else if(std::string(argv[i])=="--legacy-medic") oldMedic=true;
        else if(std::string(argv[i])=="--range") rangeOnly=true;
        else REQUIRE(false);
    }
    static_assert(FrontierBalance::HealSelf(0.f,100.f,1.f)==0.f &&
        FrontierBalance::HealSelf(99.f,100.f,1.f)==100.f &&
        FrontierBalance::HealSelf(20.f,100.f,1.f)==26.f &&
        FrontierBalance::Heal(20.f,100.f,1.f)==23.f);
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    std::cout<<std::fixed<<std::setprecision(3);
    int samples,teams;uint32_t seed;
    REQUIRE(std::cin>>samples>>teams>>seed);
    REQUIRE(samples>0 && samples%4==0 && samples<=1000 && teams>0 && teams%4==0 && teams<=samples && seed);
    read();
    if(rangeOnly){rangeTest(seed);return 0;}
    for(int sample=0;sample<samples;++sample)
    {
        for(auto& map:maps)
        {
            const int tier=(sample/2)%2;
            const bool assist=sample%2==0;
            // Same map, skill and stream keys across roles, profiles and methods.
            RNG group(seed^((sample/4+1)*0x9E3779B9u)^uint32_t(map.id*45139));
            const float skill=.08f+.9f*group.unit();
            const uint32_t key=group.next();
            for(int role=0;role<Roles;++role)
            for(int mode=0;mode<4;++mode)
            {
                if(mode>=2 && (sample>=teams || role==Med || role==Tech)) continue;
                // 0=solo control, 1=solo with kits, 2=crew without cross-support,
                // 3=crew with support. Both crew arms have personal kits.
                Run r(map,role,mode>=2?3:1,key,skill,loadouts[tier],assist,mode!=0,mode==3,stressed,oldMedic);
                if(mode<2) r.a[0].k.pressure=FrontierCampaignPressure::Solo(map.id,
                    FrontierCampaignPressure::Plate(tier?2:0)*(tier?6:2));
                const bool won=r.run();
                emit(r,sample,tier,mode,won);
            }
        }
    }
}
