#pragma once

// Secondary rigid parts in the root joint coordinates of FaunaSculpt (cm).
// Only vertices in the display stream change. The hit shapes, the animation
// tracks, the Bestiary IDs and the facing for attack tests stay authoritative.
#include <cmath>
#include <cstdint>
#include <vector>

namespace FrontierCreatureDetail
{
    constexpr float Turn=6.28318530718f;
    using FInk=std::uint32_t;
    struct FPoint
    {
        float X=0,Y=0,Z=0;
        FPoint operator+(FPoint V) const {return {X+V.X,Y+V.Y,Z+V.Z};}
        FPoint operator-(FPoint V) const {return {X-V.X,Y-V.Y,Z-V.Z};}
        FPoint operator*(float K) const {return {X*K,Y*K,Z*K};}
        float Dot(FPoint V) const {return X*V.X+Y*V.Y+Z*V.Z;}
        FPoint Cross(FPoint V) const {return {Y*V.Z-Z*V.Y,Z*V.X-X*V.Z,X*V.Y-Y*V.X};}
        FPoint Unit() const
        {
            const float L=std::sqrt(Dot(*this));
            return L>1.e-9f?(*this)*(1.f/L):FPoint{0,0,1};
        }
    };
    struct FCorner
    {
        FPoint Position,Normal;
        FInk Rgb;
        bool Luminous;
    };
    struct FTriangle { int A,B,C; };
    enum class EDrive { Fixed, Rib, Fan };
    struct FJoint
    {
        EDrive Type;
        FPoint Pivot,Axis;
        int Side,Row;
        int First;
    };
    struct FState
    {
        float Seconds,Stride,Speed,Windup,Strike,Hit,Fall;
    };
    struct FMotion
    {
        FPoint Pivot,Axis;
        float C,S,Glow;
        FPoint Rotate(FPoint V) const
        {
            return V*C+Axis.Cross(V)*S+Axis*((1-C)*Axis.Dot(V));
        }
        FPoint Pose(FPoint V) const { return Pivot+Rotate(V-Pivot); }
    };

    // Subtract this integral from the fan clock after destruction.
    // Angular velocity falls linearly to zero in 540 ms, without reversing.
    inline float Coast(float Age)
    {
        return Age<=0.f?0.f:Age<.54f?Age*Age/1.08f:Age-.27f;
    }
    inline FMotion Motion(const FJoint& Joint,int Id,FState F)
    {
        const float Live=1-F.Fall;
        const float Open=Live*(1-F.Hit*.62f);
        const float Phase=F.Seconds*(2.18f+.13f*(Id%5))+.73f*Id-.55f*Joint.Row;
        const float Breath=std::sin(Phase);
        float Angle=0;
        if(Joint.Type==EDrive::Rib)
        {
            const float Roll=std::sin(F.Stride*Turn/24.f+.49f*Joint.Row)*Joint.Side;
            Angle=Joint.Side*(Open*(.084f*Breath+.035f*Roll*F.Speed+
                .32f*F.Windup-.15f*F.Strike)-.09f*F.Fall);
        }
        if(Joint.Type==EDrive::Fan)
        {
            // Gate recoil rather than multiplying the clock by a changing
            // speed. That would cause a discontinuity on the first hit.
            Angle=Joint.Side*(F.Seconds*(4.4f+.32f*(Id%4))+.37f*Id+
                .21f*F.Windup-.17f*F.Strike);
        }
        const float Glow=Live*(.62f+.18f*Breath+.20f*F.Windup);
        return {Joint.Pivot,Joint.Axis,std::cos(Angle),std::sin(Angle),Glow};
    }

    struct FShell
    {
        float H,X,Y,Z;
        FInk Enamel,Edge,Organ;
    };

