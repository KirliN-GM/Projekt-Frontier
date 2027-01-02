#pragma once

#include "FrontierHabitat.h"

// One silhouette per operation. The indices are the mission data indices,
// independent of the language selected at runtime.
namespace FrontierMissionProps
{
    enum class Kind : unsigned char
    {
        Empty, Jammer, Press, Cell, Generator, Sample, Valve, Filter, Transmitter,
        Toolbox, Landing, Cooler, Console, Recorder, Drone, Scanner, Culture,
        Key, Core, Tank, Medkit, Mask, Mineral, Keys, Ingot, Tram, Evac,
        Pin, Count
    };
    using K=Kind;
    inline constexpr K Main[21][14]={
        {K::Console}, // ship has its own three stations
        {K::Jammer},
        {K::Press},
        {K::Cell,K::Generator},
        {K::Sample,K::Valve,K::Filter},
        {K::Transmitter,K::Cell,K::Toolbox,K::Landing},
        {K::Valve,K::Tank,K::Cooler,K::Console,K::Valve},
        {K::Scanner,K::Recorder,K::Drone,K::Cell,K::Toolbox,K::Landing},
        {K::Culture,K::Scanner,K::Valve,K::Sample,K::Culture,K::Medkit,K::Filter},
        {K::Key,K::Console,K::Cell,K::Core,K::Drone,K::Key,K::Core,K::Transmitter},
        {K::Scanner,K::Valve,K::Toolbox,K::Generator,K::Cell,K::Generator,K::Drone,K::Core,K::Transmitter},
        {K::Console,K::Recorder,K::Scanner,K::Sample,K::Filter,K::Valve,K::Generator,K::Transmitter,K::Landing,K::Landing},
        {K::Console,K::Recorder,K::Transmitter,K::Generator,K::Drone,K::Valve,K::Cell,K::Cell,K::Core,K::Ingot,K::Console},
        {K::Recorder,K::Scanner,K::Console,K::Transmitter,K::Filter,K::Generator,K::Cell,K::Cooler,K::Transmitter,K::Sample,K::Transmitter,K::Transmitter},
        {K::Transmitter,K::Recorder,K::Valve,K::Cell,K::Cooler,K::Console,K::Scanner,K::Drone,K::Valve,K::Medkit,K::Medkit,K::Landing,K::Transmitter},
        {},
        {K::Scanner,K::Recorder,K::Valve,K::Console,K::Sample,K::Tank,K::Generator,K::Transmitter,K::Cell,K::Generator,K::Recorder,K::Valve,K::Key,K::Transmitter},
        {K::Scanner,K::Recorder,K::Transmitter,K::Valve,K::Mask,K::Scanner,K::Console,K::Medkit,K::Cell,K::Cooler,K::Scanner,K::Transmitter,K::Key,K::Evac},
        {K::Scanner,K::Recorder,K::Console,K::Cooler,K::Keys,K::Core,K::Console,K::Drone,K::Cell,K::Generator,K::Scanner,K::Transmitter,K::Key,K::Transmitter},
        {K::Scanner,K::Recorder,K::Console,K::Valve,K::Medkit,K::Scanner,K::Cell,K::Transmitter,K::Generator,K::Filter,K::Sample,K::Scanner,K::Key,K::Evac},
        {K::Scanner,K::Recorder,K::Console,K::Valve,K::Sample,K::Core,K::Jammer,K::Filter,K::Cell,K::Jammer,K::Scanner,K::Culture,K::Key,K::Core}
    };
    inline constexpr K Optional[21][5]={
        {K::Recorder},
        {K::Empty,K::Toolbox,K::Empty,K::Pin,K::Empty}, // moving escort and ambush
        {K::Mineral,K::Mineral},
        {K::Transmitter,K::Transmitter,K::Transmitter},
        {K::Transmitter,K::Medkit,K::Medkit},
        {K::Transmitter,K::Recorder,K::Recorder},
        {K::Transmitter,K::Mask,K::Mask},
        {K::Transmitter,K::Recorder,K::Scanner,K::Recorder},
        {K::Transmitter,K::Culture,K::Scanner,K::Sample},
        {K::Transmitter,K::Key,K::Scanner,K::Drone},
        {K::Transmitter,K::Keys,K::Console,K::Keys},
        {K::Transmitter,K::Recorder,K::Console,K::Medkit},
        {K::Transmitter,K::Ingot,K::Scanner,K::Ingot},
        {K::Transmitter,K::Key,K::Tram,K::Tram},
        {K::Transmitter,K::Recorder,K::Scanner,K::Medkit},
        {},
        {K::Transmitter,K::Valve,K::Filter,K::Transmitter},
        {K::Transmitter,K::Recorder,K::Medkit,K::Transmitter},
        {K::Transmitter,K::Cell,K::Scanner,K::Transmitter},
        {K::Transmitter,K::Sample,K::Filter,K::Transmitter},
        {K::Transmitter,K::Culture,K::Core,K::Transmitter}
    };
    constexpr K Resolve(int level,int index,bool side)
    {
        if(level<1||level>21||level==16||index<0||index>=(side?5:14))return K::Empty;
        return side?Optional[level-1][index]:Main[level-1][index];
    }

