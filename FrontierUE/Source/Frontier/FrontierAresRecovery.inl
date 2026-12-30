// Reconstruction is presentation-only. Survey crews survive at level zero.
// All structure dimensions and effects use the same local metre frame as Pick().
namespace Recovery
{
constexpr double ScaleZ(int Level) { return !Level?.76:Level==1?.86:1.; }
// Around the pressure sockets the deck stays plumb up to bridge height.
// Outside the blast notch the shell only loses height, keeping the silhouettes
// and identity of the six districts readable even in the initial overview.
V Fracture(V P,int Site,int Level)
{
    if(Level>=2 || Site==5) return P;
    const V Strike=Polar(1.,207.+Site*32.);
    const double Rim=Site?4.8:6.5;
    const double Side=V::DotProduct(P,Strike)/Rim;
    const double Collapse=FMath::SmoothStep(.08,1.28,Side)*(!Level?1.:.16);
    const double Rise=FMath::Max(0.,P.Z-2.2);
    const double Tall=FMath::Max(0.,P.Z-4.9);
    const double Gate=FMath::SmoothStep(1.6,2.72,FMath::Min(FMath::Abs(P.X),FMath::Abs(P.Y)));
    const double Split=FrontierJet::Grain(P.X*.91,P.Y*.91);
    P.Z-=Rise*(1.-ScaleZ(Level))*(Gate+(1.-Gate)*FMath::SmoothStep(4.7,8.,P.Z));
    P.Z-=Collapse*Tall*(.32+.115*Split);
    return P+Strike*(Collapse*Tall*.14);
}

// Socket locations are in the undecimated shell. Sample the same displacement
// as the roof or the flames on short structures will light up under the deck.
V Vent(int Site)
{
    if(Site==5) return Polar(34.,198.,.59);
    const V Outlets[]={V(-1.48,-1.34,11.23),V(1.76,-.85,2.78),V(-1.22,.84,4.82),
        V(-.83,1.13,6.98),V(-1.55,-.56,5.98)};
    return Fracture(Outlets[Site],Site,0);
}
V Rupture(int Site)
{
    return Vent(Site)+Polar(Site==0?1.87:.59,Site*76.+195.,Site==0?1.13:.76);
}

void Wreck(FKit& K,int Site,int Level)
{
    // Fracture first, then rebuild the normal on each disconnected panel.
    // These are private face vertices. Shared terrain vertices live elsewhere.
    for(auto& L:K.S)
    {
        for(int I=0;I<L.P.Num();++I)
        {
            const V P=L.P[I]*.01;
            L.P[I]=Fracture(P,Site,Level)*100.;
            const double Scar=FrontierJet::Grain(.54*P.X+.31*P.Z,.57*P.Y+.22*P.Z);
            const double Scale=!Level?FMath::Clamp(.49+.38*Scar,.105,.87):.86+.11*Scar;
            auto& C=L.Ink[I];
            C.R=uint8(C.R*Scale); C.G=uint8(C.G*Scale*(!Level?.81:.96));
            C.B=uint8(C.B*Scale*(!Level?.72:.97));
        }
        for(int I=0;I<L.Indices.Num();I+=3)
        {
            const int A=L.Indices[I],B=L.Indices[I+1],C=L.Indices[I+2];
            const V N=V::CrossProduct(L.P[C]-L.P[A],L.P[B]-L.P[A]).GetSafeNormal();
            if(!N.IsNearlyZero()) L.N[A]=L.N[B]=L.N[C]=N;
        }
    }

    FRandomStream Remnants(74031+Site);
    const int Piles=(Level?1:4)*(Site==5?2:1);
    for(int I=0;I<Piles;++I)
    {
        // Leave the road, gates and base of the bridge clear for rescue teams.
        const double A=Site==5?18.+I*45.:22.5+90.*I;
        const double R=Site==5?35.42:Site?5.68:9.78;
        K.Frame(Polar(R,A,Site==5?.132:Site?.032:.196),A);
        for(int J=0;J<(Level?5:14);++J)
        {
            const double X=Remnants.FRandRange(-.4f,.41f),Y=Remnants.FRandRange(-1.37f,1.37f);
            const double H=Remnants.FRandRange(.13f,Level?.34f:.81f);
            const double Yaw=Remnants.FRandRange(-72.f,72.f);
            const V D=Polar(.38*H,Yaw,.09*H),E=Polar(.96*H,Yaw+90.,-.16*H);
            K.Block(V(X,Y,.32*H),D,E,V(-.18*H,.09*H,.37*H),J%3==0?Steel:J%3==1?0x664739:0x93806D);
        }
        if(Level) continue;
        K.Beam(V(-.18,-1.62,.27),V(.23,.71,.67),.36,.16,0x6B3824);
        K.Beam(V(-.23,-1.63,.43),V(.19,.73,.84),.064,.25,Iron);
        K.Beam(V(.18,-.69,.75),V(-.31,-.23,1.76),.08,.09,Steel);
        K.Beam(V(-.08,.74,.46),V(.03,.89,1.61),.051,.077,Brass);
    }
    if(!Level)
    {
        K.Frame(V::ZeroVector);
        const V From=Vent(Site)-Up*.44,To=Rupture(Site);
        const V Joint=(From+To)*.5+V(-.27,.11,.44);
        K.Beam(From,Joint,.23,.22,Iron);
        K.Beam(Joint,To,.12,.12,Brass);
        K.Box(To,V(.19,.21,.17),Black);
    }
    if(!Level && Site<5)
    {
        // Broken rebar and unpowered cable harnesses carry a different sag
        // to each side of the torn sections. Endpoints share the deformation.
        K.Frame(V::ZeroVector);
        for(int I=0;I<5;++I)
        {
            const double A=202.+I*69.;
            const double R=Site==0?6.14:Site==1?4.99:Site==2?4.93:Site==3?3.91:4.29;
            const double Z=Site==0?10.64:Site==1?7.62:Site==2?6.12:Site==3?6.9:5.48;
            const V H=Fracture(Polar(R,A,Z),Site,Level);
            const V U=Polar(1.,A),W=Polar(1.,A+90.);
            K.Beam(H-U*1.35,H+U*.54,.24,.31,Iron);
            K.Beam(H+U*.54,H+U*.86+W*(I%2?.54:-.52)+Up*1.14,.11,.14,Steel);
            for(int Side : {-1,1})
            {
                V Old=H+U*.52;
                for(int J=1;J<=8;++J)
                {
                    const double F=J*.125;
                    const V P=H+U*(.52+.64*F)+W*(Side*F*.88+FMath::Sin(5.*F)*.23)
                        -Up*(F*(1.71+Side*.45)+FMath::Sin(F*2.9)*.74);
                    K.Beam(Old,P,.076,.085,Side>0?Black:0xA45B35);
                    Old=P;
                }
            }
        }
        if(!Site || Site==2 || Site==4)
        {
            // Peeled, bent roof skins over the opening around the ignition source.
            const double Z=Site==0?10.65:Site==2?4.78:5.83;
            for(int J=0;J<6;++J)
            {
                const double A=60.*J;
                const V P=Fracture(Polar(2.07,A,Z),Site,0);
                const V E=P+Polar(1.24,A,1.44+.56*(J%3)),F=E+Polar(1.38,A+17.,-.36);
                K.Beam(P-Up*.46,E,1.18,.19,J%2?0x67554E:Steel);
                K.Beam(E,F,.97,.14,J%2?Iron:0xA9876C);
                K.Beam(P-Up*.46,E+Up*.15,.15,.23,Iron);
            }
        }
    }
}

struct FZone
{
    V Centre;
    double R,H,Angle;
    int Count,Storeys;
    explicit FZone(int Site,int Level):
        Centre(Site==5?V::ZeroVector:Plot(Site)),
        R(Site==5?35.93:Site==0?10.06:Site==4?7.29:6.75),
        H(Site==5?4.8+Level*.09:Site==0?14.1+Level*.125:9.8+Level*.125),
        Angle(Site==5?207.:Site?Site*90.+134.:247.5),
        Count(Site==5?64:Site?12:16),
        Storeys(Site==5?2:Site==0?5:4) {}
    V Local(double Az,double Z=0.) const { return Centre+Polar(R,Az,Z); }
    V Foot() const { return Local(Angle,.18); }
};
constexpr uint32 Safety=0xECAF39, ScaffoldSteel=0xACB7C0;

void Scaffold(FKit& K,int Site,int Level)
{
    const FZone D(Site,Level);
    K.Surface=1;
    K.Frame(V::ZeroVector);
    const double Step=360./D.Count;
    for(int I=0;I<D.Count;++I)
    {
        const double A=Step*I,B=A+Step;
        const V L=D.Local(A),R=D.Local(B),U=Polar(1.,A+Step*.5);
        // Keep bridges, the ends of the ring road and wall gates passable.
        const int Quarter=D.Count/4;
        const int Span=Site>0 && Site<5 ? D.Count : Quarter;
        const int Dock=Site==5 ? Quarter/2 : Site*Quarter;
        const int Bay=(I+D.Count-Dock)%Span;
        const bool Gap=Bay==0 || Bay==Span-1;
        const double Clearance=Site==5?3.44:5.68;
        const double Bottom=Gap?Clearance:.16;
        const double PostBase=Bay==0?Clearance:.16;
        K.Beam(L+Up*PostBase,L+Up*(D.H+.91),.125,.125,ScaffoldSteel);
        K.Box(L+Up*PostBase,V(.42,.42,.18),Iron);
        if(Bay!=0) K.Beam(L-U*.46+Up*.19,L+Up*2.06,.104,.121,Safety);
        if(Gap) K.Beam(L+Up*Clearance,R+Up*Clearance,.17,.23,Safety);
        for(int J=1;J<=D.Storeys;++J)
        {
            const double Z=D.H*J/D.Storeys;
            if(Z<=Bottom) continue;
            const V M=L+Up*Z,N=R+Up*Z;
            K.Beam(M,N,.83,.116,Steel);
            K.Beam(M+Up*.87,N+Up*.87,.086,.092,Safety);
            K.Beam(M+U*.36-Up*.14,N+U*.36-Up*.14,.12,.19,J%2?Dark:Safety);
            const double Delta=FMath::Min(Z-Bottom,Z/J);
            K.Beam(M-Up*Delta,N,.087,.113,ScaffoldSteel);
            if((I+J)%2==0) K.Beam(N-Up*Delta,M,.091,.069,Iron);
            if(J==D.Storeys && I%2==0)
            {
                K.Box(M+Up*1.05,V(.19,.21,.33),Dark);
                K.Box(M+Up*1.27,V(.19,.21,.131),Amber);
            }
        }
    }
    // Climbing crane. Ladder cage, diagonal chords, machine deck and cab.
    K.Frame(D.Foot(),D.Angle+180.);
    const double Top=D.H+3.04;
    K.Box(Up*.29,V(1.73,1.79,.65),Dark);
    for(int I=0;I<4;++I)
    {
        const V P=Polar(.82,45.+90.*I),Q=Polar(.82,135.+90.*I);
        K.Beam(P,P+Up*Top,.17,.17,Safety);
        for(int J=0;J<10;++J)
        {
            const V M=Up*(Top*J/10.),N=Up*(Top*(J+1)/10.);
            K.Beam(P+M,Q+M,.102,.107,Iron);
            K.Beam(P+(J%2?M:N),Q+(J%2?N:M),.128,.128,Safety);
        }
    }
    K.Box(Up*Top,V(2.55,2.73,.38),Dark);
    K.Drum(Up*(Top+.19),1.,.92,.309,Steel);
    // Opposite the crane a crawler supplies the maintenance deck.
    const double Az=Site==5?287.:D.Angle+(Site?92.:-90.);
    K.Frame(D.Local(Az,.16),Az+90.);
    for(int Side:{-1,1})
    {
        K.Box(V(0,.57*Side,.36),V(3.92,.36,.698),Black);
        for(int I=0;I<11;++I)
        {
            K.Box(V(-1.8+I*.36,.57*Side,.71),V(.25,.448,.081),Steel);
            K.Box(V(-1.8+I*.36,.761*Side,.4),V(.183,.08,.374),Iron);
        }
    }
    K.Box(V(0,0,.81),V(3.57,1.41,.48),Safety);
    K.Box(V(-1.22,0,1.34),V(1.34,1.37,.79),Iron);
    for(int J=0;J<4;++J) K.Box(V(-1.59+J*.25,0,1.76),V(.143,1.31,.1),Steel);
    K.Box(V(-.12,-.32,1.68),V(1.13,.77,1.21),Glass);
    K.Box(V(-.12,-.32,2.33),V(1.31,.91,.16),Safety);
    K.Box(V(-.12,-.32,2.51),V(.21,.17,.22),Amber);
    K.Beam(V(.61,.33,.97),V(1.47,.33,3.98),.342,.414,Safety);
    K.Beam(V(1.47,.33,3.98),V(3.62,.33,2.69),.32,.37,Safety);
    K.Beam(V(1.24,.33,1.09),V(1.62,.33,3.65),.14,.14,Steel);
    K.Beam(V(3.62,.33,2.69),V(3.28,.33,.79),.259,.228,Iron);
    K.Box(V(3.11,.33,.68),V(.91,1.21,.69),Safety);
    K.Frame(V::ZeroVector);
}

void Assemble(FKit& K,int Site,int Level,double Time,double Done)
{
    const FZone D(Site,Level);
    const double Turn=FMath::Sin(Time*.47)*18.;
    K.Frame(D.Foot()+Up*(D.H+3.54),D.Angle+180.+Turn);
    const double Radius=Site==5?3.25:Site?4.55:6.2;
    K.Box(Up*.48,V(2.89,2.17,.92),Safety);
    K.Box(V(.83,-.68,1.65),V(1.23,.99,1.37),Glass);
    K.Box(V(.84,-.68,2.36),V(1.42,1.12,.13),Safety);
    K.Box(V(-2.39,0,.46),V(1.57,1.7,1.73),Iron);
    for(int I=0;I<4;++I) K.Box(V(-2.89+I*.34,0,.59),V(.15,1.79,1.63),Steel);
    const V Cap(-.31,0,3.97),Tip(Radius,0,1.32);
    K.Beam(V(-2.95,0,1.32),Tip,.87,.41,Safety);
    K.Beam(V(-2.87,0,1.52),Cap,.17,.17,Steel);
    K.Beam(V(0,0,1.44),Cap,.3,.38,Safety);
    K.Beam(Cap,Tip,.078,.099,Iron);
    K.Box(Cap,V(.22,.24,.29),Amber);
    for(int J=0;J<7;++J)
    {
        const double X=J*Radius/7.,Y=X+Radius/7.;
        K.Beam(V(X,0,1.9),V(Y,0,1.9),.164,.106,Safety);
        K.Beam(V(X,0,J%2?1.9:1.41),V(Y,0,J%2?1.41:1.9),.133,.108,Dark);
    }
    const double Hoist=Convoy::Smooth(.5+.5*FMath::Sin(Time*1.21));
    const double X=Radius*(.48+.38*Hoist);
    const V Hook(X,0,-.45-(1.-Hoist)*(1.55+1.49*(1.-Done)));
    K.Box(V(X,0,1.12),V(.61,1.04,.44),Iron);
    for(int Side:{-1,1})
    {
        const V P=Hook+V(0,.14*Side,0);
        K.Beam(P,V(X,.14*Side,1.17),.057,.057,Black);
        K.Beam(P,Hook+V(0,1.03*Side,-.83),.071,.071,ScaffoldSteel);
        K.Box(Hook+V(0,1.01*Side,-.93),V(1.14,.13,.55),Safety);
    }
    K.Box(Hook,V(.42,.41,.38),Safety);
    K.Box(Hook-Up*.96,V(1.1,2.81,.36),Steel);
    // Welding crews stand on the chords, not on the circumscribed circle.
    for(int I=0;I<4;++I)
    {
        const double Step=360./D.Count;
        const int Bay=(Site==5 ? 34+I*3 : Site*D.Count/4+D.Count/4+I*2)%D.Count;
        const double Yaw=Bay*Step+Step*.5;
        const double Z=(D.Storeys-I%2)*D.H/D.Storeys;
        const V At=D.Centre+Polar(D.R*FMath::Cos(Step*Tau/720.),Yaw,Z+.05);
        K.Frame(At,Yaw+180.);
        const double Swing=.11*FMath::Sin(Time*2.+I*2.);
        K.Box(V(.13,0,1.14),V(.34,.45,.57),Safety);
        K.Box(V(.13,0,1.22),V(.36,.46,.089),Bone);
        K.Box(V(.28,0,1.535),V(.359,.338,.37),Dark);
        K.Box(V(.456,0,1.55),V(.069,.275,.17),Glass);
        K.Drum(V(.264,0,1.688),.24,.194,.115,Bone,7);
        const V Hand(.617,Swing,.89+Swing);
        for(int Side:{-1,1})
        {
            K.Beam(V(.11,.12*Side,.919),V(.104*Side,.145*Side,.12),.179,.197,Dark);
            K.Box(V(.04+.104*Side,.145*Side,.085),V(.32,.147,.165),Black);
            const V Elbow(.26,.26*Side,1.054);
            K.Beam(V(.08,.209*Side,1.34),Elbow,.16,.17,Safety);
            K.Beam(Elbow,Hand+V(0,.052*Side,0),.16,.14,Steel);
        }
        K.Box(Hand,V(.21,.16,.16),Iron);
        const double Arc=.03+.165*FMath::Square(FrontierJet::Pulse(Time*14.,74+I));
        K.Box(Hand+V(.117,0,0),V(Arc,Arc,Arc),Cyan);
        for(int N=0;N<4;++N)
        {
            double T=FMath::Fmod(Time*2.13+I*.47+N*.25,1.);
            const V P=Hand+V(.118-.25*T,(N-1.42)*.36*T,.46*T-1.78*T*T);
            K.Beam(P,P+V(.02,-.023*N,.12),.036,.036,Amber);
        }
    }
}
} // namespace Recovery

void SiteMesh(FKit& K,int Site,int Level)
{
    K.Blackout=Level==0;
    SiteShell(K,Site,Level);
    if(Level<2) Recovery::Wreck(K,Site,Level);
    K.Blackout=false;
}
