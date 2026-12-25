// Standalone C++17/20. Exercises the same signals used by FFrontierRig::Solve.
#include "../Source/Frontier/FrontierOperatorAction.h"
#include "../Source/Frontier/FrontierLoadoutRules.h"
#include "../Source/Frontier/FrontierArms.h"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace Motion = FrontierAvatarMotion;
namespace Action = FrontierOperatorAction;

static void checkCast(int role, int hz)
{
    const auto& cue=Action::Signals[role];
    if(cue.Release>0.)
    {
        // Leave the central reticle clear of the full 13 cm glove and cuff.
        // Keep a minimum 10% horizontal margin even for a widescreen view.
        assert(cue.CameraX>=35. && -cue.CameraY-13.>.10*1.5*cue.CameraX);
    }
    for (double strength:{0.,.2,.7,1.})
    {
        double high=0.,sweep=0.;
        for(int i=-1;i<=hz;++i)
        {
            double t=double(i)/hz;
            const auto v=Action::Sample(role,t,strength);
            assert(v.Press>=0 && v.Press<=strength && v.Follow>=0 && v.Follow<=strength);
            assert(v.Curl>=0 && v.Curl<=strength && v.Offhand>=0 && v.Offhand<=strength);
            if(t<=0 || t>=cue.Length || strength==0)
                assert(!v.Press && !v.Follow && !v.Curl && !v.Offhand && !v.Slide && !v.Wind);
            if(v.Press>high) high=v.Press;
            sweep+=std::abs(v.Slide)+std::abs(v.Offhand);
        }
        assert(high>=.989*strength);
        assert((sweep>0)==(strength>0));
    }
}

static void checkDigits()
{
    for(int digit=0;digit<4;++digit)
    {
        auto last=Action::Flex(digit,0,0);
        for(int i=1;i<=100;++i)
        {
            auto next=Action::Flex(digit,i*.01,0);
            assert(next.Proximal<=last.Proximal && next.Distal<=last.Distal && next.Thumb>=last.Thumb);
            assert(next.Proximal>0. && next.Distal>0.);
            assert(std::abs(next.Spread)<8.);
            last=next;
        }
        assert(Action::RootLength(digit)+Action::TipLength(digit)<=10.5);
        assert(Action::RootLength(digit)+Action::TipLength(digit)>=8.);
    }
    assert(Action::Flex(0,0,1).Proximal>Action::Flex(0,0,0).Proximal);
    assert(Action::Flex(3,0,1).Proximal==Action::Flex(3,0,0).Proximal);
}

static void checkExchange(int role,int clip,int hz,double seconds,double balance)
{
    const auto idle=Motion::Reload(role,role==3,-1,balance,clip);
    const auto aligned=Motion::Reload(role,role==3,1,balance,clip);
    assert(idle.X==aligned.X && idle.Y==aligned.Y && idle.Z==aligned.Z);
    assert(idle.HandX==aligned.HandX && idle.HandY==aligned.HandY && idle.HandZ==aligned.HandZ);
    assert(idle.Pump==0 && idle.Thumb==0 && aligned.Pump==0 && aligned.Thumb==0);
    int drops=0;
    double previous=0.,stroke=0.,aperture=0.;
    for(int i=0;i<=seconds*hz;++i)
    {
        const double t=double(i)/hz/seconds;
        const auto e=Motion::Reload(role,role==3,t,balance,clip);
        if(e.Scale>0. && previous==0.) ++drops;
        previous=e.Scale;
        if(t>=.2 && t<=.76) assert(e.HandX==e.X && e.HandY==e.Y && e.HandZ==e.Z);
        assert(e.Spare>=0 && e.Spare<=1 && e.Thumb>=0. && e.Thumb<=1.);
        if(e.Spare>0.) assert(e.Scale>0. && e.Pull>.99);
        assert(e.Drop>=0. && e.Drop<=1. && e.Scale>=0. && e.Scale<=1.);
        if(t<.45 || t>=.69) assert(!e.Scale);
        assert(std::isfinite(e.HandX+e.HandY+e.HandZ+e.Pitch+e.Yaw+e.Roll));
        if(std::abs(e.Pump)>stroke)stroke=std::abs(e.Pump);
        if(e.Thumb>aperture)aperture=e.Thumb;
    }
    assert(drops==1 && aperture>.7);
    if(role==5)assert(stroke>4.);
}

