// Paired campaign Monte Carlo, C++17. Driven by Survival.cjs with the actual
// campaign catalogue and level posts. No editor process, network or player saves.
// This is an encounter model, not an engine replay. Exposures and input errors
// are assumptions. See Docs/Przezywalnosc.md for how to interpret the output.
#include "../Source/Frontier/FrontierBalance.h"
#include "../Source/Frontier/FrontierArsenal.h"
#include "../Source/Frontier/FrontierFlight.h"
#include "../Source/Frontier/FrontierDuel.h"
#include "../Source/Frontier/FrontierEncounterRules.h"
#include "../Source/Frontier/FrontierRangeRules.h"
#include "../Source/Frontier/FrontierBaseRules.h"
#include "../Source/Frontier/FrontierTraining.h"
#include "../Source/Frontier/FrontierLoadoutRules.h"
#include "../Source/Frontier/FrontierCargo.h"
#include "../Source/Frontier/FrontierMotion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>

using namespace FrontierEncounters;
#define CHECK(X) do { if(!(X)){std::cerr<<"Survival line "<<__LINE__<<" failed "<<#X<<'\n';std::exit(1);} } while(0)
constexpr int Roles=FrontierStash::RoleCount, Stages=16;
constexpr float Dt=.05f;
struct Random
{
    uint32_t state;
    uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    int pick(int n){return int((uint64_t(next())*n)>>32);}
    float unit(){return float(next()>>8)/16777216.f;}
    bool chance(float p){return unit()<p;}
};
struct Map
{
    int id,killXP,bossXP,xp,side,credits,weight=0;
    float life,armor;
    std::vector<std::vector<int>> groups;
};
struct Weapon
{
    int category,slot,level,capacity;
    float damage,rate,accuracy,range,reload;
};
struct Kit
{
    int gun,capacity;
    float Hit,Rate,HP,Armor,Speed,Duration,Cooldown,reload,range;
    float healing=.03f;
    int pieces=0;
    float dps() const { return FrontierBalance::Sustained(Hit,Rate,capacity,reload); }
};
struct Item
{
    bool bPending=true;
    int ArmorType=-1,weapon=-1,grade=0,weight=0;
};
Map maps[Stages];
Kit base[2][Roles];
std::vector<Weapon> catalog;
int legacyChestRate, importedCount;
// Optional sensitivity analysis. These values never affect a standard replay.
struct Trial { float healing=0,techHP=0,techArmor=0; } trial;
// In this experiment both sides use the same live class, gear and loot rules.
// The only intervention is the boss response window and resulting attack power.
bool compareBoss=false;
void read()
{
    int count=0;
    CHECK(std::cin>>count>>legacyChestRate);
    CHECK(count>0 && count<=240 && legacyChestRate==80);
    catalog.resize(count);
    for(auto& d:catalog) CHECK(std::cin>>d.category>>d.slot>>d.level>>d.capacity>>d.damage>>d.rate>>d.accuracy>>d.range>>d.reload);
    importedCount=count;
    int breacherGun=-1;
    for (const auto& model:FrontierArsenal::Designs)
    {
        if(!model.IsNew || !FrontierStash::PlayableKind(model.Kind)) continue;
        if(&model==FrontierArsenal::Find("Breach")) breacherGun=int(catalog.size());
        const auto& d=model.Stats;
        catalog.push_back({model.Kind,0,1,d.Capacity,d.Damage,d.Rate,d.Accuracy,d.Range,d.Reload});
    }
    CHECK(breacherGun>=0 && std::count_if(catalog.begin(),catalog.end(),
        [](const Weapon& d){return d.category==3;})==7);
    for(int variant=0;variant<2;++variant) for(int i=0;i<Roles;++i)
    {
        auto& k=base[variant][i];
        CHECK(std::cin>>k.gun>>k.Hit>>k.Rate>>k.HP>>k.Armor>>k.Speed>>k.Duration>>k.Cooldown);
        if(i==5){CHECK(k.gun==-1);k.gun=breacherGun;}
        const auto& d=catalog.at(k.gun);
        CHECK(variant?FrontierStash::Fits(i,d.category):FrontierStash::LegacyFits(i,d.category));
        k.capacity=d.capacity;k.reload=d.reload;k.range=d.range;
        CHECK(k.Hit>0 && k.Rate>0 && k.capacity>0 && k.HP>0);
    }
    for(int id=1;id<=Stages;++id)
    {
        auto& m=maps[id-1];
        int n;
        CHECK(std::cin>>m.id>>m.life>>m.armor>>m.killXP>>m.bossXP>>m.xp>>m.side>>m.credits>>n);
        CHECK(m.id==id && m.life+m.armor==Levels[Finals[id-1].Boss][id-1].Integrity);
        m.groups.resize(Finals[id-1].Sectors-1);
        FPopulation pop(id);
        if(id==1)
        {
            CHECK(n==0);
            for(auto p:FrontierRangeRules::Posts)
                if(p.Sector<4) m.groups.at(p.Sector).push_back(p.Id);
        }
        else
        {
            int canyon=0;
            for(int i=0;i<n;++i)
            {
                int s,above;CHECK(std::cin>>s>>above);
                m.groups.at(s).push_back(above);
            }
            int section=0;
            for(auto& wave:m.groups)
            {
                int index=0;
                for(auto& type:wave)
                {
                    const int desired=id==2?Canyon[std::min(canyon++,27)][0]:Preferred(id,section+1,index,int(wave.size()));
                    type=pop.Select(desired,id>=12 && type>0);
                    ++index;
                }
                ++section;
            }
        }
        for(const auto& wave:m.groups) for(int type:wave)
        {
            CHECK(type>=0 && type<26 && Species[type].Rank<3);
            m.weight+=Species[type].XP;
        }
    }
}

