// Standalone: cl /std:c++17 /EHsc /W4 /WX /utf-8 Tools\Base.test.cpp
#include "../Source/Frontier/FrontierBaseRules.h"
#include "../Source/Frontier/FrontierTraining.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using namespace FrontierBase;
#define EXPECT(X) do { if (!(X)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#X); std::exit(1); } } while(false)

struct Pilot { float HP=100,Armor=0,Speed=5,Hit=10,Rate=1,Duration=10,Cooldown=30; };
struct Inventory
{
    int Data[6];
    int Num() const { return 6; }
    int* begin() { return Data; }
    int* end() { return Data+6; }
    int& operator[](int Id) { return Data[Id]; }
};

static constexpr long long Start=1800000000;
static void Construct(FState& Base,int Index,int Prior)
{
    const auto Bill=Construction(Base,Index);
    EXPECT(Bill.Gate==EGate::Ready && Bill.Seconds>0);
    EXPECT(!Build(Base,Index,Prior,0) && !Build(Base,Index,Prior,LastUtc));
    EXPECT(Build(Base,Index,Prior,Start) && Base.Valid());
    EXPECT(Base.Levels[Index]==Prior && Base.Site==Index && Base.DueUtc==Start+Bill.Seconds);
    EXPECT(Base.Duration==Bill.Seconds && Base.Remaining==Bill.Seconds);
    EXPECT(!Build(Base,Index,Prior,Start) && !Build(Base,0,Base.Levels[0],Start));
    EXPECT(Construction(Base,Index).Gate==EGate::Busy);
    auto Restored=Base;
    Restored.ReadClock(Start-120);
    EXPECT(Restored.Remaining==Bill.Seconds);
    for (int Elapsed=0;Elapsed<Bill.Seconds;++Elapsed)
    {
        Restored.ReadClock(Start+Elapsed);
        EXPECT(Restored.Remaining==Bill.Seconds-Elapsed && Restored.Valid());
        EXPECT(!Complete(Restored,Start+Elapsed) && Restored.Levels[Index]==Prior);
    }
    Restored.ReadClock(Start+Bill.Seconds+999999);
    EXPECT(Restored.Remaining==0 && Complete(Restored,Start+Bill.Seconds+999999));
    EXPECT(Complete(Base,Start+Bill.Seconds) && !Complete(Base,Start+Bill.Seconds));
    EXPECT(Base.Valid() && !Base.Duration && !Base.Remaining && Base.Site==-1 && !Base.DueUtc);
    EXPECT(Base.Levels[Index]==Prior+1 && Restored.Levels[Index]==Base.Levels[Index]);
    EXPECT(Base.Credits==Restored.Credits && Base.Total()==Restored.Total());
    EXPECT(!Build(Base,Index,Prior,Start));
}

static FState Settlement()
{
    FState Base{};
    EXPECT(Base.Valid() && !Build(Base,-1,0,Start) && !Build(Base,6,0,Start));
    for(int Site=0;Site<6;++Site)
    {
        EXPECT(!Base.Levels[Site]);
        if(Site) EXPECT(Construction(Base,Site).Gate==EGate::Missing);
    }
    EXPECT(Construction(Base,0).Seconds==15);
    Construct(Base,0,0);
    EXPECT(!Base.Credits && !Base.Total());
    EXPECT(Construction(Base,1).Gate==EGate::Funds);
    EXPECT(Construction(Base,0).Needed==1);
    EXPECT(Construction(Base,3).Needed==1);
    EXPECT(Capacity(0)==10 && Capacity(1)==30 && Capacity(20)==600);
    const int Initial=1000000;
    Base.Credits=Initial;
    for (int& Quantity:Base.Stock) Quantity=Initial;
    int Spent=0,Total=0,Count=1;
    for (int HQ=1;HQ<=20;++HQ)
    {
        EXPECT(Capacity(HQ)>Capacity(HQ-1));
        for (int Site=1;Site<=Lower(HQ,5);++Site)
        {
            while (Base.Levels[Site]<HQ)
            {
                const auto Bill=Construction(Base,Site);
                const auto Before=Base;
                const int Expected=Base.Levels[Site];
                EXPECT(Bill.Gate==EGate::Ready && !Build(Base,Site,Expected+1,Start));
                for (int Grade=0;Grade<6;++Grade)
                {
                    if (Bill.Units[Grade]==0) continue;
                    auto Short=Before;
                    Short.Stock[Grade]=Bill.Units[Grade]-1;
                    EXPECT(Construction(Short,Site).Gate==EGate::Funds && !Build(Short,Site,Expected,Start));
                    EXPECT(Short.Credits==Before.Credits && Short.Levels[Site]==Expected);
                }
                Construct(Base,Site,Expected);
                EXPECT(Base.Total()==Before.Total()-Bill.Total && Base.Credits==Before.Credits-Bill.Credits);
                for (int Grade=0;Grade<6;++Grade) EXPECT(Base.Stock[Grade]==Before.Stock[Grade]-Bill.Units[Grade]);
                Spent+=Bill.Credits;
                Total+=Bill.Total;
                ++Count;
            }
        }
        if (HQ<20)
        {
            const auto Bill=Construction(Base,0);
            Construct(Base,0,HQ);
            Total+=Bill.Total; Spent+=Bill.Credits; ++Count;
        }
    }
    EXPECT(Count==120 && Spent==Initial-Base.Credits && Total==6*Initial-Base.Total());
    for (int Site=0;Site<6;++Site) EXPECT(Construction(Base,Site).Gate==EGate::Maximum);
    std::printf("120 timed builds, %d credits, %d materials; ",Spent,Total);
    return Base;
}

