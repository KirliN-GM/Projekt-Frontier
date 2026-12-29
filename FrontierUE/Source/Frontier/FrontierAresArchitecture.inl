// Metric pressure hulls, service machinery and structural steel shared by
// the six districts. All geometry is baked once per change of building level.
namespace ColonyFabric
{
constexpr uint32 Ceramic=0xBCB3A0, Putty=0xA09686, Oxide=0x804531, Alloy=0x626568,
    Soot=0x302E2B, Copper=0xBB7645, Patina=0x4C6565, IceGlass=0x6399A4;
constexpr double Circle=360.;

// Chamfered corners catch the grazing light on the armour modules.
void Plinth(FKit& K,V P,double U,double W,double H,double Cut,uint32 Paint,double Taper=0.)
{
    const double L=U*.5,B=W*.5;
    const V Rim[]={V(L-Cut,-B,0),V(L,-B+Cut,0),V(L,B-Cut,0),V(L-Cut,B,0),
        V(-L+Cut,B,0),V(-L,B-Cut,0),V(-L,-B+Cut,0),V(-L+Cut,-B,0)};
    const V Scale(1.-Taper/L,1.-Taper/B,1.);
    for(int I=0;I<8;++I)
    {
        const int J=(I+1)%8;
        const V C=P+Up*H+Rim[I]*Scale,D=P+Up*H+Rim[J]*Scale;
        K.Quad(P+Rim[I],P+Rim[J],D,C,I%2?Paint:Value(Paint,.84));
        K.Tri(P+Up*H,C,D,Paint);
        if(Taper<0.) K.Tri(P,P+Rim[J],P+Rim[I],Dark);
    }
}

// A mast, rigid conduit or piston. End caps are recessed into their fittings.
void Tube(FKit& K,V Start,V End,double R,uint32 Paint,int N=8)
{
    const V Along=(End-Start).GetSafeNormal();
    V U=V::CrossProduct(Along,Up).GetSafeNormal();
    if(U.IsNearlyZero()) U=V::ForwardVector;
    const V W=V::CrossProduct(Along,U);
    V A=U*R;
    for(int J=1;J<=N;++J)
    {
        const V B=(U*FMath::Cos(Tau*J/N)+W*FMath::Sin(Tau*J/N))*R;
        K.Quad(Start+A,Start+B,End+B,End+A,Paint);
        A=B;
    }
}

void Riser(FKit& K,V From,V To,double R,uint32 Paint,int Clamps=3)
{
    const V Along=(To-From).GetSafeNormal();
    Tube(K,From,To,R,Paint);
    for(int I=0;I<Clamps;++I)
    {
        V Center=From+(To-From)*((I+.35)/(Clamps-.3));
        Tube(K,Center-Along*(.55*R),Center+Along*(.55*R),R*1.29,I%2?Dark:Steel);
    }
}

// Bent return lines with welded mitres. The open ends enter the casing,
// so the pipe can turn around a hatch without any extra discs at the joins.
void ReturnLine(FKit& K,V From,V To,V Lift,double R,uint32 Paint)
{
    const V Along=(To-From).GetSafeNormal(),Out=Lift.GetSafeNormal();
    const V Lateral=V::CrossProduct(Out,Along).GetSafeNormal();
    const double Corner=FMath::Min(Lift.Size()*.41,(To-From).Size()*.23);
    const V Path[]={From,From+Lift-Out*Corner,From+Lift+Along*Corner,
        To+Lift-Along*Corner,To+Lift-Out*Corner,To};
    const V Normals[]={Along,Along-Out*.4142,Along*.4142-Out,-Along*.4142-Out,-Along-Out*.4142,-Along};
    V Last[6]={};
    for(int I=0;I<=6;++I)
    {
        V Rim[6];
        for(int J=0;J<6;++J)
            Rim[J]=Path[J]+(Normals[J]*FMath::Cos(Tau*I/6.)+Lateral*FMath::Sin(Tau*I/6.))*R;
        if(I)
            for(int J=0;J<5;++J)
                K.Quad(Last[J],Rim[J],Rim[J+1],Last[J+1],J%2?Value(Paint,.81):Paint);
        for(int J=0;J<6;++J) Last[J]=Rim[J];
    }
    for(int S:{-1,1})
    {
        const V C=(From+To)*.5+Lift+(To-From)*(.251*S);
        Tube(K,C-Along*(.61*R),C+Along*(.61*R),R*1.29,Steel,6);
    }
}

// Service hatch facing +X. Use single front faces for stickers and fasteners.
void Hatch(FKit& K,V C,double W,double H,uint32 Paint)
{
    auto Face=[&](double X,double Y,double Z,double DY,double DZ,uint32 Ink)
    {
        const V Center=C+V(X,Y,Z),Across(0,DY*.5,0),Vertical(0,0,DZ*.5);
        K.Quad(Center-Across-Vertical,Center+Across-Vertical,Center+Across+Vertical,Center-Across+Vertical,Ink);
    };
    K.Box(C,V(.16,W,H),Black);
    K.Box(C+V(.086,0,0),V(.116,W*.91,H*.9),Paint);
    for(int Side:{-1,1})
    {
        Face(.15,Side*W*.36,H*.313,.082,.084,Iron);
        Face(.15,Side*W*.36,-H*.313,.082,.084,Iron);
    }
    Face(.15,0,H*.16,W*.46,H*.081,Dark);
    Face(.15,-W*.124,0,W*.21,H*.062,White);
    K.Box(C+V(.19,0,-H*.263),V(.123,W*.44,.119),Iron);
}

// A segmented pressure dome. Dark seam backing runs continuously underneath
// separate shell plates. Each circumferential row has a raised seal.
void Canopy(FKit& K,V Bottom,double R,double H,int Sectors,int Rows,uint32 Paint)
{
    auto Point=[&](double A,double Phase)
    {
        const double Arc=1.37*Phase;
        return Bottom+Polar(R*FMath::Cos(Arc),A,H*FMath::Sin(Arc));
    };
    for(int I=0;I<Rows;++I)
    {
        const double Start=double(I)/Rows,End=double(I+1)/Rows;
        const double EdgeLen=R*FMath::Cos(Start*1.37);
        K.Drum(Bottom+Up*(H*FMath::Sin(Start*1.37)),EdgeLen,EdgeLen,.033,Dark,Sectors);
        for(int J=0;J<Sectors;++J)
        {
            const double A=Circle*J/Sectors,B=Circle*(J+1)/Sectors;
            V BL=Point(A,Start),BR=Point(B,Start),TL=Point(A,End),TR=Point(B,End);
            K.Quad(BL,BR,TR,TL,Black);
            const auto Brim=[&](double F,double G)
            {
                return (BL*(1.-F)+BR*F)*(1.-G)+(TL*(1.-F)+TR*F)*G+Polar(.023,(A+B)*.5,.018);
            };
            const uint32 Tile=J%6==0?Alloy:J%6==1 && I==0?Oxide:Value(Paint,.87+.036*((J*3+I*7)%7));
            K.Quad(Brim(.035,.045),Brim(.965,.045),Brim(.965,.96),Brim(.035,.96),Tile);
            if(J%3==0) K.Beam(BL,TL,.089,.108,Iron);
        }
    }
    K.Drum(Bottom+Up*(H*.966),.25*R,.24*R,.12,Black,16);
    K.Drum(Bottom+Up*(H*.966+.12),.217*R,.19*R,.135,Alloy,16);
    K.Band(Bottom+Up*(H*.966+.26),.125*R,.156*R,Copper,20);
}

// A recessed air intake on a wall facing local +X.
void Louvre(FKit& K,V Center,double W,double H,int Slats)
{
    K.Box(Center,V(.088,W+.15,H+.15),Dark);
    K.Box(Center+V(.049,0,0),V(.047,W,H),Black);
    for(int I=0;I<Slats;++I)
        K.Box(Center+V(.097,0,H*((I+.5)/Slats-.5)),V(.12,W-.12,H*.52/Slats),Alloy);
}

void Condenser(FKit& K,V P,double R)
{
    K.Drum(P,R*1.04,R,.18,Dark,12);
    K.Drum(P+Up*.18,R,R*.9,.18,Steel,12);
    K.Drum(P+Up*.36,R*.83,R*.83,.067,Black,12);
    for(int I=0;I<9;++I)
        K.Box(P+Polar(R*.455,40*I,.44),V(R*.6,R*.16,.042),Alloy,40*I+19.);
    K.Drum(P+Up*.42,.23*R,.17*R,.122,Putty,8);
    K.Band(P+Up*.456,.76*R,.89*R,Brass,16);
}

// Industrial access trunk shared by the overpasses. Its raised frame masks
// the ends of the separate pressure tunnels, also on unfinished sites.
void Socket(FKit& K,double Nose)
{
    Plinth(K,V(Nose-1.42,0,.165),2.78,3.54,5.08,.32,Iron);
    K.Box(V(Nose-.019,0,3.91),V(.18,3.26,2.38),Black);
    K.Box(V(Nose-.04,0,2.81),V(.32,3.32,.156),Alloy);
    K.Box(V(Nose-.24,0,5.158),V(.88,3.53,.22),Ceramic);
    for(int Side:{-1,1})
    {
        K.Box(V(Nose-.12,Side*1.55,2.59),V(.4,.26,4.73),Putty);
        K.Box(V(Nose+.10,Side*1.55,4.84),V(.07,.135,.29),Amber);
        K.Beam(V(Nose-1.47,Side*1.79,4.76),V(Nose-.4,Side*1.79,5.19),.148,.126,Copper);
        K.Box(V(Nose-.38,Side*1.24,5.32),V(.44,.55,.18),Iron);
    }
}

void Post(FKit& K,V At,double H)
{
    K.Drum(At,.235,.18,.42,Alloy,8);
    K.Drum(At+Up*.41,.085,.044,H-.41,Steel,6);
    K.Drum(At+Up*(H*.74),.116,.116,.184,Red,6);
    K.Drum(At+Up*H,.082,.07,.155,Amber,6);
}

// Shutter strips, a maintenance door and a recessed lower threshold.
void Bay(FKit& K,V P,double W,double H,int Slats)
{
    K.Box(P+Up*(H*.5),V(.23,W+.46,H+.25),Black);
    for(int J=0;J<Slats;++J)
        K.Box(P+V(.128,0,.5*H/Slats+J*H/Slats),V(.061,W,.88*H/Slats),J==Slats-2?Oxide:Alloy);
    K.Box(P+V(.198,0,.08),V(.4,W+.55,.16),Dark);
    K.Box(P+V(.25,0,H+.21),V(.8,W+.62,.2),Iron);
    K.Box(P+V(.66,0,H+.172),V(.08,W*.62,.079),Amber);
    for(int Side:{-1,1})
    {
        K.Box(P+V(.116,Side*(W*.5+.19),H*.51),V(.41,.21,H*1.042),Ceramic);
        K.Box(P+V(.326,Side*(W*.5+.19),.74),V(.081,.16,.29),Brass);
    }
}

void Pedestal(FKit& K,bool Command)
{
    const double R=Command?10.:5.61;
    K.Drum(V(0,0,-.13),R+.08,R,.296,Dark,40);
    K.Band(Up*.17,R-.32,R-.14,Steel,64);
    K.Band(Up*.18,R-.8,R-.53,Black,64);
    const int Sides=Command?64:32;
    for(int I=0;I<Sides;++I)
    {
        const double A=Circle*I/Sides;
        K.Band(Up*.175,R-1.53,R-.87,I%7?Alloy:Putty,1,A,Circle/Sides-.4);
        if(I%4==0) K.Band(Up*.188,R-.5,R-.38,Copper,1,A,Circle/Sides-.2);
    }
}

void Observatory(FKit& K,double R,double Deck,double H,int Bays,int Level)
{
    K.Drum(Up*Deck,R-.24,R-.24,H,Black,Bays*2);
    K.Drum(Up*(Deck-.29),R-.08,R+.28,.29,Iron,Bays*2);
    K.Drum(Up*(Deck+H),R+.27,R+.12,.19,Ceramic,Bays*2);
    K.Drum(Up*(Deck+H+.19),R+.13,R-.16,.18,Iron,Bays*2);
    for(int I=0;I<Bays;++I)
    {
        const double A=Circle*I/Bays,B=Circle*(I+1)/Bays;
        auto Strip=[&](double Base,double Top,uint32 Ink,double Margin,double Offset)
        {
            const double Left=A+(B-A)*Margin, Right=B-(B-A)*Margin;
            // Reflective headers share the pane's rake and sit just proud of the glass.
            const double Lower=R-.07*(.88-Base)/.79+Offset, Upper=R-.07*(.88-Top)/.79+Offset;
            K.Quad(Polar(Lower,Left,Deck+H*Base),Polar(Lower,Right,Deck+H*Base),
                Polar(Upper,Right,Deck+H*Top),Polar(Upper,Left,Deck+H*Top),Ink);
        };
        Strip(.09,.88,(I+Level)%5?Glass:Patina,.062,0.);
        Strip(.71,.81,(I+Level)%7?IceGlass:Cyan,.09,.028);
        K.Beam(Polar(R-.05,A,Deck),Polar(R+.062,A,Deck+H),.17,.146,I%3?Alloy:Putty);
        if(I%3==0)
            K.Box(Polar(R+.22,A,Deck-.11),V(.14,.43,.09),I%2?Amber:Cyan,A);
    }
}
} // namespace ColonyFabric
