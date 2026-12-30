#pragma once
// Shared, deterministic rules for Ares settlement construction, laboratory and siege.
// Source: Campaign/Hangar/{Outpost,ResearchTree,PilotTalents,AresRaid}.cs.
#include <climits>

namespace FrontierBase
{
constexpr int Lower(int A,int B) { return A<B?A:B; }
constexpr int Higher(int A,int B) { return A>B?A:B; }
constexpr int Capacity(int Warehouse)
{
    constexpr int Slots[]={10,30,42,58,72,92,110,134,155,183,208,240,267,303,336,376,413,459,502,553,600};
    return Warehouse<0 || Warehouse>20?0:Slots[Warehouse];
}
constexpr int Rank(int Mask,int Slot) { return (Mask>>(2*Slot))&3; }
constexpr int MinimumLab(int Slot,int Target) { return (Slot%3==0?1:Slot%3==1?4:8)+6*(Target-1); }
constexpr int StudyPrice(int Slot,int Target) { return 3+3*(Slot%3)+4*Target*Target; }
// Duration to go from Current to Current+1. Sites still at zero are ruins.
constexpr int WorkSeconds(int Index,int Current) { return 15+5*Index+10*Current+5*Current*Current; }
constexpr long long LastUtc=253402300799LL; // FDateTime, 9999-12-31T23:59:59Z

struct FState
{
    int Levels[6]={};
    int Research[6]={};
    int Stock[6]={};
    int Credits=0, Wins=0;
    // One prepaid site. Persist Site and DueUtc, derive the visual clock on read.
    int Site=-1, Remaining=0, Duration=0;
    long long DueUtc=0;
    constexpr void ReadClock(long long Now)
    {
        Remaining=Duration=0;
        if (Site<0 || Site>=6 || Levels[Site]<0 || Levels[Site]>=20 || Now<=0 || DueUtc<=0 || DueUtc>LastUtc) return;
        Duration=WorkSeconds(Site,Levels[Site]);
        Remaining=DueUtc<=Now?0:DueUtc-Now>=Duration?Duration:int(DueUtc-Now);
    }

