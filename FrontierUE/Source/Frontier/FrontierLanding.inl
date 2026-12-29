#pragma once
#include <cmath>
#include <initializer_list>

// Geometry commands stay independent of the renderer. The native flight test
// traverses these same faces and checks the clear volume of the approach.
namespace FrontierLanding
{
using Paint=unsigned;
constexpr Paint Gunmetal=0x202B37, Iron=0x495A68, Steel=0x8796A2, Ivory=0xDAE6E7,
    Black=0x111921, Brass=0xE79026, Signal=0x1000000, PilotLight=0x1000001;
struct FPalette { Paint Panel,Trim,Lamp,Beacon,Horizon,Zenith; };
inline constexpr FPalette Profiles[]=
{
    {0x536985,0xF9A942,0x4DD5FF,0xFF941D,0x214A8C,0x010212}, // Frontier
    {0xA97C59,0xD45222,0xFF9D3A,0xFFDF85,0xFFD08A,0x377895}, // Khepri
    {0x326478,0xE45D29,0x3DF5FF,0xFFA22F,0x72DFEF,0x103554}, // Nereida
    {0xA49FAD,0xB34F5F,0xFF79B6,0xFFD993,0xFFD1BB,0x784D83}, // Stratos
    {0x567451,0xBDB766,0x9FE95B,0x55FFC2,0x9EE4AC,0x20515D}, // Eden
    {0x7999A8,0x157E9C,0x35EDCE,0xFF8335,0xBEEFFF,0x205788}, // Borealis
    {0x704132,0xEB6926,0xFF5517,0xFFB63F,0xD1562A,0x291930}, // Vulcan
    {0x6E6860,0xF3BA4F,0xFFC356,0x59D6FF,0x865A3D,0x04031A}, // Helix
    {0x564178,0xA049AC,0xAD5BFF,0x48F9E8,0x2F2860,0x0F0B22}, // Lumen
    {0x4A3C58,0xD89940,0xFFBB29,0xF33682,0x5C184C,0x100B28}, // Nexus
    {0x956147,0xA8371F,0xFF7725,0xFFDE9A,0xEEAF6F,0x623C2C}, // Rusthaven
    {0x778893,0xEAEDEA,0x49C3FF,0x2CFFB1,0xA5CAD5,0x284867}, // Helios
    {0x645F57,0xF5AE2B,0xFFA20C,0xFA3A14,0x99512B,0x241F2C}, // Ferrum
    {0x4C426D,0xDA478F,0xFF2C9B,0x26E8FF,0x55185F,0x0A0720}, // Night Arcade
    {0x98B2BE,0x266F8A,0x51F6FF,0xFA461C,0xD7F3FF,0x5287A1}, // Polar
    {0x614148,0xBD1B22,0x18CFFF,0xFF3629,0x33415B,0x090D1A}, // Red Arsenal
    {0x536781,0xAB3044,0xFF962D,0x56CAFF,0xDC946E,0x0F1732},
    {0x687D7D,0xA96439,0x6FFFDE,0xFFBC67,0x46656E,0x07121F},
    {0x788693,0xBA9D67,0x42DFFF,0xF9DC9A,0x4C6592,0x081329},
    {0x475361,0x4D865C,0x98FFA7,0xFF5C35,0x456053,0x060E14},
    {0x5E747D,0xB77E54,0x55ECFF,0xF7CE76,0x355D76,0x050E20}
};
constexpr double Turn=6.283185307179586;
// Soft double marker for quarantine and the brood lab, an induction swell
// for the capacitor, and a single long pulse for the port beacons. Derive
// the intensity from the existing shot clock so pausing freezes the sweep.
inline float BeaconPower(int Site,float Age)
{
    const double A=Age*Turn*(Site==19?.57:Site==18?.42:.72);
    const double Wave=.5-.5*std::cos(A);
    const double Profile=Site==19?Wave:Site>=20?Wave*(.61+.39*std::cos(2*A)) : Wave*Wave;
    return float(.31+.45*Profile);
}
struct FSitePoint
{
    double X,Y,Z;
    constexpr FSitePoint(double X0,double Y0,double Z0):X(X0),Y(Y0),Z(Z0){}
    constexpr FSitePoint operator+(FSitePoint V) const {return {X+V.X,Y+V.Y,Z+V.Z};}
    constexpr FSitePoint operator-(FSitePoint V) const {return {X-V.X,Y-V.Y,Z-V.Z};}
    constexpr FSitePoint operator*(double S) const {return {X*S,Y*S,Z*S};}
    constexpr FSitePoint Cross(FSitePoint V) const {return {Y*V.Z-Z*V.Y,Z*V.X-X*V.Z,X*V.Y-Y*V.X};}
    double Length() const {return std::sqrt(X*X+Y*Y+Z*Z);}
    FSitePoint Unit() const {return *this*(1./Length());}
};
constexpr FSitePoint East{1,0,0},North{0,1,0},Up{0,0,1};
template<class Writer> struct TLanding
{
    using V=FSitePoint;
    Writer& Emit;
    int Mission;
    FPalette Tone;
    unsigned Random;
    TLanding(Writer& Output,int Map):Emit(Output),Mission(Map),Tone(Profiles[Map-1]),Random(7919u*unsigned(Map)){}
    double Noise() {Random=1664525u*Random+1013904223u; return (Random>>8)*(1./16777216.);}
    void Box(V O,V Size,Paint Color,double Yaw=0.)
    {
        const V X=V(std::cos(Yaw),std::sin(Yaw),0)*(Size.X*.5), Y=Up.Cross(X.Unit())*(Size.Y*.5), Z=Up*(Size.Z*.5);
        auto Wall=[&](V Axis,V A,V B)
        {
            const V P=O+Axis;
            Emit(P-A-B,P+A-B,P+A+B,P-A+B,Color);
        };
        Wall(X,Y,Z);Wall(X*-1,Z,Y);Wall(Y,Z,X);Wall(Y*-1,X,Z);Wall(Z,X,Y);Wall(Z*-1,Y,X);
    }
    void Tube(V A,V B,double Bottom,double Top,Paint Color,int N=8)
    {
        const V Axis=(B-A).Unit(), X=Axis.Cross(std::abs(Axis.Z)<.94?Up:North).Unit(), Y=Axis.Cross(X);
        V Before=X;
        for (int J=1;J<=N;++J)
        {
            const double T=Turn*J/N;
            const V Next=X*std::cos(T)+Y*std::sin(T);
            const V P=A+Before*Bottom,Q=A+Next*Bottom,R=B+Next*Top,S=B+Before*Top;
            Emit(P,Q,R,S,Color);
            Emit(A,Q,P,P,Color);
            Emit(B,S,R,R,Color);
            Before=Next;
        }
    }
    void Bar(V A,V B,double R,Paint Color) { Tube(A,B,R,R,Color,6); }
    void Hoop(V O,V X,V Y,double R,double Width,Paint Color,int N=32,int Steps=32)
    {
        V Last=O+X*R;
        for (int J=1;J<=Steps;++J)
        {
            const double A=Turn*J/N;
            const V Next=O+(X*std::cos(A)+Y*std::sin(A))*R;
            Bar(Last,Next,Width,Color);
            Last=Next;
        }
    }
    void Wire(V A,V B,double Dip,bool Lanterns)
    {
        V Last=A;
        for (int I=1;I<=14;++I)
        {
            const double T=I/14.;
            const V At=A+(B-A)*T-Up*(4*Dip*T*(1-T));
            Bar(Last,At,3,Gunmetal);
            if (Lanterns && I%2 && I<14)
            {
                Bar(At,At-Up*80,3,Iron);
                Tube(At-Up*105,At-Up*45,22,22,I%4==1?Signal:PilotLight);
                Bar(At-Up*45,At-Up*37,26,Gunmetal);
                Bar(At-Up*110,At-Up*103,26,Gunmetal);
            }
            Last=At;
        }
    }
    void Cargo(V O,Paint Color)
    {
        Box(O,{400,185,158},Color);
        for (double S:{-1.,1.})
        {
            for (double Z:{-77.,77.}) Box(O+V(0,S*94,Z),{410,10,12},Gunmetal);
            for (int J=-5;J<=5;++J) Box(O+V(36.*J,S*94,0),{8,8,145},Color);
            for (double K:{-1.,1.})
            {
                Box(O+V(S*201,K*42,0),{7,76,144},Iron);
                Box(O+V(S*206,K*61,0),{6,6,137},Steel);
            }
        }
        Box(O+V(-210,35,26),{5,55,14},Ivory);
    }
    void PressureTank(V O,double H,double R,Paint Color)
    {
        Bar(O,O+Up*H,R,Color);
        Tube(O+Up*H,O+Up*(H+R*.53),R,R*.44,Color,12);
        for (double T:{.03,.22,.85,.98})
            Bar(O+Up*(H*T),O+Up*(H*T+12),R+5,T==.85?Signal:Gunmetal);
        const V Valve=O+Up*(H+R*.53);
        Bar(Valve,Valve+Up*52,11,Iron);
        Bar(Valve+Up*51,Valve+Up*58,27,Tone.Trim);
    }
    void Ridge()
    {
        const bool Ice=Mission==6 || Mission==15;
        const bool Desert=Mission==2 || Mission==11;
        for (int J=0;J<40;++J)
        {
            const double A=Turn*J/40., Radius=5250.+2200.*Noise();
            const V O(std::cos(A)*Radius,std::sin(A)*Radius,-600.);
            const double H=(1000.+2500.*Noise())*(Mission==11?.53:1.);
            if (Desert)
            {
                const double Width=690.+360.*Noise();
                const Paint Strata[]={0x723B2C,0x975034,0xBE7140,0x9D5134,0xDB8A4B};
                V Start=O;
                for (int K=0;K<5;++K)
                {
                    const V End=Start+V((Noise()-.5)*190,(Noise()-.5)*115,(K==0?.58:K==3?.05:.123)*H);
                    Tube(Start,End,Width*(K==0?1.56:1.-.086*K),Width*(.90-.086*K),Strata[K],7);
                    Start=End;
                }
            }
            else
            {
                const V Tip=O+V((Noise()-.5)*1300.,(Noise()-.5)*410.,H);
                Tube(O,Tip,950,35,Ice?(J%2?0x66ADCA:0x96D3EE):Mission==5?0x234C38:0x302336,6);
                if (Ice) Tube(O+(Tip-O)*.57,Tip+Up*95,465,9,0xE9FCFF,6);
            }
        }
    }
    void Mast(V O,double H,bool Dish)
    {
        for (double S:{-1.,1.}) for (double L:{-1.,1.})
            Bar(O+V(S*120,L*120,0),O+V(S*32,L*32,H),13,Steel);
        for (int J=0;J<7;++J)
        {
            const double W=120.-J*88./7., T=H*J/7.;
            for (double S:{-1.,1.})
            {
                Bar(O+V(S*W,-W,T),O+V(S*(W-12),W-12,T+H/7.),7,J%2?Ivory:Tone.Trim);
                Bar(O+V(-W,S*W,T),O+V(W-12,S*(W-12),T+H/7.),7,J%2?Ivory:Tone.Trim);
            }
            Box(O+Up*T,{W*2+8,W*2+8,15},Iron);
        }
        const V Peak=O+Up*H;
        if (!Dish)
        {
            for (int I=0;I<8;++I) Bar(Peak+Up*(76.*I),Peak+Up*(76.*(I+1)),24,I%2?Ivory:0xB62D22);
            Bar(Peak+Up*600,Peak+Up*649,29,PilotLight);
            for (double S:{-1.,1.}) for (double T:{75.,283.})
            {
                Bar(Peak+Up*T,Peak+V(S*81,0,T),7,Iron);
                Box(Peak+V(S*82,0,T),{29,53,142},Ivory);
            }
            return;
        }
        const V D=V(-.61,.51,.68).Unit(), X=D.Cross(Up).Unit(),Y=D.Cross(X);
        const V Focus=Peak+D*450;
        Tube(Peak,Peak+D*163,72,413,0xAFD0DE,24);
        Hoop(Peak+D*163,X,Y,413,13,Signal,24,24);
        for (int J=0;J<8;++J)
        {
            const double T=Turn*J/8;
            const V Edge=Peak+D*162+(X*std::cos(T)+Y*std::sin(T))*410;
            Bar(Peak,Edge,14,Iron);
            if (!(J%2)) Bar(Edge,Focus,7,Steel);
        }
        Bar(Focus,Focus+D*79,32,Brass);
    }
    void Orbit(bool Wreck)
    {
        if (Wreck)
        {
            // Torn outer annulus of a cruiser. The interrupting gap faces the ship.
            const V O(3650,-650,1440);
            const V A=V(0,-.8,.6), B=V(0,-.6,-.8);
            for (double W:{-265.,265.})
            {
                Hoop(O+East*W,A,B,1890,100,Iron,36,26);
                Hoop(O+East*W,A,B,1750,18,W<0?Signal:Steel,36,25);
            }
            for (int J=0;J<27;++J)
            {
                const double T=Turn*J/36;
                const V R=A*std::cos(T)+B*std::sin(T);
                Bar(O+R*1890-East*270,O+R*1890+East*270,42,Steel);
                if (J%3==0)
                {
                    Bar(O+R*1670,O+R*2210,117,Gunmetal);
                    Bar(O+R*2190,O+R*2270,121,Brass);
                }
            }
            for (int J=0;J<70;++J)
            {
                const V Drift(2460.+2120.*Noise(),4150.*(2*Noise()-1),3000.*Noise()-520.);
                Tube(Drift,Drift+V(154*Noise(),93*Noise(),96*Noise()+17),18+90*Noise(),5+58*Noise(),
                    J%3==0?0x694338:Steel,5);
            }
        }
        else
        {
            // Keep the long horizontal departure lane open between the moorings.
            for (double S:{-1.,1.})
            {
                const V O(4390,S*2650,0);
                Bar(O-Up*1400,O+Up*2220,145,Iron);
                for (int I=0;I<5;++I)
                {
                    const V At=O+Up*(472.*I-410.);
                    Tube(At,At+Up*165,397,335,I%2?Steel:Gunmetal,12);
                    Bar(At+Up*165,At+Up*182,342,Signal);
                }
                const V Cap=O+Up*2210;
                Bar(Cap,Cap+Up*600,22,Steel);
                Bar(Cap+Up*600,Cap+Up*674,23,PilotLight);
                for (double Flip:{-1.,1.}) for (int I=0;I<5;++I)
                {
                    const V P=Cap+V(0,S*Flip*(250.+I*231.),125.);
                    Box(P,{53,228,850},Steel);
                    for (int K=-2;K<=2;++K)
                        Box(P+V(-30,0,K*163.),{17,209,152},0x184477);
                }
            }
        }
    }
    void Canyon()
    {
        Ridge();
        Box({0,0,-227},{13600,13600,100},0xBB7649);
        for (double S:{-1.,1.})
        {
            const V Pump(460,S*2900,-180);
            Bar(Pump,Pump+Up*510,255,Tone.Trim);
            Tube(Pump+Up*510,Pump+Up*650,271,173,0xF9D7AC,12);
            Bar(Pump+Up*484,Pump+Up*510,285,Gunmetal);
            Bar(Pump+Up*251,Pump+Up*310,277,Iron);
            for (double X:{-770.,-163.})
            {
                PressureTank({X,S*2540,-180},780,114,0xE2B076);
                Bar({X,S*2540,302},{445,S*2900,302},26,Gunmetal);
            }
            // Twin weather masts with tapered windsocks.
            const V Pole(-740,S*2070,-180);
            Bar(Pole,Pole+Up*910,11,Gunmetal);
            V Tip=Pole+Up*885;
            for (int J=0;J<6;++J)
            {
                const V Next=Tip+V(63,-18,-J*6.);
                Tube(Tip,Next,52.-5*J,47.-5*J,J%2?Ivory:0xD24412);
                Tip=Next;
            }
        }
    }
    void Dam()
    {
        Box({0,0,-197},{14000,14000,60},0x15617C);
        for (int J=-3;J<=3;++J)
        {
            const V O(2550,985.*J,-275);
            Box(O+Up*839,{493,820,1700},0x354D57);
            Box(O+V(-195,450,856),{651,221,1860},Steel);
            Box(O+V(-320,450,1490),{526,262,123},Tone.Trim);
            Box(O+V(-373,0,1315),{260,763,212},Gunmetal);
            Box(O+V(-507,0,1369),{16,560,26},Signal);
            for (int K=-5;K<=5;++K)
            {
                // Separated spillways descend over the sloped concrete apron.
                const V Head=O+V(-373,K*56.,1218.);
                const V Tail=Head+V(-422-80*Noise(),0,-1175);
                Bar(Head,Tail,39,K%2?0x81DCF8:0x3599BE);
                if (K%4==0) Bar(Head+V(-37,0,0),Tail+V(-40,0,0),4,Signal);
            }
        }
        for (double S:{-1.,1.})
        {
            for (double H:{265.,609.})
            {
                Bar({-1160,S*1880,H},{2070,S*1880,H},96,Tone.Trim);
                for (int J=-2;J<5;++J)
                {
                    const V Start(J*455.,S*1880,H);
                    Bar(Start,Start+East*38,119,Gunmetal);
                    Bar(Start+East*12,Start+East*25,121,Steel);
                    if (J%2==0) Box(Start-Up*390,{67,120,750},Iron);
                }
            }
            for (int K=0;K<3;++K)
            {
                const V Rotor(-850.+K*873.,S*2210,975);
                Bar(Rotor,Rotor+North*(S*232),334,Iron);
                Hoop(Rotor,East,Up,303,18,Signal,24,24);
                for (int J=0;J<7;++J)
                {
                    const double A=Turn*J/7.;
                    const V D=V(std::cos(A),0,std::sin(A));
                    Tube(Rotor-North*S*20,Rotor-North*S*20+D*275,11,45,Steel);
                }
                Bar(Rotor-North*S*53,Rotor,85,Tone.Trim);
            }
        }
    }
    void City(bool Neon)
    {
        for (int J=0;J<31;++J)
        {
            const double T=Turn*J/31.,R=3300.+2800.*Noise();
            const V Base(std::cos(T)*R,std::sin(T)*R,-1800.);
            const double H=2180.+Noise()*(Neon?3750.:2500.);
            const V Roof=Base+Up*H;
            if (Neon)
            {
                Box(Base+Up*H*.5,{670,790,H},J%2?0x17203F:0x31244E,T);
                Box(Roof,{729,841,138},Gunmetal,T);
                const V Toward(-std::cos(T),-std::sin(T),0);
                for (int K=0;K<13;++K)
                {
                    const V Pane=Roof+Toward*342-Up*(148.+K*230.);
                    Box(Pane,{20,715,98},K%5==1?0x713C8B:0x215677,T);
                    if ((K+J)%7==1) Box(Pane+Up*54,{24,724,14},J%2?Signal:PilotLight,T);
                }
                if (J%3==1) Box(Roof+Toward*353-Up*684,{30,148,1320},Signal,T);
            }
            else
            {
                Bar(Base,Roof,188,0xB4C7D8);
                Tube(Roof-Up*430,Roof-Up*160,190,420,Ivory,12);
                Bar(Roof-Up*160,Roof,421,0x535475);
                Bar(Roof-Up*35,Roof-Up*18,429,Signal);
                Bar(Roof,Roof+Up*56,471,Ivory);
                Bar(Roof+Up*54,Roof+Up*461,17,Steel);
                Bar(Roof+Up*456,Roof+Up*493,26,PilotLight);
            }
        }
        for (double S:{-1.,1.})
        {
            const V A(-1340,S*1970,1150), B(2010,S*1970,1350);
            if (Neon)
            {
                Wire(A,B,461,true); Wire(A+Up*170,B+Up*420,270,false);
                for (int K=-1;K<=2;++K)
                {
                    const V Hut(K*718.,S*1970,0);
                    Box(Hut+Up*178,{693,601,757},0x202442);
                    const V Frame=Hut+V(0,-S*314,267);
                    Box(Frame,{571,44,432},Gunmetal);
                    for (double Side:{-1.,1.})
                        Box(Frame+V(Side*287,-S*22,0),{15,23,408},K%2?Signal:PilotLight);
                    Box(Frame+Up*211,{621,51,16},PilotLight);
                    for (int J=-4;J<=4;++J)
                        Box(Hut+V(J*77.,-S*304,530),{76,441,48},J%2?0xA72D6C:0x30426A);
                    Bar(Hut+Up*562,Hut+Up*749,10,Iron);
                    Box(Hut+Up*781,{509,40,143},Black);
                    for (int J=-2;J<=2;++J)
                    {
                        const V Tile=Hut+V(J*87.,-26*S,781);
                        Box(Tile,{62,14,9},K%2?Signal:PilotLight);
                        Box(Tile+East*(J*9.),{10,14,82},K%2?Signal:PilotLight);
                    }
                }
            }
            else
            {
                Box({330,S*1980,610},{4100,320,143},0xACC1CE);
                Box({330,S*1799,616},{4080,41,17},PilotLight);
                for (double X:{-650.,1222.})
                {
                    const V Hub(X,S*2280,1320);
                    Tube(Hub-Up*2800,Hub,151,35,Ivory);
                    Bar(Hub-North*(S*126),Hub,98,Iron);
                    for (int J=0;J<3;++J)
                    {
                        const double T=Turn*(J/3.+X*.0002);
                        const V End(std::cos(T),0,std::sin(T));
                        Tube(Hub-North*(S*81),Hub-North*(S*81)+End*558,55,12,Ivory);
                        Bar(Hub-North*(S*81)+End*558,Hub-North*(S*81)+End*618,14,Tone.Trim);
                    }
                }
            }
        }
    }
    void Grove(bool Cave)
    {
        Ridge();
        Box({0,0,-198},{13800,13800,73},Cave?0x231A43:0x314F31);
        for (int K=0;K<32;++K)
        {
            const double T=Turn*K/32.,R=2380.+Noise()*1610.;
            const V O(std::cos(T)*R,std::sin(T)*R,-193);
            const double H=681.+Noise()*1640.;
            const V Stem=O+V(96,-96,H*.47),Top=O+Up*H;
            const Paint Bark=Cave?0x5D6992:0x674031;
            Tube(O,Stem,138,77,Bark);
            Tube(Stem,Top,77,46,Bark);
            if (Cave)
            {
                const Paint Glow=K%2?PilotLight:Signal;
                Tube(Top-Up*102,Top,77,368,0x514278,12);
                Bar(Top,Top+Up*23,368,Glow);
                Tube(Top+Up*23,Top+Up*202,367,132,K%2?0x256FA4:0x884AAB,12);
                Tube(Top+Up*201,Top+Up*247,132,22,Glow);
                for (int J=0;J<5;++J)
                {
                    const V Crystal=O+V(125*Noise(),290*Noise(),0);
                    Tube(Crystal,Crystal+V(Noise()*175,26,395.+Noise()*380.),61,3,Glow,5);
                }
                Tube(Top+Up*3020,Top+Up*572,335,11,0x211432,5);
            }
            else for (int J=0;J<5;++J)
            {
                const double L=Turn*J/5.;
                const V Crown=Top+V(257*std::cos(L),257*std::sin(L),126.-J*98.);
                Bar(Stem,Crown,26,Bark);
                Tube(Crown-Up*166,Crown,93,305,0x265936,7);
                Tube(Crown,Crown+Up*225,305,81,J%2?0x598531:0x73A847,7);
                Bar(Crown+North*152,Crown+V(-60,150,-551*Noise()-112),5,0x588C39);
            }
        }
        if (!Cave)
        {
            const V O(2890,-230,160);
            Box(O,{895,2845,696},0x366351);
            for (int J=-6;J<=6;++J)
            {
                const V Start=O+North*(J*216.);
                Hoop(Start,East,Up,521,23,Ivory,18,9);
                Box(Start-East*454,{25,184,179},0x85B1AE);
            }
            Bar(O-North*1350+Up*521,O+North*1350+Up*521,23,Signal);
        }
    }
    void IceField(bool Cryo)
    {
        Ridge();
        Box({0,0,-179},{15100,15100,68},0xB9D7E9);
        for (int K=0;K<29;++K)
        {
            const double T=Turn*K/29.;
            const V O(3650*std::cos(T),3550*std::sin(T),-172);
            const double H=275.+810.*Noise();
            Tube(O,O+V(-135,83,H),328,36,K%2?0xB8DBE5:0x70BED7,5);
        }
        if (!Cryo)
        {
            Mast({2340,-350,-146},1086,true);
            Mast({-231,2280,-146},895,true);
            for (int J=-3;J<=3;++J)
            {
                const V Bay(473.*J,-2020,115);
                Box(Bay,{471,600,529},0x235577);
                Box(Bay+Up*276,{478,661,56},0xC6EDFF);
                Box(Bay+North*307,{401,23,126},Gunmetal);
                for (double X:{-120.,0.,120.})
                    Box(Bay+V(X,325,54),{104,15,12},Signal);
            }
        }
        else
        {
            Mast({1885,-1870,-146},1430,false);
            Mast({-309,2260,-146},1102,false);
            Wire({1885,-1870,1261},{-704,-1870,652},173,false);
            for (double S:{-1.,1.})
            {
                for (int J=-1;J<=2;++J)
                {
                    const V O(631.*J,S*1910,-152);
                    PressureTank(O,720,192,0xBDD7DD);
                    Box(O+V(0,-S*191,408),{164,65,344},0x2D4755);
                    Box(O+V(0,-S*227,408),{101,15,275},Signal);
                    Bar(O+Up*122,O+V(321,0,124),36,Steel);
                }
                Bar({-734,S*1910,133},{1831,S*1910,133},54,Tone.Trim);
            }
            for (int J=-2;J<=2;++J)
            {
                const V Vault(2500,571.*J,212);
                Box(Vault,{693,553,721},0x356A95);
                Box(Vault+Up*360,{762,560,119},Ivory);
                Box(Vault-East*351,{18,547,91},0x08305C);
                Box(Vault+V(-368,0,63),{17,529,13},Signal);
            }
        }
    }
    void Caldera()
    {
        Ridge();
        Box({0,0,-443},{11800,11800,185},0x95351A);
        for (double S:{-1.,1.})
        {
            for (int J=-1;J<4;++J)
            {
                const V O(J*846.,S*(2150.+Noise()*876.),-370);
                const double H=1920.+1160.*Noise();
                Tube(O,O+Up*(H*.52),324,201,0x5C4239,10);
                Tube(O+Up*(H*.52),O+Up*H,201,116,Iron,10);
                for (double T:{.35,.49,.79,.87,.96})
                {
                    const V E=O+Up*(H*T);
                    Bar(E,E+Up*55,T>.56?181:290,T>.70?Tone.Trim:Gunmetal);
                }
                Bar(O+Up*H,O+Up*(H+54),139,Signal);
                Tube(O+Up*(H+54),O+Up*(H+423),109,12,PilotLight,7);
            }
            for (double H:{484.,899.})
            {
                Box({526,S*1663,H},{3587,219,128},0x603426);
                Box({526,S*1545,H},{3519,20,45},Signal);
            }
        }
        for (int J=-2;J<=2;++J)
        {
            const V O(2440,J*674.,-356);
            Bar(O,O+Up*726,318,0x3B2621);
            Tube(O+Up*726,O+Up*913,345,245,0x965936);
            Bar(O+Up*913,O+Up*1148,255,Black);
            Bar(O+Up*1148,O+Up*1191,273,Signal);
            Bar(O+Up*1191,O+Up*1385,244,Iron);
            Bar(O+V(-304,0,834),O+V(-733,0,625),81,Black);
            Tube(O+V(-706,0,633),O+V(-813,0,0),58,81,Signal,9);
            Bar(O+V(-821,0,3),O+V(-835,0,87),177,PilotLight);
        }
    }
    void Matrix()
    {
        const V Heart(2882,-413,1400);
        Hoop(Heart,North,Up,1085,76,Tone.Trim,48,48);
        Hoop(Heart,North,Up,981,19,Signal,48,48);
        Hoop(Heart,V(.62,.78,0),Up,824,54,Iron,36,36);
        Hoop(Heart,North,V(0.61,0,.79),646,21,PilotLight,36,36);
        Tube(Heart-Up*521,Heart,5,346,0xAE5443,4);
        Tube(Heart,Heart+Up*521,346,5,Tone.Trim,4);
        Hoop(Heart,North,East,355,21,Signal,16,16);
        for (double S:{-1.,1.})
        {
            for (int J=-2;J<=3;++J)
            {
                const V O(J*717.,S*2088,-608.);
                const double H=1360.+1800.*Noise();
                Tube(O,O+Up*H,307,167,0x322636,4);
                Tube(O+Up*H,O+Up*(H+517),168,4,Tone.Trim,4);
                const V Axis=O+North*(-S*275);
                Bar(Axis+Up*580,Axis+Up*(H-50),13,Signal);
                const V Gem=Axis+Up*H;
                for (double K:{-1.,1.}) for (double D:{-1.,1.})
                    Bar(Gem+East*K*185.,Gem+Up*D*220.,14,Tone.Trim);
                Tube(Gem-Up*120,Gem,2,69,PilotLight,5);
                Tube(Gem,Gem+Up*120,69,2,PilotLight,5);
            }
        }
    }
    void Salvage()
    {
        Ridge();
        Box({0,0,-192},{14580,14580,146},0x79503F);
        for (double S:{-1.,1.})
        {
            for (int J=-2;J<=4;++J)
            {
                const V O(J*482.,S*1920,-33.);
                Cargo(O,J%2?0x874934:0x605944);
                if (J%3) Cargo(O+Up*166,J%2?0x45596A:Tone.Trim);
                if (J==1 || J==2) Cargo(O+Up*333,0x834A32);
            }
            for (int J=-1;J<=2;++J)
            {
                const V O(J*1230.,S*1665,-110.);
                Bar(O,O+Up*895,19,0x5E3823);
                Box(O+Up*812,{27,314,26},Iron);
                for (double Y:{-88.,88.})
                {
                    const V Eye=O+V(0,Y,865);
                    Bar(Eye-Up*55,Eye+Up*9,13,Steel);
                    if (J<2) Wire(Eye,Eye+East*1230,161,false);
                }
            }
        }
        const V Tank(2980,-1100,-127);
        for (double X:{-201.,201.}) for (double Y:{-201.,201.})
        {
            Bar(Tank+V(X,Y,0),Tank+V(X,Y,981),19,Gunmetal);
            Bar(Tank+V(-X,Y,250),Tank+V(X,Y,780),12,Iron);
        }
        PressureTank(Tank+Up*927,663,342,0xA15530);
        for (int K=-1;K<=2;++K)
        {
            const V Shack(2290,K*744.,65.);
            Box(Shack,{712,717,375},0x714939);
            Box(Shack+Up*210,{803,782,65},Iron);
            Box(Shack+V(-359,0,73),{31,536,77},Black);
            for (int J=-2;J<=2;++J) Box(Shack+V(-381,J*94.,92),{14,67,13},PilotLight);
        }
    }
    void Facade(bool Medical)
    {
        // Two accessible-looking floors around an open vertical landing shaft.
        for (int Wing=0;Wing<3;++Wing)
        {
            const double A=(Wing-1)*Turn*.25;
            const V N(std::cos(A),std::sin(A),0),U=Up.Cross(N);
            const double Radius=Wing==1?2480.:2180.;
            auto Panel=[&](double X,double Y,double Z,V Size,Paint Color)
            {
                Box(N*(Radius+X)+U*Y+Up*Z,Size,Color,A);
            };
            for (int Level=0;Level<2;++Level)
            {
                const double Base=Level*812.;
                Panel(0,0,Base+331,{196,4920,832},Medical?0xA9BCC6:0x921A1B);
                Panel(-221,0,Base-61,{605,4912,101},Iron);
                Panel(-445,0,Base-3,{132,4902,45},Black);
                Panel(-519,0,Base-3,{23,4860,15},Signal);
                for (int J=-3;J<=3;++J)
                {
                    const double K=J*697.;
                    Panel(-149,K-317,Base+391,{226,81,751},Gunmetal);
                    Panel(-264,K-317,Base+423,{19,32,347},J%3==0?Signal:Steel);
                    if (Medical || Level)
                    {
                        Panel(-109,K,Base+403,{45,526,326},Black);
                        for (double D:{-1.,0.,1.})
                        {
                            Panel(-145,K+D*165,Base+403,{31,149,265},Medical?0x286481:0x253246);
                            Panel(-164,K+D*165,Base+521,{11,132,12},Signal);
                        }
                    }
                    else
                    {
                        Panel(-113,K,Base+271,{45,517,518},0x242631);
                        for (int L=0;L<11;++L)
                            Panel(-141,K,Base+L*42.+42,{19,494,31},L==6?Tone.Trim:Iron);
                        Panel(-166,K,Base+537,{20,269,22},PilotLight);
                    }
                    if (Level)
                    {
                        Panel(-481,K,Base+73,{22,14,145},Steel);
                        Panel(-481,K,Base+144,{24,697,16},Steel);
                        Panel(-481,K,Base+66,{18,697,9},Gunmetal);
                    }
                }
            }
            Panel(-145,0,1640,{561,4890,181},Gunmetal);
            Panel(-433,0,1623,{36,4751,32},Medical?Signal:Tone.Trim);
            if (Medical)
            {
                Panel(-162,0,1261,{110,512,512},0x0F3344);
                Panel(-220,0,1261,{12,314,94},PilotLight);
                Panel(-222,0,1261,{14,94,314},PilotLight);
                for (double Y:{-1069.,1069.})
                {
                    const V O=N*(Radius-543)+U*Y;
                    PressureTank(O,473,118,Ivory);
                    Box(O-N*118+Up*313,{33,112,185},0x135277,A);
                    Box(O-N*138+Up*313,{13,63,127},Signal,A);
                }
            }
        }
        if (!Medical) for (double S:{-1.,1.})
        {
            for (int J=-2;J<=2;++J)
            {
                const V Ammo(463.*J,S*1370,82.);
                Cargo(Ammo,J%2?0x6C1D22:0x383B3D);
                if (J%2) Cargo(Ammo+Up*166,0x97683F);
            }
            for (int K=0;K<3;++K)
            {
                const double Z=1131.+K*34.;
                Wire({-1290,S*1450,Z},{1810,S*1450,Z+216},394.+K*31.,false);
            }
        }
    }
    void Forge()
    {
        Box({0,0,-232},{11500,11500,75},Gunmetal);
        for (double S:{-1.,1.})
        {
            Box({0,S*2230,1038},{5476,306,2737},0x373740);
            for (int J=-3;J<=3;++J)
            {
                const V O(J*817.,S*1780,-200);
                Box(O+Up*1112,{138,317,2390},Iron);
                Box(O+V(0,-S*161,1220),{56,16,1396},Tone.Trim);
                Box(O+V(0,-S*173,1975),{88,18,65},PilotLight);
            }
            Box({52,S*1610,1408},{5400,322,164},Brass);
            Box({52,S*1440,1390},{5400,23,33},Signal);
            for (int J=-1;J<=2;++J)
            {
                const V Hook(J*960.,S*1610,874);
                Bar(Hook,Hook+Up*455,47,Steel);
                Box(Hook,{242,171,126},Tone.Trim);
                for (double L:{-1.,1.})
                {
                    const V End=Hook+V(221*L,0,-162);
                    Bar(Hook+V(77*L,0,0),End,34,Black);
                    Bar(End,End+V(-38*L,0,-119),26,Steel);
                }
                Bar(Hook-Up*282,Hook-Up*172,132,Iron);
                Bar(Hook-Up*237,Hook-Up*204,138,PilotLight);
                Bar(Hook-Up*173,Hook-Up*137,58,Steel);
            }
        }
        for (double Z:{176.,881.})
        {
            Box({2271,0,Z},{575,3908,172},Brass);
            Box({1972,0,Z},{28,3908,104},Black);
            for (int J=-15;J<=15;++J)
            {
                const V Roller(1965,J*125.,Z+28.);
                Bar(Roller,Roller+East*525,62,Steel);
                Bar(Roller-East*10,Roller+East*11,25,Iron);
            }
            for (double Y:{-1290.,-344.,678.,1301.}) Cargo({2144,Y,Z+179},0x654929);
        }
        for (int J=-2;J<=2;++J) PressureTank({3370,900.*J,-328},2250.,368.,0x53463F);
    }
    // The following facilities surround a clear vertical approach. Positions
    // are in cm in Kestrel's local frame. Both emitters share the site palette.
    void Quay()
    {
        Box({0,0,-184},{13920,13920,78},0x20384C);
        // Long, broken sheets of reflected light on the water.
        for(int I=0;I<115;++I)
        {
            const double X=1150.+4300.*Noise(),Y=(Noise()-.5)*9600.;
            Box({X,Y,-144.},{22.+56.*Noise(),180.+290.*Noise(),2.},I%3?0x284C60:0x376073);
        }
        for(double Side:{-1.,1.})
        {
            const V Pier(2550,Side*1420,-104);
            Box(Pier,{1650,2440,167},Iron);
            Box(Pier-Up*33,{1680,2460,68},Gunmetal);
            for(double Y:{-957.,0.,957.})
            {
                const V Base=Pier+V(0,Y,90);
                Bar(Base-Up*480,Base,371,Gunmetal);
                PressureTank(Base,Side<0?704.:952.,369.,0x763142);
                Box(Base-East*565+Up*52,{405,172,140},Tone.Panel);
                Bar(Base-East*782+Up*56,Base-East*399+Up*56,44,Steel);
                for(double D:{416.,705.,788.})
                    Bar(Base-East*D+Up*56,Base-East*(D-21)+Up*56,59,D>736?PilotLight:Tone.Trim);
            }
            const V Line=Pier+V(-647,0,295);
            Tube(Line-North*1175,Line+North*1175,49,49,Iron,12);
            for(int I=-5;I<=5;++I)
            {
                const V At=Line+North*(214.*I);
                Bar(At-North*9,At+North*9,58,I%2?Tone.Trim:Steel);
                if(I%2==0)Bar(At-Up*45,At-Up*227,12,Steel);
            }
            // Twin dock cranes with catenary wires and warning beacons.
            const V A(475,Side*2160,-76),B=A+V(0,0,1785);
            Box(A,{1636,870,152},Gunmetal);
            for(double E:{-1.,1.})
            {
                Bar(A+East*(E*442),B+East*(E*67),46,Tone.Trim);
                Bar(B+Up*472,B+East*(E*988)+Up*120,9,Steel);
            }
            Box(B,{2590,179,174},Tone.Trim);
            Box(B-Up*142,{394,301,218},Iron);
            Box(B-Up*132,{402,310,95},0x163446);
            Bar(B,B+Up*481,41,Gunmetal);
            Bar(B+Up*481,B+Up*522,37,PilotLight);
            Wire(B+East*1100,Pier+V(650,0,1130),197,false);
            for(int J=0;J<4;++J)Cargo({-980.+J*428,Side*1737,79},J%2?Tone.Panel:Iron);
        }
        Mast({4130,-1240,-212},1966.,true);
    }
    void Quarters()
    {
        Box({0,0,-163},{13100,13100,72},0x204145);
        // Split residential towers and an enclosed skywalk across the flood.
        for(double Side:{-1.,1.})
        {
            const V Root(3245,Side*1730,-352);
            const int Levels=Side>0?4:6;
            for(int L=0;L<Levels;++L)
            {
                const V At=Root+Up*(640.*L+310.);
                Box(At,{1420,2418,632},L%3==2?Tone.Panel:0x48585B);
                Box(At-Up*284,{1502,2450,73},Gunmetal);
                Box(At+V(-754,0,207),{93,2494,88},Steel);
                for(int J=-2;J<=2;++J)
                {
                    const V Sill=At+V(-721,J*463.,24);
                    Box(Sill,{75,411,307},Gunmetal);
                    for(double D:{-1.,1.})
                    {
                        const V Pane=Sill+V(-44,92*D,0);
                        Box(Pane,{25,161,256},Noise()>.68?0xAE764A:0x152D36);
                        Box(Pane+Up*108-East*14,{12,148,13},Noise()>.44?Signal:PilotLight);
                    }
                    Box(Sill-Up*180-East*38,{142,426,37},Tone.Trim);
                }
                Box(At+V(-755,1155,0),{155,98,621},Iron);
                Box(At+V(-841,1155,0),{20,37,235},Signal);
            }
            const V Pump(480,Side*2128,-339);
            Box(Pump+Up*163,{2290,760,337},Iron);
            for(double E:{-1.,1.})
            {
                PressureTank(Pump+East*(E*476)+Up*337,428.,258.,0x486063);
                Wire(Pump+East*(E*476)+Up*892,Root+V(-795,E*717,1435),285,false);
            }
            Wire({-1860,Side*1990,1100},Pump+Up*953,200,true);
        }
        const V Bridge(3135,0,1081);
        Box(Bridge,{704,1190,453},Tone.Panel);
        Box(Bridge-East*356,{54,1183,269},Black);
        for(int I=-3;I<=3;++I)
        {
            const V At=Bridge+North*(152.*I)-East*384;
            Box(At,{25,134,211},0x1F3E4A);
            Box(At+Up*99-East*15,{8,122,15},Signal);
        }
        Bar(Bridge-Up*296-North*834,Bridge-Up*296+North*834,65,Iron);
        Mast({3260,-1670,3472},664.,false);
    }
    void Capacitor()
    {
        Box({0,0,-327},{13640,13640,180},0x1A2334);
        const V Hub(3074,0,1270);
        // Concentric induction coils and four quadrant bus bars sit behind
        // the berth. Arc gaps align with the four grounded towers in the hall.
        Tube(Hub+East*264,Hub+East*405,1460,1280,Gunmetal,32);
        for(double Radius:{1320.,1248.,937.,853.,574.,392.})
        {
            const V O=Hub+East*(Radius*.114);
            Hoop(O,North,Up,Radius,Radius==1320.?86.:49.,Radius==1320.?Iron:Steel);
            Hoop(O-East*58,North,Up,Radius,13.,Signal);
        }
        for(int I=0;I<16;++I)
        {
            const double A=Turn*(I+.5)/16.;
            const V D=North*std::cos(A)+Up*std::sin(A);
            Bar(Hub+D*563,Hub+D*1310,39,Iron);
            Bar(Hub+D*651-East*31,Hub+D*788-East*31,16,Tone.Trim);
            if(I%4==0)
            {
                Bar(Hub+D*928,Hub+D*1634,82,Tone.Trim);
                Bar(Hub+D*1634,Hub+D*1634-East*386,48,Gunmetal);
                Bar(Hub+D*1634-East*386,Hub+D*1634-East*413,49,PilotLight);
            }
        }
        for(int J=0;J<4;++J)
            Tube(Hub-East*(J*77.),Hub-East*(J*77.+77),351.-J*60,316.-J*60,J%2?Signal:Steel,24);
        for(double Side:{-1.,1.})
        {
            const V Gantry(2685,Side*1566,252);
            Box(Gantry,{916,451,1148},Tone.Panel);
            Box(Gantry-East*472,{75,218,952},Iron);
            for(int J=0;J<5;++J)Box(Gantry+V(-516,0,153.*J-266.),{19,145,44},J?Signal:PilotLight);
            for(double X:{-1070.,741.})
            {
                const V Stack(X,Side*2140,-265);
                Tube(Stack,Stack+Up*1500,318,170,Gunmetal,12);
                for(int I=0;I<7;++I)
                {
                    const V At=Stack+Up*(517.+I*117.);
                    Bar(At,At+Up*64,362,Steel);
                    Bar(At+Up*64,At+Up*98,271,Signal);
                }
                Tube(Stack+Up*1352,Stack+Up*1670,249,51,Tone.Trim,12);
                Wire(Stack+Up*1620,Gantry+Up*566,155,false);
            }
        }
    }
    void Ward()
    {
        Box({0,0,-203},{13800,13800,152},0x222933);
        // Paired decontamination curtains, a segmented inner shutter and
        // an inclined intake shaft with a central medical cross.
        const V Lock(2772,0,410);
        Box(Lock,{891,5360,1278},0x26323F);
        for(int I=-3;I<=3;++I)
        {
            const V Leaf=Lock+V(-503,I*225.,-43.);
            Box(Leaf,{158,217,808},I%2?Steel:Iron);
            Box(Leaf-East*82+Up*178,{17,172,92},Black);
            Box(Leaf-East*93+Up*187,{8,142,24},Signal);
        }
        for(double Side:{-1.,1.})
        {
            const V Wing=Lock+V(-570,Side*1511,0);
            Box(Wing,{554,1350,1470},Tone.Panel);
            Box(Wing+V(-252,-620*Side,12),{195,121,1265},Tone.Trim);
            Box(Wing+V(-354,-620*Side,12),{20,37,964},Signal);
            for(double Z:{-71.,559.})
            {
                const V Bay=Wing+V(-287,0,Z);
                Box(Bay,{88,974,381},Gunmetal);
                for(int I=-2;I<=2;++I)
                {
                    Box(Bay+V(-47,187.*I,18),{18,141,291},0x183936);
                    Box(Bay+V(-59,187.*I,147),{10,123,15},Signal);
                }
            }
            for(int J=0;J<3;++J)
            {
                const V Shoe(2027.-J*244,Side*811,-184);
                Box(Shoe+Up*583,{95,137,1166},Gunmetal);
                Box(Shoe+Up*1180-North*(Side*401),{95,950,127},Iron);
                Box(Shoe+Up*1112-North*(Side*451),{39,704,18},J?Signal:PilotLight);
                for(int I=0;I<5;++I)
                    Bar(Shoe+V(0,-Side*78,321.+I*151.),Shoe+V(0,-Side*119,321.+I*151.),16,Brass);
            }
            for(int I=0;I<5;++I)
            {
                const V Room(1459.-I*595,Side*2241,237);
                Box(Room,{580,831,871},I%2?Iron:Tone.Panel);
                Box(Room+V(0,-Side*419,56),{491,48,298},Black);
                Box(Room+V(0,-Side*449,146),{421,15,34},I%2?PilotLight:Signal);
                Box(Room+Up*444,{553,687,77},Gunmetal);
                Box(Room+Up*490,{471,625,23},Iron);
            }
            Mast({2778,Side*2097,999},856.,false);
        }
        Box(Lock+V(-467,0,966),{746,1645,664},Tone.Panel);
        Box(Lock+V(-855,0,957),{46,1170,501},Gunmetal);
        for(double D:{-1.,1.})
            for(int I=0;I<6;++I) Box(Lock+V(-882,391*D,817.+53*I),{19,255,21},Steel);
        Box(Lock+V(-886,0,957),{43,127,418},Signal);
        Box(Lock+V(-889,0,957),{42,416,128},Signal);
    }
    void Incubators()
    {
        Box({0,0,-246},{13520,13520,137},0x112732);
        // A breached biological containment plant. Glass columns, dimly
        // lit membrane ribs and exposed coolant feeds repeat into the mist.
        for(int J=-4;J<=4;++J)
        {
            const double A=J*Turn/16;
            const V Radial=East*std::cos(A)+North*std::sin(A);
            const V Across=Up.Cross(Radial);
            const V Pod=Radial*(J%2?3020.:2410.)-Up*258.;
            const double H=J?1190.+Noise()*575.:2361.;
            Tube(Pod,Pod+Up*358,402,335,Gunmetal,16);
            Tube(Pod+Up*358,Pod+Up*H,247,247,0x15636D,16);
            for(double Z:{373.,H})
            {
                const V Collar=Pod+Up*Z;
                Tube(Collar-Up*87,Collar+Up*77,333,314,Iron,16);
                Tube(Collar-Up*39,Collar+Up*31,339,337,Signal,16);
                for(int I=0;I<8;++I)
                {
                    const double T=Turn*I/8;
                    Box(Collar+V(std::cos(T),std::sin(T),0)*337.,{79,104,197},Tone.Panel,T);
                }
            }
            for(double Side:{-1.,1.})
            {
                const V Rib=Pod+Across*(Side*213.)-Radial*165.;
                Bar(Rib+Up*407,Rib+Up*H,39,Steel);
                Bar(Rib+Up*432-Radial*37,Rib+Up*(H-45)-Radial*37,9,Signal);
                const V Lead=Pod+Up*(H+79.)+Across*(Side*171.);
                Bar(Lead,Lead+Up*118,45,Iron);
                Bar(Lead+Up*118,Lead+Up*118+Radial*905,41,Tone.Trim);
                Bar(Lead+Up*118+Radial*905,Pod+Radial*905+Across*(171.*Side),42,Iron);
            }
            Tube(Pod+Up*(H+61),Pod+Up*(H+229.),279,114,Gunmetal,14);
            Tube(Pod+Up*(H+223),Pod+Up*(H+251),92,92,PilotLight,14);
            if(J%2==0)
            {
                // Dark root bundles climbing the front pane.
                for(double D:{-1.,1.})
                {
                    V Last=Pod-Radial*348+Up*132;
                    for(int I=1;I<=13;++I)
                    {
                        const double T=double(I)/13.;
                        const V Next=Pod-Radial*(287.+58.*std::sin(12.*T))+
                            Across*(D*148.*std::sin(4.7*T))+Up*(132.+T*(H-39));
                        Tube(Last,Next,51.-I*2.7,48.3-I*2.7,0x372733,7);
                        Last=Next;
                    }
                }
            }
        }
        Mast({4060,670,-322},2135.,true);
    }
    void Build()
    {
        switch (Mission)
        {
        case 1: Orbit(false); break;
        case 2: Canyon(); break;
        case 3: Dam(); break;
        case 4: City(false); break;
        case 5: Grove(false); break;
        case 6: IceField(false); break;
        case 7: Caldera(); break;
        case 8: Orbit(true); break;
        case 9: Grove(true); break;
        case 10: Matrix(); break;
        case 11: Salvage(); break;
        case 12: Facade(true); break;
        case 13: Forge(); break;
        case 14: City(true); break;
        case 15: IceField(true); break;
        case 16: Facade(false); break;
        case 17: Quay(); break;
        case 18: Quarters(); break;
        case 19: Capacitor(); break;
        case 20: Ward(); break;
        case 21: Incubators(); break;
        }
    }
};
}
