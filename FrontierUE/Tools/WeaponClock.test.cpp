#include "../Source/Frontier/FrontierWeaponClock.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace Clock=FrontierWeaponClock;

struct FRun
{
    int Capacity,Ammo;
    float Rate,Reload;
    int Fired=0;
    float Delay=0,Loading=0;
    int Frame(float Dt,bool Held=true,bool Target=true,bool Survives=true)
    {
        return Clock::Advance(Dt,Capacity,Rate,Reload,Held,Ammo,Delay,Loading,
            [&](){return Target;},[&](){assert(Ammo>=0 && Ammo<Capacity); ++Fired; return Survives;});
    }
};

int main()
{
    int Combinations=0,Granted=0;
    for (const auto& Row:FrontierArsenal::Designs)
    for (int Role=0;Role<FrontierStash::RoleCount;++Role)
    {
        const bool OK=Clock::Permitted(Role,Role,Row.Id);
        assert(OK==(Row.Kind==FrontierStash::WeaponKinds[Role]));
        assert(!Clock::Permitted(Role,(Role+1)%6,Row.Id));
        ++Combinations;
        if (OK) ++Granted;
    }
    assert(Combinations==534 && Granted==60);
    assert(!Clock::Permitted(-1,-1,"Mica") && !Clock::Permitted(6,6,"Mica"));
    assert(!Clock::Permitted(2,2,nullptr) && !Clock::Permitted(2,2,"mica"));
    assert(!Clock::Permitted(2,2,"MicaX") && !Clock::Permitted(2,2,""));
    constexpr float Bad[]={-1.f,0.f,.001f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()};
    for (float V:Bad)
    {
        assert(!Clock::Timing(2,V,3) && !Clock::Timing(2,3,V));
        FRun Invalid{3,3,5,1};
        if (!(V>0.f && V<=.5f)) assert(!Invalid.Frame(V) && Invalid.Ammo==3);
    }
    assert(!Clock::Timing(0,5,1) && !Clock::Timing(1025,5,1) && !Clock::Timing(3,129,1));
    assert(!Clock::Magazine(4,-1,0,0) && !Clock::Magazine(4,5,0,0) && !Clock::Magazine(4,0,0,0));
    assert(!Clock::Magazine(4,2,Bad[3],0) && !Clock::Magazine(4,2,0,Bad[4]));
    FRun Dry{5,0,6,1};
    assert(!Dry.Frame(.1f) && Dry.Ammo==0 && !Dry.Loading);
    FRun Slow{5,5,2,1};
    assert(Slow.Frame(.5f)==1 && !Slow.Delay);
    assert(!Slow.Frame(.2f,true,false) && Slow.Ammo==4);
    assert(!Slow.Frame(.1f,false) && Slow.Ammo==4);
    assert(Slow.Frame(.1f)==1 && Slow.Ammo==3);
    assert(!Slow.Frame(.1f) && !Slow.Frame(.3f,false) && Slow.Ammo==3);
    Slow.Loading=.05f;
    assert(Slow.Frame(.1f)==1 && Slow.Ammo==4);
    FRun Fatal{100,100,100,1};
    assert(Fatal.Frame(.2f,true,true,false)==1 && Fatal.Ammo==99);
    FRun Burst{100,100,100,1};
    for (int I=0;I<10;++I) assert(!Burst.Frame(.1f,false));
    assert(Burst.Frame(.05f)==5 && Burst.Ammo==95);
    FRun Pump{5,1,2.4f,1.83f};
    assert(Pump.Frame(.01f)==1 && Pump.Ammo==0 && Pump.Loading>0.f);
    Pump.Ammo=5; Pump.Loading=0; // instant Taran refill still observes cooldown
    assert(!Pump.Frame(.1f) && Pump.Frame(.4f)==1 && Pump.Ammo==4);
    constexpr FRun Specs[]={
        {5,5,5.5f,3.2f},{30,30,8.f,2.f},{33,33,10.125f,1.55f},{52,52,12.2474487f,2.f},
        {101,101,31.5238005f,4.15f},{101,101,31.5238005f*1.5f,4.15f},{5,5,2.4f,1.83f},
        {1,1,10.f,.11f},{120,120,128.f,1.f},{2,2,8.f,.125f}
    };
    int Runs=0;
    for (const auto& Spec:Specs)
    {
        constexpr int Duration=90;
        // Independent, absolute event timeline, not a second countdown.
        const double Cycle=(Spec.Capacity-1)/double(Spec.Rate)+Spec.Reload;
        int Expected=0;
        for (int Mag=0;Mag*Cycle<Duration;++Mag)
            for (int Round=0;Round<Spec.Capacity;++Round)
                Expected+=(Mag*Cycle+Round/double(Spec.Rate)<Duration-1.e-5);
        for (int Hz:{10,15,20,24,30,45,60,90,120,144,240,0})
        {
            FRun Test=Spec;
            if (Hz)
            {
                for (int I=0;I<Hz*Duration;++I) Test.Frame(1.f/Hz);
            }
            else for (int I=0;I<Duration;++I)
                for (float Dt:{.005f,.03f,.25f,.015f,.2f,.07f,.03f,.4f}) Test.Frame(Dt);
            if (Test.Fired!=Expected)
            {
                std::printf("FAIL Hz=%d rate=%f capacity=%d expected=%d got=%d\n",Hz,Spec.Rate,Spec.Capacity,Expected,Test.Fired);
                return 1;
            }
            ++Runs;
        }
    }
    std::printf("PASS %d weapon-role pairs, %d allowed, %d cadence runs over 90 seconds, invalid inputs, tactical reload, refill, occlusion and lethal interruption.\n",Combinations,Granted,Runs);
}
