#pragma once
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
}
