#pragma once

#include "FrontierRig.h"
#include "FrontierRigMesh.h"

// In the joint-local UE frame, +X faces out of the torso and +Z points up.
// A replacement item takes the place of the corresponding default assembly.
// All fittings share the owning joint's mesh, material and rigid transform.
namespace FrontierPilotKit
{
    constexpr uint32 Seal=0x141C25, Cast=0x35424F, Rail=0x647281, Rim=0xACB7BA;
    struct FFinish
    {
        uint32 Shell, Edge, Mark, Glass, Signal;
    };
    constexpr FFinish Palettes[]={
        {0x665342,0xC0A585,0xC68944,0x612F19,0xFFCA72}, // Horizon, smoked copper
        {0x3A4B5B,0x8194A0,0xE65827,0x581F1C,0xFF7028}, // Vektor, oxide red
        {0xCBCFCA,0x829A9C,0x08857A,0x104246,0x50FADF}, // Mica, jade
        {0x566774,0x92ACB8,0xF9B639,0x0B3C65,0x53D8FF}, // Spectra, cobalt
        {0x56493F,0xD2BE98,0xF87525,0x155367,0x4ADCFF}  // Cyclone, brass
    };

    // Origin is the centre of the exposed face. Use local depth for accessories
    // so that locks, fasteners and markings follow even a canted mounting rail.
    struct FMount
    {
        FVector O, N, U, V;
        FMount(FVector At, double Yaw=0., double Pitch=0., double Roll=0.) : O(At)
        {
            const FQuat Q=FRotator(Pitch,Yaw,Roll).Quaternion();
            N=Q.GetAxisX(); U=Q.GetAxisY(); V=Q.GetAxisZ();
        }
        FVector P(double Depth,double Across=0.,double Up=0.) const { return O+N*Depth+U*Across+V*Up; }
        FMount Offset(double Depth,double Across=0.,double Up=0.) const
        {
            FMount Child=*this;
            Child.O=P(Depth,Across,Up);
            return Child;
        }
    };

    struct FKit
    {
        FrontierRigMesh::FBuilder& B;
        int32 Role;
        bool Fine;
        const FFinish& C;

        void Quad(FVector A,FVector D,FVector E,FVector F,uint32 Color)
        {
            const auto Axis=FVector::CrossProduct(D-A,F-A).GetSafeNormal();
            const auto A0=B.V(A,Axis,Color), A1=B.V(D,Axis,Color), A2=B.V(E,Axis,Color), A3=B.V(F,Axis,Color);
            B.Face(A0,A1,A2);
            B.Face(A0,A2,A3);
        }

        // Cropped corners, narrower heel and a rolled edge. Detailed profiles
        // have a separate bevel band to catch grazing light in the inspection view.
        void Plate(const FMount& M,double W,double H,double D,uint32 Color,double Heel=.84)
        {
            const double R=FMath::Min(W,H)*.18;
            // Even the long narrow vent inlays must remain convex for the
            // front and rear triangle fans after the heel tapers.
            const double L=W*.5, T=H*.5, A=L-FMath::Min(L*(1.-Heel),T);
            const double U[8]={-A+R,A-R,A,L,L-R,-L+R,-L,-A};
            const double V[8]={-T,-T,-T+R,T-R,T,T,T-R,-T+R};
            const double Lip=Fine ? FMath::Min(D*.43,R*.57) : 0.;
            auto Point=[&](int32 J,double Depth,double S){return M.P(Depth,U[J]*S,V[J]*S);};
            FVertexInstanceID Face[8],Back[8];
            for(int32 J=0;J<8;++J)
            {
                const int32 K=(J+1)%8;
                const double S=Fine ? .91 : 1.;
                Face[J]=B.V(Point(J,0.,S),M.N,Color);
                Back[J]=B.V(Point(J,-D,.89),-M.N,Seal);
                Quad(Point(J,-D,.89),Point(K,-D,.89),Point(K,-Lip,1.),Point(J,-Lip,1.),Color);
                if(Fine) Quad(Point(J,-Lip,1.),Point(K,-Lip,1.),Point(K,0.,S),Point(J,0.,S),Color);
            }
            for(int32 J=1;J<7;++J)
            {
                B.Face(Face[0],Face[J],Face[J+1]);
                B.Face(Back[0],Back[J+1],Back[J]);
            }
        }

