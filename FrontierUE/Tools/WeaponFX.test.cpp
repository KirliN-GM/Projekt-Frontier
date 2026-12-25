#include "../Source/Frontier/FrontierDischarge.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace FrontierDischarge;

int main()
{
    FTriggers T;
    assert(T.Fire(1)==1);
    for(int pellet=1;pellet<7;++pellet) assert(T.Fire(1)==0);
    assert(T.Fire(3)==2 && T.Fire(0)==0 && T.Fire(70)==6);
    assert(!T.Activate(false) && T.Activate(true) && !T.Activate(true));
    assert(!T.Activate(false) && T.Activate(true));
    for(int role=0;role<6;++role)
    {
        const auto P=Gear(role);
        assert(P.Eject==(role!=3) && (P.Length>0)==P.Eject);
        assert(Pulse(P.Peak,P.Peak)==1.f && Pulse(0,P.Peak)==0.f && Pulse(1,P.Peak)==0.f);
    }
    for(int q=-1;q<=4;++q)
    {
        assert(CaseLimit(q,true)<CaseLimit(q,false) && CaseLimit(q,false)<=18);
        assert(CloudLimit(q,true)<CloudLimit(q,false) && CloudLimit(q,false)<=10);
    }
    for(double h:{0.,4.,85.,166.}) for(double v:{50.,140.,245.})
    {
        constexpr double G=FrontierReaction::Gravity;
        const double hit=(v+std::sqrt(v*v+2*G*h))/G;
        assert(Flight(h,v,hit-.000001).Impacts==0);
        assert(Flight(h,v,hit+.000001).Impacts==1);
        assert(Flight(h,v,hit).Height<1.e-6);
        for(int hz:{15,30,60,120})
        {
            FArc prev=Flight(h,v,0.);
            for(int frame=1;frame<=hz*3;++frame)
            {
                const auto arc=Flight(h,v,double(frame)/hz);
                assert(std::isfinite(arc.Rotation) && std::isfinite(arc.Height));
                assert(arc.Height>=0 && arc.Impacts>=prev.Impacts && arc.Drift>=prev.Drift);
                prev=arc;
            }
            assert(prev.Height==0 && prev.Impacts==3 && prev.Drift==Flight(h,v,10.).Drift);
        }
    }
    assert(Fade(.2f,1.f)==1 && Fade(.84f,1.f)>.4f && Fade(1.1f,1.f)==0);
    std::puts("PASS: 6 profiles, trigger edges, budgets, 48 trajectories, exact impacts and settling.");
}
