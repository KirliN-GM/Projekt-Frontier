#pragma once

#include "FrontierPilotKit.h"

// Bolt-on hardware sits above the skinned panels. The socket frame is
// unchanged by turning, recoil and ragdoll poses. All additions to one
// joint share a single transient vertex buffer and the existing alloy.
namespace FrontierWornKit
{
    using FrontierPilotKit::FMount;
    using FrontierPilotKit::FKit;
    using FrontierPilotKit::Cast;
    using FrontierPilotKit::Seal;
    using FrontierPilotKit::Rail;
    using FrontierPilotKit::Rim;

    struct FCut
    {
        double Depth,Width,Limb;
        uint32 Enamel,Light,Lens;
    };
    constexpr FCut Cuts[]={
        {.90,.85,.80,0x89654A,0xFFC17A,0x361C17}, // scout
        {.98,.96,.94,0x525D67,0xF06A2A,0x391911}, // assault
        {.94,.90,.88,0xAAB3AF,0x35E6DE,0x063B40}, // medic
        {1.,.98,.94,0x59697A,0x4ABFF7,0x0B2745}, // engineer
        {1.10,1.12,1.18,0x795940,0x61E5FF,0x122F3C}, // titan
        {1.,1.,1.,0x644E3C,0xFFAA2E,0x361F0B}  // breacher
    };
    constexpr uint32 Base[]={0x555F67,0x425D4D,0x445C78,0x624D6B,0x876B38,0x763B3A};
    constexpr uint32 Mod[]={0x424B54,0x7EA4C4,0x00C3A6,0xF4A239};

    // Joint-local distances to the outside of each imported shell (cm).
    // Sampled at the centre and corners of every mount on the rigged mesh.
    // Hoods, reinforced shoulders and medical equipment are asymmetrical
    // shapes, so scaling everything by body width would bury the hardware.
    struct FSurface
    {
        double Nape, Brow, Ear, Optic, Shoulder, Band, Clasp, Breast, Back;
        double Hip, Thigh, Knee, Shin, Toe, Heel;
    };
    constexpr FSurface Surfaces[]={
        {17.5,14.9,15.3,14.7, 8.9, 8.5,20.1,22.0,16.8, 13.9, 9.8,13.4, 8.4,24.3,10.8},
        {16.1,14.4,15.6,15.1,10.7,10.2,22.1,24.0,25.7, 16.6,11.8,15.2,10.2,26.2,11.6},
        {16.1,14.9,16.6,13.8, 9.5, 9.2,21.4,22.6,26.5, 14.9,10.4,14.0, 9.0,24.9,11.0},
        {16.8,18.4,17.0,18.9,16.8,10.4,23.6,25.6,26.2, 16.8,12.2,15.5,13.3,26.6,11.8},
        {17.3,17.1,18.7,17.8,18.9,11.4,26.4,30.9,28.9, 20.2,14.9,17.7,15.5,29.0,12.9},
        {15.3,13.0,14.0,13.6,11.8, 9.5,18.8,23.0,26.2, 17.4,12.8,14.0,10.9,27.0,12.0}
    };
    static_assert(sizeof(Surfaces)/sizeof(Surfaces[0])==sizeof(Cuts)/sizeof(Cuts[0]));

    // Grade controls the tooling pattern. A repaint changes enamel but leaves
    // the small ID plate and its marks legible against any of the six liveries.
    template<class Item>
    struct FPart
    {
        FKit& Kit;
        const Item& F;
        const FCut& Cut;
        const FSurface& Shell;
        const uint32 Body;
        FPart(FKit& K,const Item& Part)
            : Kit(K),F(Part),Cut(Cuts[K.Role]),Shell(Surfaces[K.Role]),
              Body(Part.Livery>0 ? Part.Color() : Base[Part.Grade<=5?Part.Grade:0]) {}

        void Panel(const FMount& M,double W,double H,double D,uint32 Color,double Heel=.84)
        {
            Kit.Plate(M,W,H,D,Color,Heel);
        }
        void Cap(const FMount& Face,double W,double H,double D)
        {
            Panel(Face.Offset(-.44),W,H,D,Seal);
            Panel(Face,W*.94,H*.94,.83,Body);
            if(!Kit.Fine) return;
            for(int32 S:{-1,1}) Kit.Bolt(Face.Offset(.03,S*W*.31,H*.31));
        }

