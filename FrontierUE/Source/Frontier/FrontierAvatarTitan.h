#pragma once

// HeavyRig.cs uses one full bone weight per vertex in joint-local space.
// Keep the shape descriptions in metres and the same orientation as HeavySuit.cs.
// FBuilder receives the skinned mesh in UE space only at the upload boundary.
#include <cmath>
#include <cstdint>
#include <vector>

namespace FrontierAvatarTitan
{
    struct FPoint
    {
        double X=0, Y=0, Z=0;
        FPoint operator+(FPoint B) const { return {X+B.X,Y+B.Y,Z+B.Z}; }
        FPoint operator-(FPoint B) const { return {X-B.X,Y-B.Y,Z-B.Z}; }
        FPoint operator*(double S) const { return {X*S,Y*S,Z*S}; }
        double Dot(FPoint B) const { return X*B.X+Y*B.Y+Z*B.Z; }
        FPoint Cross(FPoint B) const { return {Y*B.Z-Z*B.Y,Z*B.X-X*B.Z,X*B.Y-Y*B.X}; }
        FPoint Unit() const
        {
            const double R=std::sqrt(Dot(*this));
            return R>1.e-14 ? *this*(1./R) : FPoint{0,1,0};
        }
    };
    using FColorCode=std::uint32_t;
    struct FVertex { FPoint Position, Normal; FColorCode Tint; };
    struct FFace { int A,B,C; };
    struct FPart
    {
        std::vector<FVertex> Vertices;
        std::vector<FFace> Faces;
        void Tri(int A,int B,int C)
        {
            const FPoint N=(Vertices[B].Position-Vertices[A].Position).Cross(Vertices[C].Position-Vertices[A].Position);
            if (N.Dot(N)<1.e-23) return;
            for (int I:{A,B,C}) Vertices[I].Normal=Vertices[I].Normal+N;
            Faces.push_back({A,B,C});
        }
    };

