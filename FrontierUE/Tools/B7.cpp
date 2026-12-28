// Standalone paired encounter model, run via Tools/B7.cjs. It reads UE's
// approved loadouts. This is not a map traversal bot or a renderer.
#include "../Source/Frontier/FrontierAbility.h"
#include "../Source/Frontier/FrontierAim.h"
#include "../Source/Frontier/FrontierBalance.h"
#include "../Source/Frontier/FrontierBaseRules.h"
#include "../Source/Frontier/FrontierCoopStages.h"
#include "../Source/Frontier/FrontierDuel.h"
#include "../Source/Frontier/FrontierFirstAid.h"
#include "../Source/Frontier/FrontierMotion.h"
#include "../Source/Frontier/FrontierTactics.h"
#include "../Source/Frontier/FrontierTraining.h"
#include "../Source/Frontier/FrontierWeaponClock.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace FrontierEncounters;

#define REQUIRE(X) do { if(!(X)) {std::cerr << "B7 line " << __LINE__ << " failed " << #X << '\n';std::exit(1);} } while(0)

constexpr float dt=.05f;
// Optional sensitivity arm only. Add tracking downtime and poor evasion
// under pressure without changing the map, stats, gear, rolls or medkit policy.
bool stressed=false,oldMedic=false;
constexpr int Roles=FrontierStash::RoleCount;
constexpr int Maps=15;
constexpr int Med=2,Tech=3,Titan=4,Breacher=5;
constexpr int ResearchLimit=40; // Solo continues past death three, unlike a crew.

// A separate stream per weapon, attack source, route, objective and supply roll.
// Using a medkit never advances any combat stream, even for one dead teammate.
struct RNG
{
    uint32_t state;
    explicit RNG(uint32_t seed=1):state(seed?seed:1){}
    uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    int pick(int n){return int((uint64_t(next())*n)>>32);}
    float unit(){return float(next()>>8)/16777216.f;}
    bool chance(float p){return unit()<p;}
};

struct Kit
{
    int role=0,level=0,talents=0,capacity=0;
    float hp=0,armor=0,hit=0,rate=0,reload=0,range=0,speed=0,duration=0,cooldown=0;
};
Kit loadouts[2][Roles];

struct Post
{
    int id,sector,index;
    float x;
    bool high,captain=false;
};
struct Mission
{
    int id=0;
    float life=0,armor=0;
    std::vector<Post> solo,crew;
    std::vector<float> objectives;
};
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