struct Row
{
    int field=0,boss=0,chest=0,armor=0,guns=0,mods=0,fit=0,grade=-1,fired=0,hits=0,kills=0;
    double bossTime=0;
    int mats[6]={};
};
struct Career
{
    int role=0,level=1,xp=0,build=0;
    FrontierBase::FState colony;
    int shelf[6]={};
    bool armorNext=false;
    std::vector<Item> bag;
    bool tuned=false;
    void start(int id,bool updated)
    {
        role=id;tuned=updated;
        for(int i=0;i<Roles;++i) if(tuned || role==5 || i<5)
            bag.push_back({false,-1,base[tuned][i].gun});
    }
    bool fits(int category,int weight=-1) const
    {
        return tuned ? FrontierStash::Fits(role,category,weight) : FrontierStash::LegacyFits(role,category,weight);
    }

    // Only naturally earned talents and compatible, delivered items. No crafting,
    // respec, sidearms, lab buffs, transferred profiles or bought supplies.
    Kit equipment() const
    {
        Kit k=base[tuned][role];
        if(tuned)
        {
            k.Hit=FrontierBalance::StarterHit(role,k.Hit);
            if(role==2) k.healing=FrontierBalance::MedicHealPerSecond;
            if(role==3) k.HP=FrontierBalance::TechnicianHP;
        }
        else
        {
            // Version 7 used Atlas for the Technician and allowed Titan to
            // borrow it. Reproduce the previously measured starter damage.
            // The sixth slot is a counterfactual using the same Breach in both variants.
            constexpr float multiplier[]={3.10f,1.f,.91f,1.065f,1.52f,1.f};
            static_assert(sizeof(multiplier)/sizeof(multiplier[0])==Roles);
            k.Hit*=multiplier[role];
            if(role==3) k.HP=125.f;
        }
        if(tuned && trial.healing>0)
        {
            if(role==2) k.healing=trial.healing;
            if(role==3){k.HP=trial.techHP;k.Armor=trial.techArmor;}
        }
        FrontierBase::Apply(k,role,build,colony);
        int armor[6]={-1,-1,-1,-1,-1,-1},mods[16]={};
        const auto& starter=catalog[k.gun];
        const auto cadence=[](const Weapon& d){return std::clamp(std::sqrt(d.rate/6.f),.55f,1.35f);};
        const auto power=[](const Weapon& d){return std::clamp(1.f+(d.damage*d.rate-132.f)/760.f,.9f,1.14f);};
        Kit best=k;
        for(const auto& item:bag)
        {
            if(item.bPending) continue;
            if(item.ArmorType>=0)
            {
                if(fits(-1,item.weight))
                {
                    int& slot=armor[item.ArmorType]; slot=std::max(slot,item.grade);
                }
                continue;
            }
            const auto& d=catalog[item.weapon];
            if(!fits(d.category)) continue;
            if(d.category==FrontierStash::Module)
            {
                CHECK(d.slot>0 && d.slot<16);
                mods[d.slot]=std::max(mods[d.slot],5+item.grade);
                continue;
            }
            Kit next=k;
            const float speed=cadence(d)/cadence(starter);
            next.Rate*=speed;
            next.Hit*=(power(d)/power(starter))/speed*(!tuned && d.category==7?1.1f:1.f)*(1.f+.08f*item.grade);
            next.gun=item.weapon;
            next.range=d.range;next.reload=d.reload;next.capacity=d.capacity;
            if(next.dps()>best.dps()) best=next;
        }
        float incoming=1,interval=1,health=1,accuracy=catalog[best.gun].accuracy;
        const int mass=FrontierStash::ArmorWeights[role]==1?-1:FrontierStash::ArmorWeights[role]==2?1:0;
        int sets[6]={};
        for(int grade:armor) if(grade>=0)
        {
            ++sets[grade];incoming-=.01f*(1.f+.5f*(mass+grade));interval+=.01f*mass;
        }
        for(int n:sets)
        {
            best.pieces=std::max(n,best.pieces);
            if(tuned)
            {
                const auto bonus=FrontierStash::SetBonus(role,n);
                health+=bonus.Health;incoming*=bonus.Incoming;
                best.Hit*=bonus.Damage;best.Cooldown*=bonus.Cooldown;
                continue;
            }
            if(n>=2) health+=.05f;
            if(n>=4) incoming*=.95f;
            if(n>=6) best.Hit*=1.1f;
        }
        best.HP*=health;best.Armor=100.f-(100.f-best.Armor)*incoming;best.reload*=interval;
        best.reload*=FrontierBase::ReloadScale(role,build,colony);
        const float initial=best.range;
        for(int slot=1;slot<16;++slot)
        {
            const float scale=.01f*mods[slot];
            switch(slot)
            {
            case 2:best.range*=1+scale;break;
            case 3:best.capacity+=int(std::ceil(best.capacity*scale*2));break;
            case 4:case 8:best.reload*=1-scale;break;
            case 5:case 9:best.Hit*=1+scale;break;
            case 10:best.Rate*=1+scale;break;
            default:accuracy+=(100-accuracy)*scale*2;best.range*=1+.5f*scale;break;
            }
        }
        best.Hit*=1.f+.35f*(best.range/initial-1.f)+.005f*(accuracy-catalog[best.gun].accuracy);
        CHECK(best.HP>0 && best.Armor>=0 && best.Armor<100 && best.dps()>0);
        return best;
    }