        void Emblem(const FMount& M,double Unit)
        {
            // Vega, Orion, Sirius, Nova, Helios and Eclipse use different dies.
            const uint32 Inlay=F.Trim();
            switch(F.Grade)
            {
            case 0:
                Panel(M,Unit,Unit*.21,.48,Inlay,1.);
                break;
            case 1:
                for(int32 S:{-1,1})
                    Panel(M.Offset(0.,S*Unit*.25),Unit*.33,Unit*.32,.46,Inlay);
                break;
            case 2:
                for(int32 J=-1;J<=1;++J)
                    Panel(M.Offset(0.,J*Unit*.27),Unit*.16,Unit*(J==0?.58:.34),.49,Inlay);
                break;
            case 3:
                Kit.Disk(M,Unit*.31,.59,Inlay);
                Kit.Disk(M.Offset(.09),Unit*.18,.24,Seal);
                break;
            case 4:
                Panel(M,Unit,Unit*.22,.46,Inlay);
                Kit.Disk(M.Offset(.14),Unit*.3,.47,Inlay);
                Kit.Disk(M.Offset(.23),Unit*.17,.25,Cut.Lens);
                break;
            default:
                Kit.Disk(M,Unit*.35,.46,Inlay);
                Kit.Disk(M.Offset(.12,.078*Unit,.086*Unit),Unit*.27,.26,Seal);
                Panel(M.Offset(.17,-.08*Unit),Unit*.9,Unit*.12,.34,Inlay);
                break;
            }
        }

        void Badge(const FMount& M,double Unit)
        {
            Panel(M,1.39*Unit,1.06*Unit,.61,Cast);
            Emblem(M.Offset(.21,0.,.04*Unit),Unit*.86);
            if(!Kit.Fine)
            {
                if(F.Stars>0) Panel(M.Offset(.12,0.,-Unit*.34),Unit*F.Stars*.18,Unit*.091,.22,Rim);
                if(F.Fitting>0 && F.Fitting<=3)
                    Panel(M.Offset(.16,-Unit*.55),Unit*.12,Unit*.47,.35,Mod[F.Fitting]);
                return;
            }
            const double Width=Unit*.16;
            for(int32 J=0;J<F.Stars;++J)
                Kit.Disk(M.Offset(.16,(J-(F.Stars-1)*.5)*Width,-Unit*.34),Width*.36,.28,0xF7D387);
            if(F.Rank>0)
                Panel(M.Offset(.17,Unit*.54),Unit*.088,Unit*(.16+F.Rank*.022),.31,Cut.Light,1.);
            if(F.Fitting>0 && F.Fitting<=3) Kit.Disk(M.Offset(.16,-Unit*.53),Unit*.101,.29,Mod[F.Fitting]);
        }

        void Helmet()
        {
            // Keep the factory visor, respirator and silhouette uncovered.
            const double W=Shell.Ear;
            const double R=F.Weight==2?4.7:F.Weight==1?3.15:4.;
            for(int32 S:{-1,1})
            {
                const FMount Ear({-.8,S*(W+1.),13.5},S*91.,3.);
                Cap(Ear,R*1.72,R*2.39,4.8);
                Kit.Disk(Ear.Offset(.48),R*.75,.87,Rail);
                Kit.Disk(Ear.Offset(.66),R*.59,.42,Seal);
                Panel(Ear.Offset(.83),R*.81,.82,.39,F.Trim());
                if(Kit.Fine)
                    Kit.B.Tube(Ear.P(-1.1,S*3.,1.),FVector(8.,S*(W-.54),17.),.74,.61,Cast,8);
            }
            const FMount Crown({-Shell.Nape-1.05,0.,16.},180.,-8.);
            Cap(Crown,13.2,8.4,6.);
            Badge(Crown.Offset(.32),5.2);
            const FMount Brow({Shell.Brow+.82,0.,24.6},0.,27.);
            Panel(Brow,12.6,3.8,5.4,Body);
            Panel(Brow.Offset(.24),9.2,1.51,.64,Seal);
            Panel(Brow.Offset(.36),5.43,.57,.32,F.Trim());
            if(F.Grade>=2)
            {
                const FMount Scope({Shell.Optic+.84,-.74*W,22.4},-14.,6.);
                Panel(Scope,4.9,3.8,7.,Body);
                Kit.Lens(Scope.Offset(.8),1.47);
            }
        }

