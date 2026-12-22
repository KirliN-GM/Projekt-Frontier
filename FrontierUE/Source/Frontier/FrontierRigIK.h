#pragma once

#include <cmath>

namespace FrontierRigIK
{
    // ScoutFooting.PlaneAtAnkle, in cm. Retain the plane normal at a stair,
    // never incline a foot towards a second deck under an unsupported toe.
    constexpr double Heel=-8.4, Toe=20.;
    struct FContact
    {
        double Rise=0,Forward=0,Side=0;
        bool Valid=false;
    };
    inline FContact Contact(double Height,double Along,double Across,double Up)
    {
        if (Up<.76 || std::abs(Height)>34.) return {};
        return {Height,-Along/Up,-Across/Up,true};
    }
    inline FContact FootPlane(FContact Back,FContact Front)
    {
        const double A=Back.Rise-Heel*Back.Forward, B=Front.Rise-Toe*Front.Forward;
        if (!Back.Valid && !Front.Valid) return {};
        if (!Front.Valid || (Back.Valid && std::abs(A-B)>9.5 && A>B)) return {A,Back.Forward,Back.Side,true};
        if (!Back.Valid || std::abs(A-B)>9.5) return {B,Front.Forward,Front.Side,true};
        const double Grade=(Front.Rise-Back.Rise)/(Toe-Heel), Bank=(Front.Side+Back.Side)*.5;
        const double Inv=1./std::sqrt(1.+Grade*Grade+Bank*Bank);
        return Contact(Back.Rise-Heel*Grade,-Grade*Inv,-Bank*Inv,Inv);
    }

    template<class V> double Dot(const V& A,const V& B)
    {
        return A.X*B.X + A.Y*B.Y + A.Z*B.Z;
    }

    template<class V> double Length(const V& Vector) { return std::sqrt(Dot(Vector,Vector)); }
    template<class V> V Unit(const V& A,const V& Backup)
    {
        const double D=Length(A);
        return D>1.e-7 ? A*(1./D) : Backup;
    }

    // Solve the intersection of two spheres. The requested wrist/ankle is
    // clamped into the reachable shell, never by elongating a mesh segment.
    template<class V> V Bend(const V& Start,V& End,const V& Pole,double Upper,double Lower)
    {
        const V Ray=Unit(End-Start,V(0,0,-1));
        const double Min=std::abs(Upper-Lower)+.001, Max=Upper+Lower-.001;
        double Distance=Length(End-Start);
        Distance=Distance<Min ? Min : Distance>Max ? Max : Distance;
        End=Start+Ray*Distance;
        const double Along=(Upper*Upper-Lower*Lower+Distance*Distance)/(2.*Distance);
        const V Fallback=std::abs(Ray.X)<.8 ? V(1,0,0) : V(0,1,0);
        const V Out=Unit(Pole-Ray*Dot(Pole,Ray),Unit(Fallback-Ray*Dot(Fallback,Ray),V(0,0,1)));
        return Start+Ray*Along+Out*std::sqrt(std::abs(Upper*Upper-Along*Along));
    }

    // Two wrist sockets are fixed in the gun frame. Find the closest legal
    // grip translation in their shared workspace, before solving either arm.
    template<class V> V FitGrip(V Wanted,const V& A,const V& B,double Reach)
    {
        const auto Clamp=[&](const V& Center)
        {
            const V D=Wanted-Center;
            return Length(D)>Reach ? Center+Unit(D,V(1,0,0))*Reach : Wanted;
        };
        const V Primary=Clamp(A), Support=Clamp(B);
        if (Length(Primary-B)<=Reach) return Primary;
        if (Length(Support-A)<=Reach) return Support;
        const V Center=(A+B)*.5, Axis=Unit(B-A,V(0,1,0));
        const double R2=Reach*Reach-Dot(A-Center,A-Center);
        if (R2<=0.) return Center;
        const V Offset=Wanted-Center;
        return Center+Unit(Offset-Axis*Dot(Axis,Offset),V(0,0,0))*std::sqrt(R2);
    }

    inline double LimitHeight(double Height,double Limit)
    {
        const double Gap=6.8-std::abs(Height-Limit);
        return (Height<Limit ? Height:Limit)-(Gap>0 ? Gap*Gap/27.2:0.);
    }
}
