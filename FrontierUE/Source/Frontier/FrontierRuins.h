#pragma once

// Surveyed, pre-fractured scenery. The client and authority use the same
// centimetre records. Nothing here ticks, creates a rigid body or re-rolls.
#include "FrontierHabitat.h"
#include <utility>

namespace FrontierRuins
{
    using FrontierHabitat::Point;
    using FrontierHabitat::X;
    using FrontierHabitat::Y;
    using FrontierHabitat::Z;
    using FrontierHabitat::Tau;
    using FrontierHabitat::Polar;
    using FrontierHabitat::Cross;
    using FrontierHabitat::Unit;
    using FrontierHabitat::Shade;
    using FrontierHabitat::Tone;

    enum class Type {Rover,Freight,Store,Break,Wall};
    struct Site
    {
        int level,district;
        Type kind;
        int x,y,z,yaw,scale,seed,fracture;
        constexpr Point Feet() const {return {x*.01,y*.01,z*.01};}
        constexpr double Size() const {return scale*.01;}
        Point Along() const {return Polar(X,Y,Tau*yaw/360.);}
        Point World(Point p) const
        {
            const Point u=Along();
            return Feet()+(u*p.x+Cross(Z,u)*p.y+Z*p.z)*Size();
        }
        Point Engine() const {return World({1.08,-.14,.84});}
    };
    constexpr Site Sites[]={
#include "FrontierRuinsSites.inl"
    };

    // Collision follows the surviving masses, not wire, paint, ashes or loose
    // chips. Leave the low middle of a burst wall usable as a firing slit.
    // The full-height peeled wall already has a surveyed hull and jump guard.
    template<class Visitor>
    inline void Hulls(const Site& site,Visitor visit)
    {
        auto body=[&](Point p,Point span,double yaw=0.)
        {
            visit(site.World(p),span*site.Size(),site.yaw+yaw);
        };
        switch(site.kind)
        {
        case Type::Rover:
            body({0,0,.49},{3.74,1.76,.83});
            body({-.49,0,1.15},{1.57,1.31,.49});
            break;
        case Type::Freight: body({0,0,.68},{3.24,1.48,1.36});break;
        case Type::Store:
            body({-.50,0,.5},{1.02,.92,1.},-7.);
            body({.59,.01,.32},{.58,.89,.60},12.);
            break;
        case Type::Break:
            body({0,0,.145},{3.8,.72,.29});
            body({-1.21,0,.83},{1.29,.49,1.08});
            body({1.49,0,.64},{.75,.49,.70});
            break;
        case Type::Wall:break;
        }
    }

    template<class Sink>
    struct Frame
    {
        Sink& mesh;
        Point origin,u,v,w;
        Frame(Sink& out,const Site& r):mesh(out),origin(r.Feet()),u(r.Along()*r.Size()),v(Cross(Z,u)),w(Z*r.Size()){}
        Point At(Point a) const {return origin+u*a.x+v*a.y+w*a.z;}
        void tri(Point a,Point b,Point c,Tone t){mesh.tri(At(a),At(b),At(c),t);}
        void quad(Point a,Point b,Point c,Point d,Tone t){mesh.quad(At(a),At(b),At(c),At(d),t);}
    };

    constexpr Tone Cinder=0x201F21,Iron=0x4C4644,Oxide=0x8B412B,Bare=0xBCACA1,
                   Ash=0x595557,Rubber=0x181A20,Copper=0xD98243;

    template<class Sink>
    struct Works
    {
        Frame<Sink> frame;
        FrontierHabitat::Studio<Frame<Sink>> art;
        FrontierHabitat::Enamel c;
        unsigned state;
        bool fine;
        Works(Sink& out,const Site& site,bool detail):frame(out,site),art(frame,site.level,detail),
            c(art.c),state(unsigned(site.seed)),fine(detail){}
        double Draw()
        {
            state=state*1664525u+1013904223u;
            return (state>>8)*(1./16777216.);
        }
        void Shards(Point p,Point spread,int n)
        {
            for(int i=0;i<n;++i)
            {
                const double size=.049+.126*Draw(),a=Tau*Draw();
                const Point u=Polar(X,Y,a)*size,v=Cross(Z,u)*(.54+Draw()*.51);
                const Point m=p+X*(spread.x*(Draw()*2.-1.))+Y*(spread.y*(Draw()*2.-1.));
                const Point l=m-u,r=m+u,f=m+v,b=m-v*.76;
                const Point cap=m+Z*(size*(.32+.87*Draw()))+u*.36,tip=m-u*.56+Z*(size*.51);
                const Tone tone=i%5==1?Oxide:i%3==0?Iron:c.coat;
                frame.tri(l,b,tip,Iron);frame.tri(b,r,cap,Shade(tone,157));
                frame.tri(tip,b,cap,tone);frame.tri(f,tip,cap,i%3?Ash:c.rim);
                frame.tri(r,f,cap,Shade(tone,188));frame.tri(f,l,tip,tone);
            }
        }

