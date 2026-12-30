// Opaque traffic shares one mesh. Keep face order and material slots
// independent of time, including on the ground during the shuttle stop.
namespace Convoy
{
double Smooth(double T)
{
    T=FMath::Clamp(T,0.,1.);
    return T*T*(3.-2.*T);
}

void Technician(FKit& K,double Time,int I,double Speed,int Shift)
{
    // Pairs share their angular velocity. A different stride for each pair
    // prevents the patrols from marching in lockstep or passing through others.
    const bool Outer=I>=8;
    const int Pair=Outer?(I-8)/2:I/2;
    const double Lane=(Outer?18.7:11.25)+(I%2?.37:-.37);
    const double Direction=Outer?-1.:1.;
    const double Rate=Speed/(Outer?18.7:11.25);
    const double A=(Outer?14.+45.*Pair:42.+90.*Pair)+Direction*Time*Rate*360./Tau+(I%2?1.6:0.);
    const double Step=1.39+.045*(Pair%3);
    const double Phase=Time*Rate*Lane*Tau/Step+I*1.72;
    const double Bounce=.025*FMath::Cos(Phase*2.);
    const int Job=(I+Shift)%3;
    const uint32 Cloth=Job==0?Orange:Job==1?Blue:Bone;
    K.Frame(Polar(Lane,A,.13),A+Direction*90.);
    K.Shadow(V(0,0,.012),.39,.245);
    K.Box(V(.02,0,1.14+Bounce),V(.29,.40,.56),Cloth);
    K.Box(V(-.175,0,1.20+Bounce),V(.16,.33,.41),Iron);
    K.Drum(V(.046,0,1.415+Bounce),.19,.166,.325,Bone,K.Overview?4:6);
    if(!K.Overview) K.Box(V(.189,0,1.585+Bounce),V(.105,.32,.147),Glass);
    for(int Side : {-1,1})
    {
        // Half a cycle in contact, sliding back in the local frame at
        // exactly walking speed. The other foot swings forward in the air.
        const double Cycle=FMath::Fmod(Phase/Tau+(Side<0?.5:0.),1.);
        const double Swing=Cycle<.5?1.-4.*Cycle:2.*Smooth(Cycle*2.-1.)-1.;
        const double Lift=Cycle<.5?0.:-FMath::Sin(Cycle*Tau);
        const V Hip(0,Side*.113,.91+Bounce);
        const V Foot(Swing*Step*.25,Side*.124,.107+Lift*.11);
        const V Knee=(Hip+Foot)*.5+V(.083+.135*Lift,0,.03);
        if(K.Overview) K.Beam(Hip,Foot,.154,.167,Dark);
        else
        {
            K.Beam(Hip,Knee,.166,.175,Dark);
            K.Beam(Knee,Foot,.144,.158,Iron);
        }
        K.Box(Foot+V(.056,0,-.04),V(.30,.154,.134),Black);
        const V Elbow(-.058-.131*Swing,Side*.267,1.075+Bounce);
        const V Shoulder(.007,Side*.213,1.364+Bounce),Hand(.061-.224*Swing,Side*.263,.835+Bounce);
        if(K.Overview) K.Beam(Shoulder,Hand,.142,.147,Cloth);
        else { K.Beam(Shoulder,Elbow,.153,.151,Cloth); K.Beam(Elbow,Hand,.126,.14,Dark); }
    }
}

// Wheel tread, outer sidewall and offset hubs, local axle along +Y.
void Wheel(FKit& K,double X,double Y,double R,double Roll)
{
    const double Sign=Y>0.?1.:-1.;
    const V Rim(X,Y+Sign*.16,R);
    const V Inboard(0,-Sign*.315,0);
    const int Edges=K.Overview?6:8;
    auto Offset=[&](int I)
    {
        const double T=Roll+Sign*I*Tau/Edges;
        return V(FMath::Cos(T),0,-FMath::Sin(T));
    };
    V A=Offset(0);
    for(int I=1;I<=Edges;++I)
    {
        const V B=Offset(I);
        K.Quad(Rim+A*R+Inboard,Rim+B*R+Inboard,Rim+B*R,Rim+A*R,I%2?Dark:Black);
        K.Tri(Rim,Rim+A*R,Rim+B*R,Black);
        if(!K.Overview)
        {
            K.Tri(Rim+Inboard,Rim+B*R+Inboard,Rim+A*R+Inboard,Black);
            K.Tri(Rim+V(0,.01*Sign,0),Rim+A*(R*.57)+V(0,.01*Sign,0),Rim+B*(R*.57)+V(0,.01*Sign,0),I==1?Orange:Steel);
        }
        A=B;
    }
}

void Ground(FKit& K,double Time,int I,int Built)
{
    const bool Freight=I%4<2;
    const double R=Freight?13.7:16.3;
    const double Speed=Freight?3.02:4.15;
    const double Heading=Freight?90.:-90.;
    const double A=(Freight?144.:25.)+180.*(I%2)+(I/4)*90.+Time*Speed/R*4.*Heading/Tau;
    const double Half=Freight?2.16:1.75;
    const double Tyre=Freight?.418:.354;
    const double Axle=Freight?.91:.814;
    const uint32 Paint=I==0?Orange:I==1?Brass:I==2?Bone:I==4?Red:I==5?Steel:I==6?Clay:Built>=4?Blue:Red;
    K.Frame(Polar(R,A,.10),A+Heading);
    K.Shadow(V(0,0,.012),Half*1.098,Axle+.264);
    K.Box(V(0,0,.594),V(Half*2.,Axle*1.82,.375),Dark);
    K.Box(V(0,0,.893),V(Half*2.-.095,Axle*2.13,.205),Paint);
    const double Nose=Half-.76;
    // A recessed armoured cab with raked windscreen and impact bumper.
    K.Box(V(Nose,0,1.203),V(1.38,1.51,.495),Paint);
    K.Box(V(Half-.076,0,1.116),V(.143,1.63,.406),Iron);
    K.Box(V(Half-.021,0,.958),V(.19,1.883,.127),Dark);
    if(!K.Overview) K.Box(V(Half+.017,0,1.184),V(.047,.637,.185),Black);
    if(!K.Overview) for(int J=0;J<3;++J) K.Box(V(Half+.046,0,1.119+J*.064),V(.017,.609,.017),Steel);
    K.Beam(V(Nose+.437,0,1.725),V(Nose+.647,0,1.375),1.443,.105,0x243947);
    K.Box(V(Nose-.114,0,1.581),V(1.16,1.46,.378),Glass);
    K.Box(V(Nose-.156,0,1.811),V(1.26,1.525,.139),Bone);
    if(!K.Overview) K.Box(V(Nose-.15,0,1.888),V(.8,1.006,.036),Iron);
    K.Box(V(-Half,0,.725),V(.08,1.523,.096),Red);
    K.Box(V(Nose-.18,0,1.925),V(.23,.66,.097),Amber);
    for(int Side : {-1,1})
    {
        K.Box(V(Half+.009,Side*.591,1.214),V(.053,.277,.121),Amber);
        if(!K.Overview)
        {
            K.Box(V(Nose-.155,Side*.777,1.144),V(.859,.05,.403),0x6E6860);
            K.Box(V(Nose-.432,Side*.813,1.282),V(.182,.08,.063),Black);
            K.Box(V(-.305,Side*(Axle+.166),.875),V(Half*1.04,.141,.174),Steel);
            K.Beam(V(Nose+.411,Side*.737,1.79),V(Nose+.679,Side*.744,1.353),.086,.1,Iron);
            K.Box(V(Nose+.313,Side*.902,1.57),V(.131,.264,.17),Dark);
            for(double X : {Half-.58,-Half+.58})
                K.Box(V(X,Side*Axle,.923),V(Tyre*2.35,.483,.126),Dark);
            K.Box(V(Nose+.36,Side*.73,1.586),V(.079,.067,.41),Dark);
            K.Box(V(Nose-.52,Side*.73,1.586),V(.122,.067,.41),Paint);
        }
        Wheel(K,Half-.58,Side*Axle,Tyre,Time*Speed/Tyre);
        Wheel(K,-Half+.58,Side*Axle,Tyre,Time*Speed/Tyre);
        if(Freight) Wheel(K,-.54,Side*Axle,Tyre,Time*Speed/Tyre);
    }
    if(Freight)
    {
        K.Box(V(-.743,0,1.58),V(2.58,1.751,1.18),I?Iron:Bone);
        for(int J=0;J<4;++J)
            K.Box(V(-1.85+J*.74,0,1.62),V(.106,1.792,1.198),Paint);
        K.Box(V(-.728,0,2.184),V(1.26,.775,.098),Dark);
        if(!K.Overview) for(int J=0;J<6;++J) K.Box(V(-1.217+J*.193,0,2.242),V(.088,.638,.03),Steel);
        for(int Side:{-1,1})
        {
            K.Box(V(-.744,Side*.894,1.283),V(2.612,.083,.167),Dark);
            K.Box(V(-.764,Side*.831,2.179),V(2.641,.101,.083),Iron);
        }
    }
    else
    {
        K.Box(V(-.814,0,1.19),V(1.66,1.426,.524),Iron);
        K.Box(V(-.837,0,1.595),V(1.6,1.358,.36),Glass);
        K.Box(V(-.843,0,1.795),V(1.682,1.436,.151),Paint);
        K.Drum(V(-.946,0,1.87),.37,.30,.103,Black,8);
        K.Beam(V(-1.31,0,1.93),V(-1.54,0,2.58),.048,.048,Steel);
    }
}

// Fuselage sections from tail to nose. The final tapered section is glass.
void Airframe(FKit& K)
{
    struct FRib {double X,W,Floor,Roof;};
    constexpr FRib Hull[]={{-3.59,.898,.94,2.095},{-2.79,1.26,.647,2.688},
        {1.38,1.256,.647,2.665},{2.36,1.025,.765,2.437},{3.74,.647,1.071,1.876}};
    // Trace an octagon counterclockwise as seen from the nose.
    auto At=[](FRib R,int I)
    {
        const int J=I%8;
        constexpr double Y[]={.71,-.71,-1.,-1.,-.73,.73,1.,1.};
        const double Z=J<2?R.Roof:(J==2||J==7)?R.Roof-.41:
                        J==4||J==5?R.Floor:R.Floor+.31;
        return V(R.X,R.W*Y[J],Z);
    };
    for(int I=0;I<8;++I)
    {
        for(int J=0;J<4;++J)
        {
            const uint32 Paint=I==4?Dark:I>2&&I<6?Iron:J==3?Glass:J==0?Orange:Bone;
            K.Quad(At(Hull[J],I),At(Hull[J],I+1),At(Hull[J+1],I+1),At(Hull[J+1],I),Paint);
        }
        K.Tri(V(Hull[4].X,0,1.38),At(Hull[4],I),At(Hull[4],I+1),Iron);
        K.Tri(V(Hull[0].X,0,1.50),At(Hull[0],I+1),At(Hull[0],I),Dark);
    }
    K.Box(V(3.742,0,1.402),V(.054,.826,.138),Cyan);
    K.Box(V(-.54,0,2.72),V(3.65,1.18,.172),Dark);
    for(int I=0;I<5;++I)
        K.Box(V(-1.925+I*.44,0,2.81),V(.211,1.147,.074),Steel);
    K.Box(V(.938,0,2.85),V(.405,.491,.174),Amber);
    // Cockpit longerons, paired radiators and rear umbilical ports.
    for(int Side:{-1,1})
    {
        K.Beam(V(1.35,Side*.78,2.681),V(2.38,Side*.527,2.451),.18,.063,Dark);
        K.Beam(V(2.38,Side*.527,2.451),V(3.742,Side*.373,1.89),.079,.077,Steel);
        K.Beam(V(1.32,Side*1.273,1.431),V(2.361,Side*1.036,1.372),.121,.139,Dark);
        K.Box(V(-.684,Side*1.261,1.418),V(3.793,.126,.343),Iron);
        K.Box(V(-.44,Side*1.323,1.418),V(2.616,.056,.091),Steel);
        K.Box(V(-1.067,Side*.759,2.694),V(3.282,.168,.146),Steel);
        K.Drum(V(-2.024,Side*.529,2.749),.336,.29,.118,Iron,10);
        K.Drum(V(-2.024,Side*.529,2.864),.245,.23,.041,Black,10);
        for(int J=0;J<4;++J)
        {
            K.Box(V(-2.316+J*.952,Side*1.288,1.94),V(.165,.102,.63),Dark);
            K.Box(V(-1.845+J*.952,Side*1.277,1.99),V(.602,.056,.412),0x213340);
        }
    }
}

void Shuttle(FKit& K,double Time,FrontierJetSurface::FColumns& Jets,const V& Eye)
{
    // One uninterrupted flight. The ground shadow stays inside the landing
    // circle and shrinks to a point as the shuttle climbs past the towers.
    const double T=FMath::Fmod(Time,41.);
    const double Alt=Smooth((T-7.)/5.)-Smooth((T-36.)/5.);
    const double Orbit=Smooth((T-12.)/24.);
    const double A=-45.+360.*Orbit;
    const double Ramp=Smooth((T-.5)/1.44)-Smooth((T-5.)/1.53);
    const double Gear=1.-Smooth((Alt-.21)*2.);
    const double Shade=1.009-Smooth(Alt*1.58);
    K.Frame(Polar(26.,-45.,.415),45.);
    K.Shadow(V::ZeroVector,3.8*Shade,3.187*Shade);
    K.Frame(Polar(26.,A,.4+Alt*(23.+1.06*FMath::Sin(Orbit*Tau*3.))),A+90.);
    Airframe(K);
    TArray<FrontierJetSurface::FStream,TInlineAllocator<4>> Streams;
    const double Throttle=Smooth((T-6.57)/.79)*(1.-Smooth((T-40.59)/.41));
    const V Hinge(-3.665,0,.98);
    const V End=Hinge+V(-.047-.1*Ramp,0,.012)+V(-1.41*FMath::Sin(2.26*Ramp),0,1.41*FMath::Cos(2.26*Ramp));
    K.Beam(Hinge,End,1.293,.128,Steel);
    K.Box(End,V(.139,1.34,.14),Orange);
    for(int Side : {-1,1})
    {
        const double Y=Side*3.26;
        K.Beam(V(.18,Side*.92,1.61),V(-.977,Y,1.874),1.976,.348,Iron);
        K.Beam(V(.327,Side*1.29,1.827),V(-.463,Y,2.049),.744,.109,Bone);
        K.Beam(V(-2.377,Side*.823,2.159),V(-3.295,Side*1.327,3.554),.204,1.032,Orange);
        K.Beam(V(-3.107,Side*1.251,3.342),V(-3.365,Side*1.376,3.638),.223,1.055,Iron);
        K.Box(V(-.601,Y,1.896),V(3.46,1.109,1.056),0x78553E);
        K.Box(V(-.642,Y,2.265),V(2.803,1.156,.583),0xA79D84);
        for(double Collar:{-2.,-.645,.769})
            K.Box(V(Collar,Y,2.05),V(.176,1.206,1.04),Iron);
        K.Box(V(-.62,Y+.615*Side,2.106),V(2.97,.077,.219),Dark);
        K.Box(V(.05,Y+.661*Side,2.114),V(.735,.038,.074),Brass);
        K.Box(V(1.134,Y,1.99),V(.065,.921,.631),Dark);
        K.Box(V(1.174,Y,2.078),V(.055,.784,.114),Cyan);
        K.Box(V(-2.363,Y,1.961),V(.095,.852,.653),Dark);
        K.Box(V(-2.414,Y,1.973),V(.044,.633,.374),Cyan);
        K.Box(V(-.632,Y,2.568),V(2.237,.735,.074),Dark);
        for(int I=0;I<5;++I) K.Box(V(-1.41+I*.369,Y,2.634),V(.19,.62,.066),Steel,6.);
        K.Box(V(.853,Y,2.542),V(.206,.734,.123),Side<0?Amber:Cyan);
        K.Box(V(-1.73,Y+Side*.551,1.908),V(.16,.095,.743),Iron);
        K.Box(V(.583,Y+Side*.551,1.908),V(.16,.095,.743),Iron);
        for(double X : {-1.664,.447})
        {
            K.Drum(V(X,Y,.949),.436,.561,.491,Dark,8);
            K.Drum(V(X,Y,1.00),.477,.49,.092,Steel,8);
            if(Throttle>.02)
            {
                const int32 J=(Side>0?1:0)+(X>0?2:0);
                const V At=(K.Origin+K.Axis(V(X,Y,.945)))*100.;
                const double P=FrontierJet::Pressure(Time,J);
                Streams.Add({At,-Up,36.*FMath::Sqrt(Throttle),Throttle*P*187.,At.Z-43.,J});
            }
            const V Foot(X+.442*(1.-Gear),Side*.923,.088+(1.-Gear)*.609);
            K.Beam(V(X,Side*.731,.982),Foot,.166,.178,Steel);
            K.Box(Foot,V(.814,.388,.176),Dark);
        }
    }
    Jets.Pose(Streams,Eye*100.,Time,43.);
}

void Courier(FKit& K,double Time,int I)
{
    const double A=Time*(I?-19.:17.)+I*147.;
    const double Z=(I?8.8:6.3)+.29*FMath::Sin(Time*1.747+I);
    K.Frame(Polar(I?16.1:13.9,A,Z),A+(I?-90.:90.));
    K.Box(V(0,0,0),V(1.67,.88,.417),Iron);
    K.Box(V(.113,0,.22),V(1.232,.784,.22),Bone);
    K.Box(V(.831,0,0),V(.11,.679,.152),Cyan);
    K.Box(V(-.04,0,-.496),V(1.18,.82,.693),I?Brass:Orange);
    for(int Side : {-1,1})
    {
        K.Box(V(Side*.381,0,-.498),V(.096,.846,.747),Dark);
        K.Beam(V(.047,Side*.214,0),V(-.176,Side*1.02,.16),.326,.202,Steel);
        K.Drum(V(-.14,Side*.96,-.08),.328,.46,.396,Dark,8);
        K.Drum(V(-.14,Side*.96,-.188),.187,.262,.111,Cyan,8);
        K.Box(V(-.14,Side*.96,.344),V(.827,.087,.039),Bone,Side*Time*397.);
    }
}
// Short electric yard tugs. The rear running lights take over when backing
// out to the tunnel. Keep the southeast gate clear of the shuttle's pad.
void Tug(FKit& K,double Time,int Gate)
{
    const double A=45.+90.*Gate;
    const double Phase=FMath::Fmod(Time/(24.+Gate*3.)+.32*Gate+.37,1.);
    const double Trip=Smooth(Phase/.425)-Smooth((Phase-.56)/.425);
    const double X=59.13-37.3*Trip;
    const double Surface=.065-.082*Smooth((X-34.)/3.);
    const V Origin=Polar(X,A,Surface);
    K.Frame(Origin,A+180.);
    K.Shadow(Up*.012,2.088,1.05);
    const uint32 Paint=Gate==0?Bone:Gate==1?Orange:0x688C92;
    K.Box(Up*.58,V(3.84,1.83,.48),Dark);
    K.Box(Up*.862,V(3.79,1.85,.21),Paint);
    K.Box(V(1.09,0,1.11),V(1.36,1.68,.37),Paint);
    K.Box(V(1.01,0,1.534),V(1.27,1.49,.47),Glass);
    K.Box(V(1.05,0,1.83),V(1.39,1.58,.12),Steel);
    K.Box(V(.83,0,1.97),V(.29,.64,.19),Amber);
    K.Box(V(-.792,0,1.337),V(1.95,1.76,.88),Gate==2?Steel:Clay);
    for(int Side:{-1,1})
    {
        K.Box(V(-.792+.732*Side,0,1.366),V(.13,1.82,.925),Brass);
        K.Beam(V(1.729,.784*Side,1.25),V(1.492,.784*Side,1.8),.117,.097,Iron);
        K.Box(V(1.789,.69*Side,1.09),V(.089,.29,.118),Amber);
        K.Box(V(-1.961,.69*Side,.803),V(.088,.21,.128),Phase>.56?Cyan:Amber);
        Wheel(K,1.28,Side*.839,.37,-X/.37);
        Wheel(K,-1.28,Side*.839,.37,-X/.37);
    }
}
} // namespace Convoy

