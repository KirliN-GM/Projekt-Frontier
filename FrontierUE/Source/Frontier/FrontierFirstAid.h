#pragma once
#include <cmath>

// Campaign inventory, shared by every class. Keep the two small pockets
// separate so the counter the player tapped is the one that decreases.
namespace FrontierFirstAid
{
    constexpr int Capacity=100000000;
    struct FDrop { int Small=0,Large=0; };
    template<class TRoll>
    FDrop Open(TRoll&& Inclusive)
    {
        const bool Small=Inclusive(1,100)<=80;
        const bool Large=Inclusive(1,100)<=40;
        return {Small?Inclusive(3,5):0,Large?Inclusive(1,2):0};
    }
    inline bool Valid(int A,int B,int C)
    {
        return A>=0 && B>=0 && C>=0 && A<=Capacity && B<=Capacity && C<=Capacity;
    }
    inline bool Add(int& A,int& B,int& C,FDrop Drop)
    {
        if(!Valid(A,B,C) || Drop.Small<0 || Drop.Small>5 || Drop.Large<0 || Drop.Large>2) return false;
        int Left=A,Right=B;
        for(int I=0;I<Drop.Small;++I) ++(Left<=Right?Left:Right);
        if(!Valid(Left,Right,C+Drop.Large)) return false;
        A=Left; B=Right; C+=Drop.Large;
        return true;
    }
    inline float After(int Slot,float HP,float MaxHP)
    {
        if(Slot<0 || Slot>2 || !std::isfinite(MaxHP) || !(HP>0 && MaxHP>HP)) return HP;
        const float Next=HP+MaxHP*(Slot==2?.8f:.5f);
        return Next<MaxHP?Next:MaxHP;
    }
}