        // Continuous, round, sagging cable jacket. Sharing each successive
        // ring avoids cracks between straight cylinder segments at the bends.
        void Hose(Point a,Point b,Point bend,double radius,Tone paint,int steps)
        {
            const int n=fine?6:4;
            Point ring[6],next[6];
            for(int j=0;j<=steps;++j)
            {
                const double t=double(j)/steps;
                const Point at=a+(b-a)*t+bend*(4.*t*(1.-t));
                const Point tangent=Unit(b-a+bend*(4.-8.*t));
                const Point side=Unit(Cross(tangent,Y)),up=Cross(tangent,side);
                for(int i=0;i<n;++i)next[i]=at+Polar(side,up,Tau*i/n)*radius;
                if(j)for(int i=0;i<n;++i)
                {
                    const int k=(i+1)%n;
                    frame.quad(ring[i],ring[k],next[k],next[i],i?paint:Shade(paint,195));
                }
                for(int i=0;i<n;++i)ring[i]=next[i];
            }
        }
        // Split runs with an actual open bore and a galvanized coupling.
        void Sever(Point a,Point b,double r,Tone paint)
        {
            const int n=fine?12:8;
            const Point d=Unit(b-a),u=Unit(Cross(d,std::abs(d.z)>.94?X:Z));
            const Point v=Cross(d,u);
            art.Pipe(a,b,r,r,paint,n,false);
            art.Pipe(b-d*(2.21*r),b-d*(1.64*r),r*1.22,r*1.22,Iron,n);
            art.Pipe(b-d*(1.92*r),b-d*(1.77*r),r*1.25,r*1.25,Bare,n,false);
            art.Rim(b,u,v,r,r*.18,Bare,n);
            art.Pipe(b-d*(1.6*r),b,.82*r,.82*r,Cinder,n,false,true);
        }

