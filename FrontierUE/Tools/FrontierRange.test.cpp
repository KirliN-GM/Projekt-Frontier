// cl /nologo /W4 /WX /std:c++17 /c Tools\FrontierRange.test.cpp /Fo%TEMP%\FrontierRangeTest.obj
#include "../Source/Frontier/FrontierRangeRules.h"

namespace
{
    using namespace FrontierRangeRules;
    struct V
    {
        double X,Y,Z;
        constexpr V operator-(V B) const { return {X-B.X,Y-B.Y,Z-B.Z}; }
    };
    constexpr double Root(double N)
    {
        if (N==0) return 0;
        double X=N;
        for (int I=0;I<32;++I) X=.5*(X+N/X);
        return X;
    }
    constexpr double Trace(V Source,V Direction,double Limit=5000)
    {
        return Intersect(Source,Direction,Limit,V{0,0,0},50,180,Root);
    }
    static_assert(Trace({-500,0,125},{1,0,0})==450);
    static_assert(Trace({-500,0,125},{1,0,0},449)<0);
    static_assert(Trace({-500,0,125},{-1,0,0})<0);
    static_assert(Trace({-500,51,125},{1,0,0})<0);
    static_assert(Trace({-500,0,210},{1,0,0})<0);
    static_assert(Trace({0,0,500},{0,0,-1})==320);
    static_assert(Trace({0,0,500},{0,0,1})<0);
    static_assert(Trace({51,0,500},{0,0,-1})<0);
    static_assert(Trace({0,0,130},{0,0,-1})==0);
    static_assert(Trace({-300,0,500},{.6,0,-.8})>0);
    static_assert(Trace({-300,0,500},{.6,0,-.8},200)<0);

    constexpr bool Profile()
    {
        FScore Score;
        FShield Full{40,20}, Plate=Full;
        if (Score.Accuracy()!=0 || Score.Dps(0,.25f)!=0) return false;
        Score.Fire(10);
        if (Score.Record(15,Plate,Full)!=15 || Plate.Armor!=5 || Plate.Life!=40) return false;
        if (Score.Dps(10,.25f)!=60) return false;
        Score.Fire(10.25f);
        if (Score.Record(30,Plate,Full)!=30 || Plate.Armor!=0 || Plate.Life!=15) return false;
        Score.Fire(10.5f);
        if (Score.Record(100,Plate,Full)!=15 || Score.Destroyed!=1 || Plate.Life!=40 || Plate.Armor!=20) return false;
        Score.Fire(10.75f); // miss
        return Score.Accuracy()==75 && Score.Dps(11,.25f)==60 && Score.Dps(12,.25f)==30;
    }
    static_assert(Profile());
    static_assert(Guard(0,0).Life==64 && Guard(0,0).Armor==0);
    static_assert(Guard(1,1).Life==364.8f && Guard(1,1).Armor==72);
    static_assert(Guard(2,2).Life==1420 && Guard(2,2).Armor==710);
    static_assert(Guard(2,2,16).Life>Guard(2,2,15).Life);
    static_assert(DeckHeight(3,12887)==0 && DeckHeight(3,13200)==108);
    static_assert(DeckHeight(3,14153)==180 && DeckHeight(3,14405)==180);
    static_assert(DeckHeight(3,14900)==72 && DeckHeight(3,15572)==0);
    constexpr bool Stations()
    {
        int Count[5]={};
        for (const auto& Post:Posts)
        {
            if (Post.Id<19 || Post.Id>25 || Post.Sector<0 || Post.Sector>=5) return false;
            if ((Post.Sector==4)!=(Post.Id==20)) return false;
            ++Count[Post.Sector];
        }
        return Count[0]==3 && Count[1]==5 && Count[2]==7 && Count[3]==9 && Count[4]==1;
    }
    static_assert(Stations());
}