    void payout(const Map& m,bool side,const std::vector<int>& defeated,Random& rng,Row& r)
    {
        int threat=8,earned=0;
        const auto salvage=[&](){
            int roll=rng.pick(10000);
            ++r.mats[roll<5400?0:roll<7900?1:roll<8900?2:roll<9600?3:roll<9890?4:5];
        };
        salvage();
        for(int id: defeated)
        {
            const auto& a=Species[id];threat+=a.Threat;earned+=a.XP;
            if(m.id==1 || rng.pick(100)<a.Material) salvage();
        }
        const int budget=m.weight+(m.id==1?Species[20].XP:0)+(m.id==2 && side?Species[5].XP+Species[25].XP:0);
        CHECK(earned==budget);
        if(m.id%5==0) ++r.mats[5];
        for(int i=0;i<6;++i) colony.Stock[i]+=r.mats[i];
        colony.Credits+=m.credits;
        xp+=m.xp+m.bossXP+XP(m.killXP-m.bossXP,budget,earned)+(side?m.side:0);
        while(level<100)
        {
            int cost=int(std::nearbyint(100.*std::pow(1.08,level-1)));
            if(xp<cost) break;
            xp-=cost;++level;
        }
        constexpr int order[]={0,3,0,3,1,4,1,4,2,5,2,5};
        for(int slot:order)
            if(FrontierTraining::Rank(build,slot)<2 && FrontierTraining::CanLearn(level,build,slot))
                build+=1<<(2*slot);
        CHECK(FrontierTraining::Valid(level,build));
        const int chestRate=tuned ? FrontierStash::ChestPercent : legacyChestRate;
        // Keep the paired RNG stream aligned with version 7. A modern clear
        // always grants a chest, independent of this comparator-only draw.
        const int alignmentRoll=rng.pick(100);
        if((r.chest=chestRate==100 || alignmentRoll<chestRate)!=0)
        {
            colony.Credits+=100+rng.pick(901);
            if(rng.pick(100)<5) rng.pick(5);
            // This archived, paired A/B benchmark reproduces the old Unity
            // loot gates in *both* arms. Never use it to predict v6 loot.
            const int roll=rng.pick(10000);
            r.grade=1;
            if (m.id>=4)
            {
                if (roll < 2500-FrontierStash::Bonus(1500,threat)) r.grade=0;
                else
                {
                    constexpr int first[]={4,1,7,10,13,18};
                    constexpr int weight[]={0,0,1300,500,170,30};
                    constexpr int more[]={0,0,1000,700,330,90};
                    int top=10000;
                    for (int g=5;g>=2;--g)
                    {
                        if (m.id<first[g] || level<FrontierStash::Levels[g]) continue;
                        top-=weight[g]+FrontierStash::Bonus(more[g],threat);
                        if (roll>=top) { r.grade=g; break; }
                    }
                }
            }
            const int bonus=FrontierStash::Bonus(15,threat);
            if(rng.pick(100)<40+bonus)
            {
                const int type=rng.pick(6);
                const int weight=tuned && FrontierStash::Focused(rng.pick(100)) ? FrontierStash::ArmorWeights[role] : rng.pick(3);
                bag.push_back({true,type,-1,r.grade,weight});++r.armor;
                r.fit+=int(fits(-1,weight));
            }
            auto draw=[&](bool module,int chance){
                if(rng.pick(100)>=chance) return;
                const bool focused=tuned && !module && FrontierStash::Focused(rng.pick(100));
                std::vector<int> pool;
                for(int i=0;i<int(catalog.size());++i)
                {
                    const auto& d=catalog[i];
                    // The published five-class baseline predates native designs and shotguns.
                    if(!tuned && role<5 && (i>=importedCount || d.category==3)) continue;
                    if(d.level<=level && (d.category==FrontierStash::Module)==module &&
                        (!focused || fits(d.category))) pool.push_back(i);
                }
                if(focused) CHECK(!pool.empty()); // Every specialty has a level 1 starter.
                if(pool.empty()) return;
                int pick=pool[rng.pick(int(pool.size()))];
                bag.push_back({true,-1,pick,r.grade});
                if(module) ++r.mods; else ++r.guns;
                r.fit+=int(fits(catalog[pick].category));
            };
            draw(false,30+bonus);
            if(m.id>=2) draw(true,8+(bonus*7+7)/15);
        }
        // Simulate waiting in the hangar between missions. No game clock or
        // reward mutation beyond the actual HQ and warehouse transactions.
        long long clockUtc=1800000000;
        for(int site=0;site<=1;++site)
        {
            if(colony.Levels[site] || !FrontierBase::Build(colony,site,0,clockUtc)) continue;
            clockUtc=colony.DueUtc;
            CHECK(FrontierBase::Complete(colony,clockUtc));
        }
        FrontierCargo::Settle(bag,int(bag.size()),shelf,colony.Stock,armorNext,FrontierBase::Capacity(colony.Levels[1]),[](int){});
    }
};