        // Tapered cross section with a sloping metal roof, exposed bevels and
        // dark lower returns. The cut faces stay visible even in close views.
        void Shell(Point a,Point b,Point half0,Point half1,Tone tone)
        {
            const Point u=X*half0.x,v=Y*half0.y,w=X*half1.x,t=Y*half1.y;
            frame.quad(a-u-v,a+u-v,b+w-t,b-w-t,Shade(tone,213));
            frame.quad(a+u-v,a+u+v,b+w+t,b+w-t,Shade(tone,227));
            frame.quad(a+u+v,a-u+v,b-w+t,b+w+t,tone);
            frame.quad(a-u+v,a-u-v,b-w-t,b-w+t,Shade(tone,176));
            art.Panel(b,w,t,tone);
            art.Panel(a,v,u,Shade(tone,117));
        }
        void Rover()
        {
            const Tone paint=Draw()>.5?Shade(c.mark,198):Shade(c.coat,205);
            const int sides=fine?15:10;
            // Collapsed suspension, exposed hubs and scorched wheel arches.
            art.Box({0,0,.415},{3.58,1.19,.54},Rubber);
            Shell({0,0,.54},{-.04,0,.895},{1.83,.80,0},{1.72,.72,0},paint);
            Shell({-.42,0,.889},{-.53,0,1.27},{1.12,.688,0},{.85,.618,0},Cinder);
            Shell({-.53,0,1.261},{-.59,0,1.403},{.90,.65,0},{.77,.57,0},Iron);
            for(double s:{-1.,1.})
            {
                const Point side=Y*s;
                for(int i=0;i<3;++i)
                {
                    const Point h{(i-1)*1.23,s*.62,.365};
                    const double r=i==2&&s>0?.313:.361;
                    const Point axis=Unit(side+X*(s>0&&i==2?.21:0.));
                    const Point rim=h+axis*.273;
                    art.Pipe(h,rim,r,r,Rubber,sides,false);
                    art.Rim(rim,Z,X*s,r,r*.39,Cinder,sides);
                    art.Pipe(rim-axis*.039,rim,r*.52,r*.61,Iron,sides,false);
                    art.Rim(rim-axis*.038,Z,X*s,r*.53,r*.35,i==2?Oxide:Ash,sides);
                    art.Pipe(rim-axis*.046,rim+axis*.009,r*.26,r*.23,Iron,6);
                    if(fine)for(int k=0;k<6;++k)
                    {
                        const Point bolt=rim-axis*.034+Polar(X,Z,Tau*k/6)*.142;
                        art.Pipe(bolt,bolt+axis*.02,.021,.022,Bare,5);
                    }
                    const Point arch=h+Z*.38+side*.176;
                    art.Beam(arch-X*.443,arch+X*.434,.051,i==2?Oxide:Iron);
                    art.Beam(arch-X*.423,arch-X*.531-Z*.163,.046,Cinder);
                    if(i==2)art.Beam(arch+X*.41,arch+X*.593+side*.079-Z*.265,.041,Bare);
                }
                const Point rail={-.56,s*.677,1.291};
                art.Beam(rail-X*.908,rail+X*.96,.041,Bare);
                art.Beam(rail+X*.89,rail+X*1.21-Z*.402,.055,Iron);
                art.Beam(rail-X*.86,rail-X*1.03-Z*.41,.05,Iron);
                art.Beam(rail-X*.169,rail-X*.165-Z*.39,.04,paint);
                art.Beam(rail-X*.96-Z*.33,rail+X*1.12-Z*.33,.035,Oxide);
                // Fragments of tempered glass remain in the frame.
                const Point pane=rail+side*.025-Z*.064;
                for(int i=0;i<5;++i)
                {
                    const Point b=pane+X*(i*.31-.77);
                    frame.tri(b,b+X*(.254*s),b-Z*(Draw()*.243+.054)+X*.11,0x446776);
                }
                const Point light={1.811,s*.574,.724};
                art.Box(light,{.071,.275,.18},Cinder);
                art.Panel(light+X*.037,Y*.102,Z*.041,s>0?Copper:Iron);
                art.Box({-1.832,s*.582,.623},{.11,.22,.21},Iron);
                art.Panel({-1.89,s*.582,.623},Z*.071,Y*.042,0x972629);
            }
            art.Box({1.806,0,.46},{.163,1.66,.15},Iron);
            art.Box({1.807,0,.689},{.041,.78,.26},Rubber);
            for(int k=-3;k<=3;++k)art.Panel({1.83,k*.107,.69},Y*.011,Z*.121,Iron);
            // Raised bonnet torn at one hinge, intake manifold and feed lines.
            art.Box({1.115,0,.897},{1.05,1.071,.041},Cinder);
            for(int k=-2;k<=2;++k)
                art.Pipe({1.1+k*.132,-.46,.916},{1.1+k*.132,.24,.923},.052,.052,k==2?Oxide:Iron,6,false);
            frame.quad({.687,.34,.917},{1.602,.37,.917},{1.44,.703,1.09},{.79,.596,1.164},paint);
            Hose({.57,-.56,.94},{1.56,-.44,.94},{.08,-.14,.131},.038,Oxide,6);
            art.Beam({-1.306,.56,1.306},{-1.726,.67,1.431},.013,Bare);
            Shards({1.724,.03,.01},{.73,1.32,0},fine?24:12);
        }