        void Disk(const FMount& M,double Radius,double Depth,uint32 Color)
        {
            B.Tube(M.P(-Depth),M.O,Radius,Radius*.93,Color,Fine ? 14 : 8);
        }
        void Bolt(const FMount& M)
        {
            if(!Fine) return;
            B.Tube(M.P(-.09),M.P(.17),.54,.48,Rim,8);
            B.Tube(M.P(.14),M.P(.21),.26,.24,Seal,6);
        }
        void Lens(const FMount& M,double Radius)
        {
            Disk(M,Radius,Radius*1.35,Cast);
            if(Fine) Disk(M.Offset(.25),Radius*.85,.45,C.Edge);
            Disk(M.Offset(.39),Radius*.69,Fine ? .28 : .52,C.Glass);
            Disk(M.Offset(.51),Radius*.38,.18,C.Signal);
            if(Fine) Disk(M.Offset(.57,-Radius*.23,Radius*.22),Radius*.115,.13,0xE6F7F9);
        }

        // A wrap-around, double-curved face shield. Each row has its own
        // height, radius and tint. The gasket returns into the stock shell.
        void Shield()
        {
            const bool Hood=Role==0, Narrow=Role==1;
            const double Width=Hood ? 12.5 : Role==2 ? 13. : 14.;
            const double Height=Hood ? 5.3 : Narrow ? 3.8 : Role==2 ? 6.8 : 5.9;
            const double Center=Hood ? 15. : Narrow ? 17. : 15.5;
            const double Depth=Hood ? 22. : Role==2 ? 21.3 : 20.7;
            const int32 Count=Fine ? 16 : 8;
            struct FRow { double Z, X; uint32 Coating; };
            const FRow Rows[]={
                {-1.16,-5.7,Seal},{-1.11,-.93,Cast},{-.91,-.44,Seal},
                {-.72,0.,C.Glass},{.18,.38,C.Glass},{.66,.13,C.Signal},
                {.78,.04,C.Glass},{.92,-.16,Seal},{1.09,-.54,C.Edge},{1.2,-6.,C.Shell}};
            auto At=[&](int32 J,int32 K)
            {
                const double T=J*2./Count-1., Q=T*T;
                const double Rise=Narrow ? 2.45 : Role==3 ? -.6 : 1.15;
                return FVector(Depth+Rows[K].X-Q*(Hood ? 6.6 : 8.5), Width*T,
                    Center+Q*Rise+Height*Rows[K].Z*(1.-Q*.25));
            };
            for(int32 J=0;J<Count;++J)
                for(int32 K=0;K<9;++K)
                {
                    const auto A=At(J,K), D=At(J+1,K), E=At(J+1,K+1), F=At(J,K+1);
                    // Across the visor use the tangent of the curved slice
                    // at each meridian. Keep a crisp crease at the seal.
                    const auto Left=FVector::CrossProduct(D-At(J-1,K),F-A).GetSafeNormal();
                    const auto Right=FVector::CrossProduct(At(J+2,K)-A,E-D).GetSafeNormal();
                    const auto I0=B.V(A,Left,Rows[K].Coating), I1=B.V(D,Right,Rows[K].Coating);
                    const auto I2=B.V(E,Right,Rows[K+1].Coating), I3=B.V(F,Left,Rows[K+1].Coating);
                    B.Face(I0,I1,I2); B.Face(I0,I2,I3);
                }
        }