struct Pilot
{
    Kit k;
    int role,ammo=0;
    float skill,life=0,reload=0,delay=0,power=0,cooldown=0,rolling=0,ready=0,aim=0;
    Random rng;
    Row& row;
    bool tuned;

    Pilot(Kit kit,int id,float ability,uint32_t seed,Row& data,bool updated)
        : k(kit),role(id),skill(ability),rng{seed},row(data),tuned(updated) { spawn(); }
    void spawn()
    {
        life=k.HP;ammo=k.capacity;reload=delay=power=cooldown=rolling=ready=0;
        acquire();
    }
    void acquire(){aim=.12f+.25f*(1.f-skill)+.28f*rng.unit();}
    bool hidden() const {return role==0 && power>0;}
    void hurt(float raw)
    {
        if(rolling>0 || life<=0) return;
        const float resistance=FrontierBalance::Defence(role,power>0,false);
        life-=raw*(1.f-.01f*k.Armor)*resistance;
    }
    void dodge()
    {
        if(ready<=0 && rng.chance(.42f+.5f*skill))
        {
            rolling=FFrontierMotion::DodgeSeconds;
            ready=FFrontierMotion::RecoverySeconds;
        }
    }
    void approach(float& metres) const
    {
        if(role==5 && metres>4.5f) metres=std::max(4.5f,metres-k.Speed*Dt);
    }
    float shotgunHit(float metres,double scale) const
    {
        // Model a centred pattern against the same finite cylinder as field combat.
        // Scale approximates the ship patrols. There is no cover in this simulation.
        float fraction=0.f;
        for(int i=0;i<FrontierBalance::Pellets;++i)
        {
            const double angle=(2*(i-1)+row.fired%2)*.5235987755982988;
            const double spread=i==0?0.:.049,axis=1./std::sqrt(1.+spread*spread);
            const double t=FrontierFlight::BossHit(-metres*100./scale,0.,190.,axis,
                axis*spread*std::cos(angle),axis*spread*std::sin(angle),k.range*100./scale);
            if(t>=0.) fraction+=FrontierBalance::Payload(i)*FrontierBalance::Breach(role,power>0,t*scale);
        }
        return k.Hit*fraction;
    }
    float tick(bool boss,bool fighting=true,float metres=0.f,double scale=1.)
    {
        ready-=Dt;rolling-=Dt;power-=Dt;cooldown-=Dt;aim-=Dt;
        if(fighting && cooldown<=0 && rolling<=0 && (role!=2 || life<k.HP*.8f) && rng.chance(Dt*(.55f+skill)))
        {
            power=k.Duration;cooldown=k.Cooldown;
            if(role==5){ammo=k.capacity;reload=0.f;}
        }
        // Time actually inside the medic's 3.5 m zone during strafing.
        if(role==2 && power>0 && rng.chance(.13f+.21f*skill)) life=std::min(k.HP,life+k.HP*k.healing*Dt);
        if(reload>0)
        {
            reload-=Dt;
            if(reload<=0) ammo=k.capacity;
            delay=0;return 0;
        }
        delay-=Dt;
        if(aim>0 || rolling>0 || !fighting || (role==5 && metres>k.range)){delay=std::max(0.f,delay);return 0;}
        float hit=0;
        while(delay<=0 && ammo>0)
        {
            delay+=1.f/(k.Rate*FrontierBalance::WeaponSpeed(role,power>0));
            ++row.fired;
            if(rng.chance((boss?.68f:.49f)+.27f*skill))
            {
                hit+=role==5 ? shotgunHit(metres,scale) : k.Hit*FrontierBalance::WeaponDamage(role,tuned && power>0);
                ++row.hits;
            }
            if(--ammo==0) reload=k.reload;
            if(rng.chance(.18f/k.Rate)) aim=.1f+rng.unit()*.4f;
        }
        return hit;
    }
    // A telegraph is harder to evade for slower pilots, a wide AoE, overlapping
    // patterns and short warnings. A successful dodge also stops the player's gun.
    void strike(FAttack a,bool boss,bool ship)
    {
        if(hidden() || rolling>0) return;
        const float speed=k.Speed*(role==1 && power>0?1.35f:1.f);
        const float crowd=a.Kind==Shot?.013f*std::min(8,a.Count-1):a.Kind==Blast?.04f:(a.Kind==Cut?.03f:0.f);
        const float error=.19f-.17f*skill+.035f*(5.f-speed)+crowd+.09f*(.92f-a.Delay);
        if(!rng.chance(std::clamp(error,.015f,.48f))) return;
        if(boss || rng.chance(.46f)) dodge();
        if(ship && !boss) {hurt(a.Power);return;}
        int impacts=1;
        if(a.Kind==Shot)
        {
            // Identical directions in a zero-spread volley share an impact line.
            if(a.Width==0) impacts=a.Count;
            else if(a.Width<=5 && a.Count>1 && rng.chance(.25f)) ++impacts;
        }
        else if(a.Kind!=Dash)
            for(int n=1;n<a.Count;++n) impacts+=int(rng.chance(.5f-.32f*skill));
        hurt(a.Power*impacts);
    }
};
struct Contact
{
    int id,step=0;
    float health,range,wait;
    bool winding=false;
    FAttack attack{};
    Contact(int type,int idMap,Random& rng)
        :id(type),health(Levels[type][idMap-1].Integrity),range(8+7*rng.unit()),wait(.75f+float(type%5)*.24f){}
    void tick(Pilot& p,int idMap)
    {
        if(health<=0) return;
        wait-=Dt;
        if(winding)
        {
            if(wait>0) return;
            p.strike(attack,false,idMap==1);
            if(attack.Kind==Bomb && idMap!=1) health=0;
            winding=false;++step;
            wait=idMap==1?(id==19?2.95f:id==22?3.8f:id==23?2.f:id==25?2.45f:2.1f):
                1.55f+float(id%4)*.21f+(attack.Kind==Shot?0:(attack.Count-1)*attack.Interval);
            return;
        }
        if(p.hidden()) return;
        const auto& unit=Species[id];
        attack=unit.Attacks[step%2];
        const auto& other=unit.Attacks[(step+1)%2];
        if(idMap==1)
        {
            constexpr float powers[]={13,10,4,22,4,5,5};
            attack={Shot,unit.Attacks[0].Reach,0,1,.68f+.11f*float(id%3),powers[id-19],0,0,0,0};
        }
        else if(range>attack.Reach && (other.Kind==Shot || other.Kind==Blast)) attack=other;
        if(range>attack.Reach) range-=Levels[id][idMap-1].Speed*Dt;
        else if(wait<=0){wait=std::max(.36f,attack.Delay);winding=true;}
    }
};
void patrol(const Map& m,Pilot& p,const std::vector<int>& ids,std::vector<int>& defeated)
{
    // One to three patrol members in sight of a player in a corridor. No
    // extra healing between groups. Defeated enemies do not respawn on death.
    for(size_t begin=0;begin<ids.size();)
    {
        std::vector<Contact> visible;
        const size_t end=std::min(ids.size(),begin+1+p.rng.pick(3));
        for(;begin<end;++begin) visible.emplace_back(ids[begin],m.id,p.rng);
        p.acquire();
        int elapsed=0;
        while(!visible.empty())
        {
            CHECK(++elapsed<20000);
            auto& target=visible.front();
            for(auto& c:visible) p.approach(c.range);
            target.health-=p.tick(false,true,target.range,.46+.045*Species[target.id].Rank);
            for(auto& c:visible)
            {
                if(p.life<=0) break;
                c.tick(p,m.id);
            }
            if(target.health<=0) p.acquire();
            visible.erase(std::remove_if(visible.begin(),visible.end(),[&](const Contact& c){
                if(c.health>0) return false;
                defeated.push_back(c.id);return true;
            }),visible.end());
            if(p.life<=0)
            {
                ++p.row.field;p.spawn();
                for(auto& c:visible){c.range=12;c.winding=false;c.wait=1;c.step=0;}
            }
        }
        for(int i=0;i<32;++i) p.tick(false,false);
    }
}