    // Species proportions and pigments follow the thorax in FaunaBeasts.
    // The first nineteen records are wild species, the rest are boss pages
    // and three variants. Non-organic entries take the cooling assembly.
    inline FShell Shell(int Id)
    {
        switch(Id)
        {
        case 0: return {61,41,29,23,0x535162,0x9b8a92,0x58ddff};
        case 1: return {105,37,18,15,0x373f6c,0x714964,0xffb529};
        case 2: return {51,56,43,34,0xb6a5a2,0xe9dbce,0xffb529};
        case 3: return {51,41,29,23,0xb09d80,0xe5d1a9,0xff4539};
        case 4: return {61,41,29,23,0x443b4a,0x6d6783,0xff4539};
        case 5: return {51,41,29,23,0xb74339,0xd78b56,0xc8fe4b};
        case 6: return {61,41,29,23,0xacb9a2,0xd3caac,0xff4539};
        case 7: return {40,45,28,26,0xca988c,0xe0c2b9,0xffb529};
        case 8: return {62,55,25,25,0x282e48,0x4a5872,0xff4539};
        case 9: return {105,37,18,15,0xbc6761,0xe79b78,0x58ddff};
        case 10:return {77,55,33,37,0x85836c,0xbaaa8c,0xffb529};
        case 11:return {98,33,36,42,0x3f4054,0x6d708a,0x58ddff};
        case 12:return {40,45,28,26,0x524759,0xaf8471,0x58ddff};
        case 13:return {105,37,18,15,0x9e4b45,0xc88963,0xffb529};
        case 14:return {98,33,36,42,0x79393c,0xc75b39,0xc8fe4b};
        case 15:return {62,55,25,25,0xb7af8c,0xd5c8ae,0xff4539};
        case 16:return {62,55,25,25,0x48464b,0x6e715f,0xffb529};
        case 17:return {62,55,25,25,0xad8560,0xdec390,0xff4539};
        case 18:return {105,37,18,15,0x756051,0xb38a5e,0xffb529};
        case 27:return {51,56,43,34,0xa3583e,0xe8a958,0xffb529};
        case 28:return {51,56,43,34,0x236071,0x72b5ad,0x58ddff};
        case 30:return {51,56,43,34,0x5e663e,0x9cbd5c,0xffb529};
        case 31:return {77,55,33,37,0x536d8d,0xc0e1e2,0x58ddff};
        case 34:return {51,56,43,34,0x944869,0xfa9b89,0x58ddff};
        case 45:return {98,33,36,42,0x4d4647,0x93685d,0xffb529};
        case 46:return {105,37,18,15,0x344655,0x7d8f8c,0xff4539};
        case 47:return {40,45,28,26,0xb68051,0xe3bc78,0x58ddff};
        default:return {};
        }
    }
    inline FShell Housing(int Id)
    {
        switch(Id)
        {
        case 19:return {67,33,31,25,0x657055,0xc79936,0xff3a2d};
        case 20:return {95,31,36,38,0xc48528,0xffbc36,0xfdeac4};
        case 21:return {94,31,31,25,0x262933,0xc13e37,0xff3a2d};
        case 22:return {67,33,31,35,0x495943,0xd4a240,0x3cdaf8};
        case 23:return {43,33,21,25,0x545e48,0xb03d2c,0xff3a2d};
        case 24:return {77,16,17,21,0x31343b,0x346789,0xff3a2d};
        case 25:return {101,16,17,21,0x667357,0x8ba36f,0xff3a2d};
        case 26:return {95,31,36,38,0x3b4148,0xb45c2b,0xff9f33};
        case 29:return {94,31,31,25,0xc9d2d3,0xce812d,0x3cdaf8};
        case 32:return {95,31,36,38,0x964223,0xe39c4b,0xff9f33};
        case 33:return {67,33,31,25,0x4e6466,0xc97838,0xff9f33};
        case 35:return {94,31,31,25,0x56566c,0xcfac68,0xff9f33};
        case 36:return {95,31,36,38,0x827030,0xe8a546,0xff3a2d};
        case 37:return {67,33,31,25,0xb8c3c4,0x318799,0x3cdaf8};
        case 38:return {67,33,31,25,0x5f3d37,0xeca647,0xff9f33};
        case 39:return {94,31,31,25,0x4a4665,0xb64173,0x3cdaf8};
        case 40:return {67,33,31,25,0x8aa1b1,0x36557d,0x3cdaf8};
        case 41:return {95,31,36,38,0x654445,0xb13934,0xff3a2d};
        case 42:return {69,56,27,28,0xbcc4c9,0x9b3632,0xff3a2d};
        case 43:return {69,56,27,28,0x494a50,0x9c3228,0xff9f33};
        case 44:return {101,56,27,28,0x4a645e,0xb9a577,0x8bef81};
        default:return {};
        }
    }