    // Geometry is in metres. Align local brush marks to the panel, including
    // walls where an XY projection collapses into a single row of texels.
    struct PanelFrame
    {
        FrontierHabitat::Point u,v;
        explicit PanelFrame(FrontierHabitat::Point normal)
        {
            using namespace FrontierHabitat;
            u=Unit(Cross(std::abs(normal.z)<.93?Z:Y,normal));
            v=Cross(normal,u);
        }
        double U(FrontierHabitat::Point p) const {return FrontierHabitat::Dot(p,u)/.37;}
        double V(FrontierHabitat::Point p) const {return FrontierHabitat::Dot(p,v)/.37;}
    };

    // Work in metres. Only the moving target indicator is centred on its
    // pivot; everything else stands on the surveyed point, including ramps.
    template<class Writer>
    void Model(Writer& sink,int level,K kind,bool side,bool fine)
    {
        using namespace FrontierHabitat;
        if(kind==K::Empty||kind==K::Count)return;
        Studio<Writer> g(sink,level,fine);
        const auto c=Scheme[level-1];
        constexpr Tone rubber=0x111921,steel=0x506075,edge=0xBDCBD5,screen=0x092534,red=0xD53F29;
        const Tone trim=side?0xE79028:kind==K::Press||kind==K::Jammer?red:0x249C9D;
        const int n=fine?12:7;
        const Point zero{0,0,0};
        const auto pin=[&](Point p)
        {
            // Suspended split arrow: the open centre does not hide a target.
            for(double s:{-1.,1.})
            {
                const Point a=p+Y*(s*.244)+Z*.122;
                g.Beam(p-Z*.094,a,.036,Bulb);
                g.Beam(p-Z*.094+X*.043,a+X*.043,.042,rubber);
                if(fine)g.Beam(p+Z*.069,a+Z*.163,.021,trim);
            }
            g.Rim(p-Z*.153,X,Y,.169,.032,Bulb,n);
        };
        if(kind==K::Pin){pin(zero);return;}
        const bool evac=kind==K::Evac||kind==K::Landing;
        const bool enemy=kind==K::Press||kind==K::Jammer;
        const double radius=evac?1.07:enemy?.75:.543;
        const Point base=Z*.106;
        g.Pipe(Z*.011,base,radius,radius*.92,rubber,n);
        g.Rim(base+Z*.004,X,Y,radius*.914,.048,trim,n);
        for(int i=0;i<4;++i)
        {
            const double a=i*Tau*.25;
            g.Rim(base+Z*.012,X,Y,radius*.81,.034,Bulb,fine?4:2,a+.14,a+1.14);
        }
        if(evac)
        {
            const double sign=kind==K::Evac?1.:-1.;
            for(int i=-1;i<=1;++i)for(double s:{-1.,1.})
                g.Band(Z*.126+X*(i*.31*sign),Z*.126+X*((i*.31-.17)*sign)+Y*(s*.37),.091,i?edge:Bulb);
            for(double s:{-1.,1.})
            {
                const Point mast=Y*(s*.876);
                g.Pipe(mast+Z*.09,mast+Z*.65,.098,.067,steel,6);
                g.Pipe(mast+Z*.62,mast+Z*.86,.081,.078,Bulb,6);
            }
            pin(Z*1.76);
            return;
        }
        const auto display=[&](Point p,double w,double h)
        {
            g.Box(p,{.094,w,h},rubber);
            g.Panel(p-X*.051,Y*(-w*.444),Z*(h*.402),screen);
            for(int i=-1;i<=1;++i)
            {
                const double len=w*(.255-.071*i);
                g.Panel(p+Z*(h*i*.193)-X*.054+Y*(len-w*.362),Y*(-len),Z*(h*.034),i?edge:Bulb);
            }
            g.Box(p+X*.058,{.038,w*.56,h*.31},steel);
        };
        const auto grip=[&](Point p,double w)
        {
            for(double s:{-1.,1.})g.Box(p+Y*(s*w)-Z*.064,{.073,.063,.17},edge);
            g.Box(p,{.099,w*2.,.079},rubber);
        };
        const auto cell=[&](Point p,double r,double h,Tone body)
        {
            g.Pipe(p,p+Z*h,r*.83,r*.83,body,n);
            for(double t:{.046,.82})
                g.Pipe(p+Z*(h*t),p+Z*(h*(t+.115)),r,r,rubber,n);
            g.Pipe(p+Z*(h*.689),p+Z*(h*.763),r*.874,r*.874,Bulb,n,false);
            g.Pipe(p+Z*h,p+Z*(h+.065),r*.51,r*.38,edge,n);
            if(fine)for(double q:{-1.,1.})
                g.Box(p+Z*(h*.5)+Y*(r*q*.883),{r*.36,r*.23,h*.79},steel);
        };
        const auto foot=[&]()
        {
            g.Box(Z*.328,{.48,.638,.444},steel);
            g.Box(Z*.486,{.527,.697,.145},rubber);
            for(int i=-2;i<=2;++i)g.Box(Z*.294+Y*(i*.092)-X*.247,{.036,.051,.172},i?rubber:trim);
        };
        double crown=1.73;
        switch(kind)
        {
        case K::Jammer: case K::Transmitter:
        {
            // Offset receiver, parabolic reflector, coax leads, whip and RSSI.
            const bool large=kind==K::Jammer;
            const double h=large?1.26:.87;
            const Point deck=Z*h;
            g.Box(Z*(.5*h+.048),{large?.97:.56,large?1.12:.72,h-.096},rubber);
            for(double q:{-1.,1.})
            {
                const Point sideRail=Y*(q*(large?.56:.35));
                g.Box(sideRail+Z*(h*.55),{large?1.:.60,.101,h*.85},trim);
                g.Box(sideRail+Z*(h*.92),{large?1.04:.65,.117,.093},edge);
            }
            display(Z*(h*.59)-X*(large?.499:.30),large?.84:.535,h*.48);
            const Point at=deck+Y*.077+Z*.208;
            const Point axis=Unit(Z*.83-X+Y*.32);
            const double r=large?.48:.35;
            g.Pipe(deck,at,.127,.099,steel,7);
            g.Pipe(at,at+axis*.166,.087,r,steel,n,false);
            g.Pipe(at+axis*.021,at+axis*.187,.087,r,edge,n,false,true);
            const Point u=Unit(Cross(Z,axis)),v=Cross(axis,u);
            g.Wheel(at+axis*.17,u,v,r+.016,.041,trim,n);
            for(int j=0;j<3;++j)g.Beam(at+axis*.182+Polar(u,v,j*Tau/3.)*r,at+axis*.41,.011,rubber);
            g.Pipe(at+axis*.356,at+axis*.46,.055,.036,Bulb,6);
            const Point whip=deck-Y*(large?.462:.303)+X*.185;
            g.Pipe(whip,whip+Z*.666,.034,.014,steel,5);
            g.Pipe(whip+Z*.666,whip+Z*.748,.033,.024,Bulb,5);
            if(fine)
            {
                for(int j=0;j<5;++j)g.Box(Z*(h*.227)+Y*(.096*(j-2))-X*(large?.492:.296),
                    {.028,.053,.019*(j+1)},j<3?Bulb:trim);
                g.Beam(deck+Y*.281,whip+Z*.19,.027,c.mark);
            }
            crown=h+1.087;
            break;
        }
        case K::Press:
            g.Box(Z*.31,{1.14,1.31,.45},steel);
            g.Box(Z*1.861,{1.18,1.35,.425},rubber);
            for(double s:{-1.,1.})
            {
                g.Pipe(Y*(s*.526)+Z*.512,Y*(s*.526)+Z*1.71,.132,.132,edge,n);
                g.Pipe(Y*(s*.526)+Z*1.264,Y*(s*.526)+Z*1.719,.177,.177,red,n);
            }
            g.Pipe(Z*1.22,Z*1.66,.25,.35,steel,n);
            g.Box(Z*1.217,{.903,.842,.151},edge);
            g.Pipe(Z*.512,Z*1.14,.263,.234,Bulb,n);
            for(int i=-3;i<=3;++i)
                g.Box({-.601,i*.162,1.849},{.037,.091,.206},i%2?red:Bulb);
            crown=2.44;
            break;
        case K::Cell: case K::Tank: case K::Sample: case K::Filter:
        {
            const bool pair=kind==K::Sample||kind==K::Filter;
            if(pair)
            {
                g.Box(Z*.183,{.53,.742,.138},steel);
                for(double s:{-1.,1.})
                    cell(Z*.25+Y*(s*.184),.173,.721,kind==K::Filter?edge:0x4CA9DB);
                grip(Z*1.14,.19);
            }
            else
            {
                cell(base,.384,.91,kind==K::Tank?0x4C8DC8:trim);
                grip(Z*1.211,.216);
                g.Box({-.325,0,.487},{.037,.261,.345},rubber);
                for(int i=0;i<3;++i)g.Box({-.348,0,.405+i*.082},{.017,.172,.051},i<2?Bulb:steel);
            }
            break;
        }
        case K::Generator: case K::Cooler: case K::Core:
        {
            foot();
            const Point p=Z*.986;
            g.Pipe(p-X*.322,p+X*.322,.441,.441,steel,n);
            for(double sign:{-1.,1.})
            {
                const Point hub=p+X*(sign*.343);
                g.Wheel(hub,Y,Z,.46,.081,rubber,n);
                g.Wheel(hub+X*(sign*.021),Y,Z,.358,.031,Bulb,n);
                for(int i=0;i<6;++i)
                {
                    const Point ray=Polar(Y,Z,i*Tau/6.);
                    g.Beam(hub+ray*.074,hub+ray*.313+Cross(X,ray)*.047,.031,kind==K::Cooler?edge:trim);
                }
            }
            g.Pipe(p-X*.41,p+X*.41,.094,.094,kind==K::Core?Bulb:c.mark,n);
            crown=1.875;
            break;
        }
        case K::Valve:
        {
            const Point hub=Z*.888-X*.224;
            g.Pipe(base,Z*1.18,.215,.215,steel,n);
            g.Pipe(Z*.71-Y*.433,Z*.71+Y*.433,.182,.182,c.rim,n);
            g.Pipe(hub-X*.126,hub+X*.23,.094,.094,rubber,n);
            g.Wheel(hub-X*.077,Y,Z,.423,.088,trim,n);
            for(int i=0;i<5;++i)g.Beam(hub-X*.077,hub-X*.077+Polar(Y,Z,i*Tau/5.)*.356,.024,edge);
            g.Pipe(hub-X*.167,hub-X*.141,.067,.067,Bulb,6);
            break;
        }
        case K::Drone:
            g.Pipe(base,Z*.932,.065,.037,Bulb,5);
            g.Box(Z*1.077,{.497,.353,.277},steel);
            g.Box(Z*1.161,{.382,.37,.143},edge);
            g.Pipe({-.248,0,1.072},{-.293,0,1.072},.089,.066,Bulb,7);
            for(double s:{-1.,1.})for(double t:{-1.,1.})
            {
                const Point rotor{s*.339,t*.344,1.13};
                g.Beam(Z*1.07,rotor,.047,rubber);
                g.Wheel(rotor,X,Y,.188,.041,trim,n);
                g.Beam(rotor-X*.117,rotor+X*.117,.016,edge);
            }
            break;
        case K::Culture: case K::Mineral:
            g.Pipe(base,Z*.313,.35,.407,c.coat,n);
            g.Pipe(Z*.313,Z*.393,.411,.421,rubber,n);
            for(int j=0;j<5;++j)
            {
                const Point ray=Polar(X,Y,j*2.39);
                const Point stem=Z*.385+ray*.158,tip=Z*(.857+.18*std::cos(j*2.1))+ray*.29;
                if(kind==K::Mineral)g.Spire(stem,tip,.129,j%2?edge:c.rim);
                else
                {
                    g.Pipe(stem,tip,.067,.041,edge,5);
                    g.Pipe(tip,tip+Z*.038,.146,.148,Bulb,6);
                    g.Pipe(tip+Z*.038,tip+Z*.147,.161,.051,j%2?0x9F40B3:c.rim,6);
                }
            }
            crown=1.626;
            break;
        case K::Scanner: case K::Console: case K::Tram:
            foot();
            display(Z*.996,.87,.642);
            g.Box({.064,0,.636},{.146,.422,.206},trim);
            g.Box({-.181,0,.636},{.416,.76,.103},edge);
            for(int i=-3;i<=3;++i)
                g.Box({-.23,i*.093,.708},{.171,.067,.044},!i?Bulb:rubber);
            if(kind==K::Scanner)
            {
                for(double s:{-1.,1.})g.Box({-.149,s*.419,.92},{.282,.064,.565},steel);
                g.Box({-.232,0,1.19},{.062,.799,.037},Bulb);
            }
            if(kind==K::Tram)for(double s:{-1.,1.})
            {
                g.Box({0,s*.457,.732},{.12,.081,1.23},rubber);
                for(int i=0;i<4;++i)g.Box({0,s*.457,.48+i*.224},{.14,.093,.092},trim);
            }
            break;
        case K::Recorder: case K::Key: case K::Keys: case K::Toolbox: case K::Medkit:
        {
            const bool medic=kind==K::Medkit;
            g.Box(Z*.492,{.578,.721,.741},medic?edge:rubber);
            g.Box(Z*.788,{.608,.753,.125},medic?red:trim);
            g.Box(Z*.181,{.614,.749,.117},steel);
            for(double s:{-1.,1.})g.Box({-.297,s*.311,.52},{.069,.061,.612},steel);
            grip(Z*.961,.185);
            if(medic)
            {
                for(double s:{-1.,1.})
                {
                    g.Box({s*.298,0,.49},{.043,.317,.114},red);
                    g.Box({s*.306,0,.49},{.047,.118,.324},red);
                    g.Box({0,s*.363,.49},{.184,.037,.048},Bulb);
                }
            }
            else if(kind==K::Recorder)display({-.309,0,.489},.492,.384);
            else if(kind==K::Key||kind==K::Keys)
            {
                g.Rim({-.307,0,.576},Y*(-1.),Z,.117,.048,Bulb,n);
                g.Box({-.313,0,.388},{.044,.05,.176},edge);
                g.Box({-.317,.054,.343},{.052,.124,.046},edge);
            }
            else for(int i=-2;i<=2;++i)
            {
                g.Box({-.312,i*.093,.487},{.035,.051,.286},i?steel:Bulb);
                if(fine)g.Box({.31,i*.093,.487},{.045,.054,.199},edge);
            }
            crown=1.427;
            break;
        }
        case K::Mask:
            foot();
            g.Pipe(Z*.51,Z*1.164,.264,.307,steel,n);
            g.Pipe(Z*.97,Z*1.071,.314,.314,screen,n);
            g.Pipe(Z*1.021,Z*1.087,.317,.317,Bulb,n);
            for(double s:{-1.,1.})
            {
                const Point dir=Unit(Y*s-X),m=Z*.761;
                g.Pipe(m+dir*.178,m+dir*.41,.169,.138,rubber,8);
                g.Pipe(m+dir*.384,m+dir*.438,.144,.139,trim,8);
            }
            crown=1.607;
            break;
        case K::Ingot:
            foot();
            for(int i=-1;i<=1;++i)g.Box({0,i*.214,.69},{.567,.19,.243},i?c.rim:edge);
            for(double s:{-1.,1.})g.Box({0,s*.105,.915},{.567,.189,.201},trim);
            g.Box(Z*1.108,{.567,.19,.167},edge);
            g.Box({-.289,0,1.111},{.026,.117,.041},Bulb);
            crown=1.611;
            break;
        default: break;
        }
        pin(Z*crown);
    }
}