        void Freight()
        {
            // Deformed ISO locker. Twisted ribs, lifted corner hatch, foil
            // insulation, dented corrugation, locking bars and cargo marks.
            const Tone paint=Draw()<.45?0x834A32:Shade(c.coat,204);
            art.Box({0,0,.68},{3.15,1.30,1.25},Cinder);
            for(double s:{-1.,1.})
            {
                const Point v=Y*s;
                for(double h:{.08,1.282})
                {
                    art.Box({0,.69*s,h},{3.28,.13,.142},Iron);
                    art.Box({1.568*s,0,h},{.105,1.32,.11},Ash);
                }
                for(double t:{-1.,1.})
                {
                    art.Box({1.547*t,.68*s,.671},{.14,.161,1.28},Oxide);
                    for(double h:{.09,1.28})
                        art.Panel({1.552*t,.765*s,h},Z*.027,X*(.05*s),Rubber);
                }
                const int gap=int(Draw()*6)+2;
                for(int i=0;i<12;++i)
                {
                    const double x=i*.244-1.341;
                    const Point rib{x,.677*s,.69};
                    if(i==gap)
                    {
                        Hose(rib-Z*.56,rib+Z*.56,{.08,.177*s,-.132},.023,Oxide,6);
                        continue;
                    }
                    const Tone tone=i==gap+1?Oxide:i==1?Shade(paint,205):paint;
                    const Point u=Z*.533,outer=rib+v*(.049-.03*Draw());
                    const Point left=X*(-.121*s),right=X*(.121*s);
                    const Point a=rib+left,b=outer+left*.54,d=outer+right*.54,e=rib+right;
                    for(auto pair:{std::pair<Point,Point>{a,b},{b,d},{d,e}})
                        frame.quad(pair.first-u,pair.first+u,pair.second+u,pair.second-u,tone);
                }
                const Point plate={1.131,.736*s,.929};
                art.Panel(plate,Z*.169,X*(.231*s),Bare);
                for(int i=0;i<4;i++)art.Panel(plate+v*.007+Z*(.106-i*.061),Z*.012,X*(s*(.164-.026*(i%3))),Iron);
                art.Beam({-1.29,.738*s,.257},{-.836,.738*s,.257},.029,c.mark);
                const Point door={-1.581,.32*s,.686};
                art.Box(door,{.043,.577,1.02},paint);
                art.Pipe(door-X*.044-Z*.534,door-X*.044+Z*.534,.026,.026,Bare,6,false);
                for(double h:{-.381,.377})art.Box(door-X*.041+Z*h,{.048,.14,.08},Iron);
            }
            art.Panel({0,0,1.314},X*1.52,Y*.642,paint);
            for(int i=-3;i<=3;i++)art.Box({.388*i,0,1.324},{.092,1.29,.028},Iron);
            art.Beam({1.621,-.67,1.113},{1.621,.63,.574},.071,Oxide);
            art.Beam({1.621,-.48,.211},{1.621,.147,.726},.044,Iron);
            Shards({1.851,.013,.008},{.476,.928,0},fine?18:11);
        }

        void Store()
        {
            // Unpainted, fallen drums are empty. Red, upright fuel tanks are
            // reserved for the original gameplay objects and their hit logic.
            const double yaw=-7.*Tau/360.;
            const Point crate{-.50,0,.5},u=Polar(X,Y,yaw),v=Cross(Z,u);
            art.Box(crate,{.98,.86,.96},c.coat,yaw);
            for(double s:{-1.,1.})
            {
                for(double t:{-1.,1.})
                {
                    const Point corner=crate+u*(s*.462)+v*(t*.397);
                    art.Box(corner,{.116,.11,1.01},Iron,yaw);
                    for(double h:{-.441,.441})
                        art.Box(corner+Z*h,{.129,.125,.11},Bare,yaw);
                }
                art.Box(crate+Z*(s*.409),{1.012,.912,.084},Oxide,yaw);
                art.Box(crate+u*(s*.28),{.057,.922,.982},Cinder,yaw);
                art.Box(crate+u*(s*.28)+v*.461+Z*.334,{.094,.027,.175},Bare,yaw);
                art.Panel(crate+v*(s*.438),Z*.143,u*(.179*s),c.mark);
                for(int i=-1;i<=1;i++)
                {
                    const Point band=crate+v*(s*.445)+u*(i*.105);
                    art.Panel(band,u*(.054*s)+Z*.131,u*(-.026*s),Cinder);
                }
            }
            const int n=fine?16:10;
            const Point along=Polar(Y,X*(-1.),12.*Tau/360.),rim=Cross(along,Z);
            const Point drum{.59,.01,.321};
            art.Pipe(drum-along*.452,drum+along*.452,.297,.297,0x535A5C,n,false);
            for(double side:{-1.,1.})
            {
                const Point cap=drum+along*(side*.446);
                art.Pipe(cap-along*(side*.056),cap,.313,.318,Iron,n,false);
                art.Rim(cap,Z,rim*side,.318,.04,Bare,n);
                art.Pipe(cap-along*(side*.081),cap,.275,.278,Cinder,n,false,true);
                art.Pipe(cap-along*(side*.078),cap-along*(side*.063),.272,.272,Iron,n);
                const Point plug=cap+rim*.135+Z*.062;
                art.Pipe(plug-along*(side*.065),plug,.045,.052,Cinder,6);
                const Point band=drum+along*(side*.15);
                art.Pipe(band-along*.013,band+along*.013,.308,.308,Bare,n,false);
            }
            Shards({.36,-.713,.011},{1.107,.419,0},fine?16:8);
        }