bool arena(const Map& m,Pilot& p,bool tuned,bool newBalance)
{
    float life=m.life,armor=m.armor;
    if(tuned) FrontierBalance::SoloBoss(m.id,life,armor);
    else
    {
        const float pool=life+armor,budget=12700.f+1540.f*(m.id-1);
        if(pool>budget)
        {
            life=static_cast<float>(static_cast<int>(budget*(life/pool)+.5f));
            armor=budget-life;
        }
    }
    FFrontierDuel d;d.Reset(life,armor);d.bActive=true;
    int phase=1,index=0,frames=0;
    float wait=.75f,range=14,heading=0,hold=0,px=0,pz=585;
    bool winding=false;
    FAttack attack{};
    p.acquire();
    while(d.bActive)
    {
        CHECK(++frames<500000);
        p.row.bossTime+=Dt;
        if(m.id==16) range=std::hypot(px-d.X,pz-d.Z);
        else p.approach(range);
        d.Hit(p.tick(true,true,range));
        if(!d.bActive) break;
        if(m.id==16)
        {
            // Actual Commandant attacks, evasion, projectiles and collision tests.
            // Movement policy circles the centre of the yard, sometimes pausing
            // to reacquire the target. No perfect knowledge of future attacks.
            if(hold<=0 && p.rng.chance(Dt*(.4f-.25f*p.skill))) hold=.35f+1.15f*p.rng.unit();
            hold-=Dt;
            if(p.role==5)
            {
                // Close on the moving boss, then follow a 4.5 m orbit within the
                // same speed budget. Reacquiring aim pauses both axes of motion.
                if(hold<=0 || p.rolling>0)
                {
                    if(range<5.f) heading+=p.k.Speed*Dt/4.5f;
                    const float dx=d.X+4.5f*std::sin(heading)-px,dz=d.Z+4.5f*std::cos(heading)-pz;
                    const float step=std::min(1.f,p.k.Speed*Dt/std::max(.01f,std::hypot(dx,dz)));
                    px+=dx*step;pz+=dz*step;
                }
            }
            else
            {
                if(hold<=0 || p.rolling>0) heading+=p.k.Speed*Dt/10.f;
                px=10*std::sin(heading);pz=575.f+10*std::cos(heading);
            }
            if(d.Move!=FFrontierDuel::Idle && d.Remaining>0 && d.Remaining<=Dt*1.1f) p.dodge();
            d.bCloaked=p.hidden();
            d.Step(Dt,px,pz);
            p.hurt(!tuned?d.DamageDue:newBalance?FrontierBalance::BossDamage(m.id,d.DamageDue):d.DamageDue*.6f);
        }
        else
        {
            wait-=Dt;
            if(winding)
            {
                if(wait<=0)
                {
                    p.strike(attack,true,m.id==1);
                    wait=m.id==1?1.16f-.19f*(phase-1):1.15f-.17f*phase;
                    if(attack.Kind!=Dash && attack.Kind!=Shot) wait+=attack.Interval*(attack.Count-1);
                    winding=false;++index;
                    range=std::min(p.k.range,range+2.5f+6.f*p.rng.unit());
                }
            }
            else
            {
                const int next=PhaseFor((d.HP+d.Armor)/(life+armor));
                if(next!=phase){phase=next;index=0;wait=1.05f;}
                if(!p.hidden())
                {
                    attack=Finals[m.id-1].Actions[Technique(phase,index)];
                    if(newBalance)
                    {
                        attack.Power=FrontierBalance::BossDamage(m.id,attack.Power);
                        attack.Delay=FrontierBalance::BossWindup(m.id,attack.Delay,attack.Reach);
                    }
                    else if(tuned && m.id>=13 && m.id<=15)
                    {
                        attack.Delay+=.1f;attack.Power*=.95f;
                    }
                    if(range>attack.Reach) range-=Dt*(m.id==1?3.44f:3.3f);
                    else if(wait<=0)
                    {
                        if(m.id==1){attack.Power*=1.f+.04f*(phase-1);attack.Delay*=1.f-.09f*(phase-1);}
                        wait=std::max(.36f,attack.Delay);winding=true;
                    }
                }
            }
        }
        if(p.life<=0)
        {
            ++p.row.boss;
            if(p.row.boss>=12) return false;
            p.spawn();wait=.75f;range=14;heading=hold=0;px=0;pz=585;winding=false;phase=1;index=0;
            const float savedLife=d.HP,savedArmor=d.Armor;
            d.Reset(life,armor);d.bActive=true;
            d.HP=savedLife;d.Armor=savedArmor;
        }
    }
    CHECK(d.HP==0 && d.Armor==0);return true;
}
void run(int sample,int role,bool newBalance,float skill,uint32_t seed)
{
    const bool tuned=compareBoss||newBalance;
    Career career;career.start(role,tuned);
    for(const auto& m:maps)
    {
        // Independent streams keep level rewards and encounters paired, even
        // when a balance change alters the number of bullets fired.
        const uint32_t key=seed^uint32_t(m.id*45139);
        Random loot{key^0x79E20A49u^(uint32_t(role)*0x9E3779B9u)},route{key^0xDFE521BAu};
        const bool side=route.chance(.35f+.45f*skill);
        Row row;
        const auto kit=career.equipment();
        Pilot p(kit,role,skill,key^0x3D792EE1u,row,tuned);
        std::vector<int> defeated;
        for(const auto& wave:m.groups) patrol(m,p,wave,defeated);
        if(side && m.id==2) patrol(m,p,{5,25},defeated);
        row.kills=int(defeated.size());
        // The game awards rolls after evacuation. Use the same species order
        // for both variants so a self-detonation cannot perturb subsequent rolls.
        std::sort(defeated.begin(),defeated.end());
        const bool won=arena(m,p,tuned,newBalance);
        if(won) career.payout(m,side,defeated,loot,row);
        std::cout<<int(newBalance)<<','<<sample<<','<<role<<','<<skill<<','<<m.id<<','<<int(won)<<','<<career.level<<','
            <<kit.dps()<<','<<row.field<<','<<row.boss<<','<<row.bossTime<<','<<row.kills<<','<<row.fired<<','<<row.hits<<','
            <<row.chest<<','<<row.armor<<','<<row.guns<<','<<row.mods<<','<<row.fit<<','<<row.grade;
        for(int mat:row.mats) std::cout<<','<<mat;
        std::cout<<','<<kit.pieces;
        std::cout<<'\n';
        if(!won) break;
    }
}
int main(int argc,char** argv)
{
    if(argc==2 && std::string(argv[1])=="--boss-pairs") compareBoss=true;
    else if(argc>1)
    {
        CHECK(argc==4);
        trial.healing=float(std::atof(argv[1]));trial.techHP=float(std::atof(argv[2]));
        trial.techArmor=float(std::atof(argv[3]));
        CHECK(trial.healing>0 && trial.healing<=.1f && trial.techHP>0 && trial.techHP<300 &&
              trial.techArmor>=0 && trial.techArmor<100);
    }
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    std::cout<<std::fixed<<std::setprecision(3);
    int samples;uint32_t seed;
    CHECK(std::cin>>samples>>seed);
    CHECK(samples>0 && samples<=1000 && seed!=0);
    read();
    Random rng{seed};
    for(int sample=0;sample<samples;++sample)
    {
        const float skill=.12f+.82f*(sample+rng.unit())/samples;
        const uint32_t stream=rng.next();
        for(int role=0;role<Roles;++role)
        {
            if(trial.healing>0 && role!=2 && role!=3) continue;
            if(!trial.healing) run(sample,role,false,skill,stream);
            run(sample,role,true,skill,stream);
        }
    }
}
