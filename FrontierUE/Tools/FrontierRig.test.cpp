// Standalone MSVC tests of the exact two-link and two-grip solvers used by UE.
#include "../Source/Frontier/FrontierRigIK.h"
#include <cassert>
#include <cstdio>

struct V
{
    double X,Y,Z;
    V(double X_,double Y_,double Z_):X(X_),Y(Y_),Z(Z_){}
    V operator+(V B)const {return {X+B.X,Y+B.Y,Z+B.Z};}
    V operator-(V B)const {return {X-B.X,Y-B.Y,Z-B.Z};}
    V operator*(double S)const {return {X*S,Y*S,Z*S};}
};

int main()
{
    using namespace FrontierRigIK;
    int Samples=0;
    for(int Frame=0;Frame<720;++Frame)
    {
        const double T=Frame*.5*3.141592653589793/180.;
        const V Hip(0,0,110);
        V Foot(std::cos(T)*61,std::sin(T)*19,16+std::sin(T)*32);
        const V Knee=Bend(Hip,Foot,V(1,.12,0),48.35035,47.088);
        assert(std::abs(Length(Knee-Hip)-48.35035)<1.e-6);
        assert(std::abs(Length(Foot-Knee)-47.088)<1.e-6);
        const double Limit=16+std::sqrt(95.*95.-(Foot.X*Foot.X+Foot.Y*Foot.Y));
        const double Height=LimitHeight(110,Limit);
        assert(Height<=Limit && Height<=110);
        for(int Titan=0;Titan<2;++Titan)
        {
            const V L(7,Titan?-30:-23,160);
            const V R(-7,Titan?30:23,160);
            const V Contact(Titan?19.4:18.7,Titan?-36:-2.2,Titan?9:-1.8);
            const V Target(std::sin(T)*82,Titan?49:14.5,160-80*std::cos(T));
            const double Upper=Titan?35.55:30.7,Lower=Titan?31.22:26.0;
            const double Range=Upper+Lower-1.15;
            const V Grip=FitGrip(Target,L-Contact,R,Range);
            assert(Length(Grip+Contact-L)<=Range+1.e-6);
            assert(Length(Grip-R)<=Range+1.e-6);
            V Wrist=Grip+Contact;
            const V Elbow=Bend(L,Wrist,V(-.2,-.8,-1.),Upper,Lower);
            assert(std::abs(Length(Elbow-L)-Upper)<1.e-6);
            assert(std::abs(Length(Wrist-Elbow)-Lower)<1.e-6);
            ++Samples;
        }
    }
    const V Origin(0,0,0);
    V Collapsed=Origin;
    const V Middle=Bend(Origin,Collapsed,V(0,0,-1),20,20);
    assert(std::abs(Length(Middle)-20.)<1.e-6);
    assert(std::abs(Length(Collapsed-Middle)-20.)<1.e-6);
    std::printf("PASS: %d IK samples, two skeleton sizes and singularity fallback\n",Samples);
}