struct Metrics
{
    int field=0,boss=0,shots=0,hits=0,small=0,large=0,bossKits=0,kills=0,jobs=0;
    float elapsed=0,arena=0,useful=0,bossDmg=0,healed=0,overflow=0,self=0,given=0,prevented=0,hurt=0;
    int deaths() const {return field+boss;}
};
struct V
{
    double X=0,Y=0,Z=0;
    V operator-(V other) const {return {X-other.X,Y-other.Y,Z-other.Z};}
};
using Body=FrontierAim::TTarget<V>;
struct Actor
{
    Kit k;
    RNG fire,decide;
    Metrics m;
    float life=0,delay=0,loading=0,rolling=0,ready=0,active=0,cooldown=0,aim=0;
    float rush=0,respawn=0,think=0,skill=0;
    int ammo=0,stock[3]{},initial=0,anchor=-1;
    bool hidden() const {return k.role==0 && active>0;}
    bool alive() const {return life>0;}
    void acquire(){aim=.11f+.27f*(1.f-skill)+.28f*decide.unit();}
    void spawn()
    {
        life=k.hp;ammo=k.capacity;
        delay=loading=rolling=ready=active=cooldown=rush=respawn=think=0;
        acquire();
    }
    void start(Kit kit,float ability,uint32_t key)
    {
        k=kit;skill=ability;
        fire=RNG(key^0x9FE1130Bu);
        decide=RNG(key^0x58F1BE74u);
        RNG loot(key^0x91941D2Au);
        // Two previously retained small kits + the actual roll of one chest.
        stock[0]=stock[1]=1;
        const auto drop=FrontierFirstAid::Open([&](int a,int b){return a+loot.pick(b-a+1);});
        REQUIRE(FrontierFirstAid::Add(stock[0],stock[1],stock[2],drop));
        initial=stock[0]+stock[1]+stock[2];
        spawn();
    }
    void firstAid(bool boss)
    {
        if(!alive() || life>.52f*k.hp || think>0) return;
        const int small=stock[0]>=stock[1]?0:1;
        const int slot=stock[2] && (life<=.29f*k.hp || !stock[small])?2:small;
        if(!stock[slot]) return;
        const float was=life;
        life=FrontierFirstAid::After(slot,was,k.hp);
        REQUIRE(life>was && life<=k.hp && --stock[slot]>=0);
        if(slot==2) ++m.large;else ++m.small;
        if(boss) ++m.bossKits;
        m.healed+=life-was;
        m.overflow+=std::max(0.f,k.hp*(slot==2?.8f:.5f)-(life-was));
        think=.55f; // user reaction policy, not a game cooldown
    }
    // A pressure-dependent aim error drives both modes. Within the live cone,
    // automatic fire uses correction. Pro fires along the simulated look ray.
    float bullet(float range,const Body& target,bool assist,bool boss)
    {
        constexpr double rad=.017453292519943295;
        const bool steer=fire.chance(.38f);
        const double err=(fire.unit()+fire.unit()-1.f)*(boss?13.:17.)*(1.12-.72*skill);
        const double yaw=assist && FrontierAim::InCone(std::cos(rad*err),steer)?0.:rad*err;
        if(assist && yaw!=0.) return -1.f; // wait for the next assisted lock
        ++m.shots;
        const double x=std::cos(yaw),y=std::sin(yaw);
        const float buff=FrontierBalance::WeaponDamage(k.role,active>0);
        const int pellets=k.role==Breacher?FrontierBalance::Pellets:1;
        float hit=0;
        for(int i=0;i<pellets;++i)
        {
            const double angle=(2*(i-1)+m.shots%2)*.5235987755982988;
            const double spread=i==0?0.:.049,axis=1./std::sqrt(1.+spread*spread);
            const double side=spread*std::cos(angle);
            const double t=target.Contact({-range*100.,0.,target.Height*.5},
                {axis*(x-side*y),axis*(y+side*x),axis*spread*std::sin(angle)},k.range*100.);
            if(t>=0.) hit+=k.hit*buff*(pellets>1?FrontierBalance::Payload(i):1.f)*
                FrontierBalance::Breach(k.role,active>0,t);
        }
        if(hit>0) ++m.hits;
        return hit;
    }
    float shoot(float range,const Body& target,bool assist,bool boss,bool combat)
    {
        float total=0,next=0;
        const bool held=combat && rush<=0 && rolling<=0 && aim<=0 && range<=k.range;
        FrontierWeaponClock::Advance(dt,k.capacity,k.rate*FrontierBalance::WeaponSpeed(k.role,active>0),
            k.reload,held,ammo,delay,loading,[&](){
                next=bullet(range,target,assist,boss);
                return next>=0;
            },[&](){total+=next;return true;});
        return total;
    }
};

struct Foe
{
    Post p{};
    RNG attacks;
    FFrontierDuel pool;
    FAttack move{};
    float range=0,wait=0;
    int phase=1,step=0,repeat=0,target=-1;
    bool winding=false;
    void reset()
    {
        range=8+7*attacks.unit();
        wait=.75f+float(p.id%5)*.24f;
        winding=false;step=repeat=0;
    }
    bool alive() const {return pool.bActive;}
};

// Short measured chunks of combat between authored objectives. Only target
// distance is modelled; there is no prediction of world navigation or cover.
struct Run
{
    const Mission& map;
    int size;
    uint32_t key;
    float skill;
    bool assist,kits,aid;
    Actor a[3];
    int tick=0;
    RNG route,jobs;
    float separation[3]{},drift[3]{};
    bool boss=false;

