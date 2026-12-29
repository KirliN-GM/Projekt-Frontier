// Compile as a C++20 console program and run at the FrontierUE root.
// Reads the same survey as the field, without requiring an Unreal installation.
#include "../Source/Frontier/FrontierCoopStages.h"
#include "../Source/Frontier/FrontierShipRules.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
#include <vector>

using namespace FrontierCoopStages;
using namespace FrontierEncounters;

// Independent fixture: do not derive expected results from the gameplay curve.
constexpr int DurabilityPct[]={100,100,140,170};

static std::ifstream Survey("Content/FrontierData/ColonyRoutes.bin",std::ios::binary);

template<class T> T Read()
{
    T V;
    Survey.read(reinterpret_cast<char*>(&V),sizeof(V));
    assert(Survey.good());
    return V;
}

static int Number()
{
    const int N=Read<std::int32_t>();
    assert(N>=0 && N<100000);
    return N;
}

static void Skip(int Bytes)
{
    Survey.seekg(Bytes,std::ios::cur);
    assert(Survey.good());
}

static void Ranks(int Map,int Stage)
{
    assert(SpeciesFor(Map,Stage,1)!=SpeciesFor(Map,Stage,2));
    for (int Slot=0;Slot<Members;++Slot)
    {
        const int Id=SpeciesFor(Map,Stage,Slot);
        assert(Id>=0 && Id<26);
        assert(Species[Id].Rank==(Slot==0?2:1));
        const float Pool=Levels[Id][Map-1].Integrity;
        assert(Pool>0);
        for (int Team=1;Team<=3;++Team)
        {
            const double Expected=Pool*(DurabilityPct[Team]/100.)*(Slot==0?1.25:1.);
            assert(std::abs(Pool*Scale(Team,Slot==0)-Expected)<Expected*1.e-6);
        }
    }
}

static void Ship()
{
    using namespace FrontierRangeRules;
    FrontierShip::FProgress Progress;
    int Slots[4][3]={},Index=0;
    for (const auto& Post:Posts)
    {
        const int Slot=ShipSlot(Index++);
        if (Slot>=0)
        {
            assert(Post.Sector>=1 && Post.Sector<=Count && Slot<Members);
            ++Slots[Post.Sector][Slot];
        }
    }
    assert(Index==25 && ShipEntry(0)==0);
    for (int Sector=0;Sector<=Count;++Sector)
    {
        if (Sector)
        {
            for (int Slot=0;Slot<Members;++Slot) assert(Slots[Sector][Slot]==1);
            Ranks(1,Sector);
            assert(ShipEntry(Sector)==Sector+1);
            assert(ShipDepth(ShipEntry(Sector))>FrontierShip::Depths[Sector]);
        }
        for (int I=0;I<FrontierShip::Guards[Sector];++I)
        {
            assert(!Progress.Open(Sector));
            assert(!Progress.EnterBridge());
            assert(Progress.Defeat(Sector));
        }
        if (Sector==2)
        {
            assert(!Progress.Open(Sector));
            assert(Progress.Complete(false));
        }
        assert(Progress.Open(Sector));
        assert(!Progress.Defeat(Sector));
    }
    assert(Progress.EnterBridge() && Progress.Defeat(4));
    for (int Rank=0;Rank<=2;++Rank)
        for (int Weight=0;Weight<=2;++Weight)
            for (int Team=1;Team<=3;++Team)
            {
                const auto Base=Guard(Rank,Weight);
                FShield Armoured{Base.Life*Scale(Team),Base.Armor*Scale(Team)};
                assert(std::abs(Armoured.Life-Base.Life*DurabilityPct[Team]/100.)<.001);
                assert(std::abs(Armoured.Armor-Base.Armor*DurabilityPct[Team]/100.)<.001);
                const float ExpectedLife=Armoured.Life;
                Armoured.Hit(Armoured.Armor);
                assert(Armoured.Armor==0 && Armoured.Life==ExpectedLife);
                Armoured.Hit(ExpectedLife);
                assert(Armoured.Life==0);
            }
}

static void Field()
{
    assert(Survey.is_open());
    assert(Read<std::uint32_t>()==0x35524346u); // FCR5
    for (int Position=2;Position<=FrontierMissions::Count;++Position)
    {
        const int Map=FrontierMissions::Id(Position);
        if (Map==17)
        {
            assert(Number()==FrontierMissions::Retired);
            Survey.close();
            Survey.open("Content/FrontierData/VoyageRoutes.bin",std::ios::binary);
            assert(Survey.good() && Read<std::uint32_t>()==0x35524346u);
        }
        assert(Number()==Map);
        const int Sectors=Number();
        assert(Sectors==Finals[Map-1].Sectors);
        assert(Boundary(Map,Count)==(Map==2?20700:5000*(Sectors-1)));
        Skip(Number()*4);
        for (int Job=Number(); Job>0; --Job)
        {
            Skip(12);
            Skip(Number());
            Skip(Number());
            Skip(4);
        }
        Skip(Number()*12);
        const int N=Number();
        std::vector<float> Posts;
        for (int Id=0;Id<N;++Id)
        {
            Posts.push_back(Read<float>());
            Skip(8);
        }
        std::set<int> Used;
        for (int Stage=1;Stage<=Count;++Stage)
        {
            Ranks(Map,Stage);
            const int Start=Boundary(Map,Stage-1),End=Boundary(Map,Stage);
            assert(End>Start);
            FLine Line;
            for (int I=0;I<N;++I)
                if (Posts[I]>Start) Line.Include(I,Posts[I],End);
            assert(Line.Complete());
            for (int Slot=0;Slot<Members;++Slot)
            {
                const int Index=Line.Post[Slot];
                assert(Index>=0 && Index<N && Used.insert(Index).second);
                assert(Posts[Index]>Start && Posts[Index]<End-145);
                assert(End-Posts[Index]<3200);
                if (Slot) assert(Line.Forward[Slot]<=Line.Forward[Slot-1]);
            }
        }
        assert(Used.size()==9);
    }
    assert(Survey.peek()==std::char_traits<char>::eof());
    assert(Boundary(17,1)==20000 && Boundary(21,3)==55000 && Boundary(22,1)==0);
    assert(Boundary(16,1)==0 && Boundary(2,4)==0 && Boundary(1,1)==0);
}

int main()
{
    static_assert(Scale(0)==1.f && Scale(0,true)==1.f);
    static_assert(Scale(1)==1.f && Scale(2)==1.4f && Scale(3)==1.7f);
    static_assert(Scale(1,true)==1.25f && Scale(2,true)==1.75f && Scale(3,true)==2.125f);
    static_assert(Size(2)==2 && Size(3)==3);
    FLine Test;
    Test.Include(0,400.,600);
    Test.Include(1,450.,600);
    Test.Include(2,455.,600);
    assert(!Test.Complete());
    Test.Include(3,400.,600);
    assert(Test.Complete() && Test.Post[0]==1 && Test.Post[1]==0 && Test.Post[2]==3);
    Ship();
    Field();
    std::puts("PASS 20 maps, 60 gate squads (60 strengthened epics + 120 elites), health and armor 100/140/170%, ship progression, solo scale.");
}