static void MalformedOrders()
{
    FState Base{};
    EXPECT(Build(Base,0,0,Start));
    auto Reject=[](FState Damaged)
    {
        const auto Prior=Damaged;
        EXPECT(!Damaged.Valid());
        EXPECT(!Complete(Damaged,LastUtc) && !Build(Damaged,0,0,Start));
        EXPECT(Damaged.Levels[0]==Prior.Levels[0] && Damaged.Site==Prior.Site &&
            Damaged.DueUtc==Prior.DueUtc && Damaged.Total()==Prior.Total());
    };
    for (int Site: {INT_MIN,-2,-1,1,2,3,4,5,6,INT_MAX})
    {
        auto Corrupt=Base;
        Corrupt.Site=Site;
        Corrupt.ReadClock(Start);
        Reject(Corrupt);
    }
    for (long long Deadline: {-1LL,0LL,LastUtc+1,LLONG_MAX})
    {
        auto Corrupt=Base;
        Corrupt.DueUtc=Deadline;
        Corrupt.ReadClock(Start);
        Reject(Corrupt);
    }
    auto Bad=Base; Bad.Duration=0; Reject(Bad);
    Bad=Base; ++Bad.Remaining; Reject(Bad);
    Bad=Base; Bad.Research[0]=4; Reject(Bad);
    Bad=Base; Bad.Site=-1; Bad.ReadClock(Start); Reject(Bad);
    Bad=Base; Bad.Levels[0]=20; Bad.ReadClock(Start); Reject(Bad);
    Bad=Base; Bad.Levels[0]=2; Bad.ReadClock(Start); Reject(Bad);
    auto NearEnd=FState{};
    EXPECT(Build(NearEnd,0,0,LastUtc-15));
    EXPECT(!Complete(NearEnd,LLONG_MAX) && Complete(NearEnd,LastUtc));
}

static void Research(FState Base)
{
    Inventory Stash={ {1,2,0,1,1,1} };
    EXPECT(!Spend(Stash,7) && !Spend(Stash,-1) && Stash[0]==1);
    EXPECT(Spend(Stash,4) && !Stash[0] && !Stash[1] && !Stash[3] && Stash[4]==1);
    EXPECT(!Study(Base,6,0,0,1) && !Study(Base,0,-1,0,1) && !Study(Base,-1,6,0,1));
    EXPECT(Laboratory(FState{},0,0,1).Gate==EGate::Lab);
    EXPECT(Laboratory(Base,0,0,0).Gate==EGate::Training);
    EXPECT(Laboratory(Base,0,1,4095).Gate==EGate::Previous);
    auto Poor=Base;
    for (int& N:Poor.Stock) N=1;
    EXPECT(Laboratory(Poor,0,0,3).Gate==EGate::Materials);
    Poor.Stock[1]=2;
    EXPECT(Study(Poor,0,0,0,3) && Poor.Total()==0 && Poor.Research[0]==1 && Poor.Research[1]==0);
    int Count=0;
    for (int Role=0;Role<6;++Role)
    {
        for (int Branch=0;Branch<2;++Branch)
        {
            // Complete each branch with a legal level-30 talent build, then respec.
            const int Talents=63<<(6*Branch);
            EXPECT(FrontierTraining::Valid(30,Talents));
            for (int Slot=Branch*3;Slot<Branch*3+3;++Slot)
            {
                for (int Current=0;Current<3;++Current)
                {
                    const auto Before=Base.Total();
                    EXPECT(Study(Base,Role,Slot,Current,Talents));
                    EXPECT(!Study(Base,Role,Slot,Current,Talents));
                    EXPECT(Before==Base.Total()+StudyPrice(Slot,Current+1));
                    EXPECT(Bonus(Role,Slot,Talents,Base)==3*Plans[Role][Slot].Step+(Current+1)*Step(Plans[Role][Slot].Stat));
                    EXPECT(Bonus(Role,Slot,0,Base)==0);
                    ++Count;
                }
                EXPECT(Laboratory(Base,Role,Slot,Talents).Gate==EGate::Maximum);
            }
            Pilot Stats;
            Apply(Stats,Role,Talents,Base);
            EXPECT(Stats.HP>100 || Stats.Armor>0 || Stats.Speed>5 || Stats.Hit>10 || Stats.Rate>1);
        }
    }
    EXPECT(Count==108 && Base.Valid() && Rush(63,Base)>1.50f && Rush(0,Base)==1.f);
    EXPECT(Bonus(5,0,63,Base)==15 && Bonus(5,1,63,Base)==9 && Bonus(5,2,63,Base)==6);
    EXPECT(Bonus(5,3,4032,Base)==18 && Bonus(5,4,4032,Base)==21 && Bonus(5,5,4032,Base)==6);
    EXPECT(ReloadScale(5,4032,Base)>.78999f && ReloadScale(5,4032,Base)<.79001f);
    EXPECT(ReloadScale(5,0,Base)==1.f && ReloadScale(4,4032,Base)==1.f);
    EXPECT(!Base.Sanitize(-1) && !Base.Sanitize(4096));
    auto Damaged=Base;
    Damaged.Levels[4]=0;
    EXPECT(Damaged.Valid() && Damaged.Research[5]==4095 && Damaged.Sanitize(Damaged.Research[5])==0);
    EXPECT(Bonus(5,0,63,Damaged)==9 && Bonus(5,1,63,Damaged)==6);
    Damaged.Levels[4]=1;
    EXPECT(Bonus(5,0,63,Damaged)==11 && Bonus(5,1,63,Damaged)==6);
    for (int Lab=0;Lab<=20;++Lab)
    {
        Base.Levels[4]=Lab;
        for (int Mask=0;Mask<4096;++Mask)
        {
            const int Clean=Base.Sanitize(Mask);
            EXPECT(Base.Sanitize(Clean)==Clean);
            for (int Slot=0;Slot<6;++Slot)
            {
                const int R=Rank(Clean,Slot);
                EXPECT(!R || MinimumLab(Slot,R)<=Lab);
                EXPECT(!(Slot%3) || Rank(Clean,Slot-1)>=Lower(R,2));
            }
        }
    }
    std::printf("108 studies, 86016 save masks; ");
}