        void Harness()
        {
            const double Width=Cut.Width;
            // Keep the shell carrier clear by mounting clasps by the collar.
            for(int32 S:{-1,1})
            {
                const FMount Tab({Shell.Clasp+.84,S*14.1*Width,32.4},S*22.,18.,S*8.);
                Cap(Tab,7.8*Width,10.6,7.3);
                Panel(Tab.Offset(.25),4.5,2.1,.55,Seal);
                Panel(Tab.Offset(.49),3.7,.79,.43,F.Trim(),1.);
                if(Kit.Fine)
                    Kit.B.Tube(Tab.P(-1.,0.,3.8),FVector(10.2*Cut.Depth,S*16.8*Width,44.),1.56,1.31,Cast,9);
            }
            const FMount Lock({Shell.Breast+1.18,0.,27.3},0.,15.);
            Cap(Lock,10.3,9.,5.6);
            if(Kit.Role==2)
            {
                // Preserve the medic's turquoise rescue mark through all vests.
                Panel(Lock.Offset(.32),8.,7.78,.65,Seal);
                Panel(Lock.Offset(.64),6.5,2.1,.42,Cut.Light);
                Panel(Lock.Offset(.71),2.1,6.45,.42,Cut.Light);
            }
            else if(Kit.Role==4)
                Kit.Lens(Lock.Offset(.58),3.12);
            else Badge(Lock.Offset(.38),5.38);
            // The rear strap remains visible around a detached pack.
            const FMount Spine({-Shell.Back-1.24,0.,32.6},180.,8.);
            Panel(Spine,23.*Width,5.8,8.3,Body);
            Panel(Spine.Offset(.25),15.*Width,1.51,.57,F.Trim());
        }

        void Shoulder(int32 S)
        {
            const double W=(F.Weight==2?13.6:11.2)*Cut.Limb;
            const FMount Pauldron({-.7,S*(Shell.Shoulder+1.55),-7.4},S*87.,5.,-S*9.);
            Cap(Pauldron,W,9.,5.3);
            Badge(Pauldron.Offset(.32),5.4);
            if(F.Weight==2 || F.Grade>=3)
            {
                const FMount Flange=Pauldron.Offset(-.9,0.,-5.8);
                Panel(Flange,W*.91,3.7,4.2,Cast);
                Panel(Flange.Offset(.31),W*.65,1.16,.52,Body);
            }
        }

        void Gauntlet(int32 S)
        {
            const FMount Band({1.2,S*(Shell.Band+1.17),-14.5},S*82.,-4.);
            Cap(Band,9.3*Cut.Limb,12.2,5.1);
            if(S<0)
            {
                Panel(Band.Offset(.23),6.17,7.32,.42,Cut.Lens);
                for(int32 J=0;J<3;++J)
                    Panel(Band.Offset(.42,-J*.45,1.67-J*1.74),4.72-J*.89,.64,.34,J==2?F.Trim():Cut.Light);
            }
            else Badge(Band.Offset(.27),5.72);
        }

        void Palm(int32 S,bool Sleeve)
        {
            const FMount Cuff({0.,S*6.37,-7.1},S*90.);
            Panel(Cuff,7.1,4.7,2.9,Body);
            Panel(Cuff.Offset(.38),5.1,.86,.54,F.Trim());
            if(Sleeve)
            {
                const FMount Readout({0.,-8.3,12.4},-90.);
                Cap(Readout,8.6,10.7,5.1);
                Badge(Readout.Offset(.35),5.52);
            }
        }

