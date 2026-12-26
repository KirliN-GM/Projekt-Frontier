#include "../Source/Frontier/FrontierFirstAid.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <cmath>
#include <limits>

int main()
{
    using namespace FrontierFirstAid;
    int a=0,b=0,c=0;
    assert(Add(a,b,c,{5,2}) && a==3 && b==2 && c==2);
    assert(Add(a,b,c,{3,0}) && a==4 && b==4 && c==2);
    assert(!Add(a,b,c,{6,1}) && a==4 && b==4 && c==2);
    a=Capacity;
    assert(!Valid(-1,b,c) && !Valid(a,Capacity+1,c) && !Valid(a,b,-2));
    assert(!Add(a,a,c,{3,1}) && a==Capacity && c==2);
    for(int slot=0;slot<3;slot++)
    {
        assert(After(slot,0,500)==0 && After(slot,-1,500)==-1 && After(slot,500,500)==500);
        assert(After(slot,450,500)==500 && After(slot,50,500)==(slot==2?450:300));
    }
    assert(After(-1,20,500)==20 && After(3,10,500)==10);
    for (int slot=0;slot<3;slot++)
    {
        const float inf=std::numeric_limits<float>::infinity(),nan=std::numeric_limits<float>::quiet_NaN();
        assert(After(slot,10,inf)==10 && After(slot,10,nan)==10);
        assert(!(After(slot,inf,500)>inf) && std::isnan(After(slot,nan,500)));
        assert(After(slot,10,-500)==10);
    }
    int exact[4]={};
    for(int small=1;small<=100;++small) for(int large=1;large<=100;++large)
    {
        int calls=0;
        const auto d=Open([&](int lo,int hi){return hi==100?(++calls==1?small:large):lo;});
        ++exact[(d.Small>0?1:0)+(d.Large>0?2:0)];
    }
    assert(exact[0]==1200 && exact[1]==4800 && exact[2]==800 && exact[3]==3200);
    std::mt19937 rng(25012026);
    auto roll=[&](int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);};
    int sm=0,lg=0,both=0,stockS=0,stockL=0;
    constexpr int n=1000000;
    for(int i=0;i<n;++i)
    {
        auto d=Open(roll);
        assert(!d.Small || (d.Small>=3 && d.Small<=5));
        assert(!d.Large || d.Large==1 || d.Large==2);
        sm+=d.Small>0; lg+=d.Large>0; both+=d.Small && d.Large;
        stockS+=d.Small; stockL+=d.Large;
    }
    assert(std::abs(sm-.8*n)<2500 && std::abs(lg-.4*n)<2500 && std::abs(both-.32*n)<2500);
    assert(std::abs(stockS-3.2*n)<11000 && std::abs(stockL-.6*n)<5500);
    std::printf("PASS exact=10000 simulated=%d small=%d large=%d both=%d stock=%d/%d\n",n,sm,lg,both,stockS,stockL);
}