static void checkAttachments(const char* id,int kind,int grade,bool detail,const FrontierArms::Mesh& base)
{
    using namespace FrontierArms;
    Rack full{};
    const Mesh empty=Build(id,kind,grade,detail,0,0,&full);
    assert(empty.indices==base.indices && empty.vertices.size()==base.vertices.size());
    size_t added=0;
    for(int slot=1;slot<Rack::Count;++slot)
    {
        Rack single{};
        single.mounts[slot]=full.mounts[slot]={slot%6,slot%5,slot*11,5};
        const Mesh part=Build(id,kind,grade,detail,0,0,&single);
        const bool rotary=kind==5 && (slot==2 || slot==5);
        assert(part.tip==base.tip && part.indices.size()>base.indices.size());
        assert((part.rotorStart>base.rotorStart)==(!rotary && slot!=3));
        assert((part.feedStart-part.rotorStart>base.feedStart-base.rotorStart)==rotary);
        assert((part.indices.size()-part.feedStart>base.indices.size()-base.feedStart)==(slot==3));
        added+=part.indices.size()-base.indices.size();
    }
    const Mesh all=Build(id,kind,grade,detail,0,0,&full);
    assert(all.tip==base.tip && all.indices.size()==base.indices.size()+added);
    assert(added/3<(detail?3200u:1900u));
    for(const auto& v:all.vertices)
    {
        assert(std::isfinite(v.x+v.y+v.z));
        assert(std::abs(v.nx*v.nx+v.ny*v.ny+v.nz*v.nz-1.f)<.001f);
    }
    for(auto i:all.indices) assert(i<all.vertices.size());
}

int main()
{
    static_assert(sizeof(Action::Signals)/sizeof(Action::Signals[0])==FrontierStash::RoleCount);
    static_assert(FrontierStash::WeaponKinds[5]==3);
    checkDigits();
    int checks=0,designs=0;
    for(int role=0;role<FrontierStash::RoleCount;++role)
    {
        int family=0;
        for(const auto& item:FrontierArsenal::Designs)
        {
            if(item.Kind!=FrontierStash::WeaponKinds[role])continue;
            const auto part=FrontierArms::PatternFor(item.Kind,item.Style);
            assert(part.clip>=0 && part.clip<=3);
            const auto idle=Motion::Reload(role,role==3,0.,0.);
            const auto home=Motion::Reload(role,role==3,0.,1.7,part.clip);
            // Part pivots are baked once at rest, before weapon balance is known.
            assert(idle.X==home.X && idle.Y==home.Y && idle.Z==home.Z);
            for(bool detailed:{false,true})
            {
                const auto mesh=FrontierArms::Build(item.Id,item.Kind,item.Grade,detailed);
                assert(mesh.rotorStart<=mesh.feedStart && mesh.feedStart<mesh.indices.size());
                assert((mesh.rotorStart<mesh.feedStart)==(role==4));
                checkAttachments(item.Id,item.Kind,item.Grade,detailed,mesh);
                const double seconds=item.IsNew ? item.Stats.Reload : 1.8;
                assert(seconds>0.);
                checkExchange(role,part.clip,detailed?120:30,seconds,0.);
            }
            ++family;
        }
        assert(family>0);
        designs+=family;
        for(int hz:{30,60,120})
        {
            checkCast(role,hz);
            for(int clip=0;clip<4;++clip)for(double seconds:{.80,1.,1.5,2.,3.2})
                for(double length:{-1.7,0.,1.7})
                {
                    checkExchange(role,clip,hz,seconds,length);
                    ++checks;
                }
        }
        for(int other=0;other<role;++other)
        {
            const auto a=Motion::Reload(role,role==3,.418,0);
            const auto b=Motion::Reload(other,other==3,.418,0);
            assert(a.Cant!=b.Cant && a.Sweep!=b.Sweep);
            assert(Action::Signals[role].Peak!=Action::Signals[other].Peak);
        }
    }
    std::printf("PASS: %d magazine cycles, 6 distinct activations, 4 magazine profiles and independent digit tracks at 30/60/120 Hz.\n",checks);
    std::printf("PASS: %d playable weapon designs with desktop and mobile feeds, all ten module slots individually and combined.\n",designs);
}