    // Mirrors the 19 bone order of FrontierRig. The left tail is unoccupied
    // on the heavy rig. Both joints still animate in the shared hierarchy.
    struct FSculpt
    {
        static constexpr double Pi=3.14159265358979323846;
        FPart Parts[19];
        FSculpt()
        {
            Torso(); Face(); Arms(); Legs();
            for(auto& Part:Parts)
                for(auto& Vertex:Part.Vertices) Vertex.Normal=Vertex.Normal.Unit();
        }
    private:
        FPart* PartNow=nullptr;
        static constexpr FColorCode
            Skin=0xB36F4C,Sun=0xC6845A,Shade=0x844B34,Hair=0x261C1A,Fade=0x3E2F2A,Lip=0x823D2E,
            Shirt=0x252B30,Fabric=0x3A3E45,Pants=0x333030,Rubber=0x1B191A,Leather=0x64432C,Belt=0x443225,
            Joint=0x313A42,Iron=0x5C636E,Steel=0xA6ADB4,Bone=0xD3CAB5,Amber=0xEE6717,Sash=0xD65014,
            Copper=0xB0642F,Light=0x1CDCFF,Ivory=0xFDE8C1;
        static double Clamp01(double X) { return X<0 ? 0 : X>1 ? 1 : X; }
        static FColorCode Blend(FColorCode A,FColorCode B,double T)
        {
            FColorCode Result=0;
            for (int Shift:{0,8,16})
                Result|=FColorCode(((A>>Shift)&255)*(1.-T)+((B>>Shift)&255)*T+.5)<<Shift;
            return Result;
        }
        static FPoint P(double X,double Y,double Z) { return {X,Y,Z}; }
        struct R
        {
            double Y,RX,RZ,X,Z;
            R(double A,double B,double C,double D=0,double E=0) : Y(A),RX(B),RZ(C),X(D),Z(E) {}
        };
        struct FFrame
        {
            double SR,CR,SY,CY,SP,CP;
            FFrame(double Roll,double Yaw,double Pitch) :
                SR(std::sin(Roll*Pi/180)),CR(std::cos(Roll*Pi/180)),
                SY(std::sin(Yaw*Pi/180)),CY(std::cos(Yaw*Pi/180)),
                SP(std::sin(Pitch*Pi/180)),CP(std::cos(Pitch*Pi/180)) {}
            FPoint Rotate(FPoint V0) const
            {
                // Quaternion.Euler applies Z, X, Y rotations in that order.
                const double X=V0.X*CR-V0.Y*SR, Y=V0.X*SR+V0.Y*CR;
                const double Z=Y*SP+V0.Z*CP;
                return {X*CY+Z*SY,Y*CP-V0.Z*SP,Z*CY-X*SY};
            }
        };
        void JointAt(int I) { PartNow=&Parts[I]; }
        int Count() const { return int(PartNow->Vertices.size()); }
        void V(FPoint Point,FColorCode Tint) { PartNow->Vertices.push_back({Point,{},Tint}); }
        void T(int A,int B,int C) { PartNow->Tri(A,B,C); }
        void Connect(int N,int Sides)
        {
            for(int I=0;I<Sides;++I)
            {
                const int A=N+I,B=N+(I+1)%Sides;
                T(A-Sides,B-Sides,B); T(A-Sides,B,A);
            }
        }
        void Caps(int Start,int Sides)
        {
            const int End=Count()-Sides;
            for(int J=1;J<Sides-1;++J)
            {
                T(Start,Start+J+1,Start+J);
                T(End,End+J,End+J+1);
            }
        }
        template<class... Ts> void Loft(FColorCode Tint,int Sides,Ts... Rings)
        {
            const int Start=Count();
            for (const R& Row:{Rings...})
            {
                const int N=Count();
                for(int J=0;J<Sides;++J)
                {
                    const double A=J*2.*Pi/Sides;
                    V(P(Row.X+Row.RX*std::cos(A),Row.Y,Row.Z-Row.RZ*std::sin(A)),Tint);
                }
                if (N!=Start) Connect(N,Sides);
            }
            Caps(Start,Sides);
        }
        void Oval(FColorCode Tint,FPoint At,double X,double Y,double Z,double Roll=0,int Sides=10)
        {
            const int Start=Count();
            const FFrame Frame(Roll,0,0);
            for (int K=0;K<=6;++K)
            {
                const double Theta=(K-3)*.495, Radius=std::cos(Theta);
                const int N=Count();
                for(int J=0;J<Sides;++J)
                {
                    const double A=J*2.*Pi/Sides;
                    V(At+Frame.Rotate(P(X*Radius*std::cos(A),Y*std::sin(Theta),-Z*Radius*std::sin(A))),Tint);
                }
                if(K) Connect(N,Sides);
            }
            Caps(Start,Sides);
        }
        static double Smaller(double X,double Y) { return X<Y ? X:Y; }
        void Plate(FColorCode Tint,FPoint At,double W,double H,double D,double Roll=0,double Yaw=0,double Pitch=0)
        {
            const int Start=Count();
            const FFrame Frame(Roll,Yaw,Pitch);
            const double X=W*.5,Y=H*.5,Z=D*.5,B=Smaller(X,Y)*.28,Edge=Smaller(B*.72,Z*.45);
            for(int K=0;K<4;++K)
            {
                const int N=Count();
                const double E=K==0 || K==3 ? Edge:0, Depth=(K<2?-1:1)*(Z-Edge+E),A=X-E,L=Y-E;
                const auto Pt=[&](double U,double W0){ V(At+Frame.Rotate(P(U,W0,Depth)),Tint); };
                Pt(A,L-B); Pt(A-B,L); Pt(-A+B,L); Pt(-A,L-B);
                Pt(-A,-L+B); Pt(-A+B,-L); Pt(A-B,-L); Pt(A,-L+B);
                if(K) Connect(N,8);
            }
            Caps(Start,8);
        }
        void Link(FColorCode Tint,FPoint From,FPoint To,double Radius,int Sides=8,double End=1.)
        {
            const int N=Count();
            const FPoint Up=(To-From).Unit();
            const FPoint Right=Up.Cross(std::abs(Up.Z)>.91?P(1,0,0):P(0,0,1)).Unit();
            const FPoint Forward=Right.Cross(Up);
            for(int I=0;I<Sides*2;++I)
            {
                const double A=I*2.*Pi/Sides;
                V((I<Sides?From:To)+(Right*std::cos(A)-Forward*std::sin(A))*(Radius*(I<Sides?1.:End)),Tint);
            }
            Connect(N+Sides,Sides); Caps(N,Sides);
        }
#include "FrontierAvatarSculpt.inl"
    };
}