    struct FShape
    {
        std::vector<FCorner> Corners;
        std::vector<FTriangle> Faces;
        std::vector<FJoint> Joints;
        bool Organic=false;

        void Joint(EDrive Type,FPoint At,FPoint Axis,int Side,int Row)
        {
            Joints.push_back({Type,At,Axis,Side,Row,int(Corners.size())});
        }
        void Face(int A,int B,int C)
        {
            const FPoint Normal=(Corners[B].Position-Corners[A].Position).Cross(Corners[C].Position-Corners[A].Position);
            for(int I:{A,B,C}) Corners[I].Normal=Corners[I].Normal+Normal;
            Faces.push_back({A,B,C});
        }

        // Every sweep is a sealed volume, with each end cap sharing its
        // perimeter. Parameters stay in bind space throughout a turn.
        template<class Trace>
        void Sweep(int Sides,int Steps,Trace Sample)
        {
            const int Offset=int(Corners.size());
            for(int J=0;J<=Steps;++J)
            {
                const int Start=int(Corners.size());
                for(int I=0;I<Sides;++I)
                    Corners.push_back(Sample(float(J)/Steps,Turn*I/Sides));
                if(!J) continue;
                for(int I=0;I<Sides;++I)
                {
                    const int A=Start+I,B=Start+(I+1)%Sides;
                    Face(A-Sides,B-Sides,B); Face(A-Sides,B,A);
                }
            }
            for(int End=0;End<2;++End)
            {
                const int Start=Offset+End*Steps*Sides;
                FCorner Centre=Corners[Start];
                Centre.Position={};
                Centre.Normal={};
                for(int I=0;I<Sides;++I)
                    Centre.Position=Centre.Position+Corners[Start+I].Position*(1.f/Sides);
                const int Pole=int(Corners.size());
                Corners.push_back(Centre);
                for(int I=0;I<Sides;++I)
                {
                    const int A=Start+I,B=Start+(I+1)%Sides;
                    Face(Pole,End?A:B,End?B:A);
                }
            }
        }

