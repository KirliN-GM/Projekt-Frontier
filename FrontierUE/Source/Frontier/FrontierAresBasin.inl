// The outer cut exposes beds of sandstone. Inside the retaining wall, the
// service deck, transfer tubes and traffic lanes all share the same metre grid.
// This entire set is baked once. No material instances per rock or panel.
namespace AresYard
{
constexpr uint32 Slate=0x42413F, Soot=0x282728, Copper=0x965A37, Seal=0x191B1D,
    Zinc=0x97918A, Porcelain=0xC4B9A5, Pavement=0x5D574F, Ochre=0xC78B48,
    Dust=0xB28A69, Cell=0x283948;

void Plate(FKit& K,V P,double U,double W,uint32 Paint,double Yaw=0.)
{
    const V A=Polar(.5*U,Yaw),B=Polar(.5*W,Yaw+90.);
    K.Quad(P-A-B,P+A-B,P+A+B,P-A+B,Paint);
}

// Ground and talus share vertices. Tag them for continuous world UVs before
// the colony light pass so wind ripples carry across changes of slope.
int RockSample(FKit::FStream& L,V Position,uint32 Pigment,double Tone)
{
    const uint32 C=Value(Pigment,Tone);
    FColor Paint=FLinearColor::FromSRGBColor(FColor(uint8(C>>16),uint8(C>>8),uint8(C))).ToFColor(false);
    Paint.A=8;
    L.Ink.Add(Paint);
    L.N.Add(V::ZeroVector);
    return L.P.Add(Position*100.);
}

void RockFacet(FKit::FStream& L,int A,int B,int C)
{
    const V Normal=V::CrossProduct(L.P[B]-L.P[A],L.P[C]-L.P[A]).GetSafeNormal();
    L.N[A]+=Normal;
    L.N[B]+=Normal;
    L.N[C]+=Normal;
    L.Indices.Append({A,C,B});
}

// Shattered talus aligned to local bedding. Every fragment has an offset
// crest, dipping cap and individual fracture planes, partly buried in sand.
void Outcrop(FKit::FStream& L,FRandomStream& Random,V Centre,double R,double Aspect,double H,double Twist)
{
    constexpr int N=11;
    const V Fold=Polar(1.,Twist),Cross=Polar(Aspect,Twist+90.);
    const V Slip=Fold*Random.FRandRange(-.49f,.56f)*R;
    const double Lean=Random.FRandRange(-.46f,.46f);
    const double Tilt=Random.FRandRange(-.38f,.34f);
    const double Tone=Random.FRandRange(.76f,1.08f);
    const int First=L.P.Num();
    double Reach[N],Pitch[N];
    V Delta[N];
    for(int I=0;I<N;++I)
    {
        const V Ray=Polar(Random.FRandRange(.67f,1.19f),360.*I/N+Random.FRandRange(-10.f,10.f));
        Reach[I]=Random.FRandRange(-.16f,.18f);
        Pitch[I]=Lean*Ray.X+Tilt*Ray.Y+Random.FRandRange(-.17f,.17f);
        Delta[I]=R*(Ray.X*Fold+Ray.Y*Cross);
    }
    const double Shelf=Random.FRandRange(.43f,.68f);
    const double Size=Random.FRandRange(.54f,.89f);
    struct FRind { double Z,Radius,Tone; };
    const FRind Rings[]={{-.82,1.46,.65},{.16,1.03,.86},{Shelf,.84,.91},{.88,Size,.97},{.96,.6*Size,1.11}};
    for(const FRind& Layer : Rings)
    {
        for(int I=0;I<N;++I)
        {
            const double Width=Layer.Radius+Reach[I]+Random.FRandRange(-.118f,.116f);
            const double Z=Layer.Z<0.?-H-1.6:(Layer.Z+Pitch[I]*Layer.Radius)*H;
            RockSample(L,Centre+Delta[I]*Width+Layer.Z*Slip+Up*Z,0x995133,
                Tone*Layer.Tone*Random.FRandRange(.86f,1.14f));
        }
    }
    const int Tip=RockSample(L,Centre+Slip+Up*H*1.04,0x974D29,Tone);
    for(int I=0;I<N;++I)
    {
        const int J=(I+1)%N;
        for(int Row=First;Row<Tip-N;Row+=N)
        {
            RockFacet(L,Row+I,Row+J,Row+I+N);
            RockFacet(L,Row+I+N,Row+J,Row+J+N);
        }
        RockFacet(L,Tip,Tip-N+I,Tip-N+J);
    }
}

void Geology(FKit& K,FRandomStream& Sand)
{
    K.Frame(V::ZeroVector);
    K.Surface=1;
    auto& L=K.S[1];
    const int First=L.P.Num();
    const int Centre=RockSample(L,V(0.,0.,-.064),0x823B21,1.);
    const int StartIndex=L.Indices.Num();
    constexpr int Slices=288;
    constexpr double Radius[]={33.5,35.,36.,37.,38.,39.,40.,41.,42.,43.,44.,45.,46.,47.,48.,49.,
        50.,51.,52.,53.5,55.,56.5,58.,60.,63.,66.,70.,74.,81.,90.,104.,125.,155.,195.,320.,520.};
    constexpr int Bands=UE_ARRAY_COUNT(Radius);
    L.P.Reserve(L.P.Num()+20500); L.Ink.Reserve(L.P.Max()); L.N.Reserve(L.P.Max());
    for(int I=0;I<Slices;++I)
    {
        const double A=360.*I/Slices;
        for(double R : Radius)
        {
            // The ring grid is jittered in both directions. The haul-road
            // cuts and solar terraces remain graded and clear of the slopes.
            const V P=Polar(R+Sand.FRandRange(-.32f,.32f),A+Sand.FRandRange(-.29f,.29f));
            const FVector2D Q(P.X,P.Y);
            const double Fold=FMath::PerlinNoise2D(Q*.036);
            const double Face=FMath::PerlinNoise2D(Q*.099);
            const double Grain=FMath::PerlinNoise2D(Q*.274);
            const double Chip=Sand.FRandRange(-1.f,1.f);
            const double Wash=FMath::Min(FMath::Abs(P.X-P.Y),FMath::Abs(P.X+P.Y))*.7071;
            const double Yard=FMath::Min(FMath::Abs(P.X),FMath::Abs(P.Y));
            const double Verge=FMath::SmoothStep(4.4,10.3,Wash);
            const double Ramp=FMath::SmoothStep(64.,72.,R);
            const double Cut=FMath::Lerp(Verge,1.,Ramp);
            const double Clearing=FMath::Max(FMath::SmoothStep(6.7,9.,Yard),FMath::SmoothStep(45.8,48.,R));
            const double Shoulder=Clearing*FMath::SmoothStep(37.1,45.,R);
            const double Scarp=R+6.6*Fold+1.6*Face+.72*Grain;
            const double Ridge=FMath::SmoothStep(43.,60.,Scarp);
            const double Peak=FMath::Max(2.,9.2+8.1*Fold+5.73*Face+1.33*Grain+.63*Chip);
            const double Dunes=FMath::Max(0.,.39+.34*Face+.62*Grain+.16*Chip);
            const double Far=FMath::SmoothStep(74.,141.,R);
            const double Portal=FMath::SmoothStep(64.5,67.,R)*(1.-FMath::SmoothStep(69.,74.,R))*
                (1.-FMath::SmoothStep(4.,12.,Wash));
            double Z=FMath::Max(Shoulder*Cut*(Dunes+Ridge*Peak)+Far*(R*.056+7.*Fold),
                Portal*(7.88+1.23*Face+.51*Chip));
            if(R>=37. && R<57.)
            {
                for(double Well : {28.,111.,157.,251.,296.})
                {
                    if(FMath::Abs(A-Well)>10.) continue;
                    const double Ditch=FMath::Abs(FMath::Sin((A-Well)*Tau/360.)*R);
                    const double Bed=FMath::Max(0.,FMath::Min(7.,R-39.1)*.17+FMath::Max(0.,R-46.1)*.52);
                    const double Cutback=(1.-FMath::SmoothStep(1.95,4.1,Ditch))*(1.-FMath::SmoothStep(54.5,57.,R));
                    Z=FMath::Lerp(Z,FMath::Min(Z,Bed),Cutback);
                }
            }
            const double Shade=1.+.21*Fold+.164*Face+.18*Grain+.114*Chip;
            const double Slope=FMath::Clamp(Ridge*Cut+.58*Shoulder*Dunes*Verge,0.,1.);
            const double Tracks=1.-.094*(1.-Verge);
            RockSample(L,P+Up*(Z-.064),0xA4542B,Shade*Tracks*(1.-.214*Slope));
        }
    }
    for(int I=0;I<Slices;++I)
    {
        const int B=Centre+1+I*Bands,C=Centre+1+((I+1)%Slices)*Bands;
        RockFacet(L,Centre,B,C);
        for(int J=0;J<Bands-1;++J)
        {
            const int M=B+J,N=C+J;
            if(FMath::Abs(L.P[M].Z-L.P[N+1].Z)<FMath::Abs(L.P[M+1].Z-L.P[N].Z))
            {
                RockFacet(L,M,M+1,N+1);
                RockFacet(L,M,N+1,N);
            }
            else
            {
                RockFacet(L,M,M+1,N);
                RockFacet(L,M+1,N+1,N);
            }
        }
    }
    // Leave room both for the four truck exits and the secondary yards.
    for(int I=0;I<47;++I)
    {
        const double A=Sand.FRandRange(0.f,360.f);
        if(FMath::Abs(FMath::Fmod(A,90.)-45.)<10.) continue;
        const double D=Sand.FRandRange(47.6f,55.8f);
        const double M=Sand.FRandRange(.6f,1.31f);
        const double Strike=A+Sand.FRandRange(55.f,120.f);
        for(int J=0;J<3;++J)
        {
            const double R=M*(2.94-J*.94);
            const double Angle=A+J*2.7;
            const double Distance=D-J*1.98;
            if(FMath::Abs(FMath::Fmod(Angle,90.)-45.)<8. ||
                (Distance<47. && FMath::Abs(FMath::Fmod(Angle+45.,90.)-45.)<9.)) continue;
            int Adjacent=0;
            while(Adjacent<Bands-1 && Radius[Adjacent+1]<Distance) ++Adjacent;
            const int Column=FMath::FloorToInt(Angle*Slices/360.);
            double Z=100.;
            for(int Col=Column;Col<=Column+1;++Col)
            {
                const int Index=Centre+1+Col%Slices*Bands+Adjacent;
                Z=FMath::Min3(Z,L.P[Index].Z*.01,L.P[Index+1].Z*.01);
            }
            Outcrop(L,Sand,Polar(Distance,Angle,Z),R,Sand.FRandRange(.52f,.86f),
                R*Sand.FRandRange(.47f,1.12f),Strike);
        }
    }
    for(int I=First;I<L.N.Num();++I) L.N[I]=L.N[I].GetSafeNormal();
    // On steep slopes project from the dominant side. Only split steep
    // triangles so smooth dunes and flats retain their compact shared mesh.
    const int Sides=L.Indices.Num();
    for(int I=StartIndex;I<Sides;I+=3)
    {
        const int A=L.Indices[I],B=L.Indices[I+1],C=L.Indices[I+2];
        const V N=V::CrossProduct(L.P[C]-L.P[A],L.P[B]-L.P[A]).GetSafeNormal();
        if(FMath::Abs(N.Z)>.711) continue;
        const uint8 Plane=FMath::Abs(N.X)>FMath::Abs(N.Y)?10:9;
        for(int Corner=I;Corner<I+3;++Corner)
        {
            const int Source=L.Indices[Corner];
            const V P=L.P[Source],Smooth=(L.N[Source]+N*.31).GetSafeNormal();
            FColor Paint=L.Ink[Source];
            Paint.A=Plane;
            L.Indices[Corner]=L.P.Add(P);
            L.N.Add(Smooth);
            L.Ink.Add(Paint);
        }
    }
    // Sample the actual triangles, including changes in their diagonals. A
    // nearby vertex alone can be over a metre above the surface on a scarp.
    auto Sprinkle=[&](double A,double D)
    {
        const int Col=FMath::FloorToInt(A*Slices/360.);
        const int Row=FMath::FloorToInt(D)-34;
        const V X=Polar(D,A,0.)*100.;
        for(int I=Col-1;I<=Col+1;++I)
        {
            const int Column=(I+Slices)%Slices;
            const int Start=StartIndex+3*(Column*(2*Bands-1)+1+2*(Row-1));
            for(int J=Start;J<Start+18;J+=3)
            {
                const V P=L.P[L.Indices[J]],U=L.P[L.Indices[J+1]]-P,W=L.P[L.Indices[J+2]]-P;
                const V Delta=X-P;
                const double Cross=U.X*W.Y-U.Y*W.X;
                if(FMath::Abs(Cross)<.01) continue;
                const double B=(Delta.X*W.Y-Delta.Y*W.X)/Cross;
                const double C=(U.X*Delta.Y-U.Y*Delta.X)/Cross;
                if(B>=0. && C>=0. && B+C<=1.) return (P+B*U+C*W)*.01;
            }
        }
        return X*.01-Up*.064;
    };
    const int Scree=L.P.Num();
    for(int I=0;I<1760;++I)
    {
        const double A=Sand.FRandRange(0.f,360.f),D=Sand.FRandRange(37.f,49.6f);
        const double Bearing=FMath::Fmod(A,90.);
        if(FMath::Abs(Bearing-45.)<5.||Bearing<10.||Bearing>80.) continue;
        const V Ground=Sprinkle(A,D);
        const double U=Sand.FRand(),R=.107+.81*U*U*U;
        K.Frame(Ground-Up*(.12*R+.021),A*13.);
        const V B(-R,.22*R,0.),C(-.46*R,-.62*R,0.),E(.86*R,-.38*R,0.),F(.67*R,.61*R,0.),
            Edge(.36*R,.11*R,R*Sand.FRandRange(.33f,1.14f)),H(-.61*R,.11*R,.48*R);
        const double Light=Sand.FRandRange(.62f,1.11f);
        K.Tri(B,C,H,Value(0x753F28,Light));
        K.Quad(C,E,Edge,H,Value(0x904E31,Light));
        K.Tri(E,F,Edge,Value(0x8C472D,Light));
        K.Quad(F,B,H,Edge,Value(0x9C552E,Light));
    }
    for(int I=Scree;I<L.Ink.Num();++I) L.Ink[I].A=8;
}

// The four haul roads enter the high ground through a series of nested
// chamfered tunnel liners. The last three rings go under the terrain.
void Tunnel(FKit& K,int District)
{
    const V Forward(1.,0.,0.);
    auto Rib=[&](double X,double Length,double Inner,double Outer,uint32 Paint)
    {
        auto Arc=[](double W,int I)
        {
            const V P[]={V(0.,-2.95-W,-.67),V(0.,-2.95-W,3.83+.42*W),
                V(0.,-1.94-.42*W,4.84+W),V(0.,1.94+.42*W,4.84+W),
                V(0.,2.95+W,3.83+.42*W),V(0.,2.95+W,-.67)};
            return P[I];
        };
        for(int I=0;I<5;++I)
        {
            const V A=Forward*X+Arc(Inner,I),B=Forward*X+Arc(Inner,I+1);
            const V C=Forward*X+Arc(Outer,I),D=Forward*X+Arc(Outer,I+1);
            const V Offset=Forward*Length;
            K.Quad(A,C,D,B,Paint);
            K.Quad(C,C+Offset,D+Offset,D,Paint);
            K.Quad(A,B,B+Offset,A+Offset,Value(Paint,.56));
            K.Quad(A+Offset,B+Offset,D+Offset,C+Offset,Value(Paint,.72));
        }
    };
    K.Box(V(61.82,0.,2.39),V(.26,6.25,4.96),0x060609);
    for(int I=0;I<5;++I)
    {
        const double X=59.03+.608*I;
        Plate(K,V(X,0.,-.003),.618,5.83,Value(0x39211A,1.-.184*I));
        if(I==0 || I==3)
            for(int Side : {-1,1})
                K.Box(V(X,Side*2.39,.041),V(.21,.115,.08),Amber);
    }
    Rib(57.51,9.89,.02,.71,Slate);
    Rib(57.13,.77,-.064,.92,0x92745E);
    Rib(57.,.37,.139,.31,Soot);
    for(int I=0;I<5;++I)
    {
        const double X=58.+I*1.52;
        Rib(X,.234,-.048,.91,I==0 || I==3?Iron:Pavement);
        K.Box(V(X,0.,4.77),V(.164,2.1,.139),I==0?Amber:Soot);
        for(int Side : {-1,1})
        {
            const V L(X,Side*2.85,1.1);
            K.Box(L,V(.18,.13,1.72),Iron);
            K.Box(L+Up*.75,V(.142,.181,.22),Amber);
        }
    }
    K.Box(V(57.13,0.,5.42),V(.56,3.17,.77),Soot);
    for(int J=0;J<=District;++J)
        K.Box(V(56.82,.375*(J-District*.5),5.41),V(.11,.21,.446),Ochre,-15.);
    for(int Side : {-1,1})
    {
        const V P(57.34,3.41*Side,0.);
        K.Beam(P-V(1.63,0.,.42),P+Up*4.18,.85,.77,Iron);
        K.Box(P+V(-.88,0.,.468),V(2.42,1.141,1.02),Slate);
        K.Box(P+V(-.58,0.,3.91),V(.63,.86,.27),Soot);
        K.Box(P+V(-.89,0.,3.91),V(.07,.62,.173),Amber);
        for(int I=0;I<5;++I)
        {
            const double X=54.4-I*1.74;
            K.Box(V(X,Side*3.47,.31),V(1.69,.61,.774),I==0?Copper:Pavement);
            K.Box(V(X,Side*3.47,.69),V(1.72,.44,.139),Zinc);
        }
    }
}

void Access(FKit& K,FRandomStream& Sand)
{
    for(int I=0;I<4;++I)
    {
        K.Frame(V::ZeroVector,45.+90.*I);
        Tunnel(K,I);
        const int Ground=K.S[1].Ink.Num();
        // A worn route into the canyon, with paired wheel scars in the dust.
        Plate(K,V(49.,0.,-.039),34.,5.42,0x8D4124);
        for(int Side : {-1,1})
        {
            for(int J=0;J<46;++J)
            {
                const double X=35.+J*.655;
                const double Bend=Side*1.02+.24*FMath::Sin(X*.366)+.07*FMath::Sin(X*.91);
                Plate(K,V(X,Bend,-.02),.67,Sand.FRandRange(.41f,.59f),Value(0x6A301A,Sand.FRandRange(.9f,1.15f)));
                Plate(K,V(X,Bend+.27*Side,-.012),.64,.073,0xAB512C);
                if(J%4==0) Plate(K,V(X,2.58*Side,-.02),1.26,.68,0x9C4724,Side*7.);
            }
        }
        for(int J=Ground;J<K.S[1].Ink.Num();++J) K.S[1].Ink[J].A=8;
        for(int Side : {-1,1})
        {
            for(int J=0;J<4;++J)
            {
                const V P(37.+J*5.2,3.08*Side,-.08);
                K.Box(P+Up*.44,V(.16,.18,1.07),Slate);
                K.Box(P+Up*.83,V(.18,.20,.21),Ochre);
                K.Box(P+Up*1.,V(.175,.19,.09),Amber);
            }
        }
        Plate(K,V(28.6,0.,.022),18.6,5.46,Seal);
        for(int J=0;J<13;++J)
        {
            const double X=20.04+J*1.43;
            Plate(K,V(X,0.,.032),1.38,4.38,Value(Pavement,Sand.FRandRange(.94f,1.11f)));
            for(int Side : {-1,1})
            {
                Plate(K,V(X,Side*2.38,.038),1.38,.42,Slate);
                Plate(K,V(X,Side*1.92,.049),1.44,.073,Ochre);
                if(J%2==0) Plate(K,V(X,Side*2.38,.049),.64,.16,Zinc);
            }
            if(J>1 && J%2==1) Plate(K,V(X,0.,.05),1.18,.074,Porcelain);
        }
        for(int J=0;J<7;++J) Plate(K,V(31.3,(J-3)*.51,.059),.88,.21,Porcelain,35.);
    }
}

// Weathered expansion slabs, wheel polishing, utility channels and full-length
// gaps between each pair of maintenance panels. Walking rings top out at 13 cm.
void Apron(FKit& K,FRandomStream& Sand)
{
    K.Surface=1;
    K.Frame(V::ZeroVector);
    K.Band(V(0,0,-.02),9.98,33.6,Seal,128);
    for(int I=0;I<128;++I)
    {
        const double A=I*360./128.;
        K.Band(V::ZeroVector,19.1,33.57,Pavement,1,A,2.805);
        for(int J=0;J<4;++J)
        {
            const double R=19.43+J*3.47;
            const uint32 C=Value(J==0||J==3?0x736962:0x866E59,Sand.FRandRange(.84f,1.13f));
            K.Band(Up*.012,R,R+3.4,C,1,A,2.76);
        }
        if(I%4!=3) K.Band(Up*.018,32.28,32.5,Zinc,1,A,2.67);
    }
    Access(K,Sand);
    K.Frame(V::ZeroVector);
    K.Band(Up*.074,10.0,19.44,Seal,144);
    for(int I=0;I<144;++I)
    {
        const double A=I*2.5;
        K.Band(Up*.085,12.05,17.92,Value(0x494848,Sand.FRandRange(.92f,1.056f)),1,A,2.487);
        for(double R : {12.79,14.61,15.49,17.11})
            K.Band(Up*.093,R-.23,R+.23,Value(0x403E3C,Sand.FRandRange(.90f,1.02f)),1,A,2.487);
        K.Band(Up*.116,10.28,12.,Value(0x7D7770,Sand.FRandRange(.86f,1.16f)),1,A,2.394);
        K.Band(Up*.116,17.96,19.41,Value(0x897E72,Sand.FRandRange(.81f,1.11f)),1,A,2.4);
        K.Band(Up*.124,10.29,10.42,Soot,1,A,2.47);
        K.Band(Up*.124,11.86,11.97,Zinc,1,A,2.47);
        K.Band(Up*.124,17.99,18.16,Slate,1,A,2.47);
        K.Band(Up*.124,19.21,19.37,Zinc,1,A,2.47);
        if(I%2==0) K.Band(Up*.104,14.95,15.05,Dust,1,A,2.08);
        if(I%18==0 || I%18==17 || I%18==1 || I%18==16) continue;
        K.Band(Up*.098,12.19,12.29,Ochre,1,A,2.48);
        K.Band(Up*.098,17.65,17.75,Ochre,1,A,2.48);
        if(I%4==1)
        {
            K.Band(Up*.125,18.26,19.03,Seal,1,A,2.1);
            for(int S=0;S<5;++S) K.Band(Up*.131,18.27,19.02,Iron,1,A+.43*S,.17);
        }
    }
    for(int I=0;I<8;++I)
    {
        K.Frame(V::ZeroVector,I*45.);
        for(int J=0;J<9;++J)
            Plate(K,V(12.74+.565*J,2.31,.102),.26,.86,Value(Porcelain,Sand.FRandRange(.72f,.88f)));
        Plate(K,V(13.68,3.24,.104),2.16,.144,Zinc);
        Plate(K,V(16.05,-3.24,.104),1.97,.144,Zinc);
        const V Nose(15.95,-5.7,.11);
        K.Tri(Nose+V(.34,.07,0),Nose+V(-.33,.07,0),Nose+V(-.23,-.68,0),Dust);
        K.Frame(Polar(19.72,I*45.+16.3),I*45.+16.3);
        K.Box(V(0,0,.24),V(.42,.61,.48),Slate);
        K.Drum(Up*.46,.116,.08,2.85,Iron,6);
        K.Beam(Up*3.31,V(-.84,0,3.56),.11,.16,Zinc);
        K.Box(V(-.91,0,3.53),V(.76,.38,.16),Slate);
        K.Box(V(-.94,0,3.44),V(.64,.26,.055),Amber);
    }
    K.Frame(V::ZeroVector);
}

// Eight last-mile loading spurs. They fork beyond the footpath and end
// between a dock and its neighbouring solar or coolant plant.
void ServiceStreets(FKit& K)
{
    for(int Q=0;Q<4;++Q)
    {
        K.Frame(V::ZeroVector,90.*Q);
        for(int Side:{-1,1})
        {
            const double Y=Side*7.42;
            Plate(K,V(21.54,Y,.029),7.4,2.77,Seal);
            for(int J=0;J<6;++J)
            {
                const double X=18.55+J*1.196;
                Plate(K,V(X,Y,.043),1.171,2.52,J%2?0x56514C:0x514D48);
                for(int Edge:{-1,1})
                {
                    Plate(K,V(X,Y+.72*Edge,.052),1.183,.246,0x423D39);
                    Plate(K,V(X,Y+1.163*Edge,.059),1.176,.068,Ochre);
                }
                if(J<4) Plate(K,V(X,Y,.057),.62,.079,Zinc);
            }
            Plate(K,V(24.93,Y,.059),.17,2.51,Porcelain);
            for(int J=-2;J<=2;++J)
                Plate(K,V(24.38,Y+.425*J,.058),.56,.159,Ochre,25.*Side);
            for(int J=0;J<4;++J)
                Plate(K,V(17.37+.166*J,Y+Side*(.19-.383*J),.134),1.51,.151,Zinc,23.*Side);
            const V P(25.47,Y,.027);
            K.Box(P+Up*.182,V(.35,2.053,.36),Soot);
            for(int J=-2;J<=2;++J)
                K.Box(P+V(-.014,.39*J,.28),V(.37,.218,.153),J%2?Ochre:Porcelain);
        }
    }
    K.Frame(V::ZeroVector);
}

// Airlocked transfer tubes on the four radial axes. All fixed structure is
// above 3 m over the roads, below 4.9 m on the courier flight path.
void Transfer(FKit& K,double A,int Dock)
{
    K.Frame(V::ZeroVector,A);
    const V Rim[]={V(0.,-.975,3.10),V(0.,.975,3.10),V(0.,1.325,3.45),V(0.,1.325,4.40),
        V(0.,.975,4.75),V(0.,-.975,4.75),V(0.,-1.325,4.40),V(0.,-1.325,3.45)};
    const V Axis(1.,0.,0.);
    const uint32 District[]={Copper,0x936335,0x406462,0x815042};
    auto Shell=[&](double X,double Length,double Scale,uint32 Tint,bool Cap)
    {
        const V C(X,0.,3.925),D=C+Axis*Length;
        for(int I=0;I<8;++I)
        {
            const V L=(Rim[I]-Up*3.925)*Scale,R=(Rim[(I+1)%8]-Up*3.925)*Scale;
            const uint32 Paint=I==0?Soot:I==2||I==6?Value(Tint,.77):Tint;
            K.Quad(C+L,C+R,D+R,D+L,Paint);
            if(Cap)
            {
                K.Tri(C,C+R,C+L,Paint);
                K.Tri(D,D+L,D+R,Paint);
            }
        }
    };
    Shell(7.7,12.58,.99,Seal,true);
    for(int I=0;I<10;++I)
    {
        const double X=8.+I*1.2;
        const bool Collar=I==0 || I==9;
        Shell(X,1.165,1.,Collar?District[Dock]:I%4==1?0xA69C86:Porcelain,false);
        Shell(X,.084,1.046,I%3?Slate:Zinc,true);
        Plate(K,V(X+.64,0.,4.763),.97,.94,I%3==0?Slate:Zinc);
        if(I%3==0) for(int S=0;S<5;++S) Plate(K,V(X+.25+.195*S,0.,4.775),.09,.84,Seal);
        if(I%3==2)
            for(int Side : {-1,1})
            {
                K.Box(V(X+.63,Side*1.332,4.05),V(.92,.04,.48),Seal);
                K.Box(V(X+.64,Side*1.357,4.07),V(.81,.021,.27),Glass);
                K.Box(V(X+.64,Side*1.366,4.18),V(.76,.022,.042),I==5?Amber:Zinc);
            }
    }
    for(int Side : {-1,1})
    {
        // Paired hydraulic returns and insulated trunk lines.
        K.Beam(V(8.,Side*1.48,3.57),V(19.77,Side*1.48,3.57),.22,.21,Soot);
        K.Beam(V(8.,Side*1.51,3.64),V(19.77,Side*1.51,3.64),.134,.14,Copper);
        K.Beam(V(8.,Side*.764,4.81),V(19.77,Side*.764,4.81),.113,.13,Slate);
        for(int I=0;I<5;++I)
            K.Box(V(9.24+I*2.4,Side*1.454,3.58),V(.11,.38,.32),Zinc);
        for(double X : {9.94,19.65})
        {
            const V P(X,Side*1.04,0.);
            K.Box(P+Up*.225,V(.72,.89,.45),Slate);
            K.Beam(P+Up*.38,P+Up*3.4,.39,.42,Iron);
            K.Box(P+Up*2.91,V(.54,.42,.18),Copper);
        }
    }
}

// Shuttle contact surface is at .4 m. Paint is flush, and all protruding
// runway lights are outside the ramp and engine envelope.
void Landing(FKit& K,FRandomStream& Sand)
{
    K.Frame(Polar(26.,-45.),45.);
    K.Drum(V::ZeroVector,6.52,6.23,.331,Seal,48);
    K.Drum(Up*.33,5.86,5.84,.041,Soot,48);
    K.Drum(Up*.37,2.1,2.1,.018,Slate,24);
    for(int J=0;J<24;++J)
    {
        const double A=J*15.;
        K.Band(Up*.35,5.86,6.21,Zinc,2,A,14.42);
        K.Band(Up*.386,2.13,4.69,Value(0x5C534C,Sand.FRandRange(.88f,1.11f)),2,A,14.7);
        K.Band(Up*.389,4.73,5.23,Value(0x897563,Sand.FRandRange(.82f,1.08f)),2,A,14.3);
        K.Band(Up*.389,5.23,5.64,Slate,2,A,14.7);
        if(J%2==0) K.Band(Up*.396,5.,5.42,Ochre,2,A,10.36);
        if(J%3==0)
        {
            K.Box(Polar(6.11,A,.39),V(.34,.81,.19),Seal,A);
            K.Box(Polar(6.11,A,.5),V(.22,.62,.064),Amber,A);
        }
        K.Box(Polar(6.25,A+7.5,.18),V(.54,.28,.36),Slate,A+7.5);
    }
    K.Band(Up*.397,4.31,4.46,Porcelain,72);
    K.Band(Up*.398,2.06,2.15,Seal,48);
    Plate(K,Up*.402,.44,2.34,Porcelain);
    for(int Side : {-1,1})
    {
        Plate(K,V(0.,Side*1.38,.402),3.88,.43,Porcelain);
        for(int J=0;J<5;++J)
            Plate(K,V((J-2)*.61,Side*3.04,.398),.36,.18,Dust);
        K.Box(V(0.,Side*5.31,.379),V(2.2,.48,.024),Seal);
        for(int S=0;S<12;++S)
            Plate(K,V(.18*S-.99,Side*5.31,.4),.084,.436,Zinc);
    }
    for(int I=0;I<2;++I)
    {
        K.Frame(Polar(26.,-45.),I==0?-45.:135.);
        for(int J=0;J<5;++J)
        {
            const double R=6.02+J*.213,H=.32-J*.064;
            K.Box(V(R,0.,H*.5),V(.235,2.13,H),Iron);
            Plate(K,V(R,0.,H+.01),.15,2.08,Zinc);
        }
    }
}

// Sun-tracking panel leaves, with separate corner frames, blue photovoltaic
// strips, a yoke and individually inclined rows.
void Collector(FKit& K,V P,double Tilt)
{
    const V U(FMath::Cos(Tilt),0.,FMath::Sin(Tilt)),W(0.,1.,0.),Normal(-U.Z,0.,U.X);
    K.Box(P+Up*.21,V(1.31,1.77,.41),Slate);
    K.Box(P+Up*.9,V(.36,.43,1.32),Zinc);
    K.Box(P+Up*1.49,V(.42,4.51,.29),Iron);
    for(int Side : {-1,1})
    {
        K.Beam(P+Up*.59,P+V(0.,Side*1.39,1.53),.124,.137,Steel);
        K.Beam(P+V(0.,Side*1.76,1.46),P+V(.76,Side*1.76,1.93),.13,.14,Dark);
    }
    const V C=P+Up*1.76;
    K.Block(C,U*1.59,W*3.08,Normal*.09,Zinc);
    auto Film=[&](double X,double Y,double Z,double L,double D,uint32 Paint)
    {
        const V Start=C+U*X+W*Y+Normal*Z;
        K.Quad(Start,Start+U*L,Start+U*L+W*D,Start+W*D,Paint);
    };
    Film(-1.54,-3.03,.099,3.08,6.06,Seal);
    for(int I=0;I<4;++I)
    {
        const double Y=-2.975+I*1.49;
        for(int J=0;J<6;++J)
            Film(-1.50+J*.51,Y,.11,.48,1.413,Value(Cell,.92+.058*((I*3+J)%5)));
        Film(-1.52,Y+.681,.124,3.04,.026,Steel);
    }
    for(int I=0;I<3;++I)
        Film(-1.53,-1.534+I*1.49,.129,3.06,.049,Zinc);
    Film(-.025,-3.,.13,.05,6.,Zinc);
}

// Equipment park with insulated pressure vessels and a low compressor house.
void Tank(FKit& K,V P,double H,double R,uint32 Jacket)
{
    K.Drum(P,R*1.2,R,.38,Slate);
    K.Drum(P+Up*.38,R,R,H-.38,Jacket);
    K.Drum(P+Up*H,R,R*.71,.26,Value(Jacket,1.1));
    K.Drum(P+Up*(H+.26),R*.71,R*.21,.19,Zinc);
    K.Drum(P+Up*(H+.45),R*.21,R*.21,.21,Iron,8);
    for(double Z : {.52,H*.65,H-.11}) K.Drum(P+Up*Z,R*1.042,R*1.042,.115,Iron);
    K.Drum(P+Up*(H*.49),R*1.032,R*1.032,.22,Copper);
    K.Box(P+V(-R,0.,H*.5),V(.135,.119,H),Slate);
    K.Beam(P+V(-R,0.,H),P+Up*(H+.51),.126,.135,Slate);
}

void Station(FKit& K,V P,int Side)
{
    K.Box(P+Up*.156,V(6.16,4.98,.31),Slate);
    for(int J=0;J<3;++J)
    {
        const V D=P+V(1.98*(J-1),Side*1.09,.31);
        Tank(K,D,3.76+.74*((J+Side+1)%3),.82,J==2?0x766B5B:0xAAA294);
        K.Beam(D+V(0.,-Side*.81,1.1),D+V(0.,-Side*1.63,1.1),.213,.21,Iron);
    }
    K.Box(P+V(.03,-Side*.48,1.411),V(5.71,.265,.255),Slate);
    const V L=P+V(-.45,-Side*1.48,.31);
    K.Box(L+Up*1.12,V(4.4,1.74,2.24),Soot);
    K.Box(L+Up*2.25,V(4.54,1.93,.16),Zinc);
    for(int I=0;I<6;++I)
    {
        const V D=L+V(-1.8+I*.714,-Side*.88,.06);
        K.Box(D+Up*.98,V(.66,.079,1.96),I==1?Copper:Iron);
        K.Box(D+Up*1.56,V(.47,.102,.46),Seal);
        if(I%3==0) K.Box(D+V(0.,-Side*.063,1.68),V(.29,.023,.074),Amber);
    }
    for(int J=0;J<3;++J)
    {
        const V D=L+V(-1.42+J*1.42,0.,2.34);
        K.Drum(D,.62,.62,.122,Slate,12);
        K.Drum(D+Up*.124,.52,.52,.04,Seal,12);
        for(int I=0;I<4;++I)
            Plate(K,D+V(0.,(I-1.5)*.212,.17),.81,.077,Steel);
    }
}

// Parallel insulated supply rails feed the district bays without crossing the
// truck lane. The trench sections are interrupted for the four gate openings.
void Utilities(FKit& K)
{
    K.Frame(V::ZeroVector);
    for(int Q=0;Q<4;++Q)
    {
        const double Start=Q*90.-37.;
        K.Band(Up*.062,30.18,31.61,Seal,44,Start,74.);
        K.Band(Up*.066,31.67,31.82,Zinc,44,Start,74.);
        for(int I=0;I<16;++I)
        {
            const double A=Start+I*4.625,B=A+4.625;
            for(int J=0;J<3;++J)
            {
                const double R=30.45+J*.43;
                const V P=Polar(R,A,.263),End=Polar(R,B,.263);
                K.Beam(P,End,.342,.259,J==0?Iron:J==1?Copper:0x9E8C77);
                K.Beam(P+Up*.138,End+Up*.138,.221,.042,J==1?0xB97542:Steel);
            }
            K.Box(Polar(30.89,A,.47),V(1.48,.168,.24),Soot,A);
        }
        for(int Side : {-1,1})
        {
            const double A=90.*Q+Side*37.;
            K.Box(Polar(30.87,A,.52),V(1.87,1.43,1.04),Slate,A);
            K.Box(Polar(30.87,A,1.06),V(1.68,1.23,.12),Zinc,A);
            K.Box(Polar(29.91,A,.72),V(.11,.76,.14),Amber,A);
        }
    }
}

// Cargo deposited just inside the front gate, clear of the two traffic lanes.
// A pair of cantilevers share one travelling hoist above the loading bed.
void Freight(FKit& K)
{
    const V Carriage(-.82,0.,4.81);
    K.Box(Up*.124,V(8.49,5.57,.246),Soot);
    for(int I=0;I<9;++I)
        Plate(K,V((I-4)*.881,0.,.26),.839,5.4,I%4==0?Zinc:Pavement);
    for(int Side : {-1,1})
    {
        const double X=3.79*Side;
        K.Box(V(X,0.,.34),V(.33,5.53,.145),Copper);
        K.Box(V(X,0.,.64),V(.54,3.8,.51),Slate);
        for(int J : {-1,1})
        {
            const V P(X,1.52*J,.8),A(X,.381*J,4.87);
            K.Beam(P,A,.26,.38,Ochre);
            K.Beam(P+V(.168*Side,0.,0.),A+V(.168*Side,0.,0.),.145,.144,Copper);
            if(Side>0) K.Box(V(0.,J*.39,4.958),V(8.23,.27,.39),Ochre);
        }
        K.Box(V(X,0.,4.86),V(.73,1.91,.54),Iron);
        K.Box(V(X,0.,5.18),V(.55,1.32,.128),Zinc);
        K.Box(V(X,.55,5.34),V(.13,.135,.197),Amber);
    }
    K.Box(Carriage,V(1.34,1.25,.331),Slate);
    K.Box(Carriage+Up*.44,V(1.46,1.11,.312),Copper);
    for(double X : {-.41,.41})
        K.Beam(Carriage+V(X,0.,-.13),Carriage+V(.67*X,0.,-1.42),.038,.036,Soot);
    K.Box(Carriage-Up*1.41,V(.88,.52,.288),Ochre);
    for(int I=0;I<3;++I)
    {
        for(int J=0;J<1+(I==0);++J)
        {
            const V P(-1.97+I*1.99,I==1?.66:-.45,.99+1.463*J);
            K.Box(P,V(1.71,3.62,1.46),I==2?Porcelain:J?Copper:Iron);
            for(int Side : {-1,1})
            {
                K.Box(P+V(0.,Side*1.82,.017),V(1.51,.062,1.245),Slate);
                for(int N : {-1,1})
                    K.Box(P+V(.47*N,Side*1.86,.017),V(.082,.083,1.254),Zinc);
            }
            for(int N=0;N<6;++N)
                K.Box(P+V(0.,-.307*5+N*.614,0.),V(1.794,.113,1.538),Soot);
        }
    }
}

// Pairs of insulated lines lead to the extraction wells in the canyon.
// The first two metres sink under the curb, with a manifold and raised
// saddles beyond it. Keep the four access cuts free of exposed pipework.
void Wellhead(FKit& K,double A,int Side)
{
    K.Frame(Polar(39.1,A),A);
    auto Run=[&](V P,V End,double Radius,uint32 Jacket)
    {
        const V Direction=(End-P).GetSafeNormal();
        const V Across=V::CrossProduct(Up,Direction).GetSafeNormal();
        const V Vertical=V::CrossProduct(Direction,Across);
        auto Rim=[&](int I)
        {
            const double T=Tau*I/8.;
            return (Across*FMath::Cos(T)+Vertical*FMath::Sin(T))*Radius;
        };
        for(int I=0;I<8;++I) K.Quad(P+Rim(I),P+Rim(I+1),End+Rim(I+1),End+Rim(I),Jacket);
    };
    K.Box(V(0.,0.,.11),V(3.82,3.98,.73),Slate);
    K.Box(V(0.,0.,.51),V(3.72,3.87,.14),Zinc);
    K.Box(V(.18,0.,1.16),V(1.34,3.42,1.34),Iron);
    K.Box(V(.18,0.,1.81),V(1.47,3.62,.17),Copper);
    for(int I=0;I<2;++I)
    {
        const V P(0.,(I-.5)*1.145,1.257),Q=P+V(7.,0.,1.19);
        Run(P,V(-2.87,P.Y,-.16),.393,Soot);
        Run(P,Q,.429,I==0?0x897260:0x9F4825);
        Run(Q,Q+V(7.31,0.,3.82),.429,I==0?0x897260:0x9F4825);
        for(double X : {1.17,3.48,6.91})
        {
            const V D=P+V(X,0.,X*.17);
            Run(D,D+V(.213,0.,.036),.508,Slate);
            Run(D+V(.06,0.,.01),D+V(.138,0.,.023),.516,Zinc);
        }
        K.Drum(V(.17,P.Y,1.89),.45,.31,.234,Slate,8);
        K.Drum(V(.17,P.Y,2.127),.235,.235,.066,Copper,8);
    }
    for(double X : {3.57,6.97,10.38})
    {
        const double Z=.73+FMath::Min(7.,X)*.17+FMath::Max(0.,X-7.)*.52;
        K.Box(V(X,0.,Z*.5-.24),V(.54,1.81,Z+.48),Soot);
        K.Box(V(X,0.,Z-.11),V(.736,2.66,.25),Zinc);
    }
    // Narrow monitoring lines and collars above the insulated pipe jaws.
    for(int I=0;I<2;++I)
    {
        const V Start(.9,.197*I-.098,2.06),Rise(7.,Start.Y,3.136),End(14.,Start.Y,6.83);
        K.Beam(Start,Rise,.137,.142,I?Copper:Zinc);
        K.Beam(Rise,End,.137,.142,I?Copper:Zinc);
    }
    for(double X : {1.26,3.59,7.01,10.38})
    {
        const double Z=1.86+FMath::Min(7.,X)*.17+FMath::Max(0.,X-7.)*.52;
        K.Box(V(X,0.,Z),V(.23,2.33,.174),Iron);
        for(int Sign : {-1,1})
            K.Box(V(X,1.08*Sign,Z-.619),V(.214,.163,1.31),Slate);
    }
    // Sink each well into bedrock even when it falls in a low gully.
    const V Bore(14.24,0.,-.43);
    K.Drum(Bore,1.53,1.27,7.44,Slate,10);
    K.Drum(Bore+Up*7.42,1.406,1.39,.24,Copper,10);
    K.Drum(Bore+Up*7.66,1.19,.81,.42,Zinc,10);
    K.Drum(Bore+Up*8.08,.72,.72,.22,Iron,10);
    const V M(0.,1.69*Side,.52);
    K.Box(M+V(-.96,0.,.69),V(.83,.54,1.377),Slate);
    K.Box(M+V(-.966,0.,1.32),V(.91,.63,.184),0xAF8E66);
    K.Box(M+V(-.96,0.,2.8),V(.096,.117,2.94),Iron);
    K.Box(M+V(-.96,0.,4.18),V(.14,.16,.33),Amber);
    for(int I=0;I<4;++I)
        K.Box(M+V(-1.414,0.,.61+.139*I),V(.104,.411,.069),I==3?Amber:Steel);
}

// The exposed strip beyond the wall is the original pressure foundation.
// The paved ring ends in scalloped, dusted recesses cut into natural ground.
void Periphery(FKit& K,FRandomStream& Sand)
{
    Wellhead(K,28.,1);
    Wellhead(K,111.,1);
    Wellhead(K,157.,-1);
    Wellhead(K,251.,-1);
    Wellhead(K,296.,1);
    K.Frame(V::ZeroVector);
    K.Surface=1;
    K.Band(Up*.016,32.81,36.86,Seal,128);
    for(int I=0;I<128;++I)
    {
        const double A=I*2.8125;
        if(FMath::Abs(FMath::Fmod(A+1.40625,90.)-45.)<5.) continue;
        const double R=I%9==0?37.46:36.93;
        const uint32 C=Value(0x736359,Sand.FRandRange(.82f,1.12f));
        K.Band(Up*.073,34.61,R,C,1,A,2.733);
        K.Band(Up*.086,35.63,36.13,Soot,1,A,2.79);
        K.Band(Up*.106,36.53,36.67,Iron,1,A,2.73);
        if(I%3==0)
            for(int J=0;J<5;++J) K.Band(Up*.110,35.65,36.10,Zinc,1,A+J*.54,.251);
        else
            K.Band(Up*.115,35.86,35.96,Copper,1,A,2.69);
    }
    for(int I=0;I<4;++I)
    {
        const double A=90.*I;
        K.Frame(Polar(40.9,A),A);
        K.Box(V(0.,0.,-.03),V(8.4,11.86,.13),Slate);
        for(int J=0;J<8;++J)
            Plate(K,V(.12,(J-3.5)*1.46,.054),7.92,1.39,Value(0x8B7059,Sand.FRandRange(.88f,1.16f)));
        if(I==0 || I==3)
        {
            const int Side=I==0?1:-1;
            Station(K,V(0.,-Side*2.35,.04),Side);
            for(int J=0;J<2;++J) Collector(K,V(1.82-3.64*J,Side*3.28,.05),.39);
        }
        else
        {
            for(int Row=0;Row<2;++Row) for(int Side : {-1,1})
                Collector(K,V(Row*3.64-1.82,Side*3.12,.05),.56-.055*I);
        }
        for(int Side : {-1,1})
        {
            const V P(-5.74,Side*1.14,.284);
            K.Beam(P,P+V(2.14,0.,0.),.49,.46,Soot);
            K.Beam(P+Up*.25,P+V(2.14,0.,.25),.25,.164,Copper);
            for(int J=0;J<3;++J) K.Box(P+V(.82*J,0,.15),V(.17,.57,.53),Zinc);
        }
    }
}
} // namespace AresYard

void Basin(FKit& K)
{
    FRandomStream Sand(73109);
    AresYard::Geology(K,Sand);
    AresYard::Apron(K,Sand);
    AresYard::ServiceStreets(K);
    AresYard::Utilities(K);
    AresYard::Periphery(K,Sand);
    for(int I=0;I<4;++I) AresYard::Transfer(K,I*90.,I);
    AresYard::Landing(K,Sand);
    for(int I=0;I<3;++I)
    {
        const double A=45.+90.*I;
        K.Frame(Polar(25.46,A),A);
        for(int Side : {-1,1})
        {
            if(I==2 && Side>0)
            {
                K.Frame(Polar(25.46,A)+Polar(5.94,A+90.),A);
                AresYard::Freight(K);
            }
            else if((I==1 && Side>0) || (I==2 && Side<0))
            {
                K.Box(V(0.,Side*6.37,-.012),V(10.21,6.65,.21),AresYard::Slate);
                for(int Row=0;Row<3;++Row)
                    AresYard::Collector(K,V((Row-1)*3.35,Side*6.37,.09),.387+Row*.032);
            }
            else
            {
                AresYard::Station(K,V(-.14,Side*5.61,.011),Side);
            }
        }
    }
    K.Frame(V::ZeroVector);
}