        void Breach()
        {
            // A missing span, through-holes, exposed bars and two surviving
            // shoulders. Geometry tracks the three low boxes in Hulls().
            art.Box({0,0,.143},{3.8,.72,.286},Iron);
            for(double s:{-1.,1.})
            {
                const double start=s<0?.58:1.13;
                const double h=s<0?1.373:.995;
                const double step=(1.87-start)/7.;
                Point previous={s*start,0,h-.3};
                for(int i=0;i<7;++i)
                {
                    const double r=Draw();
                    const Point next={s*(start+(i+1)*step),0,h-.148+.197*r};
                    const Point depth=Y*(s*.256);
                    const Point bottom={previous.x,0,.283},foot={next.x,0,.283};
                    frame.quad(previous-depth,next-depth,next+depth,previous+depth,i%2?Ash:Bare);
                    frame.quad(bottom-depth,foot-depth,next-depth,previous-depth,c.coat);
                    frame.quad(foot+depth,bottom+depth,previous+depth,next+depth,Shade(c.coat,220));
                    if(i==0)frame.quad(bottom+depth,bottom-depth,previous-depth,previous+depth,Iron);
                    if(i==6)frame.quad(foot-depth,foot+depth,next+depth,next-depth,Iron);
                    if(i==0||i==1)
                    {
                        const Point shard=previous-depth;
                        // Torn triangular stub protrudes into the gap.
                        frame.tri(shard,shard-X*(s*.18)-Z*.168,shard-Z*.45,Iron);
                    }
                    previous=next;
                }
                for(int i=0;i<3;++i)
                {
                    const Point rod={s*start,.108*(i-1),h-.407-.152*i};
                    art.Beam(rod+X*(.12*s),rod-X*((.28+Draw()*.21)*s)+Z*(Draw()*.16-.119),.015,Oxide);
                }
                const Point mount={1.771*s,0,.555};
                art.Box(mount,{.14,.576,.63},c.dark);
                for(double t:{-1.,1.})
                    art.Panel(mount+Y*(.293*t),Z*.214,X*(.037*t),c.mark);
            }
            Sever({-1.62,.297,.667},{-.112,.317,.515},.087,Oxide);
            Sever({1.76,.303,.655},{.722,.377,.652},.087,Iron);
            Hose({-.96,-.279,.945},{1.52,-.30,.767},{.22,-.134,-.524},.026,Rubber,8);
            Shards({0,.58,.009},{1.68,.46,0},fine?23:15);
            Shards({-.2,-.576,.009},{1.472,.42,0},fine?14:7);
        }

