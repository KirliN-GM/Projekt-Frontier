// Ares Planitia. Eroded terraces outside a compact, graded traffic loop.
void Basin(FKit& K)
{
    FRandomStream Sand(73109);
    constexpr int Steps=108;
    constexpr double Radius[]={0.,12.,24.,34.,43.,50.,56.,61.,68.,71.,79.,90.,115.,178.,340.};
    constexpr double Rise[]={0.,0.,0.,0.,0.,.16,.33,.41,.76,.98,1.,.51,.85,1.3,1.5};
    constexpr uint32 Rust[]={0x99422A,0xAE5734,0xB35C36,0xBA6639,0xA45B31,0xA45B3D,0xB87443,0x904730,0x773D2B,0xC07D53,0xA55335,0xCE7548,0xB46136,0x955A40};
    V Ring[UE_ARRAY_COUNT(Radius)][Steps];
    for(int A=0;A<Steps;++A)
    {
        const double Angle=A*360./Steps,T=Angle*Tau/360.;
        const double Ridge=10.+6.*FMath::Cos(6*T-1.)+4.*FMath::Sin(11*T)+Sand.FRandRange(0,5);
        for(int I=0;I<int(UE_ARRAY_COUNT(Radius));++I)
        {
            const double R=Radius[I]+(I?Sand.FRandRange(-1,1):0.);
            const double H=Rise[I]*Ridge+(I>=5?Sand.FRandRange(-1,1):0.);
            Ring[I][A]=Polar(R,Angle,H-.1);
        }
    }
    for(int I=0;I<int(UE_ARRAY_COUNT(Radius))-1;++I)
        for(int A=0;A<Steps;++A)
        {
            int B=(A+1)%Steps;
            auto Tint=[&](){return Value(Rust[I],I<=3?Sand.FRandRange(.977f,1.024f):Sand.FRandRange(.90f,1.10f));};
            K.Tri(Ring[I][A],Ring[I+1][A],Ring[I+1][B],Tint());
            if(I) K.Tri(Ring[I][A],Ring[I+1][B],Ring[I][B],Tint());
        }
    for(int I=0;I<210;++I)
    {
        double A=Sand.FRandRange(0,360),R=Sand.FRandRange(36,51),L=Sand.FRandRange(.35f,2.4f);
        if(FMath::Abs(FMath::Fmod(A+22.5,90.)-67.5)<6.) continue;
        K.Frame(Polar(R,A),A);
        K.Shadow(V(.34,-.1,-.03),L*1.17,L);
        K.Drum(V(0,0,-.24),L,L*.68,L*.62,Value(0x9A5034,Sand.FRandRange(.75f,1.18f)),5);
        K.Drum(V(0,0,L*.62-.24),L*.7,L*.53,L*.23,0xDD9360,5);
    }
    // Gravel, oxidised shoulders and cable covers break up the graded soil.
    K.Frame(V::ZeroVector);
    for(int I=0;I<830;++I)
    {
        const double A=Sand.FRandRange(0,360),R=Sand.FRandRange(19.45f,42.5f);
        const double L=Sand.FRandRange(.042f,.31f);
        const V P=Polar(R,A,-.084);
        if(FMath::Abs(FMath::Fmod(A+22.5,45.)-22.5)<5.) continue;
        const V D=Polar(L,A*13.);
        const V E=Polar(L*.57,A*13.+90.);
        K.Quad(P-D-E,P+D-E,P+D+E,P-D+E,I%4?0x843E28:0xDA8852);
    }
    K.Surface=1;
    for(int I=0;I<8;++I)
    {
        const double A=I*45.;
        K.Frame(V::ZeroVector,A);
        double End=I%2?54.:25.;
        K.Box(V((End+7)/2,0,0),V(End-7,5.1,.07),0x6E6860);
        K.Box(V((End+7)/2,0,.043),V(End-7,4.2,.03),Iron);
        for(int J=20; J<End-1; J+=2) K.Box(V(J,0,.07),V(.92,.10,.018),Bone);
        for(int Side:{-1,1}) K.Box(V((End+7)/2,2.*Side,.07),V(End-7,.1,.02),Brass);
    }
    K.Frame(V::ZeroVector);
    K.Band(Up*.10,12.12,17.92,0x363D45,112);
    K.Band(Up*.11,12.35,12.48,Bone,112);
    K.Band(Up*.11,17.56,17.69,Bone,112);
    for(int I=0;I<72;++I)
    {
        const double A=I*5.;
        K.Band(Up*.116,14.95,15.05,0xC9AB76,1,A,2.7);
        K.Band(Up*.13,10.36,12.10,I%3?Steel:0x8B908C,1,A,4.91);
        K.Band(Up*.13,17.95,19.38,I%3?Steel:0x898C87,1,A,4.92);
        if (I%9==4)
        {
            for(int J=0;J<6;++J) K.Band(Up*.12,12.85+J*.78,13.18+J*.78,Bone,1,A,3.8);
            for(double R:{10.22,19.62})
            {
                V P=Polar(R,A);
                K.Drum(P,.22,.11,2.2,Black,6);
                K.Box(P+Up*2.35,V(.19,.62,.27),Cyan,A);
            }
        }
    }
    const V Pad=Polar(26.,-45.);
    K.Drum(Pad,6.65,5.98,.32,Black,20);
    K.Drum(Pad+Up*.32,5.92,5.92,.08,Iron,20);
    K.Band(Pad+Up*.41,4.5,4.69,Bone,48);
    for(int I=0;I<16;++I) K.Band(Pad+Up*.42,5.12,5.58,I%2?Amber:Orange,3,I*22.5,11.);
    K.Box(Pad+Up*.42,V(.49,3,.016),White);
    for(int Side:{-1,1}) K.Box(Pad+V(0,Side*1.5,.42),V(4,.48,.016),White);
    for(int Bank:{45,135})
    {
        K.Frame(Polar(26,Bank),Bank);
        for(int Row=0;Row<3;++Row) for(int Side:{-1,1})
        {
            V P((Row-1)*3.9,Side*5.,0);
            K.Shadow(P,2.6,3.5);
            K.Box(P+Up*.75,V(.52,3.2,1.6),Iron);
            for(int J=0;J<4;++J)
            {
                V C=P+V(0,(J-1.5)*1.38,1.48);
                K.Beam(C-V(1.48,0,.58),C+V(1.48,0,.58),1.31,.16,0x182B50);
                K.Beam(C-V(1.49,.62,.49),C+V(1.49,-.62,.67),.076,.05,Steel);
            }
        }
    }
}
