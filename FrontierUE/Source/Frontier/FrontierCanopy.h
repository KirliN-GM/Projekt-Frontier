#pragma once
#include "FrontierHabitat.h"
#include "FrontierMissions.h"
#include <algorithm>

// Metres throughout. Geometry is shared by the standalone mesh checks and
// the game. A canopy has no collision, light sources or gameplay state.
namespace FrontierCanopy
{
using namespace FrontierHabitat;

struct Roof
{
    int style;
    double start,end,halfWidth,level;
    explicit Roof(int id,int sectors) :
        style(FrontierMissions::Playable(id)?id:1),
        start(id==1?-36.:-30.),end(id==1?250.:sectors*50.+32.),
        halfWidth(id==1?60.:id>=17?17.:43.),level(id==1?14.3:FrontierMissions::Voyage(id)?13.8:id==16?10.7:17.) {}

    // Always retain a sealed envelope behind the distance-culled trusses.
    template<class Writer>
    void Shell(Writer& sink) const
    {
        Studio<Writer> s(sink,style,false);
        const double half=(end-start)*.5;
        const Point middle=X*((end+start)*.5);
        s.Panel(middle+Z*level,Y*halfWidth,X*half,s.c.coat);
        const Point wall=middle+Z*(level*.5-2.);
        const Point up=Z*(level*.5+2.);
        for(double sign:{-1.,1.})
        {
            s.Panel(wall+Y*(sign*halfWidth),X*(sign*half),up,s.c.dark);
            s.Panel(wall+X*(sign*half),up,Y*(sign*halfWidth),s.c.dark);
        }
    }

