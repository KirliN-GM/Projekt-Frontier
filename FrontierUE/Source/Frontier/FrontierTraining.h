#pragma once
namespace FrontierTraining
{
    constexpr int Grants[]={2,3,4,6,8,10,12,15,18,22,26,30};
    constexpr int Rank(int Build,int Slot) { return (Build>>(2*Slot))&3; }
    constexpr int LevelFor(int Slot) { return Slot%3==0?2:Slot%3==1?6:12; }
    constexpr int Free(int Level,int Build)
    {
        int Points=0;
        for (int Grant:Grants) Points+=Level>=Grant;
        for (int I=0;I<6;++I) Points-=Rank(Build,I);
        return Points;
    }
    constexpr bool Valid(int Level,int Build)
    {
        if (Build<0 || Build>4095 || Free(Level,Build)<0) return false;
        for (int I=0;I<6;++I)
            if (Rank(Build,I) && (Level<LevelFor(I) || (I%3 && Rank(Build,I-1)<2))) return false;
        return true;
    }
    constexpr bool CanLearn(int Level,int Build,int Slot)
    {
        return Slot>=0 && Slot<6 && Valid(Level,Build) && Rank(Build,Slot)<3 &&
            Valid(Level,Build+(1<<(2*Slot)));
    }
}
