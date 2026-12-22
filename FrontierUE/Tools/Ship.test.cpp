// Build with MSVC /std:c++17 or newer. No engine launch or user data needed.
#include "../Source/Frontier/FrontierShipRules.h"
#include "../Source/Frontier/FrontierShipRegent.h"
#include <cstdlib>
#include <cstdio>
#include <initializer_list>

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr,"FAIL at line %d: %s\n",__LINE__,#expr); std::exit(1); } } while (false)

namespace
{
    using namespace FrontierShip;
    using R=FRegent;

    constexpr bool Sortie(bool Side,bool TerminalFirst)
    {
        FProgress Run;
        if (Run.Complete(false) || Run.Complete(true) || Run.EnterBridge() || Run.Defeat(1) ||
            Run.Defeat(4) || Run.Extract(true,3)) return false;
        for (int I=0; I<4; ++I)
        {
            if (I==1 && Side && !Run.Complete(true)) return false;
            if (I==2 && TerminalFirst && !Run.Complete(false)) return false;
            for (int N=0;N<Guards[I];++N)
            {
                if (Run.Open(I) || !Run.Defeat(I)) return false;
            }
            if (Run.Defeat(I)) return false;
            if (I==2 && !TerminalFirst)
            {
                if (Run.Open(2) || Run.Defeat(3) || Run.EnterBridge() || !Run.Complete(false)) return false;
            }
            if (!Run.Open(I)) return false;
        }
        if (Run.Defeat(4) || !Run.EnterBridge() || Run.EnterBridge() || Run.Open(3) || Run.Complete(true) ||
            Run.Complete(false) || Run.Side!=Side || Run.Extract(true,3)) return false;
        if (!Run.Defeat(4) || Run.Defeat(4) || Run.Extract(true,1.f) || Run.Extract(false,.2f) || Run.Extraction>0) return false;
        if (Run.Extract(true,1.f) || !Run.Extract(true,.5f) || Run.Extract(true,9.f)) return false;
        return Run.Paid && Run.Main;
    }
    static_assert(Sortie(false,false) && Sortie(true,false) && Sortie(false,true) && Sortie(true,true));
    static_assert(R::Stage(.67f)==1 && R::Stage(2.f/3)==2 && R::Stage(.34f)==2 && R::Stage(1.f/3)==3);

    void Panels()
    {
        FCircuit Board;
        Board.Check();
        REQUIRE(Board.Optimal==3 && Board.Powered==1);
        // 3 straight tiles, 3 elbows = 2^3 * 4^3 = 512 distinct configurations.
        for (int Pattern=0;Pattern<512;++Pattern)
        {
            FCircuit Tile;
            int Digits=Pattern;
            for (int I=0;I<Tile.Count();++I)
            {
                auto& Cell=Tile.Cells[I];
                const int N=Cell==10 || Cell==5?2:4;
                for (int K=0;K<Digits%N;++K) Cell=FCircuit::Rotate(Cell);
                Digits/=N;
            }
            Tile.Check();
            const int Minimum=Tile.Optimal;
            REQUIRE(Minimum<99);
            while (Tile.Optimal)
            {
                const int Previous=Tile.Optimal;
                REQUIRE(Tile.Turn(Tile.Next) && Tile.Optimal==Previous-1);
            }
            REQUIRE(Tile.Turns==Minimum && (Tile.Powered&33)==33 && !Tile.Turn(1));
        }
        // See CircuitPanel.Setup. In addition to the complete 3x2 search,
        // cover 4096 reproducible rotations of every larger grid.
        const int Shortest[]={3,5,8,12};
        unsigned State=713;
        for (int Level=1;Level<=4;++Level)
        {
            Board.Open(Level);
            REQUIRE(Board.Optimal==Shortest[Level-1] && Board.Turns==0);
            REQUIRE(!Board.Turn(Board.Count()));
            for (int Case=0;Case<(Level==1?1:4096);++Case)
            {
                Board.Open(Level);
                for (int I=0;I<Board.Count();++I)
                {
                    State=1664525u*State+1013904223u;
                    for (int N=int(State>>30);N>0;--N) Board.Cells[I]=FCircuit::Rotate(Board.Cells[I]);
                }
                Board.Check();
                const int Remaining=Board.Optimal;
                REQUIRE(Remaining<=Board.Count()*3);
                while (Board.Optimal)
                {
                    const int Previous=Board.Optimal;
                    REQUIRE(Board.Turn(Board.Next));
                    REQUIRE(Board.Optimal==Previous-1);
                }
                REQUIRE(Board.Turns==Remaining);
                REQUIRE((Board.Powered&(1<<(Board.Input*Board.Columns)))!=0);
                REQUIRE((Board.Powered&(1<<((Board.Output+1)*Board.Columns-1)))!=0);
            }
        }
        for (int Level=1;Level<=3;++Level)
        for (int F=0;F<=8;++F) for (int G=0;G<=8;++G)
        for (int Phase=0;Phase<=(Level==1?0:8);++Phase)
        {
            FReceiver Radio;
            Radio.Open(Level);
            Radio.Dial[0]=F;
            Radio.Dial[1]=G;
            if (Level>1) Radio.Dial[2]=Phase;
            else REQUIRE(!Radio.Step(4) && !Radio.Step(5));
            while (Radio.Error())
            {
                const int Previous=Radio.Error();
                REQUIRE(Radio.Step(Radio.Assist()) && Radio.Error()+1==Previous);
            }
            constexpr int Frequency[]={480,420,660}, Gain[]={70,50,80}, Angle[]={0,30,-30};
            REQUIRE(FReceiver::Hz(Radio.Dial[0])==Frequency[Level-1]);
            REQUIRE(FReceiver::Gain(Radio.Dial[1])==Gain[Level-1]);
            REQUIRE(FReceiver::Phase(Radio.Dial[2])==Angle[Level-1]);
            REQUIRE(!Radio.Step(1));
        }
    }