        void Thigh(int32 S)
        {
            const FMount Side({2.,S*(Shell.Hip+1.14),-24.},S*85.,-3.,-S*8.);
            Cap(Side,11.*Cut.Limb,15.2,5.36);
            Panel(Side.Offset(.37,0.,-3.1),7.8,3.38,.54,Seal);
            Panel(Side.Offset(.56,0.,-3.1),5.44,1.28,.34,F.Trim(),1.);
            const FMount Front({Shell.Thigh+1.6,S*3.1,-28.},S*10.);
            Panel(Front,13.2*Cut.Limb,7.3,6.1,Body);
            if(Kit.Fine) Panel(Front.Offset(.39),7.8,.85,.62,Cast);
            if(F.Weight==2 || F.Grade>=3)
                Panel(Front.Offset(-1.,0.,-5.1),11.2*Cut.Limb,4.51,4.,Cast);
            Badge(Side.Offset(.29,0.,2.),4.86);
        }

        void Shin(int32 S)
        {
            const FMount Knee({Shell.Knee+1.56,S*.68,-3.},S*7.,13.);
            Cap(Knee,13.9*Cut.Limb,10.8,5.9);
            Badge(Knee.Offset(.33),6.42);
            const FMount Greave({Shell.Shin+1.31,S*1.14,-25.},S*7.,-4.);
            Panel(Greave,10.4*Cut.Limb,16.3,4.4,Body,.63);
            Panel(Greave.Offset(.44),4.,13.1,.94,Cast,.72);
            Panel(Greave.Offset(.69),1.17,8.16,.39,F.Trim());

            // A replaceable strip sits in the middle of the greave. Recess
            // the ends in dark collars and fasten the outer rails to the
            // plate, keeping the class colour visible between both clamps.
            for(int32 End:{-1,1})
            {
                const FMount Collar=Greave.Offset(.73,0.,End*5.13);
                Panel(Collar,2.52,1.36,.63,Seal,1.);
                Panel(Collar.Offset(.13),1.89,.58,.32,Rail,1.);
            }
            if(!Kit.Fine) return;
            for(int32 J:{-1,1})
            {
                const FMount Rib=Greave.Offset(.24,J*3.47*Cut.Limb,.82);
                Panel(Rib,1.31*Cut.Limb,10.94,.69,Cast,.87);
                for(int32 End:{-1,1}) Kit.Bolt(Rib.Offset(.03,0.,End*4.32));
            }
            // Outside edge only. The mirrored indicator clears the knee badge.
            const FMount Tag=Greave.Offset(.22,S*2.7*Cut.Limb,6.74);
            Panel(Tag,2.53*Cut.Limb,1.32,.56,Seal,1.);
            Panel(Tag.Offset(.12),1.61*Cut.Limb,.49,.28,Cut.Light,1.);
        }

        void Boot(int32 S)
        {
            // The longest shell needs extra clearance at full toe-off.
            const FMount Toe({Shell.Toe+1.09,S*.47,Kit.Role==4?-8.96:-9.6},S*4.,16.);
            Panel(Toe,13.4*Cut.Limb,5.4,5.8,Body);
            const FMount Heel({-Shell.Heel-1.03,0.,-8.1},180.);
            Panel(Heel,13.5*Cut.Limb,7.2,5.,Body);
            Panel(Heel.Offset(.32),8.6*Cut.Limb,1.4,.51,F.Trim());

            // Keep the new hardware above the tread. The heel and toe attach
            // to the ankle, so the profile follows the existing sole solver.
            Panel(Toe.Offset(.29,0.,-.92),10.42*Cut.Limb,1.33,.68,Seal,1.);
            Panel(Toe.Offset(.44,0.,-.92),7.51*Cut.Limb,.56,.31,Rail,1.);
            for(int32 J:{-1,1})
            {
                const FMount Clip=Heel.Offset(.28,J*5.01*Cut.Limb,.23);
                Panel(Clip,1.72*Cut.Limb,4.52,.68,Cast,.94);
                if(Kit.Fine)
                {
                    for(int32 End:{-1,1}) Kit.Bolt(Clip.Offset(.02,0.,End*1.36));
                    Kit.Bolt(Toe.Offset(.04,J*4.82*Cut.Limb,.91));
                }
            }
            if(!Kit.Fine) return;
            for(int32 J=-1;J<=1;++J)
                Panel(Toe.Offset(.19,J*1.47*Cut.Limb,.98),.82*Cut.Limb,1.48,.45,Cast,.63);

            // Lateral ratchet recessed into a heel bridge. The inner side
            // stays smooth so the boots can pass each other while strafing.
            const double Width=9.6*Cut.Limb;
            const FMount Ratchet({-Shell.Heel+2.25,S*Width,-6.87},S*90.);
            Panel(Ratchet,8.3,5.86,Width-3.4,Body,.79);
            Kit.Disk(Ratchet.Offset(.33),2.61,.68,Seal);
            Kit.Disk(Ratchet.Offset(.62),2.14,.48,Rail);
            Kit.Disk(Ratchet.Offset(.81),1.61,.38,Cast);
            Kit.Bolt(Ratchet.Offset(.85));
            for(int32 J:{-1,1})
                Panel(Ratchet.Offset(.99,J*1.12),.37,1.27,.36,Cut.Light,1.);
        }