struct FPopulation
{
    int Walkers,Trucks,Tugs,Couriers;
    double Tempo;
    explicit FPopulation(const FrontierBase::FState& State)
    {
        int Sum=0,Open=0;
        for(int I:State.Levels) { Sum+=I; Open+=I>0; }
        Walkers=2+Open+FMath::Min(12,Sum/8);
        Trucks=1+FMath::Min(7,Open/2+Sum/25);
        Tugs=FMath::Min(3,Open/3+Sum/64);
        Couriers=(State.Levels[3]>0)+(State.Levels[4]>1);
        Tempo=1.+Sum*.0015;
    }
};

void Traffic(FKit& K,double Time,const FPopulation& People,int HQ,int Built,FrontierJetSurface::FColumns& Jets,const V& Eye)
{
    K.Street=K.Overview;
    for(int I=0;I<People.Walkers;++I) Convoy::Technician(K,Time,I,1.23*People.Tempo,HQ+Built);
    for(int I=0;I<People.Trucks;++I) Convoy::Ground(K,Time*People.Tempo,I,Built);
    for(int I=0;I<People.Tugs;++I) Convoy::Tug(K,Time*People.Tempo,I);
    K.Street=false;
    for(int I=0;I<People.Couriers;++I) Convoy::Courier(K,Time,I);
    Convoy::Shuttle(K,Time,Jets,Eye);
    K.Frame(V::ZeroVector);
}