        void Head()
        {
            if(Role==4)
            {
                // Keep the human eye and the beard clear of the powered optic.
                const FMount Port({4.,14.,12.},90.);
                Disk(Port,4.7,4.5,Seal);
                Disk(Port.Offset(.55),3.7,.75,C.Edge);
                Disk(Port.Offset(.95),2.3,.51,C.Mark);
                B.Tube({5.,12.6,13.},{14.9,8.,11.7},1.6,1.12,Cast);
                B.Tube({6.,13.1,13.6},{14.8,8.5,12.4},.43,.34,C.Mark);
                Lens(FMount(FVector(17.2,4.9,11.1)),3.83);
                return;
            }
            Shield();
            for(int32 S:{-1,1})
            {
                const FMount Hinge({8.,15.4*S,15.},S*72.);
                Plate(Hinge,10.,13.,6.,Cast);
                Disk(Hinge.Offset(.58),3.85,.85,C.Shell);
                Disk(Hinge.Offset(.94),2.34,.44,C.Mark);
                Disk(Hinge.Offset(1.16),1.39,.38,Seal);
                Bolt(Hinge.Offset(1.18));
                const FMount Cheek({16.,S*10.6,8.3},S*42.,-12.,S*16.);
                Plate(Cheek,8.9,Role==0 ? 6. : 10.,6.2,C.Shell);
                if(Fine)
                {
                    for(int32 J=0;J<3;++J)
                        Plate(Cheek.Offset(.16,0.,(J-1)*1.36),4.3,.64,.26,Seal,1.);
                    Bolt(Cheek.Offset(0.,2.8*S,2.1));
                }
            }
            if(Role==0)
            {
                // Compact one-sided rangefinder on the hood.
                const FMount Optic({21.7,-10.,18.},-14.);
                Plate(Optic,7.1,6.8,7.4,Cast);
                Lens(Optic.Offset(.66,0.,.49),2.55);
                Disk(FMount({23.6,0.,5.},0.,-15.),4.6,4.9,Seal);
                Disk(FMount({24.,0.,4.9},0.,-15.),3.8,.66,C.Edge);
                Disk(FMount({24.25,0.,4.8},0.,-15.),3.1,.38,Cast);
            }
            else
            {
                const FMount Filter({19.8,0.,6.7},0.,-9.);
                Plate(Filter.Offset(-.6),16.7,9.,5.9,Cast);
                Plate(Filter,Role==1 ? 14. : 11.,Role==1 ? 10. : 7.6,6.,C.Shell);
                for(int32 J=-1;J<2;++J)
                    Plate(Filter.Offset(.19,0.,J*1.41),6.8-J,.81,.41,Seal,1.);
                if(Role==1)
                {
                    // A continuous ballistic brow, split at the bridge.
                    for(int32 S:{-1,1})
                    {
                        const FMount Brow({19.3,S*6.5,23.},S*24.,8.,S*-9.);
                        Plate(Brow,14.,4.4,6.9,C.Shell);
                        Plate(Brow.Offset(.23,0.,-.46),8.7,.84,.38,C.Mark,1.);
                        Bolt(Brow.Offset(0.,5.3*S,.4));
                    }
                }
                else if(Role==2)
                {
                    const FMount Crown({17.8,0.,26.},0.,22.);
                    Plate(Crown,10.5,7.2,6.,C.Shell);
                    Beacon(Crown,4.55);
                }
                else
                {
                    const FMount Bridge({19.3,-7.8,24.5},-16.,5.);
                    Plate(Bridge,13.,6.2,7.,Cast);
                    Lens(Bridge.Offset(.39,-2.8),2.42);
                    Lens(Bridge.Offset(.41,2.8),1.74);
                    B.Tube({-3.,-13.,15.},{-6.,-14.9,31.},1.3,.9,Cast);
                    B.Tube({-6.,-14.9,31.},{-8.,-16.2,39.},.72,.44,Rail);
                }
            }
        }