    void Regent()
    {
        const FPoint Start{800,20200}, Aim{800,19800};
        const FPoint Back{800,19550}, Ahead{800,20050};
        R B;
        B.Tick(.6f,1);
        REQUIRE(B.Begin(Start,Aim) && B.Attack==R::Drill);
        const auto Blade=B.Blade();
        REQUIRE(B.Hits(Aim,0) && !B.Hits(Start+B.Axis.Right()*200.,0) && !B.Hits(Aim,90));
        B.Tick(1,.62f);
        B.Release();
        REQUIRE(B.Phase==1 && B.Beat==1 && B.Delay>0 && B.Blade().Dot(Blade)<.8);
        B.Tick(.24f,.62f);
        B.Release();
        REQUIRE(B.Attack==R::Rest);
        B.Tick(.02f,.62f);
        REQUIRE(B.Phase==2 && B.Transition>0 && !B.Begin(Start,Aim));
        B.Tick(2,.62f);
        REQUIRE(B.Begin(Start,Aim) && B.Attack==R::Crown && B.ZoneCount==5);
        REQUIRE(!B.Hits(Back,0) && B.Hits(Ahead,0) && B.Hits(Aim,0));
        B.Tick(2,.31f);
        B.Release();
        B.Tick(.01f,.31f);
        REQUIRE(B.Phase==3);
        B.Tick(2,.31f);
        REQUIRE(B.Begin(Start,Aim) && B.Attack==R::Decree && B.ZoneCount==5);
        REQUIRE(B.Hits(Back,0) && !B.Hits(Ahead,0) && B.Hits(Aim,0));
        B.Tick(2,.31f);
        B.Release();
        REQUIRE(B.Beat==1 && B.Attack==R::Decree && B.Lock.X==Aim.X && B.Lock.Y==Aim.Y);
        REQUIRE(!B.Hits(Back,0) && B.Hits(Ahead,0) && B.Hits(Aim,0));
        B.Tick(1.13f,.31f);
        B.Release();
        REQUIRE(B.Attack==R::Rest && B.Recoil>0);

        R Volley;
        Volley.Tick(1.f,1);
        REQUIRE(!Volley.Begin(Start,Back)); // too far for the opening drill
        Volley.Tick(2.f,1);
        REQUIRE(Volley.Begin(Start,Back) && Volley.Attack==R::Rivets);
        Volley.Tick(.85f,.2f);
        Volley.Release();
        REQUIRE(Volley.ShotCount==5 && Volley.Phase==1);
        Volley.Tick(3,.2f);
        REQUIRE(Volley.Phase==1 && !Volley.Begin(Start,Back)); // no phase switch before live rounds settle
        const auto Centre=Volley.Bolts[2];
        REQUIRE(R::HitsBolt(Centre,600,Aim,0) && !R::HitsBolt(Centre,100,Aim,0) &&
            !R::HitsBolt(Centre,600,Aim,140) && !R::HitsBolt(Volley.Bolts[0],600,Aim,0));
        Volley.ShotCount=0;
        Volley.Tick(.01f,.2f);
        REQUIRE(Volley.Phase==3 && Volley.Transition>0);

        R Pair;
        Pair.Cursor=2;
        Pair.Tick(1,1);
        REQUIRE(Pair.Begin(Start,Aim) && Pair.Attack==R::Magnets && Pair.ZoneCount==2);
        REQUIRE(Pair.Hits(Aim,0) && !Pair.Hits(Back,0));
        Pair.Tick(1.4f,1);
        Pair.Release();
        Pair.Tick(1.2f,1);
        REQUIRE(Pair.Begin(Start,Back) && Pair.Attack==R::Ram);
        REQUIRE(Pair.HitsRam(Start,250,Aim,0) && !Pair.HitsRam(Start,600,Aim,200) &&
            !Pair.HitsRam(Start,650,Aim+FPoint{210,0},0));
    }

    void Cadence()
    {
        for (int Frames:{10,30,60,120})
        {
            R B;
            const float Dt=1.f/Frames;
            int Seen[7]{}, Echo=0;
            int Sequence[20]{}, Number=0;
            for (int T=0;T<Frames*110;++T)
            {
                const float Integrity=Number<4 ? 1.f:Number<9 ? .66f:.3f;
                B.Tick(Dt,Integrity);
                if (B.Begin({0,0},{350,0}))
                {
                    if (Number<20) Sequence[Number]=B.Attack;
                    ++Number;
                    ++Seen[B.Attack];
                }
                if (B.Attack!=R::Rest && B.Delay<=0)
                {
                    if (B.Beat && B.Attack==R::Decree) ++Echo;
                    if (B.Attack==R::Ram)
                    {
                        B.Travel+=Dt*R::Get(R::Ram).Speed;
                        if (B.Travel>=B.Distance) B.Finish();
                    }
                    else B.Release();
                }
                if (B.ShotCount && (B.Bolts[0].Left-=Dt*R::Get(R::Rivets).Speed)<0) B.ShotCount=0;
            }
            for (int I=1;I<=6;++I) REQUIRE(Seen[I]>0);
            REQUIRE(Seen[R::Decree]>=2 && Echo>=2);
            const int Expected[15]={1,2,3,4,5,1,2,3,4,6,1,2,5,3,4};
            for (int I=0;I<15;++I) REQUIRE(Sequence[I]==Expected[I]);
        }
    }
}

int main()
{
    Panels();
    Regent();
    Cadence();
    std::puts("PASS ship: 4 mission routes, 12800 circuit trials, 1539 receiver states, 3 Regent phases at 10/30/60/120 fps");
}