        void Wall(double rise)
        {
            // Face normal is +Y. A bay cut down to studs, with torn enamel
            // skins curled off both sides. The dark back is the intact core.
            const double offset=(Draw()-.5)*.51;
            const Point m{offset,0,0};
            art.Box({0,.066,1.534},{4.764,.125,2.911},Cinder);
            for(int i=0;i<8;i++)
            {
                const Point stud{i*.6-2.1,.139,1.48};
                art.Box(stud,{.076,.052,2.739},i%3?Iron:Oxide);
                for(double h:{-.868,.815})
                    art.Panel(stud+Y*.029+Z*h,Z*.059,X*.019,Bare);
            }
            for(double s:{-1.,1.})
            {
                art.Box({s*2.319,.158,1.517},{.132,.119,2.963},Ash);
                art.Box({0,.161,1.537+s*1.371},{4.604,.142,.112},Iron);
                art.Panel({0,.238,1.539+s*1.37},Z*.019,X*2.108,c.mark);
                // Folded, ragged cuts expose the seam and conduit tray. Use
                // triangles instead of flat plates to avoid an artificial edge.
                auto edge=[&](double z)
                {
                    const double gap=.55+Draw()*.38+.255*std::sin(z*2.81);
                    return m+Point{gap*s,.262+.124*Draw(),z};
                };
                Point lower=edge(.224);
                for(int i=0;i<10;++i)
                {
                    const Point upper=edge(.224+(i+1)*.262);
                    const Point a={s*2.262,.236,lower.z},b={s*2.262,.236,upper.z};
                    const Point lip=Y*.037;
                    if(s>0)
                    {
                        frame.tri(a,lower,upper,c.coat);frame.tri(a,upper,b,Shade(c.coat,245));
                        frame.quad(lower,lower-lip,upper-lip,upper,Bare);
                    }
                    else
                    {
                        frame.tri(a,b,upper,c.coat);frame.tri(a,upper,lower,Shade(c.coat,239));
                        frame.quad(lower,upper,upper-lip,lower-lip,Bare);
                    }
                    lower=upper;
                }
                for(int i=0;i<4;++i)
                {
                    const Point bolt={s*2.318,.223,.431+i*.696};
                    art.Pipe(bolt-Y*.015,bolt+Y*.019,.035,.034,Bare,6);
                }
            }
            Sever(m+Point{-1.015,.263,2.14},m+Point{-.108,.328,2.046},.122,Iron);
            Sever(m+Point{1.294,.282,2.14},m+Point{.48,.422,1.545},.122,Oxide);
            Hose(m+Point{.85,.339,2.212},m+Point{-.883,.314,2.22},{-.071,.145,-1.152},.032,Copper,10);
            Hose(m+Point{1.007,.301,2.716},m+Point{-.96,.304,2.51},{.221,.084,-.712},.036,Rubber,9);
            for(int i=0;i<3;++i)
            {
                const Point a=m+Point{-.48+.258*i,.287,2.775};
                const Point b=m+Point{-.51+.268*i,.431,.461+.19*i+Draw()*.345};
                Hose(a,b,{.212*(i-1),.061,-.133},.03-i*.004,i==1?Oxide:Rubber,7);
                art.Pipe(b+Z*.012,b-Z*.069,.013,.011,Copper,5);
                art.Beam(b-Z*.064,b+X*(i%2?.027:-.041)-Z*.13,.007,Copper);
            }
            // Buckled panel dangling from one bottom corner.
            const Point flap={-1.178,.364,.963},u=X*.431-Z*.156,v=Z*.357+Y*.115+X*.131;
            art.Panel(flap,v,u,Iron);
            art.Panel(flap+Y*.012,v*.906,u*.914,c.coat);
            for(int i=-2;i<=2;++i)art.Panel(flap+Y*.019+v*(.19*i),v*.039,u*.51,Cinder);
            Shards({.018,.464,.007},{1.78,.41,0},fine?22:14);
            if(rise<.43)return;
            // Fractured upper cladding, with exposed reinforcement extending
            // into the gaps. Match the available height on this exact hull.
            const double crown=2.954+rise;
            const double damage=.64+Draw()*.28;
            Point last{-2.19,.204,crown-.064};
            for(int i=1;i<=13;++i)
            {
                const double x=i*(4.38/13)-2.19;
                const double loss=(1.-std::abs(x)/2.19)*(.35+Draw()*.65)*damage;
                const Point next{x,.204+.113*Draw(),crown-.049-rise*loss};
                const Point a{last.x,.201,2.954},b{x,.201,2.954};
                frame.tri(a,next,b,Cinder);
                frame.tri(a,last,next,i%3?Iron:Oxide);
                frame.quad(last,next,next-Y*.105,last-Y*.105,Bare);
                if(i%2==1)
                {
                    const Point bolt=next+Y*.037;
                    const double h=crown-next.z;
                    art.Beam(bolt-Z*.117,bolt+Z*(h*.733)+X*(.139*Draw()),.016,Oxide);
                }
                last=next;
            }
            const Point left{-1.868,.28,crown-.214},right{1.957,.329,crown-.226};
            art.Box(left,{.174,.198,.22},Iron);
            art.Box(right,{.174,.198,.22},Iron);
            Hose(left,right,{-.183,.156,-rise*.75-.398},.036,Rubber,11);
            Sever(right,right+Point{-1.002,.224,-rise*.49},.081,Oxide);
        }
    };

    template<class Writer>
    void Build(Writer& sink,int map,int district,bool fine)
    {
        for(const auto& site:Sites)
        {
            if(site.level!=map||site.district!=district)continue;
            Works<Writer> piece(sink,site,fine);
            switch(site.kind)
            {
            case Type::Rover:piece.Rover();break;
            case Type::Freight:piece.Freight();break;
            case Type::Store:piece.Store();break;
            case Type::Break:piece.Breach();break;
            case Type::Wall:piece.Wall(site.fracture*.01);break;
            }
        }
    }
}