    constexpr long long Total() const
    {
        long long Sum=0;
        for (int Quantity:Stock) Sum+=Quantity;
        return Sum;
    }
    // Discovered ranks survive the loss of the lab. While it is damaged,
    // only the ranks supported by its current level provide combat bonuses.
    constexpr int Sanitize(int Mask,int LabLevel=-1) const
    {
        if (Mask<0 || Mask>4095) return 0;
        int Result=0;
        for (int Slot=0;Slot<6;++Slot)
        {
            int Count=Rank(Mask,Slot);
            while (Count>0 && MinimumLab(Slot,Count)>(LabLevel<0?Levels[4]:LabLevel)) --Count;
            if (Slot%3 && Rank(Result,Slot-1)<2) Count=Lower(Count,Rank(Result,Slot-1));
            Result|=Count<<(Slot*2);
        }
        return Result;
    }
    constexpr bool Valid() const
    {
        if (Credits<0 || Wins<0 || Levels[0]<0 || Levels[0]>20) return false;
        for (int I=0;I<6;++I)
            if (Stock[I]<0 || Levels[I]<0 || Levels[I]>Levels[0]) return false;
        for (int Mask:Research) if (Mask!=Sanitize(Mask,20)) return false;
        if (Site==-1) return !DueUtc && !Remaining && !Duration;
        if (Site<0 || Site>=6 || Levels[Site]>=20 || DueUtc<=0 || DueUtc>LastUtc ||
            Duration!=WorkSeconds(Site,Levels[Site]) || Remaining<0 || Remaining>Duration) return false;
        if (Site && Levels[0]<Higher(Site,Levels[Site]+1)) return false;
        const int Last=Site?Site-1:Lower(5,Levels[0]);
        for (int I=1;I<=Last;++I) if (!Levels[I]) return false;
        return true;
    }
};

enum class EGate { Ready, Invalid, Maximum, Missing, Funds, Lab, Training, Previous, Materials, Busy };
struct FBill
{
    int Needed=-1, Minimum=0, Seconds=0;
    int Units[6]={}, Total=0, Credits=0;
    EGate Gate=EGate::Invalid;
};
constexpr FBill Construction(const FState& State,int Site)
{
    FBill Bill;
    if (Site<0 || Site>=6 || !State.Valid()) return Bill;
    const int Current=State.Levels[Site], HQ=State.Levels[0], Next=Current+1;
    if (Current>=20) { Bill.Gate=EGate::Maximum; return Bill; }
    constexpr int Cost[]={12,10,16,20,24,28};
    const int Square=Current*Current;
    Bill.Total=Cost[Site]+4*Current+(Site==0?Square:(Square+1)/2);
    Bill.Credits=8*Cost[Site]+Current*(50+9*Current);
    // No starting money or warehouse is required to begin the recovery.
    if (!Site && !Current) Bill.Credits=Bill.Total=0;
    Bill.Seconds=WorkSeconds(Site,Current);
    if (Next>=4)  Bill.Units[1]=Bill.Total*24/100;
    if (Next>=7)  Bill.Units[2]=Bill.Total*9/100;
    if (Next>=11) Bill.Units[3]=Bill.Total*35/1000;
    if (Next>=15) Bill.Units[4]=Higher(1,Bill.Total*8/1000);
    if (Next>=18) Bill.Units[5]=1;
    Bill.Units[0]=Bill.Total;
    for (int I=1;I<6;++I) Bill.Units[0]-=Bill.Units[I];
    if (State.Site>=0) { Bill.Gate=EGate::Busy; return Bill; }
    Bill.Gate=EGate::Missing;
    const int Last=Site==0?Lower(5,HQ):Site-1;
    for (int I=1;I<=Last;++I)
        if (!State.Levels[I]) { Bill.Needed=I; Bill.Minimum=1; return Bill; }
    if (Site && HQ<Higher(Site,Next))
    {
        Bill.Needed=0;
        Bill.Minimum=Higher(Site,Next);
        return Bill;
    }
    Bill.Gate=EGate::Funds;
    if (State.Credits<Bill.Credits) return Bill;
    for (int I=0;I<6;++I) if (State.Stock[I]<Bill.Units[I]) return Bill;
    Bill.Gate=EGate::Ready;
    return Bill;
}

constexpr bool Build(FState& State,int Site,int Expected,long long Now)
{
    const FBill Bill=Construction(State,Site);
    if (Bill.Gate!=EGate::Ready || State.Levels[Site]!=Expected || Now<=0 || Now>LastUtc-Bill.Seconds) return false;
    State.Credits-=Bill.Credits;
    for (int I=0;I<6;++I) State.Stock[I]-=Bill.Units[I];
    State.Site=Site;
    State.DueUtc=Now+Bill.Seconds;
    State.ReadClock(Now);
    return true;
}

constexpr bool Complete(FState& State,long long Now)
{
    if (State.Site<0 || Now<State.DueUtc || Now>LastUtc || !State.Valid()) return false;
    ++State.Levels[State.Site];
    State.Site=-1;
    State.DueUtc=0;
    State.ReadClock(Now);
    return true;
}

constexpr FBill Laboratory(const FState& State,int Role,int Slot,int BuildMask)
{
    FBill Bill;
    if (Role<0 || Role>=6 || Slot<0 || Slot>=6 || BuildMask<0 || BuildMask>4095 || !State.Valid()) return Bill;
    const int Mask=State.Research[Role], Next=Rank(Mask,Slot)+1;
    if (Next>3) { Bill.Gate=EGate::Maximum; return Bill; }
    Bill.Total=StudyPrice(Slot,Next);
    Bill.Minimum=MinimumLab(Slot,Next);
    int Left=Bill.Total;
    // Storage.Spend consumes the most common material first.
    for (int I=0;I<6;++I)
    {
        Bill.Units[I]=Lower(Left,State.Stock[I]);
        Left-=Bill.Units[I];
    }
    if (State.Levels[4]<Bill.Minimum) Bill.Gate=EGate::Lab;
    else if (Rank(BuildMask,Slot)<Next) Bill.Gate=EGate::Training;
    else if (Slot%3 && Rank(Mask,Slot-1)<Lower(Next,2)) Bill.Gate=EGate::Previous;
    else Bill.Gate=Left>0?EGate::Materials:EGate::Ready;
    return Bill;
}

constexpr bool Study(FState& State,int Role,int Slot,int Expected,int BuildMask)
{
    const FBill Bill=Laboratory(State,Role,Slot,BuildMask);
    if (Bill.Gate!=EGate::Ready || Rank(State.Research[Role],Slot)!=Expected) return false;
    for (int I=0;I<6;++I) State.Stock[I]-=Bill.Units[I];
    State.Research[Role]+=1<<(2*Slot);
    return true;
}

enum class EBenefit { Health, Armor, Speed, Damage, Rate, Duration, Cooldown, Rush, Reload };
struct FNode { EBenefit Stat; int Step; };
inline constexpr FNode Plans[6][6]={
    {{EBenefit::Speed,3},{EBenefit::Armor,1},{EBenefit::Duration,1},{EBenefit::Damage,4},{EBenefit::Rate,2},{EBenefit::Cooldown,1}},
    {{EBenefit::Rate,4},{EBenefit::Damage,3},{EBenefit::Duration,1},{EBenefit::Health,5},{EBenefit::Armor,2},{EBenefit::Cooldown,1}},
    {{EBenefit::Health,6},{EBenefit::Cooldown,2},{EBenefit::Duration,1},{EBenefit::Speed,3},{EBenefit::Armor,1},{EBenefit::Rate,3}},
    {{EBenefit::Armor,2},{EBenefit::Health,4},{EBenefit::Cooldown,2},{EBenefit::Damage,3},{EBenefit::Rate,3},{EBenefit::Duration,1}},
    {{EBenefit::Armor,2},{EBenefit::Speed,3},{EBenefit::Rush,12},{EBenefit::Health,8},{EBenefit::Rate,3},{EBenefit::Damage,4}},
    {{EBenefit::Speed,3},{EBenefit::Armor,2},{EBenefit::Duration,1},{EBenefit::Damage,4},{EBenefit::Reload,5},{EBenefit::Cooldown,1}}
};
constexpr int Step(EBenefit Stat)
{
    return Stat==EBenefit::Health?3:Stat==EBenefit::Rush?5:(Stat==EBenefit::Speed || Stat==EBenefit::Damage || Stat==EBenefit::Reload)?2:1;
}
constexpr int Bonus(int Role,int Slot,int Mask,const FState& State)
{
    const auto Node=Plans[Role][Slot];
    const int Trained=Rank(Mask,Slot);
    int Active=Lower(Trained,Rank(State.Research[Role],Slot));
    while (Active && MinimumLab(Slot,Active)>State.Levels[4]) --Active;
    return Trained*Node.Step+Active*Step(Node.Stat);
}
constexpr float Rush(int Mask,const FState& State) { return 1.f+.01f*Bonus(4,2,Mask,State); }
// Apply after choosing the primary, reserve, or previewed gun. Its stats
// replace the class's starter reload time in each of those paths.
constexpr float ReloadScale(int Role,int Mask,const FState& State)
{
    return Role==5 ? 1.f-.01f*Bonus(Role,4,Mask,State) : 1.f;
}

template<typename PilotType>
constexpr void Apply(PilotType& Pilot,int Role,int Mask,const FState& State)
{
    if (Role<0 || Role>=6 || !Mask) return;
    for (int I=0;I<6;++I)
    {
        const float Value=static_cast<float>(Bonus(Role,I,Mask,State));
        switch (Plans[Role][I].Stat)
        {
        case EBenefit::Health: Pilot.HP+=Value; break;
        case EBenefit::Armor: Pilot.Armor+=Value; break;
        case EBenefit::Speed: Pilot.Speed+=.05f*Value; break;
        case EBenefit::Damage: Pilot.Hit*=1.f+.01f*Value; break;
        case EBenefit::Rate: Pilot.Rate*=1.f+.01f*Value; break;
        case EBenefit::Duration: Pilot.Duration+=Value; break;
        case EBenefit::Cooldown: Pilot.Cooldown-=Value; break;
        case EBenefit::Rush: break;
        case EBenefit::Reload: break; // Applied after choosing the primary or secondary gun.
        }
    }
}

struct FFort
{
    int Health,Armor,Defense,Attack,Guns;
    constexpr int Incoming(int Strength) const
    {
        if (!Health) return Strength;
        return Higher(1,((Strength-Armor)*(100-Defense)+99)/100);
    }
};
constexpr FFort Fort(int Command,int Walls)
{
    if (!Walls) return {};
    return {600+Command*125+Walls*160+Walls*Walls*9,15+Command*3+Walls*5,
            5+Command+2*Walls,12+2*Command+4*Walls,4+2*Lower(Walls/5,4)};
}

template<typename Array>
bool Spend(Array& Materials,int Count)
{
    if (Materials.Num()!=6 || Count<0) return false;
    long long Total=0;
    for (int Quantity:Materials)
    {
        if (Quantity<0) return false;
        Total+=Quantity;
    }
    if (Total<Count) return false;
    for (int I=0;I<6;++I)
    {
        const int Take=Lower(Count,Materials[I]);
        Count-=Take;
        Materials[I]-=Take;
    }
    return true;
}

// The assault is transient. Only winning and crediting the reward changes the career.
struct FRaid
{
    struct FLane { int HP=0, Life=0, Damage=0, Timer=0, Arrival=0; };
    FLane Lane[3];
    FFort Stats={};
    int Number=0,HQ=0,Walls=0,Health=0,Wave=0,Target=0,Boost=0,Shield=0,Rest=0,Destroyed=0,Age=0;
    bool Repaired=false,Paid=false;
    float GunTimer=0;
    double Accumulator=0;
    bool Won() const { return Destroyed==9 && Health>0; }
    bool Done() const { return Won() || Health<=0; }
    bool Fighting() const { return !Done() && !Rest; }
    bool Boosted() const { return Boost>140; }
    bool Guarded() const { return Shield>150; }
    int Pay() const { return 70+7*HQ+5*Walls; }
    int Scrap() const { return 3+Walls/4; }
    int Alloys() const { return 1+Walls/6; }
    int Circuits() const { return int(Walls>=10); }
    bool Start(const FState& State)
    {
        if (!State.Valid() || State.Site==0 || State.Site==5 || State.Levels[0]<5 || State.Levels[5]<1 || State.Wins==INT_MAX ||
            !Done() || (Won() && !Paid)) return false;
        *this=FRaid{};
        HQ=State.Levels[0];
        Walls=State.Levels[5];
        Number=State.Wins+1;
        Stats=Fort(HQ,Walls);
        Health=Stats.Health;
        Deploy();
        return true;
    }
    void Deploy()
    {
        ++Wave;
        Age=Target=0;
        GunTimer=0;
        const int Difficulty=Lower(Number-1,5);
        for (int I=0;I<3;++I)
        {
            const int Armor=I==1?30:I==2?-15:0;
            const int Life=(130+16*HQ+2*HQ*HQ)*(85+Wave*8+Armor+Difficulty*3)/100;
            const int Damage=(45+9*HQ+HQ*HQ)*(90+Wave*7+Armor+Difficulty*2)/100;
            const int Delay=I==1?84:I==2?48:60;
            Lane[I]={Life,Life,Damage,Delay,Delay};
        }
    }
    void Focus(int I) { if (Fighting() && I>=0 && I<3 && Lane[I].HP>0) Target=I; }
    void Overdrive() { if (Fighting() && !Boost) Boost=220; }
    void Protect() { if (Fighting() && !Shield) Shield=200; }
    void Repair()
    {
        if (Done() || Repaired || Health>=Stats.Health) return;
        Health=Lower(Stats.Health,Health+Stats.Health/4);
        Repaired=true;
    }
    void Tick()
    {
        if (Done()) return;
        if (Rest>0)
        {
            if (--Rest==0) Deploy();
        }
        else
        {
            ++Age;
            GunTimer-=.05f;
            if (GunTimer<=0)
            {
                GunTimer+=(.42f-Stats.Guns*.012f)*(Boosted()?.5f:1.f);
                auto& Enemy=Lane[Target];
                Enemy.HP=Higher(0,Enemy.HP-Stats.Attack);
                if (Enemy.HP==0)
                {
                    ++Destroyed;
                    Target=-1;
                    for (int I=0;I<3;++I) if (Lane[I].HP>0) { Target=I; break; }
                    if (Target<0 && !Won()) Rest=40;
                }
            }
            for (int I=0;I<3;++I)
            {
                auto& Enemy=Lane[I];
                if (!Enemy.HP || --Enemy.Timer>0) continue;
                Enemy.Timer=I==1?32:I==2?26:28;
                if (!Guarded()) Health=Higher(0,Health-Stats.Incoming(Enemy.Damage));
                if (!Health) break;
            }
        }
        if (Shield>0) --Shield;
        if (Boost>0) --Boost;
    }
    void Advance(float Delta)
    {
        if (!(Delta>0.f) || Done()) return;
        Accumulator+=Delta>1.f?1.f:Delta;
        while (Accumulator+.0000001>=.05 && !Done())
        {
            Accumulator-=.05;
            Tick();
        }
    }
    bool Settle(FState& State) const
    {
        if (!Won() || Paid || !State.Valid() || State.Wins!=Number-1 || HQ!=State.Levels[0] ||
            Walls!=State.Levels[5] || State.Credits>INT_MAX-Pay() || State.Stock[0]>INT_MAX-Scrap() ||
            State.Stock[1]>INT_MAX-Alloys() || State.Stock[2]>INT_MAX-Circuits()) return false;
        State.Wins=Number;
        State.Credits+=Pay();
        State.Stock[0]+=Scrap();
        State.Stock[1]+=Alloys();
        State.Stock[2]+=Circuits();
        return true;
    }
};
}