        // Teal rescue marker on an ivory field.
        void Beacon(const FMount& M,double Size)
        {
            Plate(M.Offset(.21),Size,Size*.32,.36,C.Mark,1.);
            Plate(M.Offset(.29),Size*.32,Size,.43,C.Mark,1.);
        }

        void Cartridge(const FMount& M,double Length)
        {
            const double T=Length*.5;
            B.Tube(M.P(0.,0.,-T),M.P(0.,0.,T),1.85,1.85,Cast,Fine ? 10 : 6);
            B.Tube(M.P(0.,0.,T-.4),M.P(0.,0.,T+1.5),1.97,1.59,C.Mark,Fine ? 10 : 6);
            if(Fine)
            {
                B.Tube(M.P(0.,0.,-T+.5),M.P(0.,0.,-T+1.6),2.,2.,Rail);
                Plate(M.Offset(1.95),1.08,Length*.49,.36,C.Signal);
            }
        }

        void Chest()
        {
            for(int32 S:{-1,1})
            {
                if(Role==4)
                {
                    // Shoulder webbing already exists on the Cyclone. Mount a
                    // spare charge stack on one side, a clasp on the other.
                    const FMount Web({20.6,17.*S,20.},19.*S,0.,S*12.);
                    Plate(Web,11.8,15.2,6.8,Seal);
                    if(S<0)
                    {
                        Cartridge(Web.Offset(1.27,-2.36),11.);
                        Cartridge(Web.Offset(1.27,2.36),11.);
                    }
                    else
                    {
                        Plate(Web.Offset(1.25),9.6,11.8,1.67,C.Edge);
                        Disk(Web.Offset(1.88),3.7,.95,Cast);
                        Disk(Web.Offset(2.44),2.3,.73,C.Mark);
                        Bolt(Web.Offset(2.46));
                    }
                    continue;
                }

                const bool Light=Role==0;
                const double Reach=Light ? 15.8 : 18.;
                const double Width=Light ? 14.8 : Role==2 ? 13. : 15.;
                const FMount Sling({Reach,S*Width,26.5},18.*S,3.,S*-11.);
                Plate(Sling,Light ? 5. : 7.,24.,6.,Light ? C.Shell : Cast,1.);
                Plate(Sling.Offset(.78,0.,3.7),6.9,5.6,1.4,C.Edge);
                Plate(Sling.Offset(1.,0.,3.7),5.4,2.9,.4,Seal);
                Plate(Sling.Offset(1.2,0.,3.7),4.4,1.28,.36,C.Mark);
                if(Fine && Light)
                {
                    for(int32 J=0;J<3;++J)
                        Plate(Sling.Offset(.26,0.,-3.5-J*2.35),5.4,1.12,.51,Rail,1.);
                }
                Bolt(Sling.Offset(.1,0.,8.4));

                const FMount ChestPlate({Light ? 17.4 : 21.3,S*(Light ? 7.8 : 8.6),20.6},S*15.,2.,S*5.);
                if(!Light)
                {
                    Plate(ChestPlate,16.,17.8,6.,C.Shell);
                    Plate(ChestPlate.Offset(.53,0.,4.75),10.,2.,.84,Role==2 ? C.Mark : C.Edge);
                    Bolt(ChestPlate.Offset(0.,5.8*S,5.5));
                    if(Fine)
                        for(int32 J=0;J<3;++J)
                            Plate(ChestPlate.Offset(.19,S*4.4,-3.3+J*1.1),3.8,.58,.34,Cast,1.);
                }
                if(Role==0 && S<0)
                {
                    Plate(ChestPlate,12.,11.,4.7,Cast);
                    Plate(ChestPlate.Offset(.8),9.9,8.5,1.2,C.Shell);
                    for(int32 J=-1;J<2;++J)
                        Plate(ChestPlate.Offset(1.13,0.,J*1.95),7.3,.81,.56,C.Edge);
                }
                if(Role==1)
                {
                    for(int32 J=0;J<2;++J)
                    {
                        const FMount Pouch=ChestPlate.Offset(2.8,(J-.5)*7.1,-6.);
                        Plate(Pouch,6.7,12.,4.9,Cast,.94);
                        Plate(Pouch.Offset(.62,0.,2.55),6.54,4.2,.88,C.Edge);
                        Plate(Pouch.Offset(.91,0.,1.4),1.83,5.11,.48,Seal);
                        Bolt(Pouch.Offset(.91,0.,.54));
                    }
                }
                if(Role==2 && S<0)
                {
                    Cartridge(ChestPlate.Offset(1.23,-2.3,-1.7),10.);
                    Cartridge(ChestPlate.Offset(1.23,2.3,-1.7),10.);
                }
                if(Role==3 && S>0)
                {
                    const FMount Radio=ChestPlate.Offset(2.2,0.,-2.);
                    Plate(Radio,10.2,12.,3.,Cast);
                    Plate(Radio.Offset(.44,0.,2.),7.8,3.8,.67,C.Glass);
                    Plate(Radio.Offset(.54,-1.1,2.),4.42,.84,.18,C.Signal);
                    for(int32 J=0;J<3;++J)
                        Disk(Radio.Offset(.48,(J-1)*2.65,-2.44),.92,.76,J ? C.Edge : C.Mark);
                }
            }

            if(Role==2)
            {
                const FMount Case({23.6,7.5,19.5},11.);
                Plate(Case,13.,12.,4.1,C.Shell);
                Beacon(Case,8.5);
            }
            if(Role==4) return;
            // Keep the receiver tight to the existing pack. A rear-facing
            // identity panel remains visible during the third-person run.
            const FMount Pack({Role==0 ? -18.9 : -28.1,0.,23.},180.);
            Plate(Pack,Role==0 ? 13. : 20.,Role==0 ? 17. : 27.,Role==0 ? 6. : 11.,Cast);
            Plate(Pack.Offset(1.),11.5,13.2,1.8,C.Shell);
            if(Role==2) Beacon(Pack.Offset(1.),8.);
            else
                for(int32 J=0;J<3;++J)
                    Plate(Pack.Offset(1.46,0.,(J-1)*2.7),8.6-J,1.53,.81,J==0 ? C.Mark : C.Edge);
            if(Role==3)
            {
                for(int32 S:{-1,1}) Cartridge(Pack.Offset(.2,S*8.15),19.);
                B.Tube(Pack.P(-3.,8.,12.),Pack.P(-5.,8.,25.),.95,.49,Cast);
            }
        }

