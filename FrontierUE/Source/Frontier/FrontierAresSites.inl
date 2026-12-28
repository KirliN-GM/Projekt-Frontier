void Bastion(FKit& K,int Level)
{
    const double H=Level?1.95+Level*.086:.4;
    for(int I=0;I<40;++I)
    {
        const double A=I*9.;
        K.Frame(Polar(34,A),A);
        if(I%10==5)
        {
            for(int Side:{-1,1})
            {
                K.Box(V(0,Side*2.7,H*.64),V(2.4,1.3,H*1.35),Steel);
                K.Box(V(0,Side*2.7,H*1.36),V(2.54,1.52,.23),Level?Cyan:Orange);
            }
            if(Level)
            {
                K.Box(V(0,0,H+1.6),V(1.7,7,.64),Black);
                K.Box(V(-.87,0,H+1.56),V(.09,3,.18),Amber);
            }
            continue;
        }
        K.Box(V(0,0,H*.5),V(1.24,5.48,H),Level?0x9C9385:Clay);
        K.Box(V(0,0,H),V(1.45,5.34,.27),Dark);
        if(!Level) continue;
        for(int Side:{-1,1})
        {
            K.Box(V(0,Side*2.5,H*.55),V(1.78,.44,H*1.1),Bone);
            K.Box(V(Side*.64,0,H*.63),V(.12,4.76,H*.22),Iron);
        }
        if(Level>=8) K.Box(V(.46,0,H+.39),V(.48,4.78,.6),Bone);
    }
    const int Guns=FrontierBase::Fort(1,Level).Guns;
    for(int I=0;I<Guns;++I)
    {
        const double A=90.*(I%4)+(I<4?0.:I<8?23.:-23.);
        K.Frame(Polar(34.,A),A);
        K.Drum(V::ZeroVector,2.4,1.7,H+1.24,Iron,8);
        K.Drum(Up*(H+1.24),1.85,1.85,.46,Red,8);
        K.Drum(Up*(H+1.70),1.49,1.22,.92,Bone,8);
        for(int Side:{-1,1}) K.Beam(V(.2,Side*.46,H+2.17),V(3.21,Side*.46,H+2.74),.33,.33,Black);
    }
}

void Habitat(FKit& K,V P,double R)
{
    K.Drum(P,1.09*R,R,R*.44,Iron,16);
    K.Drum(P+Up*(R*.44),R,R,.2*R,Blue,16);
    K.Drum(P+Up*(R*.64),R*1.06,R*.98,.1*R,Bone,16);
    for(int J=0;J<5;++J)
    {
        auto Slice=[](double A){return FMath::Cos(A*.28);};
        K.Drum(P+Up*(R*(.74+.86*FMath::Sin(J*.28))),R*Slice(J),R*Slice(J+1),
            R*.86*(FMath::Sin((J+1)*.28)-FMath::Sin(J*.28)),Value(Glass,1.+J*.21),16);
    }
    K.Drum(P+Up*(1.585*R),R*.195,R*.16,.15,Cyan,12);
    for(int J=0;J<8;++J)
        K.Beam(P+Polar(R,J*45),P+Polar(R*1.04,J*45,R*.74),.18,.25,Bone);
}

