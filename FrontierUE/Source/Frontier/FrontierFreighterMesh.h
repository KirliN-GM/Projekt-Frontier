#pragma once
#include <cmath>

// Centimetres, X forward, Y right, Z up. The same geometry is consumed by
// the UE mesh builder, the CPU tests and the inspection scene.
namespace FrontierFreighter
{
struct FPoint
{
    double X=0.,Y=0.,Z=0.;
    constexpr FPoint operator+(FPoint V) const {return {X+V.X,Y+V.Y,Z+V.Z};}
    constexpr FPoint operator-(FPoint V) const {return {X-V.X,Y-V.Y,Z-V.Z};}
    constexpr FPoint operator-() const {return {-X,-Y,-Z};}
    constexpr FPoint operator*(double S) const {return {X*S,Y*S,Z*S};}
    constexpr FPoint operator/(double S) const {return {X/S,Y/S,Z/S};}
};
constexpr FPoint operator*(double S,FPoint V) {return V*S;}
constexpr FPoint Cross(FPoint A,FPoint B)
{
    return {A.Y*B.Z-A.Z*B.Y,A.Z*B.X-A.X*B.Z,A.X*B.Y-A.Y*B.X};
}
constexpr double Dot(FPoint A,FPoint B) {return A.X*B.X+A.Y*B.Y+A.Z*B.Z;}
inline FPoint Unit(FPoint V)
{
    const double L=std::sqrt(Dot(V,V));
    return L>1.e-10 ? V/L:FPoint{};
}
inline constexpr double RadiansPerDegree=.017453292519943295;
inline FPoint Rotate(FPoint P,double Pitch,double Yaw,double Roll)
{
    const double A=Pitch*RadiansPerDegree,B=Yaw*RadiansPerDegree,C=Roll*RadiansPerDegree;
    const double X=P.X;
    const double Y=P.Y*std::cos(C)+P.Z*std::sin(C), Z=P.Z*std::cos(C)-P.Y*std::sin(C);
    const double U=X*std::cos(A)-Z*std::sin(A);
    return {U*std::cos(B)-Y*std::sin(B),U*std::sin(B)+Y*std::cos(B),X*std::sin(A)+Z*std::cos(A)};
}
template<class Sink>
struct TModel
{
    Sink& Out;
    void Tri(FPoint A,FPoint B,FPoint C,unsigned Color)
    {
        Out.Triangle(A,B,C,Color);
    }
    void Quad(FPoint A,FPoint B,FPoint C,FPoint D,unsigned Color)
    {
        Tri(A,B,C,Color);Tri(A,C,D,Color);
    }
    void Block(FPoint P,FPoint X,FPoint Y,FPoint Z,FPoint Size,double Bevel,unsigned Color)
    {
        const double R[3]={Size.X*.5,Size.Y*.5,Size.Z*.5};
        if(R[0]<=0. || R[1]<=0. || R[2]<=0.)return;
        double B=Bevel>0.?Bevel:0.;
        for(double H:R)if(B>H*.94)B=H*.94;
        const FPoint Axes[3]={X,Y,Z};
        FPoint Half[3],Inset[3],Cut[3];
        for(int I=0;I<3;++I)
        {
            Half[I]=Axes[I]*R[I];
            Cut[I]=Axes[I]*B;
            Inset[I]=Half[I]-Cut[I];
        }
        for(int I=0;I<3;++I)
        {
            const int J=(I+1)%3,K=(I+2)%3;
            const auto U=Inset[J],V=Inset[K];
            for(int S=-1;S<=1;S+=2)
            {
                const auto O=P+Half[I]*S;
                Quad(O-U*S-V,O+U*S-V,O+U*S+V,O-U*S+V,Color);
                if(B<=0.)continue;
                for(int T=-1;T<=1;T+=2)
                {
                    const auto A=O+Inset[J]*T,D=P+Inset[I]*S+Half[J]*T;
                    const auto W=V*(S*T);
                    Quad(A-W,D-W,D+W,A+W,Color);
                }
            }
        }
        if(B<=0.)return;
        for(int L=-1;L<=1;L+=2)for(int M=-1;M<=1;M+=2)for(int N=-1;N<=1;N+=2)
        {
            const auto C=P+Inset[0]*L+Inset[1]*M+Inset[2]*N;
            const auto A=C+Cut[0]*L,D=C+Cut[1]*M,E=C+Cut[2]*N;
            if(L*M*N>0) Tri(A,D,E,Color); else Tri(A,E,D,Color);
        }
    }
    void Box(FPoint P,FPoint Size,unsigned Color,double Pitch=0.,double Yaw=0.,double Roll=0.,double Bevel=0.)
    {
        Block(P,Rotate({1,0,0},Pitch,Yaw,Roll),Rotate({0,1,0},Pitch,Yaw,Roll),
            Rotate({0,0,1},Pitch,Yaw,Roll),Size,Bevel,Color);
    }
    void Beam(FPoint A,FPoint B,double Width,double Height,unsigned Color,double Bevel=0.)
    {
        const auto D=B-A,X=Unit(D),Y=Unit(Cross(std::abs(X.Z)>.97?FPoint{0,1,0}:FPoint{0,0,1},X));
        Block((A+B)*.5,X,Y,Cross(X,Y),{std::sqrt(Dot(D,D)),Width,Height},Bevel,Color);
    }
    void Tube(FPoint A,FPoint B,double R0,double R1,unsigned Color,int Sides=12)
    {
        const auto X=Unit(B-A),Y=Unit(Cross(std::abs(X.Z)>.97?FPoint{0,1,0}:FPoint{0,0,1},X)),Z=Cross(X,Y);
        for(int I=0;I<Sides;++I)
        {
            const double T=6.283185307179586/Sides;
            const auto V=Y*std::cos(I*T)+Z*std::sin(I*T);
            const auto W=Y*std::cos((I+1)*T)+Z*std::sin((I+1)*T);
            if(R0>0.){Tri(A,A+W*R0,A+V*R0,Color);Tri(A+V*R0,A+W*R0,B+W*R1,Color);}
            if(R1>0.){Tri(B,B+V*R1,B+W*R1,Color);Tri(A+V*R0,B+W*R1,B+V*R1,Color);}
        }
    }
};
}