        void Shoulder(int32 S)
        {
            const bool Heavy=Role==4, Light=Role==0;
            const double X=Light ? 7.3 : 8.2, Y=Heavy ? (S>0 ? 21.3 : 16.) : Light ? 14.1 : 14.7;
            const FMount Guard({X,S*Y,Light ? -6.4 : -.9},S*59.,12.,S*7.);
            const double W=Light ? 11. : Heavy ? 20.7 : 16.8;
            const double H=Light ? 11.7 : Heavy ? 21.3 : 16.6;
            Plate(Guard,W,H,Heavy ? 11. : 8.,Seal);
            Plate(Guard.Offset(.94),W*.94,H*.88,1.61,Heavy && S>0 ? C.Edge : C.Shell);
            if(Role==2) Beacon(Guard.Offset(.94),9.4);
            else if(Role==3)
            {
                Disk(Guard.Offset(1.76),5.77,1.31,Cast);
                Disk(Guard.Offset(2.21),4.54,.81,C.Mark);
                Disk(Guard.Offset(2.73),3.11,.82,Seal);
                Lens(Guard.Offset(2.96),1.65);
            }
            else
            {
                for(int32 J=0;J<(Light ? 1 : Heavy ? 3 : 2);++J)
                {
                    const double Z=(Heavy ? 3.2 : Light ? 0. : 1.65)-J*3.2;
                    Plate(Guard.Offset(1.24,0.,Z),W*.63-J,1.67,.51,J ? (Heavy && S>0 ? Cast : C.Edge) : C.Mark);
                }
            }
            if(Fine)
            {
                for(int32 J:{-1,1}) Bolt(Guard.Offset(.97,W*.29*J,-H*.29));
                if(!Light)
                {
                    const FMount Flange=Guard.Offset(-2.,0.,-H*.53);
                    Plate(Flange,W*.82,5.7,5.6,Cast);
                    Plate(Flange.Offset(.43),W*.48,1.,.78,C.Edge,1.);
                }
            }
        }

