#include "../Source/Frontier/FrontierForge.h"
#include "../Source/Frontier/FrontierCargo.h"
#include <array>
#include "../Source/Frontier/FrontierRewards.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
struct Item
{
    int Id=0,ArmorType=-1,Weight=0,Grade=3,Stars=1,RoleMask=0,SideMask=0;
    int SourceMap=0,BonusSeed=0;
    int Rank=0,Fitting=0,Livery=0,RequiredLevel=1,Type=0;
    bool bFavorite=false,bPending=false;
    int Slot() const { return Type; }
};
int main()
{
    using namespace FrontierForge;
    Item Bag[2]{};
    auto& A=Bag[0]; auto& B=Bag[1];
    const auto Ask=[&](int Op,int Target=0,int Armory=20,int Stockpile=200)
    {return Evaluate(Bag,2,0,Op,Target,Armory,Stockpile,0,100,true);};
    int Orders=0;
    for (int Slot=0;Slot<22;++Slot)
    {
        A.Type=B.Type=Slot;
        for(int G=0;G<6;++G) for(int S=0;S<=5;++S)
        {
            A.Grade=B.Grade=G;
            A.Stars=B.Stars=S;
            const auto Q=Ask(Fuse);
            assert(Q.Available()==(G>=3 && S>=1 && S<5));
            if (Q.Available()) assert(Q.Donor==1 && Q.Desired==S+1);
            const auto R=Ask(Recycle);
            assert(R.Available()==(Slot==0 || Slot>=16));
            if(R.Available())assert(R.Units==(G>=3?3:2)+(S>1?S-1:0));
            Orders+=2;
        }
    }
    A=Item{}; B=Item{};
    A.SourceMap=3; A.BonusSeed=11;
    B.SourceMap=10; B.BonusSeed=17;
    assert(Ask(Fuse).Reason==Spare);
    A.SourceMap=10;
    assert(Ask(Fuse).Available());
    A.BonusSeed=B.BonusSeed;
    assert(Ask(Fuse).Available());
    B.SourceMap=3;
    assert(Ask(Fuse).Available());
    A=Item{}; B=Item{};
    const auto Reserved=[](int){ return true; };
    assert(Evaluate(Bag,2,0,Fuse,0,20,100,0,100,false,Reserved).Reason==Spare);
    assert(Evaluate(Bag,2,0,Recycle,0,20,100,0,100,false,Reserved).Reason==InPreset);
    assert(Evaluate(Bag,2,0,Improve,0,20,100,0,100,false,Reserved).Available());
    for(int R=0;R<20;++R) for (int L=0;L<=20;++L)
    {
        A.Rank=R;
        const auto Q=Ask(Improve,0,L);
        assert(Q.Available()==(L>R) && Q.Desired==R+1 && Q.Cost==3+R*2);
        assert(!Ask(Improve,0,L,Q.Cost-1).Available());
        Orders+=2;
    }
    A.Rank=20; assert(Ask(Improve).Reason==Maximum);
    A.Rank=0;
    for (int N=1;N<=5;++N)
    {
        const int Need=N==1?1:(N-1)*4;
        assert(Ask(Paint,N,Need).Available() && !Ask(Paint,N,Need-1).Available());
        if (N<=3)
        {
            const int Lab=N==1?1:N==2?3:6;
            assert(Ask(Fit,N,Lab).Cost==3+2*N && Ask(Fit,N,Lab-1).Reason==Facility);
        }
    }
    assert(!Ask(Fit,4).Available() && !Ask(Paint,6).Available());
    for (int I=0;I<5;I++)
    {
        B.SideMask=1<<I;
        assert(!Ask(Fuse).Available()); B.SideMask=0;
        B.RoleMask=1<<I;
        assert(!Ask(Fuse).Available()); B.RoleMask=0;
        A.SideMask=1<<I; assert(Ask(Recycle).Reason==Worn); A.SideMask=0;
        A.RoleMask=1<<I; assert(Ask(Recycle).Reason==Worn); A.RoleMask=0;
    }
    B.bFavorite=true;assert(!Ask(Fuse).Available());B.bFavorite=false;
    B.Livery=1;assert(!Ask(Fuse).Available());B.Livery=0;
    B.Fitting=1;assert(!Ask(Fuse).Available());B.Fitting=0;
    B.Rank=1;assert(!Ask(Fuse).Available());B.Rank=0;
    A.ArmorType=B.ArmorType=3; B.Weight=1;assert(!Ask(Fuse).Available());B.Weight=0;
    assert(Ask(Fuse).Available());
    A=Item{};B=Item{};
    A.bFavorite=true; assert(Ask(Recycle).Reason==Favorite);A.bFavorite=false;
    A.Grade=0;assert(Ask(Recycle).Reason==Starter);B.Grade=0;assert(Ask(Recycle).Available());
    assert(Evaluate(Bag,2,0,Recycle,0,20,0,INT_MAX,1,true).Reason==Full);
    B.bPending=true; A.Grade=B.Grade=3;
    assert(!Ask(Fuse).Available()); A.bPending=true; assert(!Ask(Recycle).Available());
    std::array<Item,42> Delivery{};
    for(int I=0;I<42;++I)
    {
        Delivery[I].bPending=I>=5;
        Delivery[I].ArmorType=I>22?0:-1;
    }
    std::array<int,6> Shelf={49,0,0,0,0,0},Total={75,52,1,1,1,1};
    bool Next=false;
    int Released=0;
    const auto Settle=[&](int Limit)
    {
        FrontierCargo::Settle(Delivery,42,Shelf,Total,Next,Limit,[&](int){++Released;});
        int Used=0;
        for(auto& Piece:Delivery) if(!Piece.bPending) ++Used;
        for (int I=0;I<6;++I)
        {
            assert(Shelf[I]>=0 && Shelf[I]<=Total[I]);
            Used+=FrontierCargo::Slots(Shelf[I]);
        }
        assert(Used<=Limit || Limit<5+Released);
    };
    Settle(10);
    assert(Released==4 && !Delivery[5].bPending && !Delivery[23].bPending && !Delivery[24].bPending && !Delivery[6].bPending);
    assert(Shelf[0]==50 && Shelf[1]==0);
    Settle(10); assert(Released==4);
    Settle(4); assert(Released==4 && Shelf[0]==0);
    Settle(30); assert(Released==25);
    Settle(60); assert(Released==37 && Shelf==Total);
    Total[1]=0; Settle(60); assert(Shelf==Total);
    std::puts("Warehouse: 37 deferred items, alternating categories, partial stacks, legacy overflow and spending OK");
    using namespace FrontierRewards;
    for(int FPS:{10,30,60,120})
    {
        float Height=0;
        for(int I=0;I<3*FPS;++I)
        {
            const float T=float(I)/FPS;
            assert(Lift(T)>=Height && Lift(T)<=1 && Card(T,2)<=Card(T,1) && Card(T,1)<=Card(T,0));
            Height=Lift(T);
            assert(!Skip(false,T));
        }
        assert(Height==1 && Card(RevealTime,2)==1 && !Skip(true,RevealTime));
    }
    std::printf("Forge: %d matrix cases, protected copies, fitting, livery, 4 reward timelines OK\n",Orders);
}
