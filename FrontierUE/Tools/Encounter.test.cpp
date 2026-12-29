// Standalone C++17 regression tests. No Unreal headers, game launch or player saves.
// Tools/Encounters.cjs --check separately verifies the full generated file against Unity data.
#include "../Source/Frontier/FrontierEncounterRules.h"
#include "../Source/Frontier/FrontierMissions.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string_view>
#include <vector>

namespace
{
    using namespace FrontierEncounters;
    int Map=0, Unit=-1, Case=0;
    #define REQUIRE(expr) do { if (!(expr)) { \
        std::fprintf(stderr,"FAIL line %d map %d unit %d case %d: %s\n",__LINE__,Map,Unit,Case,#expr); \
        std::exit(1); } } while (false)

    static_assert(std::size(Species)==26 && std::size(Levels)==26 && std::size(Levels[0])==FrontierMissions::Last);
    static_assert(std::size(Finals)==FrontierMissions::Last && std::size(Finals[0].Actions)==6);
    static_assert(std::size(Mix)==FrontierMissions::Last-2 && std::size(Mix[0])==8 && std::size(Canyon)==28);

    bool Near(double A,double B) { return std::abs(A-B)<1e-5; }

    void Attack(const FAttack& A,char Kind)
    {
        REQUIRE(A.Kind>=Cut && A.Kind<=Bomb && "CNSDBX"[A.Kind]==Kind);
        REQUIRE(A.Reach>0 && A.Reach<=36 && A.Power>0 && A.Power<=30);
        REQUIRE(A.Delay>0 && A.Delay<2 && A.Count>=1 && A.Count<=16);
        REQUIRE(A.Width>=0 && A.Width<=180 && A.Interval>=0 && A.Interval<=1.12f);
        REQUIRE(A.Speed>=0 && A.Speed<=62);
        REQUIRE((A.Speed>0)==(A.Kind==Shot || A.Kind==Dash));
        if (A.Kind==Blast || A.Kind==Cut || A.Kind==Dash) REQUIRE(A.Width>0);
        if (A.Kind==Nova) REQUIRE(A.Width<A.Reach);
        if (A.Kind==Dash || A.Kind==Bomb) REQUIRE(A.Count==1);
        if (A.Count>1 && A.Kind!=Shot) REQUIRE(A.Interval>0);
        if (A.Echo) REQUIRE(A.Kind==Blast && A.Cells && A.Count==2);
    }

    void Roster()
    {
        // Six distinct HP + armour progressions in Campaign.json. Speed grows by 2.4% of base per map.
        constexpr double HP[][FrontierMissions::Last]={
            {64,69,75,80,86,91,97,102,108,113,118,124,129,135,140,146,151.66667,157.33333,163,168.66667,174.33333},
            {436.8,481.8,523.8,568.8,613.2,655.2,700.2,742.2,787.2,829.2,876.6,918.6,960.6,1005.6,1047.6,1095,1139.8,1184.6,1229.4,1274.2,1319},
            {2130,2374,2623,2867,3116,3360,3600,3844,4093,4337,4586,4830,5070,5314,5563,5807,6052.66667,6298.33333,6544,6789.66667,7035.33333},
            {20240,25140,30210,35450,40870,46460,52220,58160,64270,70550,77000,83630,90430,97400,104540,111860,119352,127016,134852,142860,151040},
            {92,100,108,115,123,131,139,147,155,162,170,178,186,194,201,209,216.66667,224.33333,232,239.66667,247.33333},
            {687.6,757.2,826.8,896.4,966,1032.6,1102.2,1171.8,1241.4,1311,1375.2,1444.8,1514.4,1584,1653.6,1723.2,1792.8,1862.4,1932,2001.6,2071.2}
        };
        constexpr double Speed[]={3.76,3.25,2.56,3.44,3.25,2.56};
        constexpr int Weight[]={5,9,17,0},Threat[]={0,3,5,8},Salvage[]={50,75,100,100};
        constexpr const char* Kits[]={"CN","SD","--","BC","CS","CX","BC","NS","DC","NS","--","--","CD",
                                       "BX","CB","CN","SD","DB","SC","SB","--","SB","SN","SX","SB","SC"};
        for (Unit=0;Unit<26;++Unit)
        {
            const auto& S=Species[Unit];
            constexpr int ShapesBySpecies[]={0,0,0,0,0,0,8,0,0,0,0,0,0,1,5,0,0,0,0,3,0,7,0,0,0,0};
            REQUIRE(Shape(Unit)==ShapesBySpecies[Unit]);
            const int Rank="10302012003300101202312010"[Unit]-'0';
            REQUIRE(S.Rank==Rank && S.XP==Weight[Rank] && S.Threat==Threat[Rank] && S.Material==Salvage[Rank]);
            for (Case=0;Case<2;++Case)
            {
                const auto& A=S.Attacks[Case];
                REQUIRE(!A.Cells && !A.Echo);
                if (Rank==3) REQUIRE(!A.Count && !A.Power); // bosses use map-specific kits
                else Attack(A,Kits[Unit][Case]);
            }
            const int Profile=Unit==3?4:Unit==14?5:Rank;
            const double Base=Unit==13?2.5192:Speed[Profile];
            for (Map=1;Map<=FrontierMissions::Last;++Map)
            {
                const auto& L=Levels[Unit][Map-1];
                REQUIRE(L.Integrity==static_cast<float>(HP[Profile][Map-1]));
                REQUIRE(Near(L.Speed,Base*(1+.024*(Map-1))));
            }
            Map=0;
        }
        Unit=-1;
    }

    struct Point { double Forward,Right; };

    void Shapes()
    {
        // Independent, unordered footprints from FoeCombat.cs in units of one stride.
        const std::vector<Point> Expected[]={
            {{0,0}}, // single unmasked blast
            {{0,-.54},{0,.54}},
            {{0,0}},
            {{0,-1.86},{0,-.93},{0,0},{0,.93},{0,1.86}},
            {{-1,0},{0,-1},{0,0},{0,1},{1,0}},
            {{-1.72,0},{-.86,0},{0,0},{.86,0},{1.72,0}},
            {{0,0}},
            {{.71,0},{-.4,-.69},{-.4,.69}},
            {{0,0},{.52,-1},{-1,.8},{1.21,.58}},
            {{0,0},{1,0},{-1,0},{.5,.8660254},{-.5,.8660254},{.5,-.8660254},{-.5,-.8660254}},
            {{0,0},{0,-1.12},{0,1.12},{-1.12,-1.12},{-1.12,0},{-1.12,1.12},{1.12,-1.12},{1.12,0},{1.12,1.12}},
            {{0,-2},{0,-1},{0,0},{0,1},{0,2},{-1,0},{-2,0}},
            {{0,0},{-1,-1.35},{-1,1.35},{0,-1.35},{0,1.35},{1,-1.35},{1,1.35},{1.38,0}},
            {{0,0},{-1,0},{-2,0},{.7,-.7},{.7,.7},{1.4,-1.4},{1.4,1.4}},
            {{0,0},{1.6,0},{-1.6,0},{1,1.23},{-1,1.23},{1,-1.23},{-1,-1.23}},
            {{0,0},{.8,.8},{.8,-.8},{1.6,1.6},{1.6,-1.6},{-1,.52},{-1,-.52}},
            {{0,-2},{0,-1},{0,0},{0,1},{0,2},{1,-1},{1,0},{1,1},{2,0}},
            {{-1,-.8},{-1,.8},{0,-.8},{0,.8},{1,-.8},{1,.8}},
            {{-1.04,2},{-.52,1},{0,0},{.52,-1},{1.04,-2}},
            {{0,0},{1,1},{1,-1},{-1,-1},{-1,1}},
            {{-1,0},{-.55,-1.25},{0,0},{.45,-1.25},{1,0},{1.45,-1.25}},
            {{0,0},{1.5,0},{-1.5,0},{0,1.5},{0,-1.5}}
        };
        for (Map=0;Map<=FrontierMissions::Last;++Map)
        {
            auto Remaining=Expected[Map];
            Zones(Map,0,[&](double F,double R){
                const auto Match=std::find_if(Remaining.begin(),Remaining.end(),[&](Point P){
                    return Near(F,1.83*P.Forward) && Near(R,1.83*P.Right);
                });
                REQUIRE(Match!=Remaining.end());
                Remaining.erase(Match);
            });
            REQUIRE(Remaining.empty());
            // Every nonempty 3x3 mask overrides the base shape. Detect repeated, transposed or lost cells.
            for (Case=1;Case<512;++Case)
            {
                int Seen=0;
                Zones(Map,Case,[&](double F,double R){
                    const int Row=static_cast<int>(std::lround(F/1.74));
                    const int Col=static_cast<int>(std::lround(R/1.74));
                    REQUIRE(std::abs(Row)<=1 && std::abs(Col)<=1 && Near(F,Row*1.74) && Near(R,Col*1.74));
                    const int Cell=1<<(4+Row*3+Col);
                    REQUIRE(!(Seen&Cell));
                    Seen|=Cell;
                });
                REQUIRE(Seen==Case);
            }
        }
        Map=0;
    }

    int Mask(std::string_view Grid)
    {
        int Bits=0;
        for (char Digit:Grid) Bits|=1<<(Digit-'1');
        return Bits;
    }

    void CheckEscape(int Bits)
    {
        // Unity BossMove.Verify checks the indicated exit 1.5 radii away for both beats.
        REQUIRE((Bits&Mask("5")) && Bits<512);
        const int F=!(Bits&Mask("8"))?1:!(Bits&Mask("2"))?-1:0;
        const int R=F?0:-1;
        Zones(Map,Bits,[&](double X,double Y){ REQUIRE(std::hypot(X-1.5*F,Y-1.5*R)>1); });
    }

    void Bosses()
    {
        constexpr int IDs[]={20,2,2,11,10,10,20,20,2,11,20,20,20,20,20,20,20,20,20,11,20};
        constexpr int Sectors[]={5,5,10,6,6,8,9,10,11,12,12,12,12,12,12,12,12,12,12,12,12};
        constexpr const char* Kinds[]={"CSBD","NSBD","DBNS","SDBC","DBNS","DSBC","DBNC","DSBC",
                                       "NSBD","CBSD","DNSB","SBNC","BSNC","SBDN","SBNC","SBDC","SBNC","DNSB","BSNC","SBDN","DNSB"};
        constexpr const char* Counts[]={"2511","1731","1123","3113","1129","1621","1131","1812",
                                        "2511","2191","1271","5132","1721","8113","7122","9111","5132","1271","1721","8113","1271"};
        constexpr const char* Grids[][2]={
            {"12456","45789"},{"12589","13456"},{"456789","12358"},{"2589","123456"},
            {"13578","124569"},{"12356","1456789"},{"1258","345678"},{"345689","123457"},
            {"123579","14589"},{"14568","125789"},{"23456","1345789"},{"1345689","123589"},
            {"2578","1345679"},{"3456789","1235789"},{"12345679","13456789"},{"123578","1234567"},
            {"134578","135679"},{"234567","125689"},{"13579","134569"},{"134568","235678"},{"1235678","145679"}
        };
        constexpr std::string_view Rotations[]={"0123","40123","501423"};
        REQUIRE(PhaseFor(1)==1 && PhaseFor(.66668)==1 && PhaseFor(.66667)==2 && PhaseFor(2./3)==2);
        REQUIRE(PhaseFor(.33335)==2 && PhaseFor(.33334)==3 && PhaseFor(1./3)==3 && PhaseFor(0)==3);
        bool Seen[512]={};
        for (Map=1;Map<=FrontierMissions::Last;++Map)
        {
            const int I=Map-1;
            const auto& B=Finals[I];
            REQUIRE(B.Boss==IDs[I] && Species[B.Boss].Rank==3 && B.Sectors==Sectors[I]);
            REQUIRE(B.Indoor=="101000110101100101111"[I]-'0' && B.Optional==(Map==3 || Map>=8?2:1));
            const int Page=FrontierMissions::BossPage(Map);
            REQUIRE(IsBossPage(Page) && B.Boss==Finals[Page-26].Boss);
            for (int RGB:B.Tint) REQUIRE(RGB>=0 && RGB<=255);
            for (int C:Circuits[I]) REQUIRE(C>=-3 && C<=4);
            for (int C:SideCodes[I]) REQUIRE(C>=-3 && C<=4);
            for (Case=0;Case<6;++Case)
            {
                const auto& A=B.Actions[Case];
                Attack(A,Case<4?Kinds[I][Case]:'B');
                if (Case<4)
                {
                    REQUIRE(!A.Cells && !A.Echo && A.Count==Counts[I][Case]-'0');
                    continue;
                }
                REQUIRE(A.Cells==Mask(Grids[I][Case-4]) && !Seen[A.Cells]);
                Seen[A.Cells]=true;
                REQUIRE(A.Echo==(Case==5?B.Actions[4].Cells:0));
                REQUIRE(A.Count==Case-3 && Near(A.Interval,1.12) && Near(A.Delay,1.77) && Near(A.Reach,36));
                REQUIRE(Near(A.Width,Case==4?1.72:1.85) && A.Power==(Case==4?19:12));
                CheckEscape(A.Cells);
                if (A.Echo) CheckEscape(A.Echo);
            }
            for (int Phase=1;Phase<=3;++Phase)
            {
                const auto Cycle=Rotations[Phase-1];
                for (Case=0;Case<120;++Case)
                {
                    const int Index=Technique(Phase,Case);
                    REQUIRE(Index==Cycle[Case%Cycle.size()]-'0');
                    REQUIRE(B.Actions[Index].Count>0);
                }
            }
        }
        Map=0;
    }

    int Quota(int N)
    {
        const double Share=Finals[Map-1].Indoor?.8:.3;
        return static_cast<int>(std::lround(Share*N));
    }

    int Place(FPopulation& Pop,int Pick,bool Upper)
    {
        Unit=Pick;
        REQUIRE(Unit>=0 && Unit<26 && Species[Pick].Rank<3);
        const int N=Pop.Occupied+1, Prior=Pop.Robots;
        const int Chosen=Pop.Select(Pick,Upper);
        REQUIRE(Chosen>=0 && Chosen<26 && Species[Chosen].Rank==Species[Pick].Rank);
        REQUIRE(Pop.Occupied==N && Pop.Robots==Prior+int(Chosen>=19));
        // A living indoor boss already holds the first slot. A single robot cannot fill two slots.
        if ((Map==10 || Map==20) && N==2) REQUIRE(Quota(N)==2 && Pop.Robots==1);
        else REQUIRE(Pop.Robots==Quota(N));
        if (Upper)
        {
            constexpr int Allowed[]={18,3,9,1,6,14,16,4,17,25,21,24,19,22};
            REQUIRE(std::find(std::begin(Allowed),std::end(Allowed),Chosen)!=std::end(Allowed));
            for (const auto& A:Species[Chosen].Attacks) REQUIRE(A.Kind!=Bomb);
        }
        else if ((Chosen>=19)==(Pick>=19)) REQUIRE(Chosen==Pick);
        Unit=-1;
        return Species[Chosen].XP;
    }

    int Khepri()
    {
        constexpr int IDs[]={3,5,6,18,9,7,3,0,8,4,13,1,14,6,9,5,18,15,17,3,5,0,15,18,6,12,8,1};
        constexpr int Groups[]={0,1,1,1,0,0,2,2,2,0,4,3,4,3,4,3,4,3,0,5,6,5,6,5,6,5,6,5};
        int Members[7]={},Leaders[7]={},Weight=0;
        FPopulation Pop(2);
        for (Case=0;Case<28;++Case)
        {
            const int Id=Canyon[Case][0], Team=Canyon[Case][1];
            REQUIRE(Id==IDs[Case] && Team==Groups[Case]);
            ++Members[Team];
            Leaders[Team]+=int(Species[Id].Rank==1);
            REQUIRE(!Team || Species[Id].Rank<2);
            Weight+=Place(Pop,Id,false);
        }
        REQUIRE(Members[0]==5 && Leaders[0]==0);
        for (int Team=1;Team<=6;++Team)
            REQUIRE(Members[Team]>=3 && Members[Team]<=5 && Leaders[Team]==1);
        REQUIRE(Pop.Occupied==29 && Pop.Robots==9 && Weight==200);
        return Weight;
    }

    void Squads()
    {
        const auto& R=Mix[Map-3];
        bool Seen[26]={};
        for (int I=0;I<8;++I)
        {
            REQUIRE(R[I]>=0 && R[I]<26 && !Seen[R[I]]);
            Seen[R[I]]=true;
            REQUIRE(Species[R[I]].Rank==(I<4?0:I<6?1:2));
        }
        // Model rejected pads by exercising every remaining group size, including one or two sentries.
        for (Case=1;Case<Finals[Map-1].Sectors;++Case)
        {
            for (int Count=1;Count<=32;++Count)
            {
                const bool Epic=Count>=4 && Case%2==0;
                const int Squad=std::min(Count-int(Epic),3+(Map+Case)%3);
                FPopulation Pop(Map);
                int Leaders=0,Epics=0;
                for (int I=0;I<Count;++I)
                {
                    const int Pick=Preferred(Map,Case,I,Count);
                    const bool Captain=Count>=3 && I==Squad/2;
                    const bool Lone=Epic && I==Count-1;
                    REQUIRE(Pick==R[Captain?4+Case%2:Lone?6+(Case/2)%2:(Case+I)%4]);
                    Leaders+=int(Species[Pick].Rank==1);
                    Epics+=int(Species[Pick].Rank==2);
                    Place(Pop,Pick,I%3==0);
                }
                REQUIRE(Leaders==int(Count>=3) && Epics==int(Epic));
            }
        }
    }

    void Experience(int Weight)
    {
        // Kill budgets after subtracting the separately awarded boss XP.
        constexpr int Budgets[]={255,349,459,587,731,893,1071,1267,1479,1709,1955,2219,2499,2797,3111,3443,3791,4157,4539,4939,5355};
        const int Budget=Budgets[Map-1];
        REQUIRE(XP(Budget,0,1)==0 && XP(Budget,-1,1)==0 && XP(Budget,Weight,-1)==0);
        REQUIRE(XP(Budget,Weight,Weight+1)==Budget && XP(0,Weight,Weight)==0);
        int Previous=0;
        for (Case=0;Case<=Weight;++Case)
        {
            const int Award=XP(Budget,Weight,Case);
            REQUIRE(Award>=Previous && Award<=Budget);
            REQUIRE(Award==std::lround(double(Budget)*Case/Weight));
            Previous=Award;
        }
        REQUIRE(Previous==Budget && XP(Budget,2,1)==(Budget+1)/2);
    }

    void Populations()
    {
        for (Map=1;Map<=FrontierMissions::Last;++Map)
        {
            for (Case=0;Case<=1000;++Case) REQUIRE(RobotCount(Map,Case)==Quota(Case));
            if (Map>=3) Squads();
            if (Map==2) Experience(Khepri());
            for (bool Upper:{false,true})
            {
                FPopulation Pop(Map);
                REQUIRE(Pop.Occupied==(Map==3?2:1));
                REQUIRE(Pop.Robots==int(Finals[Map-1].Boss>=19)+int(Map==3));
                int Weight=0;
                for (Case=0;Case<10;++Case)
                    for (int Id=0;Id<26;++Id)
                        if (Species[Id].Rank<3) Weight+=Place(Pop,Id,Upper);
                Experience(Weight);
            }
        }
    }
}

int main()
{
    Roster();
    Shapes();
    Bosses();
    Populations();
    std::puts("PASS: 26 species x 21 levels (including fixture 16), 44 unit attacks, 126 boss attacks, 3 rotations, 21 zone layouts,");
    std::puts("      511 masks per layout, 42 special patterns + 21 echoes, populations, 28 Canyon posts and XP.");
}