        void Forearm(int32 S)
        {
            const bool Heavy=Role==4;
            const double Y=Heavy ? (S>0 ? 15.1 : 13.) : 8.9;
            const FMount Band({1.9,S*Y,Role==0 ? -12. : -16.3},S*80.,-5.);
            Plate(Band,Heavy ? 13. : 10.4,Role==0 ? 12. : 16.,5.2,Cast);
            if(S<0 && (Role==2 || Role==3))
            {
                Plate(Band.Offset(.99),9.8,12.4,1.5,C.Shell);
                Plate(Band.Offset(1.33),7.9,8.5,.58,C.Glass);
                for(int32 J=0;J<3;++J)
                    Plate(Band.Offset(1.47,-J*.45,2.12-J*2.1),5.8-J,.95,.27,J==2 ? C.Mark : C.Signal);
            }
            else
            {
                Plate(Band.Offset(.86),9.1,Role==0 ? 9.8 : 13.,1.31,C.Shell);
                Plate(Band.Offset(1.12),3.5,7.91,.54,C.Edge);
                Plate(Band.Offset(1.31),1.89,6.74,.31,C.Mark);
            }
            if(Fine)
                for(int32 J:{-1,1}) Bolt(Band.Offset(1.,J*3.,4.3));
        }

        void Shin(int32 S)
        {
            const bool Heavy=Role==4, Light=Role==0;
            // Cyclone's ceramic kneecap already rides the upper leg.
            if(!Heavy)
            {
                const FMount Knee({Light ? 13.4 : 15.,S*1.6,-2.5},S*7.,5.);
                Plate(Knee,15.2,13.,6.5,Cast);
                Plate(Knee.Offset(.89),13.2,10.7,1.48,C.Shell);
                Plate(Knee.Offset(1.21,0.,1.6),8.1,1.6,.59,C.Mark);
                if(Fine)
                    for(int32 J:{-1,1}) Bolt(Knee.Offset(.95,J*4.,-2.41));
            }
            if(Light) return;
            const FMount Guard({Heavy ? 16.9 : 12.9,Heavy ? 0. : S*2.,Heavy ? -26.4 : -24.},Heavy ? 0. : S*9.,-3.);
            Plate(Guard,Heavy ? 14.5 : 11.7,20.2,5.8,C.Shell,.66);
            Plate(Guard.Offset(.53),6.,16.,1.1,Cast,.67);
            Plate(Guard.Offset(.86,0.,1.4),2.2,10.7,.54,Heavy ? C.Mark : C.Edge);
            if(Fine)
                for(int32 J=0;J<3;++J)
                    Plate(Guard.Offset(1.,0.,4.1-J*3.),3.71,.81,.28,Seal,1.);
        }
    };

    inline void Add(FrontierRigMesh::FBuilder& B,int32 Role,int32 I,bool Detailed)
    {
        using namespace FrontierRig;
        if(Role<0 || Role>4 || I<0 || I>=Bones) return;
        FKit Kit{B,Role,Detailed,Palettes[Role]};
        if(I==Head) Kit.Head();
        if(I==Spine) Kit.Chest();
        const int32 S=I>=ThighR ? 1 : -1;
        switch(I-(S>0 ? SideStride : 0))
        {
            case ShoulderL: Kit.Shoulder(S); break;
            case ElbowL: Kit.Forearm(S); break;
            case KneeL: Kit.Shin(S); break;
            default: break;
        }
    }
}
