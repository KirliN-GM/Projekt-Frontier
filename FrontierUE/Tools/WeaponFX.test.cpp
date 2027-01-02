#include "../Source/Frontier/FrontierDischarge.h"
#include "../Source/Frontier/FrontierArms.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace FrontierDischarge;

int main()
{
    constexpr EPayload Families[]={EPayload::Bullet,EPayload::Bullet,EPayload::Bullet,
        EPayload::Buckshot,EPayload::Bullet,EPayload::Bullet,EPayload::Rocket,
        EPayload::Laser,EPayload::Plasma};
    int catalog=0,beam=0,kinetic=0,available=0,rotary=0;
    for(const auto& row:FrontierArsenal::Designs)
    {
        assert(row.Kind>=0 && row.Kind<9);
        const auto shape=ForWeapon(row.Id,-1);
        const auto pattern=FrontierArms::PatternFor(row.Kind,row.Style);
        if(row.Kind==5)
        {
            assert(pattern.front>=3 && pattern.front<=6);
            for(int i=0;i<pattern.front;++i)
            {
                const auto port=FrontierArms::RotorPort(i,pattern.front);
                assert(std::abs(std::sqrt(port.dot(port))-9.09)<.00001);
                ++rotary;
            }
        }
        assert(shape.Ammo==Families[row.Kind]);
        assert(shape.VisiblePath()==(row.Kind>=6));
        assert(shape.Eject==(row.Kind<=5));
        assert(shape.Cold()==(row.Kind==7 || row.Kind==8));
        assert(shape.Flash>0 && shape.Flash<30 && shape.FlashLife()>.03f && shape.FlashLife()<.08f);
        for(int role=0;role<FrontierStash::RoleCount;++role)
            if(FrontierStash::WeaponKinds[role]==row.Kind)
            {
                assert(Gear(role).Ammo==shape.Ammo);
                ++available;
            }
        ++catalog;
        if(shape.Ammo==EPayload::Laser)++beam;
        if(!shape.VisiblePath())++kinetic;
    }
    assert(catalog==89 && available==60 && beam==9 && kinetic==64);
    assert(!Gear(-1).VisiblePath() && !Gear(6).VisiblePath());
    assert(!ForWeapon(nullptr,1).VisiblePath() && ForWeapon("unknown",5).Ammo==EPayload::Buckshot);
    std::printf("PASS: %d designs, %d compatible with current roles, %d ballistic, %d lasers, %d bounded bolts.\n",
        catalog,available,kinetic,beam,catalog-kinetic-beam);
    std::printf("PASS: %d individual rotary outlets.\n",rotary);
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
    constexpr int Cases[2][4]={{6,10,14,18},{3,4,14,18}};
    constexpr int Clouds[2][4]={{4,6,8,10},{2,3,8,10}};
    for(bool handheld:{false,true})
    {
        int changes=0;
        bool previous=ReducedEffects(0,handheld);
        for(int q:{0,1,2,3,2,1,0})
        {
            const bool reduced=ReducedEffects(q,handheld);
            assert(reduced==(handheld && q<2));
            assert(CaseLimit(q,reduced)==Cases[handheld][q]);
            assert(CloudLimit(q,reduced)==Clouds[handheld][q]);
            assert(CloudLimit(q,reduced)<=CloudLimit(3,reduced));
            if(previous!=reduced)++changes;
            previous=reduced;
        }
        assert(changes==(handheld?2:0));
    }
    assert(ReducedEffects(-1,true) && !ReducedEffects(4,true));
    std::puts("PASS: desktop and handheld quality transitions, High and Ultra share full FX budgets.");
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