    // One 50 m cell. The service spine is deliberately above the upper
    // walkways and the jump camera. All underside panels face -Z.
    template<class Writer>
    void Cell(Writer& sink,int sector,bool fine) const
    {
        Studio<Writer> s(sink,style,fine);
        const auto& c=s.c;
        const bool forge=style==7 || style==13;
        const bool clean=style==12 || style==1;
        const bool arc=style==10 || style==8;
        const double span=std::min(50.,end-sector*50.);
        const double hw=halfWidth;
        const double radius=forge?.43:style==3?.36:.25;
        const Point rail=Z*(level-.54);
        s.Box(rail+X*(span*.5),{span,4.25,.84},c.dark);
        for(double sign:{-1.,1.})
        {
            const Point edge=Y*sign;
            s.Box(rail+edge*2.+X*(span*.5),{span,.25,1.05},c.rim);
            s.Box(rail+edge*10.4+X*(span*.5),{span,1.42,.84},clean?c.rim:c.coat);
            if(hw>23.)s.Box(rail+edge*22.+X*(span*.5),{span,1.56,1.01},c.dark);
            for (int line=0;line<(fine || forge?3:2);++line)
            {
                const Point p=rail+edge*(4.6+(radius*2.+.16)*line)-Z*.08;
                s.Pipe(p,p+X*span,radius,radius,line==1?c.mark:c.rim,8,false);
            }
            if(hw>23.)s.Panel(rail+edge*21.85+X*(span*.5)-Z*.52,Y*.055,X*(span*.5),c.mark);
        }
        for(int i=0;i<5 && 10.*(i+1)<=span;++i)
        {
            const Point at=X*(10.*i)+Z*level;
            const Point bay=at+X*5.;
            s.Box(at-Z*.69,{.46,hw*2.,1.38},c.dark);
            s.Box(at-Z*1.4,{.67,hw*2.,.09},c.rim);
            for(double sign:{-1.,1.})
            {
                const Point side=Y*sign;
                s.Beam(at+side*2.15-Z*.99,at+side*6.28-Z*.20,.19,c.coat);
                s.Beam(at+side*9.15-Z*1.22,at+side*13.8-Z*.25,.24,c.coat);
                const auto lamp=bay+side*10.4-Z*.99;
                s.Panel(lamp,Y*.53,X*3.6,c.dark);
                s.Panel(lamp-Z*.035,Y*.26,X*(forge?2.45:3.18),Bulb);
                for(double dir:{-1.,1.})
                {
                    s.Panel(lamp-Z*.043+X*(dir*3.38),Y*.39,X*.121,c.mark);
                    if(fine)s.Panel(lamp-Z*.044+X*(dir*2.1),Y*.41,X*.066,c.coat);
                }
                // Vented plates frame the negative space between pipes.
                const double vent=hw<19.?1.48:3.1;
                s.Panel(bay+side*15.3-Z*.18,Y*vent,X*4.68,c.dark);
                s.Panel(bay+side*15.3-Z*.21,Y*(vent-.15),X*4.5,clean?c.rim:c.coat);
                s.Panel(bay+side*7.9-Z*.12,Y*.87,X*4.43,c.dark);
                for(int l=-3;l<=3;++l)
                    s.Panel(bay+side*7.9-Z*.19+X*(l*1.15),Y*.82,X*.26,c.coat);
                s.Panel(at+side*5.25-Z*1.46,Y*1.18,X*.29,c.mark);
                if(fine)
                {
                    for(int l=-2;l<=2;++l)
                        s.Panel(at+side*(5.25+l*.44)-Z*1.47,Y*.105,X*.29+Y*.12,c.dark);
                    s.Panel(bay+side*1.69-Z*1.002,Y*.054,X*4.35,c.mark);
                }
            }
            const Point hub=bay-Z*1.;
            if(arc || (i+sector)%2==0)
            {
                // Heat exchanger / coolant manifold, complete with annular
                // light, recessed vanes and an armoured central cap.
                s.Rim(hub,Y,X,1.81,.32,c.rim,16);
                s.Rim(hub-Z*.022,Y,X,1.58,.105,Bulb,16);
                for(int l=0;l<8;++l)
                {
                    const Point radial=Polar(X,Y,l*Tau/8.);
                    const Point lateral=Cross(Z,radial);
                    s.Panel(hub-Z*.04+radial*.94,lateral*.148,radial*.5+lateral*.18,c.coat);
                }
                s.Pipe(hub,hub-Z*.33,.55,.41,c.mark,8);
            }
            else
            {
                s.Panel(hub,Y*1.42,X*3.82,c.coat);
                for(double sign:{-1.,1.})
                    s.Panel(hub-Z*.025+Y*(sign*.79),Y*.095,X*3.41,Bulb);
            }
            if(fine) s.Stencil(hub+X*3.52-Z*.08,Y*.46,X*.49,sector+1,c.rim);
        }
    }
};

// Fleet carrier. Local +X is the bow. Twin side docks, armour strakes,
// elevated command island and a staggered bank of engines form its silhouette.
template<class Writer>
void Carrier(Writer& sink,int map)
{
    Studio<Writer> s(sink,map,false);
    constexpr Tone shadow=0x101927,keel=0x1C2838,body=0x35485F,pale=0x71899C;
    const auto trim=s.c.mark;
    s.Box({-19,0,0},{238,47,19},shadow);
    s.Box({-18,0,-13},{186,43,9},body);
    s.Box({-48,0,10},{178,33,7},body);
    s.Box({-53,0,-15},{132,28,12},keel);
    s.Box({-49,1,18},{52,23,14},body);
    s.Box({-59,0,32},{21,15,19},keel);
    s.Box({-55,0,43},{43,31,6},pale);
    s.Box({-56,0,39},{40,33,3.8},Bulb);
    s.Beam({-65,0,40},{-65,0,58},1.6,pale);
    s.Beam({-46,0,42},{-46,0,52},1.,pale);
    s.Box({-65,0,58},{3.6,3.6,2.7},Bulb);
    for(double sign:{-1.,1.})
    {
        const Point offset=Y*sign;
        s.Beam(offset*9.-X*30.+Z*10.,offset*7.-X*47.+Z*27.,3.,body);
        s.Beam(offset*18.-X*75.-Z*10.,offset*19.-X*45.-Z*26.,5.,body);
        // Armoured landing sponsons and side-deck launch rails.
        s.Beam(offset*20.-X*24.,offset*56.-X*99.-Z*3.,9.,keel);
        s.Box(offset*56.-X*80.-Z*3.,{80,14,14},body);
        s.Box(offset*56.-X*71.+Z*4.,{74,15,3},pale);
        s.Box(offset*64.-X*76.-Z*3.,{57,2.4,2.9},Bulb);
        s.Pipe(offset*56.-X*121.-Z*3.,offset*56.-X*117.-Z*3.,5.8,7.3,Bulb,8);
        const Point hangar=offset*31.;
        s.Box(hangar-X*51.,{118,18,16},keel);
        s.Box(hangar-X*42.-Z*7.,{102,23,5},body);
        s.Box(hangar-X*58.+Z*8.,{105,23,4},pale);
        s.Box(hangar-X*31.+offset*10.,{79,1.6,4},Bulb);
        for(int i=0;i<7;++i)
            s.Box(hangar-X*(i*13.-6.)+offset*9.,{4.6,5.3,14},body);
        for(int row=0;row<2;++row)
        {
            const Point jet=offset*(14.+row*21.)-X*(151.-row*32.);
            s.Pipe(jet,jet+X*35.,11.,14.,body,8);
            s.Pipe(jet-X*3.,jet,8.5,10.,keel,8);
            s.Pipe(jet-X*6.,jet-X*3.,5.7,7.8,Bulb,8);
            s.Pipe(jet-X*17.,jet-X*6.,.55,4.,Bulb,8);
            for(int i=0;i<3;++i)
            {
                const Point band=jet+X*(6.+7.*i);
                s.Pipe(band,band+X*2.,13.7,13.7,i==0?trim:shadow,8,false);
            }
        }
        // Split prow with splayed leading edges and illuminated trench.
        const Point nose=offset*12.+X*174.;
        const Point root=offset*18.+X*21.;
        s.Beam(root+Z*9.,offset*17.+X*98.+Z*11.,4.8,body);
        s.Beam(root-Z*11.,offset*14.+X*121.-Z*10.,4.2,body);
        s.Beam(offset*19.+X*104.+Z*10.,nose+Z*5.,3.7,keel);
        s.Beam(root,nose,8.7,body);
        s.Beam(root+Z*8.,nose+Z*6.,3.7,pale);
        s.Beam(root-Z*7.,nose-Z*5.,3.6,keel);
        s.Beam(root+offset*9.,nose+offset*9.,1.45,Bulb);
        for(int i=0;i<5;++i)
        {
            const Point plate=root+(nose-root)*(.13+i*.157)+offset*7.;
            s.Box(plate+Z*5.,{20,9,7},i==3?trim:body);
            s.Box(plate-Z*5.,{20,9,6},keel);
        }
        s.Box(nose+X*4.,{12,18,19},pale);
        s.Box(nose+X*11.,{4,13,6},Bulb);
        s.Beam(offset*14.-X*89.-Z*8.,offset*24.-X*118.-Z*32.,4.,body);
    }
    s.Box({-95,0,-26},{32,16,11},body);
    s.Box({-95,0,-32},{24,13,2},Bulb);
}

// Yaw is measured in world space. An observer turning the camera sees the
// opposite hemisphere. No part of the procession is locked to the reticle.
enum Layer { Dusk, Stars, Giant, Moon, FarWorld, Ark, Ice, Ember, Layers };
struct Orbit { double radius,yaw,pitch,roll; };
inline Orbit Resolve(Layer item,int map,double t)
{
    const double heading=FrontierMissions::LandingYaw(map,false)*.73;
    const double phase=std::sin(.037*t);
    switch(item)
    {
        case Dusk: return {0,heading-244.+.107*t,0,0};
        case Stars: return {0,.164*t,0,0};
        case Giant: return {1300,heading-31.+5.*phase,(map==9 || map==5?38.:20.)+2.8*std::sin(.03*t),-17.+phase*3.};
        case Moon: return {1180,heading+34.+4.*std::sin(.044*t),27.+4.*std::cos(.037*t),5.*std::sin(.025*t)};
        case FarWorld: return {1320,145.+.14*t,23.+7.*std::sin(.022*t),-26.};
        case Ark: return {915,heading+4.+7.*std::sin(.053*t),
            (map==6 || map==9?37.:map==5 || map==2 || map==11?26.:19.)+2.*std::sin(.31*t),-4.};
        case Ice: return {805,heading+21.-4.7*t,40.-10.*std::sin(.12*t),161.+18.*(1.-std::cos(.12*t))};
        case Ember: return {780,heading-82.+3.9*t,31.+10.*std::cos(.094*t),9.};
        default: return {};
    }
}
}