void SiteMesh(FKit& K,int Site,int Level)
{
    K.Surface=1;
    if(Site==5) {Bastion(K,Level); return;}
    const double A=Site?Site*90.:180.;
    K.Drum(V::ZeroVector,Site?6.86:10.15,Site?6.5:9.78,.19,Iron,24);
    K.Band(Up*.2,Site?6.18:9.36,Site?6.36:9.58,Level?Bone:Brass,48);
    const double R=Site?5.3:8.4;
    K.Shadow(V(1,.42,.206),R+1.06,R*.9);
    K.Frame(Up*.21,A);
    if(!Level)
    {
        for(int Side:{-1,1})
        {
            for(int I=0;I<5;++I)
                K.Box(V(I*1.65-3.3,4.*Side,.09),V(1.22,.29,.12),Brass);
            K.Box(V(-3.9,Side*2.,.9),V(1.75,3.8,1.8),Side<0?Clay:Steel);
            K.Box(V(-3.9,Side*2.,1.83),V(1.79,3.88,.16),Bone);
            K.Box(V(3,Side*3.,.78),V(1.,.75,1.6),Brass);
        }
        for(int I=0;I<3;++I) K.Box(V(-.32,0,.15+I*.23),V(1.7,5,.19),Steel,-5.*I);
        return;
    }
    const int T=Level/5;
    const double Lift=Level*.125;
    if(Site==0)
    {
        const double Z=5.1+Lift;
        K.Drum(V::ZeroVector,6.65,5.13,Z,0xC0B9AA,20);
        for(int I=0;I<12;++I)
        {
            const double B=I*30.;
            K.Frame(Up*.21,B);
            K.Box(V(6.7,0,1.28),V(3.7,2.37,2.56),Iron);
            K.Beam(V(8.5,0,2.53),V(5.,0,Z-.56),2.28,.6,I%3?Bone:Orange);
            K.Box(V(8.56,0,1.22),V(.16,1.74,2.02),Black);
            K.Box(V(8.66,0,2.14),V(.18,1.63,.18),I%3?Blue:Cyan);
            for(int Side:{-1,1}) K.Beam(V(8.73,Side*1.2,0),V(5.2,Side*1.2,Z-.12),.34,.46,Steel);
        }
        K.Frame(Up*.21);
        K.Drum(Up*(Z-.9),5.87,5.78,.38,Red,24);
        K.Drum(Up*(Z-.52),5.63,5.78,.9,Black,24);
        K.Drum(Up*(Z+.38),5.94,5.94,.39,Bone,24);
        for(int I=0;I<24;++I) K.Box(Polar(5.72,I*15,Z-.08),V(.14,1.21,.34),I%3?Blue:Cyan,I*15);
        K.Drum(Up*(Z+.77),5.67,4.06,.87,Iron,24);
        K.Drum(Up*(Z+1.64),4.13,4.13,.25,Brass,24);
        Habitat(K,Up*(Z+1.89),2.78);
        for(int I=0;I<=T;++I)
        {
            K.Frame(Polar(4.63,17+72*I,Z+1.52));
            K.Drum(V::ZeroVector,.36,.15,3.3+T*.6,Dark,6);
            K.Drum(Up*(3.3+T*.6),.14,.11,.26,Amber,6);
        }
    }
    else if(Site==1)
    {
        K.Box(V(-1.3,0,2+Lift*.5),V(5.6,8.2,4+Lift),Steel);
        for(int J=0;J<5;++J)
        {
            K.Box(V(-1.3,1.83*(J-2),4.23+Lift),V(5.92,1.66,.47),Bone);
            K.Box(V(1.57,1.83*(J-2),2+Lift*.5),V(.23,1.37,3+Lift),Black);
            K.Box(V(1.69,1.83*(J-2),3.22+Lift),V(.15,1.23,.25),Amber);
        }
        for(int I=0;I<3;++I) for(int J=0;J<1+(I+T)%3;++J)
        {
            const V P(3.34,(I-1)*2.65,.66+J*1.34);
            K.Box(P,V(2.13,2.32,1.24),I==0?Red:I==1?Brass:Blue);
            for(int Side:{-1,1}) K.Box(P+V(0,Side*.91,0),V(2.21,.12,1.31),Dark);
        }
        for(int Side:{-1,1}) K.Box(V(.6,Side*4.05,3+Lift*.5),V(.6,.54,6+Lift),Brass);
        K.Box(V(.6,0,6+Lift),V(.92,10,.61),Brass);
    }
    else if(Site==2)
    {
        K.Box(V(0,0,1.63),V(8.49,7.63,3.26),Iron);
        for(int I=0;I<8;++I)
        {
            const auto Arc=[&](int J){return V(0,-3.96*FMath::Cos(J*Tau/16.),3.14+(2.5+Lift)*FMath::Sin(J*Tau/16.));};
            K.Beam(Arc(I),Arc(I+1),8.65,.46,I==2 || I==5?Orange:Bone);
            for(int Side:{-1,1})
            {
                V P=V(4.25*Side,0,3.14);
                K.Tri(P,P+Arc(I)-(Up*3.14),P+Arc(I+1)-(Up*3.14),Steel);
                K.Tri(P,P+Arc(I+1)-(Up*3.14),P+Arc(I)-(Up*3.14),Steel);
            }
        }
        K.Box(V(4.29,0,1.65),V(.25,6.45,3.29),Black);
        for(int I=0;I<5;++I) K.Box(V(4.45,0,.41+I*.52),V(.2,5.23,.39),Steel);
        K.Box(V(4.47,0,3.18),V(.23,5.84,.22),Amber);
        for(int I=0;I<=T;++I) K.Box(V(-3+1.48*I,0,5.98+Lift),V(1.2,1.5,.57),Dark);
    }
    else if(Site==3)
    {
        const double Z=6.+Lift;
        K.Drum(V::ZeroVector,5.54,3.58,2.88,Steel,8);
        K.Drum(Up*2.88,3.67,3.07,Z-2.88,Bone,8);
        K.Drum(Up*Z,4.44,4.55,.61,Dark,8);
        K.Drum(Up*(Z+.61),3.92,4.22,1.55,Glass,8);
        K.Drum(Up*(Z+2.16),4.58,4.1,.51,Bone,8);
        K.Drum(Up*(Z+2.67),1.78,.67,1.33,Iron,8);
        for(int I=0;I<8;++I)
        {
            K.Beam(Polar(5.6,I*45),Polar(3.37,I*45,Z),.62,.83,Dark);
            K.Box(Polar(4.06,I*45,Z+1.36),V(.34,.38,1.62),Bone,I*45);
        }
    }
    else
    {
        Habitat(K,V(0,0,1.33+Lift),2.81);
        K.Drum(V::ZeroVector,3.4,2.8,1.39+Lift,White);
        for(int I=0;I<4;++I)
        {
            double B=I*90.;
            K.Box(Polar(3,B,1.25),V(4,1.7,2.5),Steel,B);
            Habitat(K,Polar(4.61,B),1.68);
            for(int Side:{-1,1}) K.Beam(Polar(1.97,B+Side*13.,2.74+Lift),Polar(4.12,B+Side*6.,2.08),.26,.28,Brass);
        }
    }
    K.Frame(Up*.21);
    for(int I=0;I<Level;++I)
        K.Band(Up*.03,Site?5.92:9.1,Site?6.15:9.33,Cyan,2,172+I*8,6.);
}
