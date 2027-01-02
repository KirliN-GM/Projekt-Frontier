#pragma once

#include "FrontierFreighterMesh.h"
#include <cmath>

namespace FrontierFreighter
{
    // One wheel, local Y axle, centimetres. Side reflects only the axial
    // coordinate, so both tyres have the same forward tread direction.
    template<class T>
    void Wheel(T& G,int Side)
    {
        constexpr double Turn=6.2831853071795864769;
        constexpr unsigned Casing=0x24292C, Groove=0x12171B, Rib=0x30363A;
        constexpr unsigned Iron=0x49545B, Steel=0x849098, Lip=0xC6C4B6;
        constexpr unsigned Recess=0x222C32, Seal=0x161D21, Paint=0xEB6A1C;
        const double Sign=Side<0?-1.:1.;
        const auto Point=[&](double A,double R,double Y) -> FPoint
        {
            return {R*std::cos(A),Y*Sign,R*std::sin(A)};
        };
        const auto Panel=[&](FPoint A,FPoint B,FPoint C,FPoint D,unsigned Colour)
        {
            if(Side<0) G.Quad(A,D,C,B,Colour);
            else G.Quad(A,B,C,D,Colour);
        };
        const auto Cap=[&](FPoint A,FPoint B,FPoint C,unsigned Colour)
        {
            if(Side<0) G.Tri(C,B,A,Colour);
            else G.Tri(A,B,C,Colour);
        };

        // Continuous lathed section from the inside of the axle to the
        // outboard reduction hub. Each colour applies to the next band.
        struct FSection { double R,Y; unsigned Colour; };
        constexpr FSection Section[]={
            {0,-10.7,Iron},{9.5,-10.7,Steel},{10.4,-10,Iron},{11,-6,Recess},
            {17,-7,Iron},{18.5,-13.7,Steel},{20,-14,Groove},{21,-14,Casing},
            {24.5,-16.3,Rib},{28,-17.5,Casing},{31.3,-16.7,Casing},
            {34.5,-12.3,Groove},{34.5,12.3,Casing},{31.3,16.7,Casing},
            {29,17.4,Rib},{28.7,17.5,Rib},{28,17.5,Casing},
            {24.3,16.8,Groove},{24,16.3,Rib},{23.6,16.5,Casing},
            {21,14.4,Seal},{20.5,14.35,Iron},{20.3,15.2,Lip},{19.6,15.6,Steel},
            {17.3,15.6,Iron},{16.7,14.8,Recess},{16.3,10.8,Iron},
            {14,10.1,Steel},{11.4,12,Iron},{10.7,13.4,Lip},{7.6,13.4,Recess},
            {7.2,12.9,Seal},{6.7,12.9,Iron},{6.2,15.7,Steel},
            {5.4,16.2,Iron},{3.6,16.2,Recess},{3.25,15.9,Steel},{0,15.9,0}
        };
        constexpr int Segments=40;
        for(int I=0;I<Segments;++I)
        {
            const double A=Turn*I/Segments, B=Turn*(I+1)/Segments;
            for(int J=1;J<int(sizeof(Section)/sizeof(Section[0]));++J)
            {
                const FSection& L=Section[J-1];
                const FSection& H=Section[J];
                const auto P=Point(A,L.R,L.Y), Q=Point(A,H.R,H.Y);
                const auto U=Point(B,H.R,H.Y), V=Point(B,L.R,L.Y);
                if(L.R==0) Cap(P,Q,U,L.Colour);
                else if(H.R==0) Cap(P,Q,V,L.Colour);
                else Panel(P,Q,U,V,L.Colour);
            }
        }

        // Stagger the pairs by half a pitch. Shoulder blocks wrap down
        // the casing; the centre chevrons meet the 36.5 cm running circle.
        constexpr int Pitches=24;
        constexpr double Pitch=Turn/Pitches;
        for(int I=0;I<Pitches;++I) for(int Row=0;Row<2;++Row)
        {
            const double Direction=Row?-1.:1.;
            const double Start=Pitch*(I+(Row?.5:0.));
            const unsigned Surface=I%3==Row?0x393E40:0x34393B;
            // Each section is wound around the radial axis, then swept to
            // the next section. Intersect the core without exposing the base.
            const auto Pad=[&](bool Shoulder)
            {
                struct FLevel {double First,Last,R0,R1,Skew,Half;};
                constexpr FLevel Centre[]={
                    {.32,8.85,33.9,33.9,.106,.091},
                    {.43,8.73,36.1,36.1,.103,.086},
                    {.84,8.34,36.5,36.5,.094,.074}
                };
                constexpr FLevel Outer[]={
                    {9.3,16.35,33.9,30.4,-.052,.093},
                    {9.45,17.3,35.97,31.7,-.049,.085},
                    {9.87,14.5,36.38,35.7,-.031,.076}
                };
                const auto* Levels=Shoulder?Outer:Centre;
                const double Base=Start+(Shoulder?-.04:0.);
                FPoint Rings[3][4];
                for(int J=0;J<3;++J)
                {
                    const auto& L=Levels[J];
                    for(int K=0;K<4;++K)
                    {
                        const bool Last=(K==1 || K==2)==(Row==0);
                        const double Angle=Base+(K<2?-L.Half:L.Half)+(Last?L.Skew:0.);
                        Rings[J][K]=Point(Angle,Last?L.R1:L.R0,Direction*(Last?L.Last:L.First));
                    }
                }
                Panel(Rings[0][3],Rings[0][2],Rings[0][1],Rings[0][0],Groove);
                for(int J=0;J<2;++J) for(int K=0;K<4;++K)
                {
                    const int Next=(K+1)%4;
                    Panel(Rings[J][K],Rings[J][Next],Rings[J+1][Next],Rings[J+1][K],J?Rib:Casing);
                }
                Panel(Rings[2][0],Rings[2][1],Rings[2][2],Rings[2][3],Surface);
            };
            Pad(false);
            Pad(true);
        }

        // A recessed socket and locknut for each stud. The rim marker
        // crosses one retaining screw and makes rolling direction legible.
        const auto Stud=[&](double A,double R,double Y,double Width,double Height,unsigned Colour,int N)
        {
            const FPoint Base=Point(A,R,Y), Top=Point(A,R,Y+Height);
            for(int J=0;J<N;++J)
            {
                const auto U=Point(A+J*Turn/N,Width,0);
                const auto V=Point(A+(J+1)*Turn/N,Width,0);
                Panel(Base+U,Top+U,Top+V,Base+V,Colour);
                Cap(Base,Base+U,Base+V,Colour);
                Cap(Top,Top+V,Top+U,Colour);
            }
        };
        for(int I=0;I<8;++I)
        {
            const double A=Turn*I/8;
            Stud(A,9.25,13.22,1.22,.42,Seal,10);
            Stud(A,9.25,13.51,.91,1.62,Steel,6);
            Stud(A,9.25,15.06,.53,.26,Iron,6);
            Stud(A+.16,18.48,15.46,.49,.5,Recess,6);
            Stud(A+.55,18.48,15.46,.49,.5,Recess,6);
        }
        // A short machined witness plate and raised moulding ribs. Each
        // small solid closes below the supporting surface to hide its seam.
        const auto Strip=[&](double A,double B,double Skew,double Inner,double Outer,
                             double Y0,double Y1,unsigned Colour)
        {
            FPoint Face[4]={Point(A+Skew,Outer,Y1),Point(A,Inner,Y0),
                            Point(B,Inner,Y0),Point(B+Skew,Outer,Y1)};
            const auto Into=Point(0.,0.,-.5);
            Panel(Face[0],Face[1],Face[2],Face[3],Colour);
            Panel(Face[3]+Into,Face[2]+Into,Face[1]+Into,Face[0]+Into,Colour);
            for(int J=0;J<4;++J)
            {
                const int K=(J+1)%4;
                Panel(Face[J],Face[J]+Into,Face[K]+Into,Face[K],Colour);
            }
        };
        Strip(-.04,.231,0.,17.63,19.53,15.78,15.78,Paint);
        for(int I=0;I<8;++I) for(int J=0;J<5;++J)
        {
            const double A=I*Turn/8+J*.049+.02;
            Strip(A,A+.029,.044,24.93,27.46,17.04,17.49,Rib);
        }
        // The dust-capped valve is visibly offset from the fastener pattern.
        Stud(.37,14.4,9.91,.73,1.58,Seal,10);
        Stud(.37,14.4,11.38,.52,3.33,Iron,10);
        Stud(.37,14.4,14.65,.64,1.02,Groove,10);
    }
}