    Run(const Mission& m,int role,int n,uint32_t seed,float ability,int tier,bool automatic,
        bool supplies,bool support):map(m),size(n),key(seed),skill(ability),assist(automatic),
        kits(supplies),aid(support),route(seed^0xACF1B193u),jobs(seed^0xB430A487u)
    {
        for(int i=0;i<size;++i)
            a[i].start(loadouts[tier][i==0?role:i==1?Med:Tech],skill,key^(uint32_t(i)*0x2991BD89u));
    }
    bool covered(int owner,int recipient) const
    {
        const auto& p=a[owner];
        if(!p.alive() || p.active<=0 || !a[recipient].alive() || (owner!=recipient && !aid)) return false;
        const double distance=p.k.role==Med?drift[recipient]-float(p.anchor):drift[recipient]-drift[owner];
        // --legacy-medic replays the historical self-heal that required
        // standing inside the original 3.5 m zone. Do not silently give it
        // the larger radius when comparing the old rule to the suit pump.
        if (oldMedic && owner==recipient && p.k.role==Med) return std::abs(distance)<=350.;
        return FrontierBalance::InsideField(p.k.role,distance*distance,0.);
    }
    void hurt(int seat,float raw)
    {
        auto& p=a[seat];
        if(!p.alive() || p.rolling>0 || p.rush>0 || (map.id==1 && p.hidden())) return;
        const float incoming=raw*(1.f-.01f*p.k.armor);
        const float normal=FrontierBalance::Defence(p.k.role,p.active>0,false);
        const bool protectedByDrone=size==3 && seat!=2 && covered(2,seat);
        const float loss=std::min(p.life,incoming*FrontierBalance::Defence(p.k.role,p.active>0,protectedByDrone));
        if(protectedByDrone) a[2].m.prevented+=std::min(p.life,incoming*normal)-loss;
        p.life-=loss;
        p.m.hurt+=loss;
        if(!p.alive())
        {
            if(boss) ++p.m.boss;else ++p.m.field;
            p.active=0;
            if(size==3 && p.m.deaths()<3) p.respawn=2.f;
        }
    }
    int liveTarget(RNG& r) const
    {
        int members[3]{},n=0;
        for(int i=0;i<size;++i) if(a[i].alive() && !a[i].hidden()) members[n++]=i;
        return n?members[r.pick(n)]:-1;
    }
    void strike(Foe& f)
    {
        const auto& x=f.move;
        auto& rng=f.attacks;
        for(int i=0;i<size;++i)
        {
            auto& p=a[i];
            if(!p.alive() || p.rolling>0 || p.rush>0) continue;
            const bool targeted=f.target==i;
            if(!targeted && (x.Kind==Shot || std::abs(drift[i]-drift[f.target])>
                (x.Kind==Blast?100.f*x.Width:80.f*x.Reach))) continue;
            // Exposure model. A failed strafe may still be saved by an available
            // roll. Count distinct beats separately so kits can land in between.
            const float speed=p.k.speed*(p.k.role==1 && p.active>0?1.35f:1.f);
            const float crowd=x.Kind==Shot?.013f*std::min(8,x.Count-1):x.Kind==Blast?.04f:(x.Kind==Cut?.03f:0.f);
            const float error=.275f-.215f*skill+.035f*(5.f-speed)+crowd+.09f*(.92f-x.Delay)
                +(stressed?.18f:0.f);
            if(!rng.chance(std::clamp(error,.025f,.55f)*(targeted?1.f:.50f))) continue;
            if(p.ready<=0 && rng.chance((boss?1.f:.50f)*(.29f+.60f*skill)*(stressed?.5f:1.f)))
            {
                p.rolling=FFrontierMotion::DodgeSeconds;p.ready=FFrontierMotion::RecoverySeconds;
                separation[i]+=rng.chance(.5f)?500.f:-500.f;
                continue;
            }
            int impacts=1;
            if(x.Kind==Shot)
            {
                if(x.Width==0) impacts=x.Count;
                else if(x.Width<=5 && x.Count>1 && rng.chance(.25f)) ++impacts;
            }
            hurt(i,x.Power*impacts);
        }
    }
    void enemy(Foe& f,int& busy)
    {
        if(!f.alive()) return;
        const bool ship=map.id==1;
        const int id=f.p.id;
        constexpr float shipCooldown[]={2.95f,1.95f,2.1f,3.8f,2.f,2.1f,2.45f};
        f.wait-=dt;
        if(f.winding)
        {
            if(f.wait>0) return;
            strike(f);
            if(f.move.Kind==Bomb && !ship){f.pool.Hit(f.pool.HP+f.pool.Armor+1.f);f.winding=false;--busy;return;}
            if(++f.repeat<f.move.Count && f.move.Kind!=Shot && f.move.Kind!=Dash && f.move.Interval>0)
            {
                f.wait=f.move.Interval;
                return;
            }
            ++f.step;--busy;f.winding=false;
            f.wait=boss?(ship?1.16f-.19f*(f.phase-1):1.15f-.17f*f.phase):
                ship?shipCooldown[id-19]:1.55f+float(id%4)*.21f;
            if(boss) f.range=std::min(16.f,f.range+2.5f+6.f*f.attacks.unit());
            return;
        }
        const int target=liveTarget(f.attacks);
        if(target<0) return;
        const auto& types=Species[id].Attacks;
        if(boss)
        {
            const int next=PhaseFor((f.pool.HP+f.pool.Armor)/(f.pool.MaxHP+f.pool.MaxArmor));
            if(next!=f.phase){f.phase=next;f.step=0;f.wait=1.05f;}
            f.move=Finals[map.id-1].Actions[Technique(f.phase,f.step)];
            f.move.Power=FrontierBalance::BossDamage(map.id,f.move.Power);
            f.move.Delay=FrontierBalance::BossWindup(map.id,f.move.Delay,f.move.Reach);
            if(ship){f.move.Power*=1.f+.04f*(f.phase-1);f.move.Delay*=1.f-.09f*(f.phase-1);}
        }
        else if(ship)
        {
            constexpr float powers[]={13,10,4,22,4,5,5},reach[]={19,26,15,22,8.7f,15.8f,11.5f};
            f.move={Shot,reach[id-19],0,1,.68f+.11f*float(f.p.index%3),powers[id-19],0,0,0,0};
        }
        else
        {
            f.move=types[f.step%2];
            const auto& alt=types[(f.step+1)%2];
            if((f.p.high || f.range>f.move.Reach) && (alt.Kind==Shot || alt.Kind==Blast)) f.move=alt;
        }
        if(f.range>f.move.Reach)
            f.range-=dt*(boss?(ship?3.44f:3.3f):Levels[id][map.id-1].Speed);
        else if(f.wait<=0)
        {
            const int limit=ship?(f.p.sector<2?1:2):FrontierTactics::Limit(map.id);
            if(busy>=limit){f.wait=.22f;return;}
            f.wait=std::max(.36f,f.move.Delay);f.winding=true;++busy;
            f.target=target;f.repeat=0;
        }
    }
    void frame(bool engage,const Actor* operating=nullptr)
    {
        using FrontierAbility::Elapse;
        ++tick;
        bool injured=false;
        for(int i=0;i<size;++i)
        {
            auto& p=a[i];
            if(!p.alive() && p.respawn>0)
            {
                p.respawn=Elapse(p.respawn,dt);
                if(!p.respawn) p.spawn();
            }
            if(!p.alive()) continue;
            if(kits) p.firstAid(boss);
            if(p.life<p.k.hp*.80f) injured=true;
            if(engage){p.m.elapsed+=dt;if(boss) p.m.arena+=dt;}
            p.aim=Elapse(p.aim,dt);p.think=Elapse(p.think,dt);
            p.rolling=Elapse(p.rolling,dt);p.ready=Elapse(p.ready,dt);
            p.rush=Elapse(p.rush,dt);
            p.active=Elapse(p.active,dt);p.cooldown=Elapse(p.cooldown,dt);
            // Movement across the firing lane in cm. A roll can take a pilot
            // outside either field, even when the rest of the team stays close.
            const int phase=(tick+31*i)%160;
            const float spacing=(i==0?0.f:i==1?-155.f:155.f);
            const float strafe=(stressed?10.f:p.k.role==Med?3.6f:5.6f)*(std::abs(phase-80)-40);
            separation[i]*=.98f;
            drift[i]=spacing+strafe+separation[i];
        }
        for(int i=0;i<size;++i)
        {
            auto& p=a[i];
            if(!p.alive()) continue;
            const int r=p.k.role;
            if(engage && !p.active && !p.cooldown && !p.rolling &&
                (r!=Med || injured) && p.decide.chance(dt*(.55f+skill)))
            {
                p.active=p.k.duration;p.cooldown=p.k.cooldown;p.anchor=int(drift[i]);
                if(r==Breacher){p.ammo=p.k.capacity;p.loading=0;}
                if(r==Titan) p.rush=.41f;
            }
            if(r==Med && p.active>0)
            {
                for(int seat=0;seat<size;++seat)
                {
                    const bool pump=i==seat && !oldMedic;
                    if(!pump && !covered(i,seat)) continue;
                    auto& member=a[seat];
                    const float before=member.life;
                    const float pulse=std::min(p.active,dt);
                    member.life=pump?FrontierBalance::HealSelf(before,member.k.hp,pulse):
                        FrontierBalance::Heal(before,member.k.hp,pulse);
                    (i==seat?p.m.self:p.m.given)+=member.life-before;
                }
            }
            if(!engage && &p!=operating) p.shoot(0,{},assist,boss,false);
        }
    }
    void weapon(Actor& p,Foe& target)
    {
        const double scale=boss?1.:.46+.045*Species[target.p.id].Rank;
        Body body{{},130.*scale,380.*scale};
        if(map.id==1)
        {
            constexpr double radius[]={76,155,56,76,45,56,45},height[]={231,367,198,239,158,196,161};
            body={{},radius[target.p.id-19],height[target.p.id-19]};
        }
        const float range=p.k.role==Breacher?target.range:std::max(target.range,2.f);
        float damage=p.shoot(range,body,assist,boss,true);
        if(p.rush==.41f && range<=10.f)
            damage+=90.f*FrontierBase::Rush(p.k.talents,FrontierBase::FState{});
        const float before=target.pool.HP+target.pool.Armor;
        target.pool.Hit(damage);
        const float useful=before-(target.pool.HP+target.pool.Armor);
        p.m.useful+=useful;
        if(boss) p.m.bossDmg+=useful;
        if(!target.alive()) ++p.m.kills;
    }
    bool fight(const Post* group,int n)
    {
        Foe enemies[3];
        int busy=0;
        REQUIRE(n>0 && n<=3);
        for(int i=0;i<n;++i)
        {
            auto& e=enemies[i];e.p=group[i];
            e.attacks=RNG(key^(uint32_t(1+e.p.index)*0x1B873593u));
            e.reset();
            const auto& level=Levels[e.p.id][map.id-1];
            float life=level.Integrity-level.Armor,armor=level.Armor;
            if(boss){life=map.life;armor=map.armor;e.range=14;e.wait=map.id==1?.52f:.75f;}
            else if(map.id==1)
            {
                const int rank=Species[e.p.id].Rank;
                const auto guard=FrontierRangeRules::Guard(rank,rank);
                life=guard.Life;armor=guard.Armor;
            }
            const float scale=FrontierCoopStages::Scale(size,e.p.captain);
            e.pool.Reset(life*scale,armor*scale);e.pool.bActive=true;
            REQUIRE(life>0 && armor>=0);
        }
        int target=0;
        for(int i=0;i<size;++i) a[i].acquire();
        for(int ticks=0;;++ticks)
        {
            REQUIRE(ticks<50000);
            frame(true);
            auto& t=enemies[target];
            for(int i=0;i<size && t.alive();++i)
            {
                auto& p=a[(tick+i)%size];
                if(!p.alive()) continue;
                if(stressed && ((tick+int(key%120u)+31*p.k.role)%120)<36)
                {
                    // Changing lane or recovering aim costs the pilot 1.8 s
                    // every 6 s. Enemies retain their current attack.
                    p.shoot(0,{},assist,boss,false);
                    continue;
                }
                // Breacher closes into the 5 m bonus window. Other weapons
                // keep range. The whole patrol can react while the pilot moves.
                if(p.k.role==Breacher && t.range>4.5f)
                    for(int j=target;j<n;++j)
                        enemies[j].range=std::max(1.f,enemies[j].range-p.k.speed*dt);
                weapon(p,t);
            }
            for(int j=target;j<n;++j)
            {
                if(!enemies[j].alive() && enemies[j].winding)
                {
                    --busy;enemies[j].winding=false;
                }
                enemy(enemies[j],busy);
            }
            REQUIRE(busy>=0 && busy<=n);
            if(size==1 && !a[0].alive())
            {
                if(a[0].m.deaths()>=ResearchLimit) return false;
                a[0].spawn();
                for(int j=target;j<n;++j) enemies[j].reset();
                busy=0;
            }
            if(size==3 && std::all_of(a,a+size,[](const Actor& p){return p.m.deaths()==3;})) return false;
            if(!t.alive())
            {
                while(target<n && !enemies[target].alive()) ++target;
                if(target==n) return true;
                for(int i=0;i<size;++i) a[i].acquire();
            }
        }
    }
    void objective(Actor& p,size_t index)
    {
        if((map.id==2 || map.id==3) && !index)
        {
            // Device integrity, silhouette and ammunition consumption. Device
            // damage does not contribute to damage dealt to hostile actors.
            float life=map.id==2?390.f:840.f;
            const Body device{{},130.*.56,380.*.56};
            p.acquire();
            int steps=0;
            while(life>0)
            {
                REQUIRE(++steps<2000);
                frame(false,&p);
                life-=p.shoot(6.f,device,assist,false,true);
            }
        }
        ++p.m.jobs;
        const int hold=int(std::ceil(map.objectives[index]/dt));
        for(int i=0;i<hold;++i) frame(false);
    }
    bool run()
    {
        const auto& posts=size==1?map.solo:map.crew;
        size_t job=0;
        for(size_t begin=0;begin<posts.size();)
        {
            size_t end=begin+1;
            const size_t count=1+route.pick(3);
            while(end<posts.size() && end-begin<count && posts[end].sector==posts[begin].sector) ++end;
            if(!fight(&posts[begin],int(end-begin))) return false;
            begin=end;
            for(int i=0;i<32;++i) frame(false);
            while(job<map.objectives.size() && (job+1)*posts.size()<=end*map.objectives.size())
            {
                const int actor=jobs.pick(size);
                while(std::none_of(a,a+size,[](const Actor& p){return p.alive();})) frame(false);
                for(int i=0;i<size;++i)
                {
                    auto& p=a[(actor+i)%size];
                    if(p.alive()){objective(p,job++);break;}
                }
            }
        }
        REQUIRE(job==map.objectives.size());
        boss=true;
        const Post leader{Finals[map.id-1].Boss,99,999,0,false};
        return fight(&leader,1);
    }
    void emit(int sample,int tier,int mode,bool won) const
    {
        float totalBoss=0;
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
};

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
                Run r(map,role,mode>=2?3:1,key,skill,tier,assist,mode!=0,mode==3);
                const bool won=r.run();
                r.emit(sample,tier,mode,won);
            }
        }
    }
}
