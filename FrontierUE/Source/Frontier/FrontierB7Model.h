#pragma once
// Reused by the native B7 harness and the UE pressure automation test.
// This stochastic model uses the deployed timing and damage rules. It does
// not trace projectiles through world geometry or navigate the map.
#include "FrontierAbility.h"
#include "FrontierAim.h"
#include "FrontierBalance.h"
#include "FrontierBaseRules.h"
#include "FrontierCoopStages.h"
#include "FrontierDuel.h"
#include "FrontierDisengage.h"
#include "FrontierFirstAid.h"
#include "FrontierMotion.h"
#include "FrontierTactics.h"
#include "FrontierTraining.h"
#include "FrontierWeaponClock.h"

#include <algorithm>
#include "FrontierCampaignPressure.h"
#include <cstdint>
#include <vector>

namespace FrontierB7
{
using namespace FrontierEncounters;

constexpr float dt=.05f;
constexpr int Roles=FrontierStash::RoleCount;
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
    FrontierCampaignPressure::FPressure pressure;
    float hp=0,armor=0,hit=0,rate=0,reload=0,range=0,speed=0,duration=0,cooldown=0;
};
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
struct Metrics
{
    int field=0,boss=0,shots=0,hits=0,small=0,large=0,bossKits=0,kills=0,jobs=0;
    float elapsed=0,arena=0,useful=0,healed=0,overflow=0,self=0,given=0,prevented=0,hurt=0;
    // Keep the sum of thousands of small post-armour deltas precise on large pools.
    double bossDmg=0;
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
    bool valid=true;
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
        valid=FrontierFirstAid::Add(stock[0],stock[1],stock[2],drop);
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
        --stock[slot];
        valid &= life>was && life<=k.hp && stock[slot]>=0;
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
    float range=0,wait=0,lowest=-1.f;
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
    bool assist,kits,aid,stressed,oldMedic;
    Actor a[3];
    int tick=0;
    RNG route,jobs;
    float separation[3]{},drift[3]{};
    bool boss=false;

    Run(const Mission& m,int role,int n,uint32_t seed,float ability,const Kit (&builds)[Roles],bool automatic,
        bool supplies,bool support,bool exposed=false,bool legacy=false):
        map(m),size(n),key(seed),skill(ability),assist(automatic),kits(supplies),aid(support),
        stressed(exposed),oldMedic(legacy),route(seed^0xACF1B193u),jobs(seed^0xB430A487u)
    {
        for(int i=0;i<size;++i)
            a[i].start(builds[i==0?role:i==1?Med:Tech],skill,key^(uint32_t(i)*0x2991BD89u));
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
            if(x.Kind==Shot && !(boss && FrontierMilestone::IsMap(map.id)))
            {
                if(x.Width==0) impacts=x.Count;
                else if(x.Width<=5 && x.Count>1 && rng.chance(.25f)) ++impacts;
            }
            hurt(i,(size==1?p.k.pressure.Impact(x.Power):x.Power)*impacts);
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
            if(size==1) f.wait*=a[0].k.pressure.Recovery;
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
        const double scale=boss?FrontierBalance::BossScale(map.id):.46+.045*Species[target.p.id].Rank;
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
        if(boss) damage*=FrontierBalance::BossPenetration(map.id,p.k.talents);
        const float before=target.pool.HP+target.pool.Armor;
        target.pool.Hit(damage);
        const float after=target.pool.HP+target.pool.Armor;
        const float useful=float(FrontierDisengage::Credit(before,after,target.lowest));
        if(useful>0) target.lowest=after;
        p.m.useful+=useful;
        if(boss) p.m.bossDmg+=useful;
        if(!target.alive()) ++p.m.kills;
    }
    bool fight(const Post* group,int n)
    {
        Foe enemies[3];
        int busy=0;
        if(n<=0 || n>3) return false;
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
            if(!(life>0 && armor>=0)) return false;
        }
        int target=0;
        for(int i=0;i<size;++i) a[i].acquire();
        for(int ticks=0;;++ticks)
        {
            if(ticks>=ResearchLimit*10000) return false;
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
            if(busy<0 || busy>n) return false;
            // Solo and squad attempts obey the same wipe rule as the live
            // encounter. Keep dead guards and the earned damage floor.
            if(std::none_of(a,a+size,[](const Actor& member){return member.alive();}))
            {
                for(int j=target;j<n;++j)
                {
                    auto& e=enemies[j];
                    if(!e.alive() || (!e.winding && e.pool.HP==e.pool.MaxHP && e.pool.Armor==e.pool.MaxArmor)) continue;
                    e.pool.HP=e.pool.MaxHP;
                    e.pool.Armor=e.pool.MaxArmor;
                    e.phase=1;
                    e.reset();
                }
                busy=0;
            }
            if(size==1 && !a[0].alive())
            {
                if(a[0].m.deaths()>=ResearchLimit) return false;
                const float remaining=boss && FrontierMilestone::IsMap(map.id)?a[0].cooldown:0.f;
                a[0].spawn();
                a[0].cooldown=remaining;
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
    bool objective(Actor& p,size_t index)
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
                if(++steps>=2000) return false;
                frame(false,&p);
                life-=p.shoot(6.f,device,assist,false,true);
            }
        }
        ++p.m.jobs;
        const int hold=int(std::ceil(map.objectives[index]/dt));
        for(int i=0;i<hold;++i) frame(false);
        return true;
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
                    if(p.alive()){if(!objective(p,job++)) return false;break;}
                }
            }
        }
        if(job!=map.objectives.size()) return false;
        boss=true;
        const Post leader{Finals[map.id-1].Boss,99,999,0,false};
        if(!fight(&leader,1)) return false;
        return std::all_of(a,a+size,[](const Actor& participant){return participant.valid;});
    }
};
}