        void Carapace(int Id,const FShell& Body)
        {
            // Nested ribs hinge inside the upper mantle, mirrored on each
            // side. Both the tendon and the tactile strip travel with it.
            const int Rows=Body.Y>=33?7:(4+Id%3);
            for(int Side:{-1,1}) for(int I=0;I<Rows;++I)
            {
                const float U=float(I)/(Rows-1),Arc=std::sin(U*Turn*.5f);
                const float Width=Body.X*.93f/Rows;
                const FPoint Anchor{Body.X*(.33f-.98f*U),Side*Body.Y*.49f,Body.H+Body.Z*(.42f+.08f*Arc)};
                Joint(EDrive::Rib,Anchor,{1,0,0},Side,I);
                const FPoint X{1,0,0},Y{0,.65f,-Side*.76f};
                auto Path=[&](float T)
                {
                    return Anchor+FPoint{-Body.X*T*(.19f+.095f*T),
                        Side*Body.Y*T*(.55f+.17f*Arc),Body.Z*T*(.88f-.40f*T+.19f*Arc)};
                };
                auto Span=[&](float T){return .048f+.67f*(1.f-T)+.49f*std::sin(T*Turn*.5f);};
                const float Thick=Body.Y*.124f;
                Sweep(14,12,[&](float T,float A)
                {
                    const float Flute=.92f+.08f*std::cos(6*A+T*1.35f);
                    const FPoint P=Path(T)+(X*(Width*std::cos(A))+Y*(Thick*std::sin(A)))*(Flute*Span(T));
                    return FCorner{P,{},T>.79f?Body.Edge:Body.Enamel,false};
                });
                Sweep(8,10,[&](float U0,float A)
                {
                    const float T=.12f+.78f*U0;
                    const float Size=Thick*(.05f+.20f*std::sin(U0*Turn*.5f));
                    const FPoint Rib=Path(T)-Y*(Side*Thick*.87f*Span(T));
                    const FPoint P=Rib+(X*std::cos(A)+Y*std::sin(A))*Size;
                    return FCorner{P,{},U0<.38f?Body.Edge:Body.Organ,U0>=.38f};
                });
            }
        }
        void Cooling(int Id,const FShell& Body)
        {
            const FPoint Axis{-.8f,0,.6f},U{0,1,0},V=Axis.Cross(U);
            const float Radius=Body.Y*.38f;
            for(int Side:{-1,1})
            {
                const FPoint Seat{-Body.X,Side*Body.Y*.46f,Body.H+Body.Z*.43f};
                Joint(EDrive::Fixed,Seat,Axis,Side,0);
                auto Radial=[&](float A){return U*std::cos(A)+V*std::sin(A);};
                auto Cylinder=[&](FPoint Centre,float R,float From,float To,int N,FInk Color)
                {
                    Sweep(N,1,[&](float T,float A)
                    {
                        const auto P=Centre+(Radial(A)*R+Axis*(From+T*(To-From)))*Radius;
                        return FCorner{P,{},Color,false};
                    });
                };
                // A recessed circular intake with a turned lip. The axial
                // section is revolved separately to leave the impeller open.
                Cylinder(Seat,.975f,-1.47f,.54f,24,Body.Enamel);
                Cylinder(Seat,.93f,.52f,.59f,28,0x151b26);
                struct FBand {float R,Z;FInk Paint;bool Signal;};
                const FBand Bands[]={{.81f,.49f,0x111823,false},{.96f,.49f,Body.Enamel,false},
                    {1,.56f,0x9fa5aa,false},{1,.67f,0xa46e48,false},{.976f,.70f,0x472d28,false},
                    {.976f,.77f,Body.Edge,false},{1,.80f,0x596370,false},{1,.90f,0x778691,false},
                    {.945f,.965f,0xb8c1be,false},{.84f,.965f,Body.Enamel,false},
                    {.78f,.905f,0x687078,false},{.78f,.84f,Body.Organ,true},{.78f,.77f,Body.Organ,true},
                    {.78f,.72f,0x1d2534,false}};
                constexpr int Rings=int(sizeof(Bands)/sizeof(Bands[0])),Sides=32;
                const int Start=int(Corners.size());
                for(const auto& Band:Bands) for(int I=0;I<Sides;++I)
                    Corners.push_back({Seat+(Radial(I*Turn/Sides)*Band.R+Axis*Band.Z)*Radius,{},Band.Paint,Band.Signal});
                for(int K=0;K<Rings;++K) for(int I=0;I<Sides;++I)
                {
                    const int A=Start+K*Sides,B=Start+((K+1)%Rings)*Sides,J=(I+1)%Sides;
                    Face(A+I,A+J,B+J); Face(A+I,B+J,B+I);
                }
                for(int I=0;I<8;++I)
                {
                    const auto Head=Seat+Radial(I*Turn/8)*(.893f*Radius);
                    Cylinder(Head,.055f,.945f,.99f,6,0x1f2730);
                    Cylinder(Head,.034f,.98f,1.005f,6,0xb6b8ad);
                }
                Joint(EDrive::Fan,Seat,Axis,Side,1);
                Cylinder(Seat,.246f,.56f,.835f,16,0x7e8890);
                Cylinder(Seat,.16f,.81f,.898f,8,Body.Edge);
                Cylinder(Seat,.075f,.87f,.907f,6,0x313943);
                const int Blades=7+Id%3;
                for(int I=0;I<Blades;++I)
                    Sweep(8,5,[&](float T,float A)
                    {
                        const float Angle=I*Turn/Blades+Side*T*T*.40f;
                        const FPoint R=Radial(Angle),Tangent=Axis.Cross(R);
                        const float Curve=std::sin(A)*(.055f+.09f*T);
                        const auto P=Seat+(R*(.20f+.53f*T)+Tangent*Curve+
                            Axis*(.712f-Side*Curve*.29f-.034f*std::cos(A)))*Radius;
                        return FCorner{P,{},T>.9f?Body.Edge:(I%3?0x526576u:0x9ba7aeu),false};
                    });
            }
        }
        explicit FShape(int Id)
        {
            const FShell Body=Shell(Id);
            Organic=Body.H>0;
            if(Organic)Carapace(Id,Body);
            else if(Housing(Id).H>0)Cooling(Id,Housing(Id));
            for(auto& Corner:Corners)Corner.Normal=Corner.Normal.Unit();
        }
    };
}
