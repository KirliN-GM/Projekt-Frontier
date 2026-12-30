#pragma once
#include "FrontierMissions.h"
namespace FrontierRewards
{
constexpr float RevealTime=1.65f;
constexpr float Center(bool Complete) { return Complete?267.f:284.f; }
constexpr float Ease(float T)
{
    return T<=0.f?0.f:T>=1.f?1.f:T*T*(3.f-2.f*T);
}
constexpr float Lift(float Age) { return Ease((Age-.28f)/.58f); }
constexpr float Card(float Age,int Index) { return Ease((Age-.76f-Index*.16f)/.44f); }
constexpr bool Skip(bool Chest,float Age) { return Chest && Age<RevealTime; }

// Coordinates relative to the centre of the safe viewport, shared by
// the canvas, mobile input and geometry tests. Positive action = map ID.
enum : int { None=0, Menu=-1, Again=-2, Change=-3, Proceed=-4, Close=-5 };
constexpr int CampaignAfter(int Current)
{
    return !FrontierMissions::Playable(Current)?0:
        Current==FrontierMissions::Last?Current:FrontierMissions::Next(Current);
}
struct FButton
{
    int Action;
    float X,Y,W,H;
    constexpr bool Hit(float DX,float DY) const
    {
        return DX>=X-W*.5f && DX<=X+W*.5f && DY>=Y-H*.5f && DY<=Y+H*.5f;
    }
};
template<typename T>
constexpr void Buttons(bool Team,bool Lost,bool Ready,bool Picker,T Visit)
{
    if(!Ready) { Visit(FButton{Menu,0,Lost?150.f:Center(true),Lost?196.f:500.f,56}); return; }
    if(Team && Picker)
    {
        Visit(FButton{Close,423,-249,214,56});
        for(int I=0;I<FrontierMissions::Count;++I)
            Visit(FButton{FrontierMissions::Id(I+1),-403.5f+(I%4)*269.f,-163.f+(I/4)*96.f,253,80});
        return;
    }
    if(Team && Lost)
    {
        Visit(FButton{Menu,-210,150,196,54});
        Visit(FButton{Change,0,150,196,54});
        Visit(FButton{Again,210,150,196,54});
        return;
    }
    if(Team)
    {
        Visit(FButton{Menu,-449,Center(true),166,56});
        Visit(FButton{Again,-233,Center(true),234,56});
        Visit(FButton{Change,22,Center(true),244,56});
        Visit(FButton{Proceed,346,Center(true),372,56});
        return;
    }
    Visit(FButton{Menu,-257,Center(true),250,56});
    Visit(FButton{Proceed,133,Center(true),498,56});
}
constexpr int Choice(bool Team,bool Lost,bool Ready,bool Picker,float X,float Y)
{
    int Result=None;
    Buttons(Team,Lost,Ready,Picker,[&](FButton B){ if(B.Hit(X,Y)) Result=B.Action; });
    return Result;
}
}