static void Assaults(FState Base)
{
    FRaid Siege;
    auto Work=Base;
    Work.Levels[5]=19;
    EXPECT(Build(Work,5,19,Start) && !Siege.Start(Work));
    EXPECT(Complete(Work,Work.DueUtc));
    EXPECT(!Siege.Start(FState{}) && Siege.Start(Base) && !Siege.Start(Base));
    Siege.Focus(2); Siege.Focus(-1);
    EXPECT(Siege.Target==2);
    Siege.Overdrive(); Siege.Protect();
    for (int N=0;N<50;++N) Siege.Tick();
    EXPECT(!Siege.Guarded() && Siege.Boosted() && Siege.Boost==170);
    Siege.Overdrive(); Siege.Protect();
    EXPECT(Siege.Boost==170 && Siege.Shield==150);
    Siege.Health-=100; Siege.Repair(); Siege.Health-=100;
    const int Prev=Siege.Health;
    Siege.Repair();
    EXPECT(Siege.Health==Prev);
    int Wins=0,Losses=0;
    for (int HQ=5;HQ<=20;++HQ) for (int Wall=1;Wall<=HQ;++Wall) for (int RankIndex=0;RankIndex<6;++RankIndex)
    {
        FState Outpost=Base;
        for (int& Level:Outpost.Levels) Level=HQ;
        Outpost.Levels[5]=Wall;
        Outpost.Wins=RankIndex;
        FRaid Run;
        EXPECT(Run.Start(Outpost));
        for (int StepId=0;StepId<10000 && !Run.Done();++StepId)
        {
            Run.Overdrive();
            if (Run.Age>=40) Run.Protect();
            if (Run.Health<Run.Stats.Health*3/4) Run.Repair();
            Run.Tick();
        }
        EXPECT(Run.Done());
        if (!Run.Won()) { EXPECT(!Run.Settle(Outpost)); ++Losses; continue; }
        ++Wins;
        auto Full=Outpost;
        Full.Credits=INT_MAX;
        EXPECT(!Run.Settle(Full) && !Run.Start(Outpost));
        EXPECT(Run.Settle(Outpost) && !Run.Settle(Outpost));
        EXPECT(Outpost.Wins==RankIndex+1 && Outpost.Credits==Base.Credits+Run.Pay());
        EXPECT(Outpost.Total()==Base.Total()+Run.Scrap()+Run.Alloys()+Run.Circuits());
        Run.Paid=true;
        EXPECT(Run.Start(Outpost));
    }
    EXPECT(Wins>0 && Losses>0 && Wins+Losses==1200);
    FRaid Reference;
    EXPECT(Reference.Start(Base));
    for (int N=0;N<340;++N) Reference.Tick();
    constexpr int Rates[]={10,30,60,120};
    for (int FPS:Rates)
    {
        FRaid Trial;
        EXPECT(Trial.Start(Base));
        for (int Frame=0;Frame<17*FPS;++Frame) Trial.Advance(1.f/FPS);
        EXPECT(Trial.Health==Reference.Health && Trial.Destroyed==Reference.Destroyed && Trial.Age==Reference.Age);
    }
    std::printf("1200 sieges (%d victories, %d defeats); identical at 10/30/60/120 FPS.\n",Wins,Losses);
}

int main()
{
    MalformedOrders();
    const FState Base=Settlement();
    Research(Base);
    Assaults(Base);
}
