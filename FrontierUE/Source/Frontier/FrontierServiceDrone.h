#pragma once
#include "FrontierFreighterMesh.h"
#include <initializer_list>

// Local centimetres. The body and its two counter-rotating impellers are
// independent rigid meshes, driven by the existing support ability clock.
namespace FrontierServiceDrone
{
using Point=FrontierFreighter::FPoint;
inline constexpr double Turn=6.283185307179586;
inline constexpr double Offset=38.5;
inline constexpr unsigned Lamp=0x1000000,Carbon=0x202B37,Steel=0x738797,Porcelain=0xDCE6E0,
    Copper=0xFF942B,Trim=0xB4C4CB,Insulator=0x111823,Blade=0x476073;
inline double Spin(int Side,double Clock)
{
    return Side*std::remainder(Clock*901.,360.);
}

template<class Sink>
void Impeller(Sink& Out,int Side)
{
    FrontierFreighter::TModel<Sink> M{Out};
    // Mirrored swept blades with opposite pitch. Preserve winding on the
    // mirrored side by rotating the local chord, never scaling the mesh by -1.
    for(int I=0;I<5;++I)
    {
        const double A=Turn*I/5.;
        const Point Radial={std::cos(A),std::sin(A),0.};
        const Point Chord={-Radial.Y,Radial.X,0.};
        const Point Chute=Chord*.951+Point{0.,0.,.309*Side};
        const Point Axis=FrontierFreighter::Cross(Radial,Chute);
        const auto Slice=[&](double R,double Width,double Sweep,int Edge,int Surface){
            return Radial*R+Chord*(Side*Sweep)+Chute*(Width*Edge)+Axis*(.21*Surface);
        };
        // Shared end profile between the blade and its painted warning tip.
        Point Outer[3][4];
        for(int J=0;J<3;++J)
        {
            const double R=J==0?2.45:J==1?11.2:12.22;
            const double W=J==0?.86:J==1?2.31:1.93;
            const double S=J==0?0.:J==1?-2.0:-2.55;
            for(int K=0;K<4;++K)Outer[J][K]=Slice(R,W,S,K==0||K==3?-1:1,K<2?-1:1);
        }
        M.Quad(Outer[0][3],Outer[0][2],Outer[0][1],Outer[0][0],Blade);
        for(int J=0;J<2;++J)for(int K=0;K<4;++K)
        {
            const int L=(K+1)%4;
            M.Quad(Outer[J][K],Outer[J][L],Outer[J+1][L],Outer[J+1][K],J?Copper:Blade);
        }
        M.Quad(Outer[2][0],Outer[2][1],Outer[2][2],Outer[2][3],Copper);
    }
    M.Tube({0,0,-1.47},{0,0,1.56},3.41,3.21,Steel,20);
    M.Tube({0,0,1.42},{0,0,2.4},3.0,2.17,Copper,20);
    M.Tube({0,0,2.31},{0,0,2.64},1.13,1.08,Insulator,12);
}

template<class Sink>
void Frame(Sink& Out)
{
    FrontierFreighter::TModel<Sink> M{Out};
    // A cut-back ceramic cowling leaves the rear service port and heatsink exposed.
    M.Box({0,0,-.8},{38,29,14},Carbon,0,0,0,3.8);
    M.Box({1,0,4.6},{36,28,8},Porcelain,0,0,0,3.4);
    M.Box({2,0,8.52},{30,11,2.2},Copper,0,0,0,.92);
    M.Box({-2,0,9.58},{15,7,.75},Insulator,0,0,0,.22);
    for(int J=-2;J<=2;++J)M.Box({-2.+2.71*J,0,10.03},{1.16,6.6,.64},Steel,0,0,0,.16);
    M.Box({-16.2,0,-.27},{9,24,12},Steel,0,0,0,2.15);
    M.Box({-20.8,0,.1},{1.49,20.8,8.3},Insulator,0,0,0,.63);
    for(double S:{-1.,1.})
    {
        M.Box({-21.51,6.38*S,1.9},{.92,6.84,1.92},Lamp,0,0,0,.3);
        for(int J=0;J<4;++J)M.Box({-21.6,(3.4+1.86*J)*S,-1.46},{.58,.86,2.4},Trim);
        M.Box({-1.,14.1*S,.2},{30,4.8,10.8},Copper,0,0,0,1.8);
        M.Box({-3.,16.23*S,.3},{17,1.24,5.4},Insulator,0,0,0,.46);
        M.Box({-1.,16.97*S,.3},{10,.49,1.7},Lamp);
        // Landing skids, twin fork and exposed hinge.
        M.Beam({-12,7*S,-5},{-9,11*S,-11.4},1.8,1.84,Steel,.4);
        M.Beam({12,7*S,-5},{9,11*S,-11.4},1.8,1.84,Steel,.4);
        M.Box({0,11*S,-11.42},{26,2.5,2.52},Carbon,0,0,0,.95);
        for(double F:{-1.,1.})
        {
            M.Beam({11*F,12*S,.5},{7.4*F,25*S,.2},5.,4.7,Steel,.84);
            M.Beam({11*F,14*S,2.73},{7.4*F,24.5*S,2.53},2.91,1.03,Porcelain,.34);
            M.Tube({10*F,17*S,2.52},{10*F,17*S,3.53},1.23,1.,Carbon,10);
        }

        // Hollow, rolled shroud. The lateral locator arcs are embedded in
        // its profile rather than stacked over a coplanar emissive surface.
        const Point Centre{0,Offset*S,0};
        constexpr int Segments=48;
        struct Lip{double Radius,Height; unsigned Paint;};
        constexpr Lip Profile[]={{13.92,-3.15,Steel},{16.03,-3.15,Carbon},{17.54,-1.82,Carbon},
            {17.54,-.82,Lamp},{17.54,.72,Steel},{17.54,1.95,Porcelain},
            {16.47,3.17,Porcelain},{14.47,3.17,Trim},{13.6,2.44,Insulator},{13.6,-2.36,Carbon}};
        for(int I=0;I<Segments;++I)
        {
            const auto Rim=[&](int Index,int Row){
                const double Angle=Turn*(Index%Segments)/Segments;
                const auto& T=Profile[Row];
                return Centre+Point{T.Radius*std::cos(Angle),T.Radius*std::sin(Angle),T.Height};
            };
            for(int J=0;J<10;++J)
            {
                const int Next=(J+1)%10;
                unsigned Tone=Profile[J].Paint;
                if(Tone==Lamp && I%12>=9)Tone=Insulator;
                if(J>=5 && J<=7 && (I%12<2 || I%12>=10))Tone=Copper;
                M.Quad(Rim(I,J),Rim(I+1,J),Rim(I+1,Next),Rim(I,Next),Tone);
            }
        }
        for(int J=0;J<3;++J)
        {
            const double Angle=Turn*J/3.;
            const Point Spoke{std::cos(Angle),std::sin(Angle),0.};
            const Point Root=Centre+Point{0.,0.,-2.67};
            M.Beam(Root,Root+Spoke*14.37,1.02,.92,Steel,.18);
        }
        M.Tube(Centre+Point{0.,0.,-4.21},Centre+Point{0.,0.,-1.72},2.45,3.21,Carbon,16);
        M.Tube(Centre+Point{0.,0.,-4.34},Centre+Point{0.,0.,-4.18},1.72,1.72,Lamp,16);
    }
    M.Tube({-21.3,0,.16},{-22.1,0,.16},3.04,2.6,Copper,18);
    M.Tube({-22.0,0,.16},{-22.5,0,.16},2.1,1.75,Lamp,18);
    // Forward rangefinder with independently coloured retention collar.
    M.Tube({16,0,-1},{21,0,-1},7.,6.47,Steel,20);
    M.Tube({20.91,0,-1},{22.6,0,-1},6.24,5.39,Copper,20);
    M.Tube({22.56,0,-1},{23.4,0,-1},5.1,4.36,Carbon,20);
    M.Tube({23.17,0,-1},{23.82,0,-1},3.41,2.85,Lamp,20);
}
}