        void Pack()
        {
            const double W=Cut.Width*(F.Weight==1?19.1:F.Weight==2?26.4:23.6);
            const double H=F.Weight==1?24.:30.;
            const FMount Back({-Shell.Back-(F.Weight==1?7.:9.),0.,22.},180.);
            Cap(Back,W,H,16.);
            const FMount Door=Back.Offset(.76,0.,.23*H);
            Panel(Door,W*.8,H*.33,1.44,Cast);
            Badge(Door.Offset(.42),7.5);
            for(int32 J=0;J<(Kit.Fine?4:2);++J)
                Panel(Back.Offset(.4,0.,-H*.093-J*2.12),W*(.55-J*.045),1.28,.81,Seal);
            for(int32 S:{-1,1})
            {
                const FMount RailPoint=Back.Offset(-2.6,S*W*.55);
                const double R=F.Weight==2?3.35:2.27;
                Kit.B.Tube(RailPoint.P(0.,0.,-H*.39),RailPoint.P(0.,0.,H*.41),R,R,Rail,Kit.Fine?14:8);
                for(int32 End:{-1,1})
                    Kit.B.Tube(RailPoint.P(0.,0.,End*H*.34),RailPoint.P(0.,0.,End*H*.43),R*1.08,R,End<0?Seal:F.Trim(),Kit.Fine?14:8);
                if(S>0 && (F.Fitting || F.Grade>=2))
                    Kit.B.Tube(RailPoint.P(0.,0.,H*.43),RailPoint.P(-1.,1.,H*.43+7.+F.Grade),.91,.54,Cast,8);
            }
        }
    };

    template<class Equip>
    void Attach(FrontierRigMesh::FBuilder& B,int32 Role,int32 Bone,const Equip& Worn,bool Fine)
    {
        using namespace FrontierRig;
        if(Role<0 || Role>5) return;
        const auto& T=Cuts[Role];
        const FrontierPilotKit::FFinish Palette{T.Enamel,Rim,T.Enamel,T.Lens,T.Light};
        FKit Build{B,Role,Fine,Palette};
        auto On=[&](int32 Slot){ return Worn.Slots[Slot].On(); };
        auto Make=[&](int32 Slot){ return FPart{Build,Worn.Slots[Slot]}; };
        if(Bone==Head && On(0)) Make(0).Helmet();
        if(Bone==Spine)
        {
            if(On(1)) Make(1).Harness();
            if(On(5)) Make(5).Pack();
        }
        const int32 S=Bone>=ThighR?1:-1;
        switch(Bone-(S>0?SideStride:0))
        {
            case ShoulderL: if(On(1)) Make(1).Shoulder(S); break;
            case KneeL: if(On(2)) Make(2).Shin(S); break;
            case AnkleL: if(On(2)) Make(2).Boot(S); break;
            case ElbowL: if(On(3)) Make(3).Gauntlet(S); break;
            case WristL: if(On(3)) Make(3).Palm(S,false); break;
            case ThighL: if(On(4)) Make(4).Thigh(S); break;
            default: break;
        }
        if(Bone==Sleeve && On(3)) Make(3).Palm(-1,true);
    }
}
