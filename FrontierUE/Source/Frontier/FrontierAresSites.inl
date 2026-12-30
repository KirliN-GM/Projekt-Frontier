#include "FrontierAresArchitecture.inl"

namespace ColonyFabric
{
// The command core has four transit docks at road level and four diagonal
// personnel airlocks. The upper observation drum sits in a second shell.
void CommandCore(FKit& K,int Level,double Lift)
{
    const double Deck=10.61+Lift;
    K.Drum(Up*.16,7.99,6.11,7.15,Alloy,40);
    K.Drum(Up*.28,6.45,5.25,Deck-.28,Dark,40);
    K.Drum(Up*6.79,6.21,6.48,.61,Iron,40);
    K.Drum(Up*7.40,6.48,6.24,.23,Putty,40);
    K.Drum(Up*7.63,6.24,5.39,Deck-7.63,Ceramic,32);
    K.Drum(Up*(Deck-.66),5.66,6.39,.51,Soot,48);
    K.Drum(Up*(Deck-.20),6.39,6.42,.21,Copper,48);
    if(Level)
    {
        Observatory(K,6.24,Deck,1.37,36,Level);
        K.Drum(Up*(Deck+1.74),6.08,4.87,.48,Putty,48);
        // Narrow brass chase and standing seam along the annular eaves.
        K.Drum(Up*(Deck+1.916),5.72,5.63,.036,Alloy,48);
        K.Drum(Up*(Deck+2.01),5.49,5.4,.046,Copper,48);
        K.Drum(Up*(Deck+2.22),4.97,4.97,.24,Dark,48);
        K.Band(Up*(Deck+2.47),4.32,4.76,Copper,48);
        Canopy(K,Up*(Deck+2.45),4.37,3.72,36,6,Ceramic);
    }
    else
    {
        // Breached observation deck. The remaining roof sits on the rear truss.
        K.Drum(Up*Deck,5.91,5.89,.09,Soot,36);
        K.Drum(Up*(Deck+.08),3.7,3.5,.4,Iron,24);
        K.Drum(Up*(Deck+.46),3.45,3.42,.09,Black,24);
        for(int I=0;I<24;++I)
        {
            const double A=15.*I;
            const V P=Polar(6.11,A,Deck);
            const bool Hit=I>=10 && I<=18;
            const V M=P+Polar(Hit?.65:.11,A,Hit?.26+.32*(I%4):1.88);
            K.Beam(P,M,.19,.23,Iron);
            if(Hit)
            {
                if(I%2) K.Beam(M,M+V(.34,.77,-.32),.11,.16,Copper);
                continue;
            }
            const V B=Polar(6.22,A+15.,Deck+1.88);
            K.Beam(M,B,.23,.26,Putty);
            if(I%3) K.Beam(M-Up*.64,B-Up*.64,.09,1.,Glass);
            const V Brace=Polar(4.32,A,Deck+2.46),Tip=Polar(1.37,A,Deck+4.23);
            K.Beam(M,Brace,.21,.23,Oxide);
            K.Beam(Brace,Tip,.19,.16,Alloy);
            if(I%5 && I!=9)
                K.Quad(Brace,Polar(4.32,A+15.,Deck+2.46),Polar(1.37,A+15.,Deck+4.23),Tip,Putty);
        }
    }

    for(int I=0;I<16;++I)
    {
        const double A=I*22.5;
        K.Frame(V::ZeroVector,A);
        if(I%4==0) Socket(K,8.52);
        if(I%4==2)
        {
            Plinth(K,V(7.84,0,.17),3.37,3.25,3.65,.43,Putty,.19);
            Bay(K,V(9.38,0,.22),2.02,2.52,8);
            K.Box(V(8.43,0,3.96),V(1.86,2.14,.32),Dark);
            for(int J=0;J<6;++J) K.Box(V(7.78+.25*J,0,4.14),V(.116,1.82,.11),Alloy);
        }
        // External load paths in warm ceramic, with a central recessed slot.
        const bool Braced=I%2!=0;
        if(Braced)
        {
            const uint32 Paint=I%4==1?Bone:Ceramic;
            Plinth(K,V(8.19,0,.16),2.58,2.43,2.17,.23,Iron,.17);
            Plinth(K,V(7.97,0,2.32),2.59,2.1,1.28,.21,Oxide,.14);
            K.Beam(V(8.36,0,3.08),V(6.26,0,7.05),1.87,1.14,Paint);
            K.Beam(V(8.79,0,3.52),V(6.81,0,7.24),.83,.41,Dark);
            K.Beam(V(8.98,0,3.58),V(7.02,0,7.29),.3,.15,Copper);
            for(int Side:{-1,1})
            {
                const double S=.83*Side;
                K.Beam(V(8.75,S,3.45),V(6.71,S,7.25),.22,.31,Iron);
                Riser(K,V(7.53,Side*1.14,.23),V(6.28,Side*1.14,6.85),.133,Copper);
            }
            Louvre(K,V(9.43,0,1.19),1.42,1.33,6);
            K.Box(V(9.29,0,2.53),V(.14,1.12,.088),I%4==1?Cyan:Amber);
        }
        else
        {
            K.Beam(V(8.12,0,4.61),V(6.45,0,6.99),2.38,.63,Iron);
            for(int Side:{-1,1}) K.Beam(V(8.15,Side*.96,4.84),V(6.82,Side*.96,7.08),.21,.17,Bone);
            K.Beam(V(8.17,0,5.24),V(6.99,0,6.96),1.41,.148,Black);
            for(int J=0;J<6;++J) K.Box(V(8.15-.19*J,0,5.49+.278*J),V(.145,1.29,.127),Alloy);
        }
        K.Beam(V(6.22,0,7.53),V(5.43,0,Deck-.44),1.99,.26,I%2?Ceramic:Alloy);
        for(int Side:{-1,1})
            K.Beam(V(6.33,Side*1.04,7.58),V(5.55,Side*1.04,Deck-.44),.131,.22,Dark);
        if(I%2==0)
        {
            K.Beam(V(6.29,0,7.78),V(5.69,0,Deck-.66),.98,.14,Black);
            for(int Side:{-1,1})
            {
                const double Y=Side*.33;
                Riser(K,V(6.44,Y,7.69),V(5.81,Y,Deck-.52),.145,Side>0?Copper:Alloy);
            }
        }
        else
        {
            // Stacked avionics drawers under the observation ring.
            const double Gap=Deck-8.22;
            K.Beam(V(6.39,0,7.69),V(5.66,0,Deck-.55),1.69,.122,Iron);
            for(int J=0;J<2;++J)
            {
                const double F=.28+J*.45;
                Hatch(K,V(6.46-.73*F,0,7.69+Gap*F),1.52,Gap*.406,J?Putty:Ceramic);
            }
            K.Box(V(6.49,0,7.86),V(.19,1.61,.12),Oxide);
        }
        if(Level)
        {
            K.Beam(V(6.07,0,Deck+1.82),V(4.81,0,Deck+2.34),.22,.15,Iron);
            K.Box(V(5.94,0,Deck+1.89),V(.39,.46,.18),I%2?Ceramic:Alloy);
        }
        if(Level && I%2==0)
        {
            K.Frame(V::ZeroVector,A+11.25);
            ReturnLine(K,V(4.66,-.71,Deck+2.32),V(4.66,.71,Deck+2.32),Up*.44,.114,Copper);
            K.Frame(V::ZeroVector,A);
        }
        if(I%4==3 || (I%2 && Level>=10))
        {
            Plinth(K,V(6.06,0,7.27),1.6,2.1,.53,.27,Iron);
            Condenser(K,V(6.12,0,7.77),.65);
        }
        if((I%4==0 && (Level || I==0 || I==4)) || (I%4==2 && Level>=5))
        {
            // Folded comms spires brace the pressure shell, not the glazing.
            V Foot(6.28,0,7.11);
            const double Spire=!Level?7.46:I==0?11.92:I==12?10.4:7.26;
            K.Drum(Foot,.62,.27,2.82,Alloy,8);
            K.Drum(Foot+Up*2.82,.25,.215,2.89,Iron,8);
            K.Beam(Foot+V(.34,0,.22),Foot+V(0,0,5.61),.155,.24,Ceramic);
            Post(K,Foot+Up*5.68,Spire-5.68);
            if(Level && (I==0 || I==12))
            {
                for(int Side:{-1,1})
                    K.Beam(Foot+V(.39,.56*Side,3.8),Foot+V(.09,0,Spire-1.42),.14,.13,Alloy);
                for(int J=0;J<5;++J)
                {
                    const double Z=J*.82+5.73,W=1.15-J*.17;
                    K.Beam(Foot+V(.3,-W*.5,Z),Foot+V(.3,W*.5,Z+.82),.11,.095,Steel);
                    K.Box(Foot+V(.25,0,Z),V(.25,W,.113),J%2?Oxide:Putty);
                }
            }
        }
        if(Level>=12 && I%2==0)
            K.Box(V(6.29,0,Deck+.52),V(.22,.37,1.27),Ceramic);
    }
}

// Construction moves from the dock and core girders to an enclosed warehouse
// with stacked doors and a crane carrying a latched cargo pallet.
void Logistics(FKit& K,int Level,double Lift)
{
    const double Roof=7.6+Lift;
    Plinth(K,V(-.6,0,.14),8.64,8.29,2.56,.68,Alloy);
    if(Level) Plinth(K,V(-.71,0,2.67),7.92,7.63,Roof-2.67,.46,Iron);
    for(int Row=0;Row<(Level?3:2);++Row)
    {
        const double Z=.29+Row*(Roof-.41)/3.,H=(Roof-.41)/3.-.16;
        for(int Side:{-1,1})
        {
            for(int I=0;I<4;++I)
            {
                const double X=-3.61+I*1.96;
                if(!Level && ((Row==1 && I!=3) || (!Row && Side==1 && I==0))) continue;
                K.Box(V(X,Side*3.93,Z+H*.5),V(1.88,.75,H),I==Row?Oxide:Ceramic);
                K.Box(V(X,Side*4.32,Z+.54*H),V(1.47,.08,H*.62),Alloy);
                for(int J=-2;J<=2;++J)
                    K.Box(V(X+.283*J,Side*4.41,Z+.54*H),V(.118,.136,H*.56),Steel);
                K.Box(V(X+.5,Side*4.43,Z+.14*H),V(.28,.071,.078),Row?Brass:Amber);
            }
            K.Box(V(-.61,Side*4.03,Z+H+.09),V(8.22,.91,.133),Dark);
        }
    }
    for(int Side:{-1,1})
    {
        for(int I=0;I<5;++I)
        {
            K.Box(V(-4.59+I*1.96,Side*4.02,Roof*.51),V(.146,.72,Roof),I%2?Iron:Putty);
            if(!Level && I<4)
                K.Beam(V(-4.59+I*1.96,Side*4.13,Roof*.43),V(-2.63+I*1.96,Side*4.13,Roof),.17,.174,Copper);
        }
        K.Box(V(-.62,Side*4.08,Roof),V(8.46,.65,.36),Dark);
        K.Box(V(-.68,Side*4.08,Roof+.18),V(8.9,.26,.23),Putty);
        for(double X:{-4.1,2.75})
            K.Beam(V(X-.33,Side*4.38,.17),V(X,Side*4.26,Roof),.25,.31,Iron);
        ReturnLine(K,V(-4.42,Side*3.82,1.05),V(-4.42,Side*3.82,Roof-.25),
            V(-.87,Side*.638,0),.188,Oxide);
        K.Box(V(-4.49,Side*4.16,Roof*.48),V(.429,.79,Roof*.87),Putty);
        K.Box(V(-4.72,Side*4.16,Roof*.53),V(.14,.873,.68),Iron);
        K.Box(V(-4.8,Side*4.16,Roof*.53),V(.159,.56,.183),Brass);
        Riser(K,V(-4.19,Side*4.514,Roof-.219),V(3.43,Side*4.514,Roof-.219),.149,Steel,5);
        if(Level) for(int Row=0;Row<3;++Row)
        {
            K.Box(V(-4.74,Side*1.79,1.31+Row*2.05),V(.3,3.31,1.95),Row==0?Iron:Putty);
            K.Box(V(-4.919,Side*1.79,1.31+Row*2.05),V(.13,2.78,1.329),Iron);
            for(int J=0;J<4;++J)
                K.Box(V(-5.,Side*1.79,.891+Row*2.05+J*.291),V(.119,2.61,.136),Steel);
        }
    }
    // A transverse gantry on rails, operable while the roof is still open.
    for(int I=0;I<6;++I)
    {
        const double X=-4.06+1.38*I;
        K.Box(V(X,0,Roof),V(.15,8.13,.42),Iron);
        if(!Level && I>1) continue;
        K.Box(V(X,0,Roof),V(1.28,7.7,.32),I%2?Putty:Ceramic);
        K.Box(V(X,0,Roof+.17),V(1.03,4.36,.17),I==2?Glass:Alloy);
        for(int J=0;J<4;++J)
            K.Box(V(X,1.73-J*1.12,Roof+.25),V(1.03,.095,.15),Iron);
    }
    const double Gantry=Level?1.69:-1.64;
    for(int Side:{-1,1})
    {
        K.Box(V(Gantry,Side*4.08,Roof+.47),V(1.72,.55,.42),Black);
        K.Beam(V(Gantry-.63,Side*4.08,Roof+.55),V(Gantry+.33,Side*4.08,Roof+2.07),.51,.49,Copper);
        K.Beam(V(Gantry+.67,Side*4.08,Roof+.55),V(Gantry+.24,Side*4.08,Roof+2.07),.51,.45,Putty);
        K.Box(V(Gantry+.3,Side*4.16,Roof+2.37),V(.24,.22,.185),Amber);
    }
    K.Box(V(Gantry+.24,0,Roof+2.08),V(.91,9.21,.48),Copper);
    K.Box(V(Gantry+.24,0,Roof+2.32),V(.46,9.21,.13),Dark);
    K.Box(V(Gantry+.25,-1.13,Roof+2.16),V(1.08,1.77,.75),Iron);
    K.Box(V(Gantry+.25,-1.13,Roof+2.54),V(.821,1.22,.19),Alloy);
    for(int J=0;J<6;++J) K.Box(V(Gantry+.25,-1.59+J*.172,Roof+2.65),V(.71,.086,.173),Putty);
    for(int Side:{-1,1})
    {
        K.Beam(V(Gantry+.23,-1.12+Side*.45,Roof+2.02),V(Gantry+.23,-1.12+Side*.45,Level?Roof+.34:1.6),.04,.04,Dark);
        K.Box(V(Gantry+.21,Side*4.52,Roof+1.81),V(.919,.24,.971),Dark);
        K.Box(V(Gantry+.19,Side*4.65,Roof+1.79),V(.734,.172,.677),Alloy);
        K.Box(V(Gantry+.19,Side*4.73,Roof+1.79),V(.399,.113,.293),Brass);
        for(int J=0;J<3;++J)
            K.Beam(V(Gantry-.654+J*.198,Side*4.08,Roof+1.+J*.283),
                V(Gantry+.672-J*.137,Side*4.08,Roof+1.+J*.283),.179,.122,Dark);
    }
    if(Level)
    {
        for(int J=0;J<2;++J)
            Condenser(K,V(-3.23,1.43-J*2.86,Roof+.21),1.06);
        for(int J=0;J<Level/5;++J)
            K.Box(V(-1.6+J*.65,-2.84,Roof+.32),V(.56,1.04,.69),Alloy);
    }
    for(int Side:{-1,1})
    {
        const double Y=Side*3.24;
        K.Box(V(3.96,Y,1.41),V(1.1,2.96,2.54),Alloy);
        Bay(K,V(4.55,Y,.2),1.76,2.22,7);
        Riser(K,V(3.44,Y,2.79),V(3.44,Y,Roof-.47),.17,Copper);
    }
    if(!Level)
    {
        K.Box(V(Gantry+.23,-1.12,1.09),V(1.68,2.53,1.04),Oxide);
        for(int I=0;I<3;++I)
            K.Box(V(1.62,1.24,.77+I*1.17),V(2.94,1.53,1.12),I==1?Iron:Putty);
    }
}

// Reinforced fabrication vault with curved roof ribs, rear exhaust stacks,
// pressure door, side plant rooms and amber heat sinks.
void Foundry(FKit& K,int Level,double Lift)
{
    const double H=Level?5.68+Lift:4.76;
    Plinth(K,V(-.18,0,.12),8.65,8.35,H-.12,.51,Alloy,.21);
    for(int Side:{-1,1})
    {
        const double Y=Side*4.28;
        K.Box(V(-.2,Y,H*.47),V(7.71,.66,H*.82),Dark);
        for(int I=0;I<5;++I)
        {
            const double X=I*1.52-3.27;
            K.Box(V(X,Y,H*.39),V(1.38,1.27,H*.69),I%2?Ceramic:Putty);
            K.Box(V(X,Y+Side*.61,H*.51),V(.97,.14,H*.26),Black);
            for(int J=0;J<4;++J)
                K.Box(V(X,Y+Side*.73,H*(.418+J*.061)),V(.98,.15,H*.029),Alloy);
            K.Beam(V(X,Y+Side*.56,H*.732),V(X,Y-Side*.39,H*1.02),.97,.28,Oxide);
        }
        Riser(K,V(-4.05,Y,H*.84),V(3.69,Y,H*.84),.175,Copper,7);
    }

    auto Vault=[&](double X,int I,double Offset)
    {
        const double Arc=I*Tau/32.;
        return V(X,-(3.93+Offset)*FMath::Cos(Arc),H+(3.23+Offset)*FMath::Sin(Arc));
    };
    for(int I=0;I<16;++I)
    {
        if(Level || I<5 || I>=12)
        {
            // Alternating seam courses cap the shell.
            const uint32 Ink=I==4 || I==11?Oxide:(I>=7 && I<=8)?Dark:Putty;
            K.Quad(Vault(-4.46,I,0),Vault(4.09,I,0),Vault(4.09,I+1,0),Vault(-4.46,I+1,0),Ink);
        }
        for(int Side:{-1,1})
        {
            const double X=Side>0?4.08:-4.41;
            V A=Vault(X,I,0),B=Vault(X,I+1,0);
            if(Side>0) K.Tri(V(X,0,H),B,A,Alloy);
            else K.Tri(V(X,0,H),A,B,Alloy);
        }
        for(int Rib=0;Rib<7;++Rib)
        {
            if(!Level && Rib>1 && Rib<6 && I>3+Rib%3 && I<13-Rib%2) continue;
            const double X=-4.35+Rib*1.4;
            K.Beam(Vault(X,I,.079),Vault(X,I+1,.079),.174,.24,Rib==0 || Rib==6?Iron:Ceramic);
        }
    }
}

void FoundryPlant(FKit& K,int Level,double Lift,double A)
{
    const double H=Level?5.68+Lift:4.76;
    K.Frame(V::ZeroVector,A+180.);
    Bay(K,V(4.56,0,.23),5.87,H-.52,10);
    Louvre(K,V(4.49,0,H+1.06),4.09,1.42,5);
    for(int Side:{-1,1})
    {
        K.Box(V(4.55,3.54*Side,H*.5),V(.42,.33,H),Iron);
        ReturnLine(K,V(4.31,Side*3.59,.67),V(4.31,Side*3.59,H-.45),V(.71,0,0),.14,Copper);
    }
    K.Frame(V::ZeroVector,A);
    K.Box(V(4.09,0,H+1.17),V(.27,4.49,1.95),Iron);
    Louvre(K,V(4.23,0,H+1.06),4.09,1.42,5);
    // Blast facings, coolant returns and a shielded duct header that rises
    // above the elevated walk. Leave the dock throat free up to 5.4 m.
    K.Box(V(4.14,0,H+2.01),V(.28,3.96,.21),Ceramic);
    K.Box(V(4.15,0,H+2.44),V(.29,1.65,.53),Dark);
    for(int I=-2;I<=2;++I)
        K.Box(V(4.34,.265*I,H+2.45),V(.14,.126,.31),I==0?Amber:Copper);
    K.Box(V(4.12,0,H-.21),V(.31,7.77,.44),Iron);
    if(Level)
    {
        K.Box(V(4.135,0,(5.38+H)*.5),V(.31,3.52,H-5.38),Putty);
        ReturnLine(K,V(4.02,-2.36,H-.27),V(4.02,2.36,H-.27),V(.57,0,0),.142,Oxide);
        if(H>6.55) Louvre(K,V(4.319,0,(5.22+H)*.5),2.71,H-5.96,4);
    }
    for(int Side:{-1,1})
    {
        const double Y=Side*2.85;
        K.Box(V(4.16,Y,(H+2.83)*.5),V(.31,1.96,H-2.85),Alloy);
        K.Box(V(4.16,Y,H+.54),V(.22,1.21,1.14),Oxide);
        Hatch(K,V(4.376,Y,H-1.11),1.27,1.33,Ceramic);
        if(H>6.38) Hatch(K,V(4.376,Y,3.94),1.27,1.49,Putty);
        for(int J=0;J<2;++J)
        {
            const double Offset=Side*(1.9+.313*J);
            ReturnLine(K,V(4.08,Offset,1.06),V(4.08,Offset,H+1.78),V(.71,0,0),.123,J?Copper:Steel);
        }
        K.Box(V(4.03,Side*3.78,H*.504),V(.41,.34,H-.07),Iron);
        K.Box(V(4.29,Side*3.78,H*.47),V(.172,.171,H*.82),Oxide);
        K.Beam(V(4.21,Side*3.77,H-.23),V(4.21,Side*2.36,H+1.79),.22,.19,Ceramic);
        for(int J=0;J<4;++J)
            K.Box(V(4.37,Side*(2.54+.19*J),H+.61),V(.31,.1,.79),Steel);
        const int N=Level>=10?2:1;
        for(int J=0;J<N;++J)
        {
            const V P(-2.87+J*1.44,Side*3.06,0);
            const double Top=H+5.73-J*.9;
            K.Drum(P+Up*H,.79,.55,Top-H,Iron,12);
            for(int I=0;I<4;++I)
                K.Drum(P+Up*(Top-2.85+.68*I),.654,.667,.19,I==2?Copper:Alloy,12);
            K.Drum(P+Up*(Top-.56),.62,.71,.56,Ceramic,12);
            K.Drum(P+Up*Top,.548,.548,.045,Black,12);
            K.Band(P+Up*(Top+.05),.39,.45,Amber,12);
        }
        Bay(K,V(4.19,3.04*Side,.2),1.69,2.52,6);
        ReturnLine(K,V(-2.87,Side*3.42,H+2.15),V(-2.87,Side*3.42,H+4.66),
            V(0,Side*.69,0),.141,Copper);
        Riser(K,V(-2.87,Side*3.06,H+1.95),V(2.84,Side*3.06,H+1.95),.193,Steel,5);
        for(int J=0;J<4;++J)
        {
            const double X=.24+J;
            K.Box(V(X,Side*2.35,H+2.6),V(.69,1.67,.85),Iron);
            K.Box(V(X,Side*2.35,H+3.035),V(.39,1.25,.04),J%2?Copper:Oxide);
        }
    }
    if(Level)
    {
        K.Box(V(.18,0,H+3.45),V(7.19,1.7,.32),Dark);
        for(int I=0;I<11;++I)
            K.Box(V(-2.95+I*.617,0,H+3.67),V(.369,1.61,.21),I%3?Steel:Putty);
        for(int I=0;I<Level/5;++I) K.Box(V(-2.61+I*1.89,0,H+3.88),V(.3,.57,.17),Amber);
    }
}

void ArrayTower(FKit& K,int Level,double Lift,double A)
{
    const double Shaft=Level?8.23+Lift:6.42;
    K.Drum(Up*.16,5.55,4.52,2.7,Iron,16);
    K.Drum(Up*2.86,4.52,4.55,.18,Copper,16);
    K.Drum(Up*3.04,4.37,3.12,Shaft-3.04,Dark,12);
    for(int I=0;I<12;++I)
    {
        const double Az=A+30.*I;
        K.Frame(V::ZeroVector,Az);
        K.Beam(V(5.18,0,.32),V(4.17,0,3.23),1.79,.65,I%3?Putty:Alloy);
        if(I%3!=0) Louvre(K,V(5.066,0,1.36),1.14,1.13,5);
        K.Beam(V(4.14,0,3.14),V(3.06,0,Shaft),1.47,.37,I%3?Ceramic:Alloy);
        K.Beam(V(4.23,.81,3.06),V(3.19,.81,Shaft),.16,.33,Iron);
        K.Beam(V(4.24,0,3.2),V(3.26,0,Shaft-.22),.67,.22,Dark);
        if(I%2==1)
            Riser(K,V(4.53,0,3.04),V(3.38,0,Shaft),.093,Copper);
        else
        {
            ReturnLine(K,V(4.08,0,3.18),V(3.01,0,Shaft-.24),V(.711,0,0),.19,Copper);
            K.Box(V(4.47,0,3.42),V(.62,.67,.53),Alloy);
        }
        K.Box(V(4.32,0,3.03),V(.68,1.38,.22),Iron);
    }
    K.Frame(V::ZeroVector,A);
    K.Drum(Up*(Shaft-.31),3.24,4.02,.58,Steel,16);
    if(!Level)
    {
        K.Drum(Up*(Shaft+.28),3.97,3.95,.22,Oxide,16);
        for(int I=0;I<8;++I)
        {
            const V P=Polar(3.53,I*45.,Shaft+.5);
            K.Beam(P,P+Up*2.,.19,.19,Iron);
            K.Beam(P+Up*2.,Polar(3.53,(I+1)*45.,Shaft+.5),.09,.13,Alloy);
            K.Beam(P+Up*2.,Polar(3.53,(I+1)*45.,Shaft+2.5),.16,.16,Putty);
        }
        Post(K,Up*(Shaft+.46),1.94);
        return;
    }
    Observatory(K,4.33,Shaft+.51,1.77,24,Level);
    K.Drum(Up*(Shaft+2.65),4.31,3.66,.57,Ceramic,24);
    K.Drum(Up*(Shaft+3.22),3.76,3.75,.26,Iron,24);
    K.Drum(Up*(Shaft+3.48),1.98,1.17,.69,Steel,16);
    K.Drum(Up*(Shaft+4.17),1.24,1.24,.20,Dark,16);
    K.Band(Up*(Shaft+3.49),2.85,3.32,Copper,24);
    K.Drum(Up*(Shaft+3.762),1.729,1.689,.087,Dark,24);
    K.Drum(Up*(Shaft+3.994),1.452,1.402,.09,Copper,24);
    for(int I=0;I<8;++I)
    {
        K.Box(Polar(2.799,I*45.,Shaft+3.512),V(1.61,.36,.19),Steel,I*45.);
        K.Box(Polar(2.71,I*45.,Shaft+3.631),V(.476,.273,.08),Iron,I*45.);
        K.Box(Polar(3.699,I*45.,Shaft+3.264),V(.39,.38,.178),Iron,I*45.);
        K.Box(Polar(3.78,I*45.,Shaft+2.98),V(1.22,.58,.64),Alloy,I*45.);
        if(I%2 && Level>=5)
            K.Box(Polar(3.97,I*45.,Shaft+3.32),V(.58,.26,.074),Amber,I*45.);
        K.Box(Polar(3.85,I*45.,Shaft+1.35),V(1.61,.34,1.96),Putty,I*45.);
    }
}

// Laboratory pressure sphere, separated sample annexes and upright cryogenic
// reservoirs. The closed dome is assembled only after commissioning.
void Biolab(FKit& K,int Level,double Lift,double A)
{
    const double Crown=Level?8.03+Lift:5.22;
    K.Drum(Up*.14,4.62,4.11,2.74,Putty,24);
    K.Drum(Up*2.88,4.09,3.95,Crown-2.88,Iron,24);
    for(int I=0;I<16;++I)
    {
        K.Frame(V::ZeroVector,A+I*22.5);
        K.Beam(V(4.1,0,2.94),V(3.98,0,Crown-.22),1.31,.27,I%4?Ceramic:Alloy);
        K.Beam(V(4.14,.72,2.93),V(4.04,.72,Crown-.22),.18,.19,Dark);
        if(I%2) K.Box(V(4.145,0,Crown-.78),V(.121,1.16,.36),I%4==1?IceGlass:Glass);
        if(Level && I%2==0)
        {
            const double Gap=Crown-3.18;
            Hatch(K,V(4.25,0,3.11+Gap*.61),1.22,Gap*.57,Patina);
            K.Box(V(4.27,0,3.27+Gap*.204),V(.167,1.18,.118),Copper);
        }
    }
    K.Frame(V::ZeroVector,A);
    K.Drum(Up*(Crown-.26),4.26,4.49,.34,Iron,32);
    K.Drum(Up*(Crown+.08),4.35,4.28,.25,Putty,32);
    if(Level)
    {
        K.Drum(Up*(Crown+.33),4.12,4.12,.34,Glass,32);
        Canopy(K,Up*(Crown+.67),4.22,3.58,30,6,Ceramic);
        for(int J=0;J<2+Level/5;++J) K.Box(Polar(4.21,J*60.,Crown+.49),V(.16,.88,.128),Cyan,J*60.);
    }
    else
    {
        for(int J=0;J<16;++J)
        {
            auto Pt=[&](int B){return Polar(4.07*FMath::Cos(B*.26),J*22.5,Crown+.32+3.25*FMath::Sin(B*.26));};
            for(int I=0;I<(J>=7 && J<13 ? J%3+1 : 5);++I) K.Beam(Pt(I),Pt(I+1),.124,.142,J%4?Alloy:Copper);
        }
        K.Drum(Up*(Crown+3.41),1.22,1.21,.19,Iron,16);
        K.Drum(Up*(Crown+.33),3.58,3.58,.27,Black,24);
        for(int J=0;J<3;++J) Condenser(K,Polar(1.64,120.*J,Crown+.59),1.18);
    }
    for(int Side:{-1,1})
    {
        const V C(.35,Side*4.66,0);
        const double Z=Level?4.04+Lift*.6:2.55;
        K.Drum(C+Up*.15,2.16,2.07,Z-.15,Steel,16);
        K.Drum(C+Up*Z,2.19,2.17,.26,Dark,16);
        Canopy(K,C+Up*(Z+.26),2.14,1.91,18,4,Putty);
        for(int I=0;I<6;++I)
        {
            const double Angle=Side*(19.+I*27.);
            K.Box(C+Polar(2.07,Angle,Z*.51),V(.32,.844,Z*.87),I%2?Ceramic:Putty,Angle);
            K.Box(C+Polar(2.26,Angle,Z*.69),V(.076,.77,.44),Glass,Angle);
        }
        for(int I=0;I<2;++I)
        {
            const V P(-4.55,Side*(1.12+I*2.15),0);
            const double Top=(Level?6.28+Lift:4.65)-I*.84;
            K.Drum(P+Up*.14,.91,.94,Top,Alloy,12);
            for(int J=0;J<3;++J)
                K.Drum(P+Up*(.44+J*Top*.395),1.,1.,.23,J==2?Copper:Dark,12);
            K.Drum(P+Up*(Top+.14),.88,.5,.5,Ceramic,12);
            K.Drum(P+Up*(Top+.62),.288,.314,.162,Iron,8);
            K.Drum(P+Up*(Top+.775),.198,.192,.095,Steel,8);
            ReturnLine(K,P+V(-.71,0,.63),P+V(-.71,0,Top-.53),V(-.584,0,0),.11,Copper);
            K.Box(P+V(-.949,0,Top*.56),V(.349,.947,1.09),Alloy);
            K.Box(P+V(-1.144,0,Top*.57),V(.089,.869,.534),Oxide);
            K.Box(P+V(-1.19,0,Top*.55),V(.069,.741,.161),White);
            Riser(K,P+Up*(Top+.6),P+V(1.99,0,Top+.6),.113,Patina);
        }
    }
}

// Flush stamped plates. One-sided details carry the inspection marks and
// fasteners without paying for the back face on every repeated fence panel.
void ArmourFace(FKit& K,int Side,int Index,double H)
{
    auto Plate=[&](double X,double Y,double Z,double W,double D,uint32 Paint)
    {
        const V C(Side*X,Y,Z),U(0,Side*.5*W,0),WZ(0,0,D*.5);
        K.Quad(C-U-WZ,C+U-WZ,C+U+WZ,C-U+WZ,Paint);
    };
    for(int J=-1;J<=1;++J)
    {
        const double Y=1.35*J;
        Plate(1.026,Y,H*.74,.97,H*.135,J?Alloy:Dark);
        Plate(1.034,Y,H*.75,.87,H*.082,J?Iron:Copper);
        Plate(1.026,Y+.35,H*.596,.27,.078,Iron);
    }
    Plate(.752,0,H*.197,4.32,.25,Black);
    Plate(.768,0,H*.215,4.07,.062,Steel);
    if(Index%2)
    {
        K.Box(V(1.069*Side,Side*1.98,H*.51),V(.29,.284,H*.867),Iron);
        K.Box(V(1.264*Side,Side*1.98,H*.614),V(.113,.203,.77),Copper);
    }
}

// Separate reinforced perimeter sections expose a utility trench and the
// expansion joints. Four functioning gates straddle the radial access roads.
void Perimeter(FKit& K,int Level)
{
    const double H=Level?2.16+Level*.086:.85;
    for(int I=0;I<40;++I)
    {
        const double A=9.*I;
        K.Frame(Polar(34.,A),A);
        if(I%10==5)
        {
            for(int Side:{-1,1})
            {
                const double Y=Side*3.18;
                Plinth(K,V(0,Y,-.12),3.94,1.52,H+2.32,.25,Iron,.19);
                K.Box(V(.24,Y,H+2.31),V(3.12,1.55,.32),Putty);
                K.Box(V(-.54,Y,H+1.),V(1.48,1.78,1.93),Alloy);
                K.Box(V(-1.29,Y,H+1.41),V(.19,1.52,.62),Glass);
                K.Box(V(-1.38,Y,H+.88),V(.11,.64,.117),Amber);
                K.Box(V(1.19,Y,H+1.38),V(1.41,1.41,1.84),Alloy);
                Louvre(K,V(1.92,Y,H+1.39),1.01,1.06,5);
                K.Box(V(1.96,Y,H+2.16),V(.11,.79,.146),Amber);
                Hatch(K,V(1.89,Y,H*.48),1.04,H*.76,Ceramic);
                K.Box(V(-1.88,Y,H*.5),V(.144,.93,H*.93),Alloy);
                ReturnLine(K,V(-1.74,Y,.27),V(-1.74,Y,H+.51),V(-.51,0,0),.146,Copper);
                for(int J=-2;J<=2;++J)
                    K.Box(V(.83+J*.371,Y,H+2.49),V(.185,1.22,.136),Iron);
                if(Level) Post(K,V(.38,Y,H+2.42),1.57);
            }
            if(Level)
            {
                K.Box(V(0,0,H+1.74),V(1.89,6.45,.66),Black);
                K.Box(V(0,0,H+2.12),V(2.07,6.42,.19),Ceramic);
                ReturnLine(K,V(0,-2.61,H+2.11),V(0,2.61,H+2.11),Up*.46,.171,Steel);
                for(int Side:{-1,1})
                {
                    K.Box(V(Side,0,H+1.69),V(.14,3.8,.26),Iron);
                    K.Box(V(Side*1.08,0,H+1.74),V(.13,2.77,.092),Cyan);
                    K.Beam(V(0,2.48*Side,H+.44),V(0,1.44*Side,H+1.61),.65,.346,Iron);
                }
            }
            continue;
        }
        if(!Level && (I%10==2 || I==21 || I==23 || I==37))
        {
            // Fractured wall bays expose the underground raceway.
            K.Box(V(0,0,.127),V(1.46,5.18,.25),Soot);
            for(int Side:{-1,1})
            {
                const V Foot(.39*Side,Side*2.39,.18),Tip(.6*Side,Side*1.72,.92+.23*Side);
                K.Beam(Foot,Tip,.49,.42,Alloy);
                K.Beam(Tip,Tip+V(.32,-.53*Side,.31),.063,.065,Copper);
                K.Beam(Foot,V(.13*Side,.42*Side,.33),.47,.21,Putty);
                K.Beam(V(-.2,2.7*Side,.97),V(-.64,.58*Side,.38),.15,.16,Oxide);
            }
            K.Box(V(.18,-.34,.328),V(.63,1.06,.28),Iron,27.);
            continue;
        }
        // Mitre ends meet tangentially. Pier feet hide the small expansion gap.
        K.Box(V(0,0,H*.5-.056),V(1.46,5.25,H+.136),Iron);
        K.Box(V(0,0,H+.072),V(1.64,5.26,.19),Alloy);
        K.Box(V(0,0,H+.19),V(.85,5.24,.104),Soot);
        if(I%2==0)
        {
            Tube(K,V(0,-2.68,H+.31),V(0,2.68,H+.31),.167,Copper,6);
            K.Box(V(0,0,H+.347),V(.97,.34,.312),Alloy);
        }
        else
            K.Box(V(0,0,H+.282),V(.53,5.26,.109),Alloy);
        for(int Side:{-1,1})
        {
            const double X=.76*Side;
            K.Box(V(X,0,H*.57),V(.203,4.87,H*.53),I%3?Putty:Alloy);
            K.Box(V(X,0,H+.24),V(.23,5.28,.25),Iron);
            K.Box(V(X,Side*2.52,H*.55),V(.658,.49,H*1.17),Ceramic);
            K.Beam(V(X*1.58,Side*2.51,.05),V(X*1.11,Side*2.51,H),.45,.42,Alloy);
            if(Level)
            {
                K.Box(V(X*1.2,0,H*.38),V(.125,4.71,.16),Dark);
                for(int J=0;J<3;++J)
                    K.Box(V(X*1.23,1.35*(J-1),H*.71),V(.16,1.28,H*.34),J==1 && I%5==2?Oxide:Ceramic);
                K.Box(V(X*1.04,Side*2.49,H*1.16),V(.42,.28,.144),Amber);
                if(Level>=8) K.Box(V(X*.94,0,H+.61),V(.34,4.24,.66),Alloy);
                ArmourFace(K,Side,I,H);
            }
        }
        if(!Level && I%5==0)
            for(int J=0;J<3;++J) K.Box(V(.2,J-1,H+.29),V(.26,.64,.19),Copper);
    }
    const int Pieces=FrontierBase::Fort(1,Level).Guns;
    for(int I=0;I<Pieces;++I)
    {
        const double A=90.*(I%4)+(I<4?0.:I<8?23.:-23.);
        K.Frame(Polar(34.,A),A);
        K.Drum(V(0,0,-.17),2.18,1.65,H+1.27,Alloy,12);
        K.Drum(Up*(H+1.06),1.84,1.93,.36,Putty,12);
        K.Drum(Up*(H+1.42),1.64,1.64,.26,Iron,16);
        K.Drum(Up*(H+.83),1.815,1.83,.18,Copper,12);
        K.Box(V(.426,0,H+2.774),V(.589,1.04,.111),Alloy);
        Plinth(K,V(-.18,0,H+1.68),2.21,2.71,1.07,.34,Ceramic,.18);
        K.Box(V(-.716,0,H+2.83),V(.68,1.51,.29),Dark);
        K.Box(V(-.352,0,H+2.86),V(.12,.95,.146),Glass);
        for(int Side:{-1,1})
        {
            const V P(.76,Side*.64,H+2.18),End=P+V(2.86,0,.62);
            K.Box(P,V(1.04,.89,.953),Iron);
            K.Box(V(-.361,Side*1.29,H+2.18),V(1.215,.32,.422),Iron);
            K.Box(V(-.556,Side*1.46,H+2.17),V(.413,.067,.215),Oxide);
            K.Beam(P,End,.23,.26,Black);
            K.Beam(P,P+V(1.38,0,.3),.45,.445,Alloy);
            K.Beam(End-V(.39,0,.085),End,.36,.359,Steel);
            K.Box(End+V(.041,0,0),V(.094,.22,.209),Black);
        }
    }
}
} // namespace ColonyFabric

void SiteShell(FKit& K,int Site,int Level)
{
    K.Surface=1;
    if(Site==5) { ColonyFabric::Perimeter(K,Level); return; }
    ColonyFabric::Pedestal(K,Site==0);
    const double Lift=Level*.125,A=Site*90.;
    K.Frame(V::ZeroVector,A);
    switch(Site)
    {
        case 0: ColonyFabric::CommandCore(K,Level,Lift); return;
        case 1: ColonyFabric::Logistics(K,Level,Lift); break;
        case 2:
            ColonyFabric::Foundry(K,Level,Lift);
            ColonyFabric::FoundryPlant(K,Level,Lift,A);
            break;
        case 3: ColonyFabric::ArrayTower(K,Level,Lift,A); break;
        case 4: ColonyFabric::Biolab(K,Level,Lift,A); break;
        default: return;
    }
    K.Frame(V::ZeroVector,A);
    ColonyFabric::Socket(K,5.28);
}
