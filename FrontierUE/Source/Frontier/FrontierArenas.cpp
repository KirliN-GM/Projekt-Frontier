#include "FrontierArenas.h"
#include "FrontierGame.h"
#include "FrontierHabitatView.h"
#include "FrontierJetSurface.inl"
#include "FrontierRuinsFX.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace FrontierArenas
{
namespace Detail
{
    constexpr int32 W=25,H=15;
    constexpr double Radius=39.;
    constexpr int32 Cell(int32 X,int32 Y){return (Y+7)*W+X+12;}
    static int32 Cell(FVector P)
    {
        return Cell(FMath::Clamp(FMath::RoundToInt(P.X/200.),-12,12),FMath::Clamp(FMath::RoundToInt(P.Y/200.),-7,7));
    }
    static FVector Node(int32 I){return FVector((I%W-12)*200.,(I/W-7)*200.,FloorZ);}
    static int32 Side(int32 N){return ((N-1)%5==1 || (N-1)%5==3)?1:-1;}
    struct FTitle {const TCHAR* PL; const TCHAR* EN;};
    constexpr FTitle Names[]={
        {TEXT("Dok Trzynasty"),TEXT("Dock Thirteen")},{TEXT("Wrota Junony"),TEXT("Juno Gate")},
        {TEXT("Suchy basen"),TEXT("Drydock")},{TEXT("Przesmyk"),TEXT("The Narrows")},{TEXT("Złomowisko"),TEXT("Salvage Yard")},
        {TEXT("Rafineria"),TEXT("Refinery")},{TEXT("Rdzawy szyb"),TEXT("Rust Shaft")},{TEXT("Węzłownia"),TEXT("The Junction")},
        {TEXT("Dwie turbiny"),TEXT("Twin Turbines")},{TEXT("Palenisko"),TEXT("Furnace")},
        {TEXT("Skład helu"),TEXT("Helium Depot")},{TEXT("Śluza zero"),TEXT("Airlock Zero")},{TEXT("Biały rowek"),TEXT("White Trench")},
        {TEXT("Stacja szronu"),TEXT("Frost Station")},{TEXT("Kriokomora"),TEXT("Cryochamber")},
        {TEXT("Dzielnica echa"),TEXT("Echo District")},{TEXT("Stary targ"),TEXT("Old Market")},
        {TEXT("Zaułek Hery"),TEXT("Hera Alley")},{TEXT("Martwy sektor"),TEXT("Dead Sector")},{TEXT("Plac buntu"),TEXT("Riot Square")},
        {TEXT("Kopalnia jonów"),TEXT("Ion Mine")},{TEXT("Spalona ziemia"),TEXT("Scorched Earth")},
        {TEXT("Bramy pieca"),TEXT("Kiln Gates")},{TEXT("Kamieniołom"),TEXT("Quarry")},{TEXT("Pogorzelisko"),TEXT("Afterburn")},
        {TEXT("Katedra fal"),TEXT("Wave Cathedral")},{TEXT("Linia burzy"),TEXT("Squall Line")},
        {TEXT("Rdzeń orbitalny"),TEXT("Orbital Core")},{TEXT("Akcelerator"),TEXT("Accelerator")},
        {TEXT("Ostatni bastion"),TEXT("Last Bastion")}
    };
    constexpr FTitle Skies[]={
        {TEXT("Deszcz"),TEXT("Rain")},{TEXT("Pył pustynny"),TEXT("Dust gusts")},
        {TEXT("Śnieżyca"),TEXT("Snowfall")},{TEXT("Mgła"),TEXT("Drifting mist")},
        {TEXT("Popiół"),TEXT("Ember storm")},{TEXT("Burza jonowa"),TEXT("Ion storm")}
    };
    static_assert(UE_ARRAY_COUNT(Names)==Count && UE_ARRAY_COUNT(Skies)==WeatherCount);
    struct FStroke {int8 X,Y,Dx,Dy;};
    // Survey the west half in two-metre cells, then turn the entire half 180 degrees.
    // These six silhouettes have distinct choke points and flanking lanes.
    constexpr FStroke Outer[6][8]={
        {{-10,-6,0,3},{-10,2,0,4},{-9,2,2,0},{-8,0,0,1},{-6,-1,2,0},{-6,5,3,0},{-4,2,1,0},{-1,3,0,3}},
        {{-10,-4,2,0},{-8,-4,0,2},{-10,1,3,0},{-8,4,0,3},{-6,-7,0,2},{-5,0,0,3},{-3,-3,3,0},{-2,5,0,2}},
        {{-10,-6,0,4},{-10,3,0,3},{-9,-2,2,0},{-7,1,2,0},{-7,6,3,0},{-5,-3,0,3},{-2,-3,0,1},{-2,3,2,0}},
        {{-10,-5,2,0},{-10,3,2,0},{-9,-2,0,4},{-7,0,2,0},{-5,2,0,4},{-4,-6,0,3},{-2,-2,1,0},{-2,5,0,1}},
        {{-10,-7,0,3},{-10,1,0,4},{-8,-2,1,0},{-8,3,2,0},{-6,-1,0,2},{-5,-6,3,0},{-4,3,0,3},{-1,2,0,3}},
        {{-10,-5,0,2},{-10,3,2,0},{-9,-2,1,0},{-8,0,0,1},{-7,6,3,0},{-5,-5,0,3},{-4,1,2,0},{-3,4,0,3}}
    };
    constexpr FStroke Gates[5][4]={
        {{-10,0,0,0},{-7,-3,2,0},{-3,0,0,2},{0,-7,0,1}},
        {{-8,0,2,0},{-4,-2,0,2},{-3,3,0,2},{0,-4,0,1}},
        {{-9,0,1,0},{-6,-1,0,3},{-3,-6,0,2},{0,-3,0,1}},
        {{-10,-1,0,1},{-7,3,3,0},{-2,-3,0,2},{0,-6,0,3}},
        {{-7,0,0,2},{-5,-4,0,3},{-2,0,0,3},{0,-5,0,1}}
    };
    template<class Visitor>
    void Adjacent(int32 N,Visitor&& Visit)
    {
        if(N%W>0) Visit(N-1);
        if(N%W<W-1) Visit(N+1);
        if(N>=W) Visit(N-W);
        if(N<W*(H-1)) Visit(N+W);
    }
    static bool Connected(const TArray<uint8>& Grid)
    {
        int32 Pending[FLayout::Cells],Tail=1;
        bool Seen[FLayout::Cells]={};
        Pending[0]=Cell(0,0);Seen[Pending[0]]=true;
        for(int32 I=0;I<Tail;++I)
            Adjacent(Pending[I],[&](int32 J){
                if(!Seen[J] && Grid[J]==FLayout::Deck){Seen[J]=true;Pending[Tail++]=J;}
            });
        for(int32 I=0;I<FLayout::Cells;++I) if(!Seen[I] && Grid[I]==FLayout::Deck)return false;
        return true;
    }
}
FString FLayout::Name(bool English) const
{
    const auto& N=Detail::Names[Number-1];return English?N.EN:N.PL;
}
FString FLayout::WeatherName(bool English) const
{
    const auto& N=Detail::Skies[Weather];return English?N.EN:N.PL;
}
FVector FLayout::Spawn(int32 Team,int32 Slot) const
{
    const int32 S=Team==0?-1:1;
    constexpr int32 Yaw[5]={0,2,-2,4,-4};
    return FVector(2350.*S,Yaw[FMath::Clamp(Slot,0,4)]*200.*S,FloorZ);
}
FVector FLayout::Point(int32 Index) const
{
    const double K=FMath::Clamp(Index,0,2)-1.;
    return FVector(800.*K,-Detail::Side(Number)*K*(600.+200.*((Number-1)%3)),FloorZ);
}
FVector FLayout::Flag(int32 Team) const{return FVector(Team==0?-2100.:2100.,0.,FloorZ);}
FVector FLayout::Barrel(int32 Index) const{return Supply.IsValidIndex(Index)?Supply[Index]:FVector(0,0,FloorZ+60.);}
void FLayout::Build(int32 Id)
{
    using namespace Detail;
    Number=FMath::Clamp(Id,1,Count);
    Weather=(Number-1)/5;
    const int32 Style=(Number-1)%5;
    const int32 S=Side(Number);
    Blocks.Reset();Supply.Reset();
    Kind.Init(Deck,Cells);
    bool Keep[Cells]={};
    for(int32 J=0;J<Cells;++J)
    {
        const FVector C=Node(J);
        Keep[J]=FMath::Abs(C.X)>=2200 || FVector::DistSquared2D(C,Point(0))<90000. ||
             FVector::DistSquared2D(C,Point(2))<90000. || FVector::DistSquared2D(C,Point(1))<90000. ||
             FVector::DistSquared2D(C,Flag(0))<90000. || FVector::DistSquared2D(C,Flag(1))<90000.;
    }
    // Raised firing galleries have opposed ladders. Keep the two landings clear.
    for(int32 T:{-1,1})
    {
        auto PlatformAt=[&](int32 X,int32 Y,bool North,int32 Length)
        {
            const int32 Ex=North?0:Length,Ey=North?Length:0;
            for(int32 K=-Length-1;K<=Length+1;++K)
            {
                const int32 J=Cell(X+(North?0:K),Y+(North?K:0));
                Keep[J]=true;
                if(FMath::Abs(K)<=Length)Kind[J]=Platform;
            }
            FBlock B;
            B.Min=Node(Cell(X-Ex,Y-Ey))-FVector(100,100,0);
            B.Max=Node(Cell(X+Ex,Y+Ey))+FVector(100,100,185.+Style*12.);
            B.AlongY=North;B.Raised=true;B.Ladder=North?X*200.:Y*200.;
            Blocks.Add(B);
        };
        PlatformAt(7*T,-4*S*T,Style%2!=0,1);
        PlatformAt(2*T,5*S*T,Style==2,1);
    }
    auto Paint=[&](FStroke A)
    {
        for(int32 I=0;I<=A.Dx+A.Dy;++I)
        {
            int32 X=A.X+(A.Dx?I:0),Y=(A.Y+(A.Dy?I:0))*(Style==3 || Style==4?-1:1);
            const int32 J=Cell(X,Y),K=Cells-1-J;
            if(Keep[J] || Kind[J]!=Deck)continue;
            Kind[J]=Kind[K]=Wall;
            if(!Connected(Kind)) Kind[J]=Kind[K]=Deck;
        }
    };
    for(auto Item:Gates[Style])Paint(Item);
    for(auto Item:Outer[Weather])Paint(Item);

    // Batch collinear tiles. The same extents feed collision, visibility and art.
    bool Done[Cells]={};
    for(int32 J=0;J<Cells;++J)
    {
        if(Done[J] || Kind[J]!=Wall)continue;
        int32 A=0,B=0;
        while(J%W+A+1<W && !Done[J+A+1] && Kind[J+A+1]==Wall)++A;
        while(J+W*(B+1)<Cells && !Done[J+W*(B+1)] && Kind[J+W*(B+1)]==Wall)++B;
        const int32 Stride=A>=B?1:W,Length=FMath::Max(A,B);
        for(int32 K=0;K<=Length;++K) Done[J+K*Stride]=true;
        FBlock Block;
        Block.Min=Node(J)-FVector(100.,100.,0.);
        Block.Max=Node(J+Length*Stride)+FVector(100.,100.,285.+15.*Style);
        Block.AlongY=Stride==W;Blocks.Add(Block);
    }
    for(int32 K=0;K<2;++K)
    {
        double Best=1.e30;FVector At=FVector::ZeroVector;
        const FVector Desired=FVector(K?-505.:-1510.,K?S*850.:-S*310.,FloorZ);
        for(int32 J=0;J<Cells;++J)
        {
            FVector C=Node(J);
            if(Kind[J]!=Deck || Keep[J] || C.X>-200. || C.X<-1850.)continue;
            if(K && FVector::DistSquared2D(Supply[0],C)<400.*400.)continue;
            int32 Neighbours=0;Adjacent(J,[&](int32 Q){if(Kind[Q]==Wall)++Neighbours;});
            const double Score=FVector::DistSquared2D(Desired,C)+(Neighbours==1?0.:60000.);
            if(Score<Best){At=C;Best=Score;}
        }
        Supply.Add(At+FVector(0.,0.,60.));
        Supply.Add(FVector(-At.X,-At.Y,FloorZ+60.));
    }
    // All first hops computed once. Sideways drops are legal for the player.
    // Bots use both ends of a ladder so the reverse route stays traversable.
    Paths.Init(-1,Cells*Cells);
    auto Allowed=[&](int32 A,int32 B)
    {
        if(Kind[B]==Wall)return false;
        if(Kind[A]==Deck && Kind[B]==Deck)return true;
        const int32 P=Kind[A]==Platform?A:B;
        const FVector N=Node(P);
        for(const auto& Block:Blocks)
        {
            if(!Block.Raised)break;
            if(N.X>Block.Min.X && N.X<Block.Max.X && N.Y>Block.Min.Y && N.Y<Block.Max.Y)
                return Block.AlongY==(FMath::Abs(A-B)==W);
        }
        return false;
    };
    int32 Queue[Cells];
    for(int32 Goal=0;Goal<Cells;++Goal)
    {
        if(Kind[Goal]==Wall)continue;
        int16* Step=Paths.GetData()+Cells*Goal;
        Step[Goal]=int16(Goal);
        int32 Tail=1;Queue[0]=Goal;
        for(int32 Head=0;Head<Tail;++Head)
        {
            const int32 A=Queue[Head];
            Adjacent(A,[&](int32 B){
                if(Step[B]<0 && Allowed(A,B)){Step[B]=int16(A);Queue[Tail++]=B;}
            });
        }
    }
}
FVector FLayout::Waypoint(FVector Feet,FVector Goal) const
{
    if(Feet.ContainsNaN() || Goal.ContainsNaN() || Paths.Num()!=Cells*Cells)return Feet;
    const int32 Here=Detail::Cell(Feet),Dest=Detail::Cell(Goal);
    const int32 Next=Paths[Cells*Dest+Here];
    if(Next<0)return Feet;
    if(Here==Dest)return Goal;
    const FVector Mid=Detail::Node(Here),End=Detail::Node(Next);
    const bool North=End.X==Mid.X;
    // Settle into a turn before crossing the next cell boundary.
    if(FMath::Abs(North?Feet.X-Mid.X:Feet.Y-Mid.Y)>42.)return Mid;
    return End;
}

FVector FLayout::Move(FVector Feet,FVector Delta) const
{
    using namespace Detail;
    if(Feet.ContainsNaN() || Delta.ContainsNaN())return Feet;
    Delta.Z=0.;
    const int32 Steps=FMath::CeilToInt(FMath::Min(6000.,Delta.Size2D())/19.);
    if(!Steps)return Feet;
    Delta=Delta.GetClampedToMaxSize(6000.)/Steps;
    const auto Attempt=[&](double X,double Y)
    {
        const double TX=FMath::Clamp(X,Radius-2500.,2500.-Radius),TY=FMath::Clamp(Y,Radius-1500.,1500.-Radius);
        double Z=FloorZ;
        for(const auto& B:Blocks)
        {
            if(TX<=B.Min.X-100. || TX>=B.Max.X+100. || TY<=B.Min.Y-100. || TY>=B.Max.Y+100.)continue;
            const double Gap=FMath::Max(FMath::Max(B.Min.X-TX,TX-B.Max.X),FMath::Max(B.Min.Y-TY,TY-B.Max.Y));
            if(!B.Raised){if(Gap<Radius)return;continue;}
            // The final metre outside each end is a climb volume. A normal
            // forward command moves the pilot up successive rungs, no teleport.
            const double End=B.AlongY?FMath::Max(B.Min.Y-TY,TY-B.Max.Y):FMath::Max(B.Min.X-TX,TX-B.Max.X);
            const double Offset=FMath::Abs((B.AlongY?TX:TY)-B.Ladder);
            if(End>=0. && Offset<=54.)
            {
                Z=FMath::Max(Z,FloorZ+(B.Max.Z-FloorZ)*(1.-End*.01));
                continue;
            }
            if(Gap<Radius)
            {
                if(Feet.Z<B.Max.Z-1. && !(Offset<=54. && End>=-20. && Feet.Z>FloorZ+.70*(B.Max.Z-FloorZ)))return;
                Z=FMath::Max(Z,B.Max.Z);
            }
        }
        Feet=FVector(TX,TY,Z);
    };
    for(int32 I=0;I<Steps;++I)
    {
        if(Delta.X!=0.) Attempt(Feet.X+Delta.X,Feet.Y);
        if(Delta.Y!=0.) Attempt(Feet.X,Feet.Y+Delta.Y);
    }
    return Feet;
}

bool FLayout::Clear(FVector From,FVector To) const
{
    if(From.ContainsNaN() || To.ContainsNaN())return false;
    const FVector V=To-From;
    for(const auto& B:Blocks)
    {
        double Near=0.,Far=1.;
        for(int32 K=0;K<3;++K)
        {
            if(FMath::Abs(V[K])<1.e-6)
            {
                if(From[K]<=B.Min[K] || From[K]>=B.Max[K]){Far=-1.;break;}
                continue;
            }
            const double A=(B.Min[K]-From[K])/V[K],C=(B.Max[K]-From[K])/V[K];
            Near=FMath::Max(Near,FMath::Min(A,C));
            Far=FMath::Min(Far,FMath::Max(A,C));
            if(Near>=Far)break;
        }
        if(Near<Far)return false;
    }
    return true;
}

#include "FrontierArenasView.inl"
}
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierArenasTests.inl"
#endif
