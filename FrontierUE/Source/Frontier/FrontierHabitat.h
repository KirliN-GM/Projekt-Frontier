#pragma once

// Survey coordinates in metres. Decoration uses existing surfaces. The
// separately marked low barriers share a single source with their colliders.
#include <cmath>
#include <initializer_list>

namespace FrontierHabitat
{
    using Tone=unsigned;
    constexpr double Tau=6.283185307179586;
    constexpr Tone Bulb=0x1000000u;
    struct Point
    {
        double x,y,z;
        constexpr Point operator+(Point b) const {return {x+b.x,y+b.y,z+b.z};}
        constexpr Point operator-(Point b) const {return {x-b.x,y-b.y,z-b.z};}
        constexpr Point operator*(double k) const {return {x*k,y*k,z*k};}
    };
    constexpr Point X{1,0,0},Y{0,1,0},Z{0,0,1};
    constexpr Point Cross(Point a,Point b)
    {
        return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    }
    constexpr double Dot(Point a,Point b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    inline Point Unit(Point a){return a*(1./std::sqrt(Dot(a,a)));}
    inline Point Polar(Point u,Point v,double angle){return u*std::cos(angle)+v*std::sin(angle);}
    constexpr Tone Shade(Tone rgb,unsigned gain)
    {
        return rgb==Bulb?rgb:(((rgb&0xff00ffu)*gain>>8)&0xff00ffu)|(((rgb&0xff00u)*gain>>8)&0xff00u);
    }
    struct Enamel {Tone dark,coat,rim,mark,lamp;};
    constexpr Enamel Scheme[]={
        {0x151F2B,0x35485F,0x98B5C9,0xDD993B,0x69EEFF}, // 01 ship
        {0x322826,0x86513D,0xD6B581,0xCE4E24,0xFFD277}, // 02 Khepri
        {0x102F3D,0x245768,0x88BCBC,0xE57936,0x62FCEF}, // 03 Nereida
        {0x222736,0x526074,0xCBD3D6,0xD45330,0xFFC477}, // 04 Stratos
        {0x173125,0x436241,0xA7B755,0xD8CF72,0xB7F56C}, // 05 Eden
        {0x172C45,0x4B779B,0xA1D4DF,0xED6A22,0x70F4FF}, // 06 Borealis
        {0x231E20,0x4F3A31,0x976048,0xD95822,0xFF6426}, // 07 Vulcan
        {0x1B252E,0x45535A,0x8B9DA8,0xD39B4D,0xFFE587}, // 08 Helix
        {0x1D223B,0x534D88,0x639ED9,0xC073C6,0x60F7F9}, // 09 Lumen
        {0x251A2C,0x503752,0xA89089,0xAF5046,0xFF6983}, // 10 Nexus
        {0x332D28,0x7F4330,0xB79266,0x469396,0xFFCA65}, // 11 Rusthaven
        {0x1C2839,0x45607A,0xBAD3CF,0x40867D,0xC9FFEB}, // 12 Bastion Helios
        {0x1A2026,0x444B52,0x826D54,0xE28722,0xFFA242}, // 13 Ferrum
        {0x171831,0x343055,0x547F9D,0xC34471,0xFF55C8}, // 14 Night Arcade
        {0x16293D,0x496580,0xCBD1D9,0xDC5B27,0x84EAFF}, // 15 Polar Station
        {},
        {0x192331,0x364861,0x536781,0xAB3044,0xFF934D},
        {0x12262B,0x324F56,0x687D7D,0xA96439,0x63FFDF},
        {0x192637,0x36495E,0x788693,0xBA9D67,0x56DBFF},
        {0x101822,0x2E3A4B,0x475361,0x4D865C,0x83FFA3},
        {0x132A31,0x374F5C,0x5E747D,0xB77E54,0x57E3FF}
    };
    struct Surface
    {
        // Vertex alpha controls the amount of exposed metal in M_OperatorAlloy.
        unsigned char alloy;
        double scale;
        unsigned char gain;
    };
    inline Surface Finish(int map,double up,Tone rgb)
    {
        const bool floor=up>.87;
        const int r=int(rgb>>16),g=int((rgb>>8)&255u),b=int(rgb&255u);
        if(map==2 || map==11)
        {
            if(r>g+18 && g>b+8) return {27,1./222.,231};
        }
        if(map==5 && g>r && g>b) return {21,1./157.,242};
        if(map==3 && b>r+27 && g>r+22) return {128,1./346.,241};
        if(map==7 && r>g+27) return {61,1./177.,239};
        if((map==6||map==15)&&b>=r && g>125) return {75,1./265.,214};
        if(map==9 && b>r+36) return {134,1./270.,238};
        if(map==14 && floor) return {173,1./226.,218};
        if(floor) return {99,1./176.,230};
        if(r>115 && g>112 && b>99) return {185,1./123.,232};
        return {146,1./141.,241};
    }

    struct BoxShape
    {
        Point center,span;
        double yaw;
        bool ground;
    };
    struct Bed { double lateral,altitude; };
    // The same centimetre records feed both simple collision and the visible
    // cases. Ship barriers lie across +Y, colony barriers across +X.
    struct ShieldSite
    {
        int level,district,x,y,base,depth,width,height;
        constexpr Point Feet() const { return {x*.01,y*.01,base*.01}; }
        constexpr Point Span() const
        {
            return level==1?Point{width*.01,depth*.01,height*.01}:Point{depth*.01,width*.01,height*.01};
        }
        constexpr Point Centre() const { return Feet()+Z*(height*.005); }
    };
    constexpr ShieldSite Shields[]={
#include "FrontierHabitatSites.inl"
    };


    // For ordinary sections the forward axis is +X. The ship is +Y.
    template<class Writer>
    struct Studio
    {
        Writer& emit;
        int map;
        bool fine;
        Enamel c;
        Studio(Writer& sink,int mission,bool detail):emit(sink),map(mission),fine(detail),c(Scheme[mission-1]) {}

        void Panel(Point m,Point u,Point v,Tone paint)
        {
            emit.quad(m-u-v,m+u-v,m+u+v,m-u+v,paint);
        }
        void Box(Point m,Point size,Tone paint,double turn=0.)
        {
            const Point a=Polar(X,Y,turn)*(size.x*.5);
            const Point b=Polar(Y,X*(-1.),turn)*(size.y*.5);
            const Point d=Z*(size.z*.5);
            Panel(m+a,b,d,Shade(paint,221));Panel(m-a,d,b,Shade(paint,221));
            Panel(m+b,d,a,Shade(paint,233));Panel(m-b,a,d,Shade(paint,233));
            Panel(m+d,a,b,paint);Panel(m-d,b,a,Shade(paint,157));
        }
        void Beam(Point a,Point b,double half,Tone paint)
        {
            const Point axis=Unit(b-a),m=(a+b)*.5;
            const Point u=Unit(Cross(axis,std::abs(axis.z)>.94?X:Z))*half;
            const Point v=Cross(axis,u),d=(b-a)*.5;
            Panel(a,v,u,Shade(paint,191));Panel(b,u,v,paint);
            Panel(m+u,v,d,paint);Panel(m-u,d,v,Shade(paint,216));
            Panel(m+v,d,u,Shade(paint,212));Panel(m-v,u,d,Shade(paint,232));
        }
        void Pipe(Point a,Point b,double r,double top,Tone paint,int n=8,bool ends=true,bool inside=false)
        {
            const Point axis=Unit(b-a);
            const Point u=Unit(Cross(axis,std::abs(axis.z)>.94?X:Z));
            const Point v=Cross(axis,u);
            Point last=u;
            for(int i=1;i<=n;++i)
            {
                const Point next=Polar(u,v,Tau*i/n);
                const Point aa=a+last*r,ab=a+next*r,ba=b+last*top,bb=b+next*top;
                const Tone tone=Shade(paint,(i%3==0)?226u:248u);
                if(inside)emit.quad(aa,ba,bb,ab,tone);
                else emit.quad(aa,ab,bb,ba,tone);
                if(ends)
                {
                    emit.tri(a,ab,aa,Shade(paint,187));
                    emit.tri(b,ba,bb,paint);
                }
                last=next;
            }
        }
        void Rim(Point o,Point u,Point v,double r,double w,Tone paint,int n=16,double begin=0.,double end=Tau)
        {
            Point last=Polar(u,v,begin);
            for(int i=1;i<=n;++i)
            {
                const Point next=Polar(u,v,begin+(end-begin)*i/n);
                emit.quad(o+last*r,o+next*r,o+next*(r-w),o+last*(r-w),paint);
                last=next;
            }
        }
        void Wheel(Point o,Point u,Point v,double r,double w,Tone paint,int n,double begin=0.,double end=Tau)
        {
            const Point t=Cross(u,v)*(w*.5);
            Point a=Polar(u,v,begin);
            for(int i=1;i<=n;++i)
            {
                const Point b=Polar(u,v,begin+(end-begin)*i/n);
                const Point l=o+a*r,k=o+b*r,m=o+b*(r-w),j=o+a*(r-w);
                emit.quad(l+t,k+t,m+t,j+t,paint);emit.quad(l-t,j-t,m-t,k-t,paint);
                emit.quad(l-t,k-t,k+t,l+t,Shade(paint,233));emit.quad(j-t,j+t,m+t,m-t,Shade(paint,166));
                if(i==1 && end-begin<Tau)emit.quad(l-t,l+t,j+t,j-t,paint);
                if(i==n && end-begin<Tau)emit.quad(k-t,m-t,m+t,k+t,paint);
                a=b;
            }
        }

        // Sparse stencilled sector ID. Seven strokes per digit, in the local plane.
        void Stencil(Point at,Point u,Point v,int number,Tone paint)
        {
            constexpr unsigned masks[]={119,36,93,109,46,107,123,37,127,111};
            for(int i=0;i<2;++i)
            {
                const unsigned bits=masks[(i?number%10:number/10)%10];
                // Cross(u,v) points outwards. Viewed from that side in UE's
                // left-handed space, the viewer's right is the -u direction.
                const Point origin=at+u*(i?-.76:.76);
                for(int j=0;j<7;++j) if(bits&(1u<<j))
                {
                    if(j%3==0)Panel(origin+v*(1.-j/3),u*.42,v*.088,paint);
                    else Panel(origin+u*(j%3==1?.46:-.46)+v*(j<3?.50:-.50),u*.087,v*.39,paint);
                }
            }
        }
        void Band(Point a,Point b,double width,Tone paint)
        {
            const Point t=Unit(Cross(Z,b-a))*(width*.5);
            emit.quad(a-t,b-t,b+t,a+t,paint);
        }

        // The narrow grooves use opaque faces so they read as material inlay
        // in shoulder view without extra transparent decals on mobile.
        void Hatch(Point p,Point u,Point v,int id)
        {
            const Point h=Z*.007;
            Panel(p,u*.91,v*.54,c.dark);
            Panel(p+h,u*.87,v*.50,c.coat);
            Panel(p+h*2.,u*.71,v*.33,c.dark);
            for(int i=-3;i<=3;++i)
                Panel(p+h*3.+u*(i*.188),u*.049,v*.30,Shade(c.rim,174));
            for(double s:{-1.,1.})
            {
                Panel(p+h*2.+u*(s*.786),u*.024,v*.38,c.mark);
                if(fine)for(double q:{-1.,1.})
                    Panel(p+h*2.+u*(s*.774)+v*(q*.426),u*.037,v*.037,c.rim);
            }
            if(fine)Stencil(p+v*.97,u*.22,v*.27,id,Shade(c.rim,175));
        }
        void Seal(Point p,Point u,Point v,double r)
        {
            const Point h=Z*.008;
            const int n=fine?20:12;
            Rim(p,u,v,r,r*.18,c.dark,n);
            Rim(p+h,u,v,r*.957,r*.046,c.rim,n);
            for(int j=0;j<4;++j)
            {
                const double a=Tau*j*.25;
                Rim(p+h,u,v,r*.87,r*.038,j%2?c.mark:Bulb,fine?4:2,a+.10,a+.80);
                if(fine)
                {
                    const Point radial=Polar(u,v,a);
                    Panel(p+h*2.+radial*(r*.917),radial*(.087*r),Cross(Z,radial)*(.042*r),c.coat);
                }
            }
        }


        void Spire(Point foot,Point tip,double radius,Tone paint)
        {
            const Point joint=foot+(tip-foot)*.71;
            Pipe(foot,joint,radius*.58,radius,paint,5,false);
            Pipe(joint,tip,radius,radius*.04,Shade(c.rim,221),5);
            if(fine||map==9)Beam(foot-X*(radius*.54),joint-X*(radius*.98),radius*.037,Bulb);
        }

        void Canopy(Point stool,double h,double phase)
        {
            const Point crown=stool+Z*h+Y*std::cos(phase)+X*std::sin(phase);
            Pipe(stool,crown,h*.052,h*.028,0x443928,6);
            const int branches=fine?15:7;
            for(int j=0;j<branches;++j)
            {
                const Point ray=Polar(X,Y,j*2.39+phase),side=Cross(Z,ray);
                const Point root=crown-Z*(h*j*.023),node=root+(ray*.17+Z*.078)*h;
                const Point tip=node+ray*(h*(.15+.04*(j%3)))-Z*(h*(.016+.05*(j%4)));
                const Point l=node-side*(h*.066)-Z*(h*.025),r=l+side*(h*.132);
                const Tone paint=j%4==0?c.rim:Shade(0x5E8B4E,248-j*6);
                emit.tri(root,l,node,paint);emit.tri(l,tip,node,paint);
                emit.tri(node,tip,r,Shade(paint,199));emit.tri(root,node,r,Shade(paint,199));
                const Tone under=Shade(paint,132);
                emit.tri(root,node,l,under);emit.tri(l,node,tip,under);
                emit.tri(node,r,tip,under);emit.tri(root,r,node,under);
                if(j%3==0)
                {
                    const Point pod=node-Z*(h*(.09+.046*(j%4)));
                    Beam(node,pod,h*.004,c.coat);
                    Pipe(pod,pod-Z*(h*.042),h*.017,h*.009,Bulb,5);
                }
            }
        }

        // Silhouettes are assembled behind the playable perimeter. The
        // repeated motif at extraction is a larger, axial variant.
        void Landmark(Point o,int district,double h)
        {
            const double phase=district*.86;
            const Point k=o+Z*h;
            const int n=fine?20:10;
            switch(map)
            {
            case 2: // Khepri, solar desalination sails on a common spindle
                Pipe(o,k,1.51,.59,c.coat);
                for(double s:{-1.,1.})
                {
                    const Point hinge=k+Y*(s*.67)-Z*(s+2.);
                    for(int i=0;i<4;++i)
                    {
                        const Point arm=Y*(s*1.63)+Z*(s*.41);
                        const Point tile=hinge+arm*(i+.5);
                        const Point chord=Polar(X,Z,phase*.24-.32)*2.1;
                        Panel(tile,chord,arm*.477,0x27405D);Panel(tile,arm*.477,chord,c.coat);
                        Beam(tile-chord-arm*.5,tile-chord+arm*.5,.087,c.rim);
                        Beam(tile+chord-arm*.5,tile+chord+arm*.5,.087,c.rim);
                        Beam(tile-arm*.49-chord,tile-arm*.49+chord,.059,c.mark);
                        if(fine)for(double q:{-.6,-.2,.2,.6})
                            Beam(tile+chord*q-arm*.49,tile+chord*q+arm*.49,.021,c.rim);
                    }
                    Beam(hinge-Y*s-Z*5.,hinge+Y*(s*4.),.13,c.coat);
                }
                Pipe(k,k+Z*1.2,.27,.11,Bulb,5);
                break;
            case 3: // Nereida, tidal vanes in a pressure housing
                Pipe(o,k-Z*4.,3.,1.8,c.coat);
                Wheel(k,Y,Z,6.6,1.08,c.rim,n);
                Wheel(k-X*.46,Y,Z,6.9,.27,c.mark,n);
                Wheel(k-X*.11,Y,Z,5.43,.144,Bulb,n);
                for(int j=0;j<7;++j)
                {
                    const Point a=Polar(Y,Z,phase+j*Tau/7.),b=Cross(X,a);
                    Beam(k+a*.66,k+a*5.19+b*.77,.26,c.coat);
                    emit.quad(k+a*.7,k+a*.9+b*.52,k+a*4.86+b*1.99,k+a*5.07+b*.75,c.rim);
                }
                Pipe(k-X*1.48,k+X*1.35,.86,1.3,c.dark,n);
                Pipe(k-X*1.49,k-X*1.54,.56,.52,Bulb,n);
                break;
            case 4: // Stratos, suspended mooring forks and aviation lamps
                Pipe(o-Z*8.,k-Z*3.,1.5,3.8,c.dark,6);
                Pipe(k-Z*3.,k-Z*2.55,3.95,3.95,c.mark,6);
                Pipe(k-Z*2.55,k,3.91,2.1,c.rim,6);
                for(double s:{-1.,1.})
                {
                    const Point tip=k+Y*(s*4.1)+Z*(s<0?7.:5.);
                    Beam(k+Y*s-Z*2.,tip,.58,c.coat);
                    Beam(k+Y*s-X*.6-Z*1.9,tip-X*.6,.095,Bulb);
                    Beam(tip-Z*.3,tip+Z*.64,.45,c.mark);
                    Beam(tip+Z*.73,tip+Z*.89,.21,Bulb);
                    Beam(k-Z*3.1+Y*(s*3.),tip-Z*4.,.23,c.rim);
                }
                Wheel(k+Z*2.47,Y,Z,2.,.26,c.rim,n,.32,Tau-.32);
                if(fine)Wheel(k+Z*2.47,Y,Z,1.61,.12,Bulb,n,phase,phase+3.1);
                break;
            case 5: // Eden, a breach in the botanical dome
                for(int i=0;i<3;++i)
                    Wheel(o+X*((i-1)*3.2),Y,Z,8.-std::abs(i-1),.31,c.rim,n,.1,2.82-.24*i);
                for(int j=-1;j<=1;++j)
                    Canopy(o+Y*(j*3.3)+X*(j*j*2.1),h*(1.-.24*std::abs(j)),phase+j);
                break;
            case 6: // Borealis, glacier-mounted weather masts
                for(int j=-1;j<=1;++j)
                    Spire(o+Y*(j*3.),o+Y*(j*4.56)+X*1.8+Z*(h*(.62-.16*j)),2.51,c.coat);
                Pipe(o,k+Z*3.,.61,.15,c.dark,6);
                for(int j=0;j<4;++j)
                {
                    const Point at=k-Z*(j*1.48);
                    Box(at,{.31,7.8-.9*j,.23},j==3?c.mark:c.rim,phase*.36);
                    for(double s:{1.,-1.})
                    {
                        const Point cap=at+Polar(Y,X,-phase*.36)*(s*(3.74-.45*j));
                        Pipe(cap-Z*.44,cap+Z*.51,.17,.14,c.coat,5);
                        Beam(cap+Z*.55,cap+Z*.77,.10,Bulb);
                    }
                }
                break;
            case 7: // Vulcan, refractory flues and a common molten feed
                for(int j=-1;j<=1;++j)
                {
                    const Point f=o+Y*(j*5.),cap=f+Z*(h*(1.-std::abs(j)*.25+j*.09));
                    Pipe(f,cap,2.56,1.41,c.dark,n);
                    for(int m=0;m<3;++m)
                    {
                        const Point ring=cap-Z*(m*1.18);
                        Pipe(ring,ring+Z*.37,1.92,1.92,m==1?Bulb:c.coat,n,false);
                    }
                    for(double s:{-1.,1.})Beam(f-X*2.2+Y*s,cap-X*1.45+Y*s-Z*2.7,.095,c.mark);
                }
                Pipe(o-X*2.5-Y*6.+Z*4.,o-X*2.5+Y*6.+Z*4.,.69,.69,c.rim);
                break;
            case 8: // Helix, fractured torus with broken transfer ribs
                for(double x:{-1.8,1.8})
                {
                    Wheel(k+X*x,Y,Z,8.5,.87,c.coat,n,.44+phase*.06,5.98);
                    Wheel(k+X*x,Y,Z,7.55,.18,Bulb,n,.62+phase*.06,4.76);
                }
                for(int j=0;j<8;++j)
                {
                    const Point a=k+Polar(Y,Z,1.26+j*.65)*8.06;
                    Beam(a-X*2.4,a+X*2.4,.36,j%3?c.rim:c.mark);
                }
                for(double s:{1.,-1.})Beam(o+Y*(s*5.),k+Y*(s*5.)-Z*6.,.84,c.dark);
                break;
            case 9: // Lumen, phototropic mineral outcrops
                for(int j=-3;j<=3;++j)
                {
                    const Point base=o+Y*(j*1.2)+X*(2.*std::sin(j+phase));
                    Spire(base,base+Y*(j*1.74)+Z*(h*(.8+.28*std::cos(2.*j+phase*.3))),1.86,j%2?c.coat:c.mark);
                }
                break;
            case 10: // Nexus, split monolith and levitating rhombi
                for(double s:{-1.,1.})
                {
                    Spire(o+Y*s,k+Y*(s*6.37),1.81,c.coat);
                    Wheel(k+Z*.86+X*(s*.5),Y,Z,4.88,.5,c.rim,4);
                }
                Wheel(k+Z*.86,Y,Z,3.71,.19,Bulb,4,phase,phase+Tau);
                Pipe(k-Z*1.98,k+Z*.86,.09,1.9,c.mark,4);
                Pipe(k+Z*.86,k+Z*3.70,1.9,.09,c.rim,4);
                break;
            case 11: // Rusthaven, freight gantry hauling a standard container
                for(double s:{-1.,1.})
                {
                    Beam(o+Y*(s*7.),k+Y*(s*5.),.51,c.coat);
                    Beam(o+Y*(s*4.),k+Y*(s*5.),.38,c.rim);
                    Beam(k+X*s-Y*8.,k+X*s+Y*8.,.54,c.mark);
                    Beam(k+Y*(s*2.)-Z*4.,k+Y*(s*2.),.073,c.dark);
                }
                Box(k-Z*5.3,{2.8,6.8,2.7},c.coat);
                for(int i=-6;i<=6;++i)Box(k-Z*5.3-X*1.42+Y*(i*.48),{.13,.14,2.45},c.rim);
                Box(k+Y*5.-Z,{2.4,2.1,2.64},c.dark);Box(k+Y*5.-Z-X*1.22,{.16,1.7,.59},Bulb);
                break;
            case 12: // Helios, sterile suspended treatment modules
                Box(k-Z*2.8,{5.,14.,1.45},c.dark);
                for(int j=-1;j<=1;++j)
                {
                    const Point m=k+Y*(j*4.56);
                    Pipe(m-Z*h,m-Z*2.,1.18,1.4,c.coat);
                    Pipe(m-Z*2.,m+Z*2.,1.96,1.96,c.rim,n);
                    Pipe(m+Z*1.6,m+Z*1.8,2.,2.,c.mark,n,false);
                    Box(m-X*1.93,{.21,2.28,2.36},c.coat);
                    Box(m-X*2.05,{.07,1.8,.46},Bulb);Box(m-X*2.06,{.08,.46,1.8},Bulb);
                }
                break;
            case 13: // Ferrum, canted manipulator and casting tongs
            {
                const Point elbow=k-Y*5.,wrist=k+Y*4.-Z*(2.3+std::sin(phase));
                Pipe(o-Y*3.,o-Y*3.+Z*4.,3.,2.3,c.dark);
                Beam(o-Y*3.+Z*3.,elbow,1.48,c.coat);
                Beam(elbow,wrist,1.06,c.mark);
                Beam(elbow+Z*1.56,wrist+Z*1.56,.36,c.rim);
                for(Point m:{elbow,wrist})
                {
                    Pipe(m-X*1.99,m+X*1.99,1.8,1.8,c.dark,n);
                    Pipe(m-X*2.,m-X*2.17,1.16,1.16,c.rim,n);
                    Rim(m-X*2.2,Y*(-1.),Z,1.,.24,Bulb,n);
                }
                for(double s:{-1.,1.})
                {
                    const Point knuckle=wrist+Y*(s*2.18)-Z*2.93;
                    Beam(wrist,knuckle,.42,c.coat);
                    Beam(knuckle,knuckle-Y*(s*.88)-Z*2.1,.38,c.mark);
                }
                break;
            }
            case 14: // Night Arcade, offset vertical billboards and lightboxes
                for(int j=-1;j<=1;++j)
                {
                    const Point f=o+Y*(j*4.36)+X*(j*j*1.4),top=f+Z*(h*(1.+j*.19));
                    Box((f+top)*.5,{5.2,4.13,top.z-f.z},j?c.coat:c.dark);
                    const Point face=top-X*2.67-Z*3.;
                    Box(face,{.18,3.71,5.62},j==1?c.mark:c.dark);
                    for(int i=0;i<9;++i)
                    {
                        const double span=.8+1.79*(.5+.5*std::sin(phase+i*1.69+j));
                        Panel(face-X*.11-Z*(i*.52-2.)+Y*(1.46-span*.5),Y*(-.5*span),Z*.123,
                            (i+j)%3?0x47DCD6:Bulb);
                    }
                    Box(top-Z*6.3,{6.25,4.27,.45},c.rim);
                    Box(top-Z*6.64,{6.1,4.21,.17},Bulb);
                }
                break;
            case 15: // Polar Station, segmented tracking dish
            {
                Pipe(o,k-Z,2.21,.69,c.coat);
                const Point aim=Unit(Z*.62-X+Y*(.37*std::sin(phase)));
                const Point u=Unit(Cross(Z,aim)),v=Cross(aim,u);
                for(int j=0;j<4;++j)
                {
                    const Point a=k+aim*(j*j*.17),b=k+aim*((j+1)*(j+1)*.17);
                    Pipe(a,b,.4+j*1.4,1.8+j*1.4,c.coat,n,false);
                    Pipe(a+aim*.052,b+aim*.052,.4+j*1.4,1.8+j*1.4,j==3?c.mark:c.rim,n,false,true);
                }
                for(int j=0;j<4;++j)
                    Beam(k+aim*2.78+Polar(u,v,j*Tau*.25)*5.97,k+aim*5.9,.065,c.dark);
                Pipe(k+aim*5.4,k+aim*6.24,.81,.39,Bulb);
                break;
            }
            }
        }


        // A plate is always backed by a physical wall. The width and the
        // direction towards the inside of the lane come from that wall.
        void Plaque(Point p,Point right,Point front,double width,int id)
        {
            const Point edge=right*width;
            Panel(p,edge,Z*.37,c.dark);
            Panel(p+front*.007,edge*.96,Z*.322,c.coat);
            Panel(p+front*.011+Z*.24,edge*.95,Z*.037,c.rim);
            Panel(p+front*.013-Z*.25,edge*.95,Z*.041,c.mark);
            for(double s:{-1.,1.})
                Panel(p+front*.02+edge*(s*.885),right*.039,Z*.137,Bulb);
            if(map==12)
            {
                Panel(p+front*.021,right*.057,Z*.181,c.rim);
                Panel(p+front*.021,right*.18,Z*.057,c.rim);
            }
            else if(map==14)
            {
                for(int j=-3;j<=3;++j)Panel(p+front*.017+edge*(j*.192),
                    edge*.043,Z*(.065+.037*((j+id+6)%4)),j%2?Bulb:0x50FFEB);
            }
            else if(map==4||map==13)
            {
                for(int j=-2;j<=2;++j)
                {
                    const Point r=p+front*.018+edge*(j*.299);
                    const Point u=right*.11;
                    emit.quad(r-u*1.6-Z*.16,r+u*.36-Z*.16,r+u*1.6+Z*.16,r-u*.36+Z*.16,j%2?c.mark:c.rim);
                }
            }
            else if(fine)Stencil(p+front*.019,right*.157,Z*.159,id,c.rim);
            else Panel(p+front*.018,edge*.51,Z*.042,c.rim);
        }

        void Cover(BoxShape h,int sec)
        {
            if(h.ground||h.span.z<1.46||h.span.z>6.05||h.center.z<.5)return;
            const double yaw=h.yaw*Tau/360.;
            const Point a=Polar(X,Y,yaw),b=Cross(Z,a);
            const Point top=h.center+Z*(h.span.z*.5);
            if(map<=10)
            {
                if(h.span.y<2.1||h.span.x<.87||h.span.x>9.2||h.span.y>35.)return;
                const Point front=a*(-1.),right=b*(-1.);
                const Point p=top+front*(h.span.x*.5+.053)-Z*.47;
                const double w=h.span.y*.5-.17;
                const int parts=w>5.?3:1;
                for(int j=0;j<parts;++j)
                {
                    const Point badge=p+b*((j-(parts-1)*.5)*w*.67);
                    Plaque(badge,right,front,w>2.?1.54:w*.86,sec+1);
                }
                if(!fine)return;
                Beam(p-b*w+Z*.39,p+b*w+Z*.39,.051,c.dark);
                for(double s:{-1.,1.})
                {
                    const Point post=p+b*(w*s);
                    Beam(post+Z*.34,post-Z*1.01,.066,c.coat);
                    Beam(post+front*.071-Z*.31,post+front*.071-Z*.86,.027,c.mark);
                    if(w<3.)Beam(post+Z*.516,post+a*(h.span.x+.063)+Z*.516,.075,c.rim);
                }
                return;
            }
            if(h.span.x<3.19||h.span.x>12.||h.span.y>8.22||
                std::abs(h.center.y)<4.||std::abs(h.center.y)>(fine?16.1:10.1))return;
            const Point front=b*(Dot(b,h.center-X*h.center.x)>0.?-1.:1.);
            const Point right=Cross(Z,front);
            const Point p=top+front*(.5*h.span.y+.052)-Z*.69;
            const double w=h.span.x*.5-.22;
            Plaque(p,right,front,w>2.42?1.95:w*.78,sec+1);
            if(!fine)return;
            Beam(p-right*w+Z*.47,p+right*w+Z*.47,.071,c.dark);
            for(double s:{1.,-1.})
            {
                const Point node=p+right*(s*w);
                Beam(node+Z*.39,node-Z*.64,.049,c.rim);
                if(map==15||map==11)Beam(node+Z*.47,node+Z*.78,.077,Bulb);
            }
        }

        // Landmarks at foot level have a distinct vocabulary for each route.
        // Leave the central 2.5 m clear for objective paint and pickups.
        void Motif(Point o,int index)
        {
            const Point f=X,r=Y*(-1.),lift=Z*.007;
            switch(map)
            {
            case 2: // twin crawler pads, missing teeth and older tyre grooves
                for(double s:{-1.,1.})
                {
                    Panel(o+Y*(s*.42),r*.034,f*1.31,Shade(c.coat,189));
                    for(int i=-5;i<=5;++i)if((index+i)%7)
                    {
                        const Point p=o+Y*(s*.42)+f*(i*.24)+lift;
                        Band(p+Y*.23,p-Y*.23+X*(s*.14),.071,i%3?c.coat:Shade(c.rim,186));
                    }
                }
                break;
            case 3: // circular sluice grate and adjacent depth ticks
                Seal(o,r,f,.86);
                for(int i=-3;i<=3;++i)
                    Panel(o+Y*(i*.16),r*.038,f*(.60-i*i*.032),c.dark);
                for(int i=-4;i<=4;++i)
                    Panel(o+Y*1.18+f*(i*.2),r*(i%2?.077:.18),f*.029,c.rim);
                break;
            case 4: // slanted beacon chevrons along the runway
                for(int i=0;i<3;++i)
                {
                    const Point tip=o+f*(i*.67-.29);
                    for(double s:{-1.,1.})Band(tip-f*.41+Y*(s*.67),tip,.158,i==2?c.rim:c.mark);
                }
                for(double s:{-1.,1.}) Panel(o+Y*(s*.88),r*.037,f*.91,Bulb);
                break;
            case 5: // roots following the seams, with veined elliptical leaves
                for(int i=0;i<(fine?9:5);++i)
                {
                    const Point p=o+X*(i*.22-.79)+Y*(.3*std::sin(index+i));
                    const Point a=Polar(X,Y,index+i*1.57),b=Cross(Z,a);
                    const Point k=p+a*.32+b*.04+Z*.035;
                    emit.tri(p,p+a*.28-b*.16,k,c.coat);
                    emit.tri(p+a*.28-b*.16,p+a*.66,k,c.coat);
                    emit.tri(p,k,p+a*.3+b*.13,0x67904A);
                    emit.tri(k,p+a*.66,p+a*.3+b*.13,0x67904A);
                    if(fine)Band(p+lift,p+a*.67+lift,.036,c.rim);
                }
                break;
            case 6: case 7: case 9: case 15: // fractured ice, slag or geodes
            {
                Point tail=o-X*1.36;
                for(int i=1;i<=7;++i)
                {
                    const Point head=o+X*(i*.37-1.36)+Y*(.36*std::sin(index+i*2.7));
                    Band(tail,head,map==7?.176:.074,c.dark);
                    Band(tail+lift,head+lift,map==7?.049:.025,(map==9||map==7)?Bulb:c.rim);
                    if(i%2==0)
                    {
                        const Point fork=head+X*.18+Y*(.49*std::sin(i+index));
                        Band(head,fork,.033,map==7?c.mark:c.coat);
                        if(map==9)Rim(fork+lift,r,f,.19,.04,c.mark,5);
                    }
                    tail=head;
                }
                if(map==15)for(int j=0;j<4;++j)
                    Panel(o+Y*1.02+X*(j*.31-.62),r*.19,f*.069,j%2?c.mark:c.rim);
                if(map==6)Rim(o-Y*.87,r,f,.44,.086,c.mark,6);
                break;
            }
            case 8:
                Seal(o,r,f,1.14);
                for(int j=0;j<3;++j)
                    Rim(o,r,f,.68-j*.12,.079,j==1?c.mark:c.dark,11,index*.45,index*.45+4.4);
                break;
            case 10:
                for(int i=0;i<3;++i)
                    Rim(o,r,f,.43+i*.28,i==1?.11:.056,i==1?c.mark:c.dark,4);
                Rim(o+lift,r,f,.34,.037,Bulb,4);
                for(double s:{-1.,1.})Panel(o+X*(s*1.18),r*.069,f*.13,c.rim);
                break;
            case 11:
                for(int i=-3;i<=3;++i)
                {
                    const Point p=o+X*(i*.37);
                    Panel(p,r*.89,f*.073,c.coat);
                    if(fine)for(double s:{-1.,1.})Panel(p+lift+Y*(s*.75),r*.047,f*.047,c.mark);
                }
                for(double s:{-1.,1.})Panel(o+lift+Y*(s*.53),r*.067,f*1.31,c.rim);
                break;
            case 12:
                Rim(o,r,f,.74,.071,c.mark,12);
                Panel(o,r*.41,f*.122,c.rim);Panel(o,r*.122,f*.41,c.rim);
                for(double s:{-1.,1.})Panel(o+X*(s*.94),r*.73,f*.032,c.coat);
                break;
            case 13:
                Hatch(o,r,f,index);
                for(int j=-2;j<=2;++j)Band(o+Y*1.125+X*(j*.21),o+Y*1.49+X*(j*.21+.21),.106,c.mark);
                break;
            case 14:
                for(int j=-2;j<=2;++j)for(int k=0;k<4;++k)
                    Panel(o+Y*(j*.34)+X*(k*.33-.51),r*.132,f*.121,
                        (index+j*3+k)%7==0?Bulb:((index+j+k)%3?c.coat:c.mark));
                break;
            }
        }

        void Landing(Point at,int number)
        {
            const Point u=map==1?X:Y*(-1.),v=map==1?Y:X;
            const double roll=map*.413;
            const Point lift=Z*.008;
            Rim(at,u,v,3.83,.19,c.dark,fine?52:24);
            Rim(at+lift,u,v,3.798,.076,c.rim,fine?52:24);
            if(fine)Rim(at,u,v,3.5,.025,c.rim,48);
            for(int j=0;j<8;++j)
            {
                const double angle=roll+Tau*j/8.;
                Rim(at,u,v,3.31,.119,j%3?c.mark:Bulb,fine?7:4,angle,angle+.51);
                const Point dir=Polar(u,v,angle);
                const Point side=Cross(Z,dir);
                Panel(at+lift*2.+dir*3.727,dir*.182,side*.19,c.coat);
                Panel(at+lift*3.+dir*3.727,dir*.057,side*.093,j%2?c.mark:c.rim);
            }
            for(double s:{-1.,1.})
            {
                const Point p=at+u*(s*1.94);
                Panel(p,u*.072,v*1.38,c.rim);
                Panel(p+v*1.23-u*(s*.24),u*.247,v*.094,c.rim);
                for(int i=0;i<4;++i)
                    Panel(p+u*(s*.25)+v*(i*.255-.98),u*.14,v*.042,i?c.mark:c.rim);
            }
            Stencil(at+v*.45,u*.62,v*.63,number,c.rim);
        }

        // Sector entry is seen most often from above. Each industry uses a
        // different apron, with the original centre lane and arrows left open.
        void Ingress(Point o)
        {
            const Point u=Y*(-1.),v=X,lift=Z*.007;
            const int n=fine?24:12;
            const bool cold=map==6||map==15;
            const Tone ink=cold?c.dark:c.rim;
            const auto code=[&](Point p)
            {
                Panel(p,u*1.35,v*1.03,cold?c.rim:c.dark);
                Panel(p+lift,u*1.27,v*.97,cold?0xB4C7D3:Shade(c.coat,151));
                Stencil(p+lift*2.,u*.63,v*.67,map,ink);
                for(double s:{-1.,1.})Panel(p+lift*2.+u*(s*1.14),u*.045,v*.71,c.mark);
            };
            if(map==4||map==8)
            {
                Landing(o,map);
                for(double s:{-1.,1.})
                {
                    const Point bay=o+u*(s*6.37);
                    if(map==4)
                    {
                        Panel(bay,u*1.26,v*2.83,c.dark);
                        for(int j=-7;j<=7;++j)
                        {
                            const Point vane=bay+lift+v*(j*.36);
                            Panel(vane,u*1.16,v*.112,j%4?c.coat:c.mark);
                            if(fine)Panel(vane+lift+v*.097,u*1.16,v*.018,c.rim);
                        }
                        for(double q:{-1.,1.})Panel(bay+lift+u*(q*1.41),u*.059,v*2.74,c.rim);
                    }
                    else
                    {
                        for(int j=-1;j<=1;++j)
                        {
                            const Point p=bay+v*(j*1.95)+u*(s*j*.44);
                            Rim(p,u,v,.86,.27,c.dark,n,.28+j,5.47+j);
                            Rim(p+lift,u,v,.74,.059,j?c.mark:Bulb,n,.39+j,4.79+j);
                        }
                    }
                }
                return;
            }
            if(map==2||map==11)
            {
                code(o+u*2.46);
                for(double s:{-1.,1.})
                {
                    const Point track=o+u*(s*(map==2?5.36:6.14));
                    Motif(track-v*1.33,1);
                    Motif(track+v*1.33,2);
                    for(int i=-3;i<=3;++i)
                    {
                        const Point p=track+u*(s*1.47)+v*(i*.84);
                        Band(p,p+v*.32+u*(s*.63),.18,i%2?c.rim:c.dark);
                    }
                }
                return;
            }
            if(map==5||map==6||map==9||map==15)
            {
                code(o+u*2.56);
                for(double s:{-1.,1.})
                {
                    const Point shelf=o+u*(s*6.14);
                    if(map==5)
                    {
                        for(int j=-1;j<=1;++j)
                        {
                            const Point p=shelf+u*(j*1.1);
                            Panel(p,u*.51,v*2.73,Shade(c.dark,180));
                            for(int i=-5;i<=5;++i)
                                Panel(p+lift+v*(i*.49),u*.46,v*.205,i%2?c.coat:Shade(c.coat,198));
                            if(fine||!j)Motif(p+lift*2.+v*.41,j+map);
                        }
                    }
                    else
                    {
                        const int corners=map==9?5:6;
                        for(int j=-1;j<=1;++j)
                        {
                            const Point p=shelf+u*(j*1.67)+v*(j*j*.91-.56);
                            Rim(p,u,v,1.04,.21,c.dark,corners);
                            Rim(p+lift,u,v,.97,.053,j?c.mark:Bulb,corners);
                            if(j==0)Seal(p,u,v,.71);
                            else if(fine)Rim(p,u,v,.57,.11,c.coat,corners);
                        }
                        Motif(shelf-v*2.24,2);
                    }
                }
                return;
            }
            if(map==3||map==7||map==10)
            {
                const int teeth=map==10?4:(map==7?8:n);
                for(double s:{-1.,1.})
                {
                    const Point turbine=o+u*(s*5.42);
                    Rim(turbine,u,v,2.52,.47,c.dark,teeth);
                    Rim(turbine+lift,u,v,2.43,.12,c.mark,teeth);
                    Rim(turbine+lift,u,v,2.19,.056,Bulb,teeth);
                    if(map==10)
                    {
                        for(int j=0;j<3;++j)Rim(turbine,u,v,1.8-j*.49,.16,j==0?c.mark:c.rim,4);
                    }
                    else
                    {
                        const int blades=map==3?9:13;
                        for(int j=0;j<blades;++j)
                        {
                            const Point a=Polar(u,v,j*Tau/blades),b=Cross(Z,a);
                            emit.quad(turbine+a*.54,turbine+a*1.94,turbine+a*1.77+b*.67,
                                      turbine+a*.48+b*.18,j%3?c.coat:c.dark);
                            if(fine)Band(turbine+a*.62+lift,turbine+a*1.91+lift,.036,c.rim);
                        }
                        Seal(turbine,u,v,.49);
                    }
                }
                code(o-v*.84);
                return;
            }
            // Existing painted arrows, stairs and road crossings on city maps.
            code(o+u*(map==13?-4.21:4.21));
            const Point station=o+u*(map==13?5.68:-5.68);
            for(int j=-1;j<=1;++j)
            {
                const Point p=station+u*(j*2.28);
                Motif(p,j+2);
                for(double s:{-1.,1.})
                    Panel(p+v*(s*1.66),u*1.06,v*.079,j==0?Bulb:c.mark);
            }
        }


#include "FrontierMicroHabitat.inl"

        // Physical low cover. The centre, two uprights and top rails run to
        // the edges of the collision box. Thin inlays are purely cosmetic.
        void Shelter(const ShieldSite& site)
        {
            const Point f=map==1?Y:X,r=Cross(Z,f);
            const Point foot=site.Feet();
            const double w=site.width*.005,d=site.depth*.005,h=site.height*.01;
            const auto body=[&](Point p,double depth,double width,double height,Tone color)
            {
                Box(p,map==1?Point{width,depth,height}:Point{depth,width,height},color);
            };
            const Tone frame=(map==6||map==12||map==15)?c.rim:c.coat;
            body(site.Centre()-Z*.018,d*2.-.074,w*2.-.14,h-.036,frame);
            body(foot+Z*.077,d*2.,w*2.,.154,c.dark);
            body(foot+Z*(h-.059),d*2.-.019,w*2.-.06,.118,c.dark);
            for(double s:{-1.,1.})
            {
                body(foot+r*(s*(w-.094))+Z*(h*.5),d*2.,.188,h,c.dark);
                body(foot+r*(s*(w-.094))+Z*(h-.195),d*2.+.018,.198,.168,c.mark);
                body(foot+r*(s*(w-.094))+Z*(h+.009),d*1.3,.118,.018,c.rim);
            }
            const Point top=foot+Z*(h+.006);
            for(double side:{-1.,1.})
            {
                const Point edge=top+f*(side*(d-.09));
                Panel(edge,f*.041,r*(w-.23),c.mark);
                if(fine)
                {
                    for(int i=-3;i<=3;++i)
                        Panel(edge+r*(i*.21)+Z*.004,f*.043,r*.033,c.dark);
                }
            }
            for(double sign:{-1.,1.})
            {
                const Point normal=f*sign,u=r*sign;
                const Point face=foot+normal*(d-.024)+Z*(h*.5);
                const Point relief=normal*.012;
                Panel(face,u*(w-.21),Z*(h*.32),c.dark);
                switch(map)
                {
                case 2: case 11: // field condenser, ribbed salvage case
                    for(int i=-4;i<=4;++i)
                    {
                        const Point p=face+relief+u*(i*(w-.34)*.25);
                        Panel(p,u*.072,Z*.329,i%3?frame:c.rim);
                        if(fine)Panel(p+relief,u*.038,Z*.212,c.coat);
                    }
                    if(map==11)
                    {
                        Beam(face+relief*2.-u*(w-.25)-Z*.33,
                             face+relief*2.+u*(w-.25)+Z*.33,.039,c.mark);
                    }
                    break;
                case 3: case 8: // sealed pressure cells
                    for(int i=-1;i<=1;++i)
                    {
                        const Point p=face+relief+u*(i*(w-.51));
                        Rim(p,u,Z,.291,.097,c.coat,fine?12:8);
                        Rim(p+relief,u,Z,.252,.035,i?c.rim:Bulb,fine?12:8);
                        Panel(p,u*.104,Z*.03,c.mark);
                    }
                    break;
                case 5: case 6: case 9: case 10: // armour facets
                    for(int i=-1;i<=1;++i)
                    {
                        const Point p=face+relief+u*(i*(w-.51));
                        const Point a=u*.26,b=Z*.343;
                        const Tone gem=map==5?0x789F50:(map==10?c.mark:c.rim);
                        emit.tri(p-a,p-b,p+a,Shade(gem,168));
                        emit.tri(p-a,p+a,p+b,gem);
                        if(!i||fine)Rim(p+relief,u,Z,.132,.034,i?c.dark:Bulb,4);
                    }
                    break;
                case 7: case 15: // furnace vents, inset thermal exchanger
                    for(int i=-2;i<=2;++i)
                    {
                        const Point p=face+relief+Z*(i*.134);
                        Panel(p,u*(w-.31),Z*.045,i?frame:Bulb);
                        if(map==15)for(double q:{-1.,1.})Panel(p+relief+u*(q*.53),u*.05,Z*.061,c.mark);
                    }
                    break;
                default:
                    Plaque(face+relief,u,normal,w-.23,site.district+1);
                    break;
                }
            }
            if(map==3||map==7||map==15)
            {
                for(int j=-3;j<=3;++j)Panel(top+r*(j*.168),f*(d-.162),r*.043,frame);
            }
            else if(map==10||map==14||map==9)
            {
                for(int j=-2;j<=2;++j)Rim(top+r*(j*.285),f,r,.11,.042,j?c.mark:Bulb,4);
            }
            else if(map==5)
            {
                for(int j=-2;j<=2;++j)
                {
                    const Point p=top+r*(j*.273);
                    emit.tri(p-f*.14,p+f*.14,p+r*.11,c.rim);
                    emit.tri(p-f*.14,p-r*.11,p+f*.14,c.coat);
                }
            }
            else if(map==12)
            {
                Panel(top,f*.151,r*.061,c.rim);Panel(top,f*.061,r*.201,c.rim);
            }
            else
            {
                for(int j=-3;j<=3;++j)
                {
                    const Point p=top+r*(j*.189);
                    Band(p-f*.134-r*.061,p+f*.134+r*.061,.091,j%2?c.mark:c.rim);
                }
            }
            if(fine)
            {
                CaseDetail(site,f,r,d,w,h);
                for(double s:{-1.,1.})for(double q:{-1.,1.})
                {
                    // Chamfered footplates carry the two strips of safety
                    // paint. Seat each plate slightly below the apron.
                    const Point p=foot+f*(s*d)+r*(q*w);
                    const Point hub=p-f*(s*.085)-r*(q*.085);
                    const Point upper=hub+Z*.025;
                    for(int i=0;i<8;++i)
                    {
                        const Point a=Polar(f,r,(i+.5)*Tau/8.)*.254;
                        const Point b=Polar(f,r,(i+1.5)*Tau/8.)*.254;
                        emit.quad(hub+a-Z*.012,hub+b-Z*.012,upper+b*.96,upper+a*.96,c.coat);
                        emit.tri(upper,upper+a*.96,upper+b*.96,c.dark);
                    }
                    Panel(p-f*(s*.107)+r*(q*.069)+Z*.027,f*.104,r*.031,c.mark);
                    Panel(p-r*(q*.107)+f*(s*.069)+Z*.027,f*.031,r*.104,c.mark);
                }
            }
        }


        void Ship(int sector)
        {
            constexpr double axis[]={0.,48.,92.,140.,199.};
            constexpr double half[]={34.7,11.,12.,14.,21.};
            constexpr double links[]={0.,27.,69.,115.,165.};
            const double deck=sector==3?1.8:0.;
            const Point at{sector?8.:11.,axis[sector],deck+.038};
            if(sector==0||sector==4)Landing(at,sector+1);
            else Seal(at,X,Y,3.04);
            for(double side:{-1.,1.})
            {
                const Point run=at+X*(side*4.38);
                Hatch(run,X,Y,sector+1);
                for(double s:{-1.,1.})
                {
                    const Point p=run+Y*(s*2.44);
                    Band(p,p+Y*(s*3.24),.135,c.mark);
                    for(int j=0;j<6;++j)Panel(p+Y*(s*j*.51)+X*(side*.28),X*.17,Y*.039,c.rim);
                }
                const Point wall={(sector?8.:0.)+side*half[sector],axis[sector],0.};
                const Point base=wall-X*(side*(sector?.04:.02));
                for(int j=-1;j<=1;++j)
                {
                    const Point a=base+Y*(j*8.);
                    Box(a+Z*2.75,{.38,.54,5.5},c.coat);
                    Box(a+Z*2.57-X*(side*.21),{.084,.18,2.4},Bulb);
                    if(fine)
                    {
                        Box(a+Z*.59,{.61,.91,1.17},c.dark);
                        if(j==0)ServiceRiser(a,X*(-side),Y*(-side),sector);
                    }
                    if(j==1)continue;
                    for(int i=0;i<(fine?3:1);++i)
                    {
                        const Point pipe=a-X*(side*.17)+Z*(3.28+i*.38);
                        Pipe(pipe,pipe+Y*8.,.14,.14,i?c.rim:c.mark,6,false);
                    }
                    Plaque(a+Y*4.-X*(side*.23)+Z*2.55,Y*(-side),X*(-side),1.6,sector+1);
                }
                if(!sector)continue;
                const Point tunnel{8.+side*2.43,links[sector],.038};
                Box(tunnel+Z*.24,{.17,5.97,.41},c.coat);
                Box(tunnel+Z*.44,{.19,5.84,.043},Bulb);
                for(int i=-1;i<=1;++i)
                {
                    const Point rib=tunnel+Y*(i*2.37);
                    Box(rib+Z*2.,{.23,.22,4.},c.dark);
                    Box(rib-X*(side*.127)+Z*2.72,{.055,.186,1.7},c.rim);
                    Box(rib-X*(side*.133)+Z*1.29,{.056,.186,.75},c.mark);
                    Beam(rib+Z*3.37,rib-X*(side*.64)+Z*4.12,.094,c.dark);
                }
                const Point edge=tunnel-X*(side*.55);
                Band(edge-Y*2.83,edge+Y*2.83,.14,c.mark);
                for(int j=-5;j<=5;++j)Panel(edge+Y*(j*.48)-X*(side*.27),X*.155,Y*.053,c.rim);
            }
            if(sector)Stencil({8.,links[sector],.042},X*.51,Y*.64,sector+1,c.rim);
        }


        // Do not paint over a ramp transition. The survey is sampled every
        // half metre and a flat patch needs a full 3 m of bearing.
        template<class Route>
        void District(int sec,int count,Route sample)
        {
            for(const auto& site:Shields)
                if(site.level==map&&site.district==sec)Shelter(site);
            if(map==1) { Ship(sec); return; }
            const double start=sec*50.,side=(sec+map)%2?1.:-1.;
            const double high=sample(start+28.).altitude;
            Landmark({start+32.,side*42.,high-1.6},sec,15.2+((sec*3+map)%5)*1.24);
            if(sec==count-1)
                Landmark({count*50.+34.,0.,-.6},sec+2,23.);
            if(sec==0)Ingress({3.94,0.,.052});
            for(int j=0;j<10;++j)
            {
                const double x=start+2.5+j*5.;
                if(!sec&&x<8.)continue;
                const Bed axis=sample(x);
                const Bed prev=sample(x-1.62),next=sample(x+1.62);
                if(std::abs(prev.altitude-axis.altitude)>.017||
                   std::abs(next.altitude-axis.altitude)>.017)continue;
                const Point mid{x,axis.lateral,axis.altitude+.052};
                const double sign=(j+sec)%2?-1.:1.;
                const Point shoulder=mid+Y*(sign*(map>=11?3.96:3.26));
                if(j%2 || fine)Motif(shoulder,sec*10+j);
                if(fine && (j+sec)%4<2)GroundFringe(shoulder,sec*10+j);
                if(j==4 || j==8)
                {
                    const Point label=mid-Y*(sign*3.48);
                    if(j==4)Stencil(label,Y*(-.46),X*.54,sec+1,c.rim);
                    else if(fine)Hatch(label,Y*(-1.),X,map);
                }
                // Follow the curvature of an open stretch. Deliberately
                // interrupt the inlay at junctions, lifts and transitions.
                if(map==2||map==5||map==6||map==7||map==9)continue;
                for(double s:{-1.,1.})
                {
                    const Point a=mid-X*1.6+Y*(s*1.82+prev.lateral-axis.lateral);
                    const Point b=mid+X*1.6+Y*(s*1.82+next.lateral-axis.lateral);
                    Band(a,b,map==4?.121:.069,map==14?c.mark:c.coat);
                    if(fine||map==4)
                    {
                        const Point offset=Y*(s*.19);
                        Band(a+offset,a+(b-a)*.22+offset,.058,(map==10||map==14)?Bulb:c.rim);
                        Band(a+(b-a)*.83+offset,b+offset,.058,c.mark);
                    }
                }
            }
        }
    };
}
