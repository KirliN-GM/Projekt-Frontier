#pragma once

#include "FrontierFreighterMesh.h"
#include <cmath>
#include <initializer_list>

// Khepri recovery vehicle, cargo unit 07. The body origin is on the nominal
// ground plane, not the suspension centre. All six tyres are separate draws.
namespace FrontierFreighter
{
template<class T> void Body(T& G)
{
    constexpr unsigned Ink=0x172129u, Tyre=0x21292cu, Recess=0x0b141cu, Blackout=0x0e1e27u;
    constexpr unsigned Plate=0x34434du, Steel=0x53626au, Alloy=0x899398u, Edge=0xb3bab6u;
    constexpr unsigned Sand=0xc9c5b6u, Shell=0xe0ded2u, Shade=0xa7a699u;
    constexpr unsigned Orange=0xe96921u, Copper=0xac421bu, Ochre=0xff973bu, Gold=0xe8a557u;
    constexpr unsigned Glass=0x183648u, Tint=0x244458u;
    constexpr unsigned Lamp=0x00eeffu, Stop=0xff3300u, Beacon=0xffaa00u;
    constexpr double Tau=6.283185307179586;
    const FPoint X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
    auto Box=[&](FPoint P,FPoint D,unsigned C,double B=0.){G.Box(P,D,C,0.,0.,0.,B);};
    auto Disc=[&](FPoint P,FPoint N,double DimR,double H,unsigned C,int Sides=8)
    {
        G.Tube(P,P+N*H,DimR,DimR,C,Sides);
    };
    // Sweep a closed, counterclockwise convex section in the YZ plane.
    // Separate stations allow the pod to taper at the pressure seals.
    auto Pod=[&](double A,double B,double W,double H,double Cut,unsigned C)
    {
        const FPoint P[]={{0.,-W+Cut,-H},{0.,W-Cut,-H},{0.,W,-H+Cut},{0.,W,H-Cut},
                          {0.,W-Cut,H},{0.,-W+Cut,H},{0.,-W,H-Cut},{0.,-W,-H+Cut}};
        const FPoint O{A,0.,151.},Q{B,0.,151.};
        for(int I=0;I<8;++I)
        {
            const FPoint U=P[I],V=P[(I+1)%8];
            G.Tri(O,O+V,O+U,C);
            G.Quad(O+U,O+V,Q+V,Q+U,C);
            G.Tri(Q,Q+U,Q+V,C);
        }
    };
    // A convex extrusion across the cab. The XZ section starts at bottom
    // left and winds towards the nose, so its front face points to -Y.
    struct FSection {double X,Z;};
    auto Cab=[&](double A,double B,std::initializer_list<FSection> Shape,unsigned C)
    {
        const auto* V=Shape.begin();
        const int N=static_cast<int>(Shape.size());
        auto R=[&](int I,double Side){return FPoint{V[I].X,Side,V[I].Z};};
        for(int I=0;I<N;++I)
        {
            const int J=(I+1)%N;
            G.Quad(R(I,A),R(I,B),R(J,B),R(J,A),C);
            if(I>0 && I+1<N)
            {
                G.Tri(R(0,A),R(I,A),R(J,A),C);
                G.Tri(R(0,B),R(J,B),R(I,B),C);
            }
        }
    };

    // Double spine. The longitudinal rails and skid trays leave a full
    // steering pocket outboard of 56 cm, including under the rear tandem.
    Box({-2.,0.,76.},{385.,106.,20.},Ink,4.);
    Box({-6.,0.,48.},{318.,61.,27.},Plate,6.);
    for(double Station:{-122.,-43.,116.})
    {
        G.Tube({Station,-55.,44.},{Station,55.,44.},11.,11.,Ink,16);
        G.Tube({Station,-24.,43.},{Station,24.,43.},17.,17.,Steel,12);
        Box({Station,0.,27.},{32.,38.,6.},Ink,2.);
    }
    for(double S:{-1.,1.})
    {
        const FPoint N=Y*S;
        Box({0.,S*45.,57.},{361.,12.,27.},Steel,3.);
        Box({-7.,S*46.,42.},{308.,14.,5.},Ink,1.3);
        Box({35.,S*47.2,50.},{59.,15.8,45.},Plate,4.);
        for(int I=0;I<6;++I) Box({15.+I*8.,S*55.3,50.},{4.,1.5,32.},Steel);
        for(double Station:{-122.,-43.,116.})
        {
            Box({Station,S*42.,58.},{42.,24.,33.},Ink,4.);
            for(double J:{-1.,1.})
            {
                const FPoint A{Station+J*12.,S*51.,40.},B{Station+J*23.,S*51.,72.};
                G.Tube(A,A+(B-A)*.61,2.1,2.1,Edge);
                G.Tube(A+(B-A)*.38,B,3.8,3.8,Copper);
            }
        }
        // Overlapping running boards with an orange inset and fasteners.
        for(double Front:{-1.,1.})
        {
            const double M=Front>0.?113.:-86.,L=Front>0.?162.:205.;
            Box({M,S*88.,91.},{L,48.,9.},Plate,2.4);
            Box({M,S*109.,93.},{L-6.,8.,9.},Ink,1.8);
            Box({M,S*113.,93.},{L-16.,1.4,4.},Orange,.43);
            for(double J:{-.44,-.16,.16,.44})
                Disc({M+J*L,S*113.5,93.},N,1.07,1.1,Steel,6);
        }
        for(double I:{-168.,-115.,-62.,-9.5,49.,101.,153.})
        {
            Box({I,S*99.,96.},{45.,17.,1.9},Steel,.55);
            for(int J=0;J<6;++J)
                Box({I-16.+J*6.4,S*99.,97.1},{2.5,11.,.7},Ink);
        }
    }
    Box({0.,0.,92.7},{382.,175.,12.8},Plate,3.);

    // Clamshell pod. Four over-centre clamps per side and a service drum on
    // top make a legible silhouette both from the road and the high camera.
    Pod(-182.,17.,84.,51.,19.,Plate);
    Pod(-179.,14.,85.4,52.4,20.,Sand);
    for(double P:{-173.,-117.,-49.,8.})
    {
        Pod(P-5.8,P+5.8,87.,54.,21.,Ink);
        Pod(P-4.1,P+4.1,88.4,55.4,21.8,Steel);
        Pod(P-2.8,P+2.8,88.86,55.86,22.05,Orange);
        for(double S:{-1.,1.})
        {
            const FPoint N=Y*S;
            Box({P,S*88.,119.},{14.,9.,23.},Ink,1.6);
            Box({P,S*92.,119.},{10.,5.,15.},Steel,1.);
            Box({P,S*94.8,118.},{6.,1.9,8.},Ochre,.7);
            G.Tube({P-6.,S*95.,124.},{P+6.,S*95.,124.},1.6,1.6,Alloy,8);
            Disc({P,S*89.,170.},N,3.1,1.5,Ink,12);
            Disc({P,S*90.4,170.},N,1.55,1.2,Edge,6);
            Box({P,S*55.,207.4},{13.,15.,3.},Ink,.9);
            Box({P,S*55.,209.},{8.,11.,2.},Steel,.6);
            for(double D:{-1.,1.})
                Disc({P,S*55.+D*3.,209.7},Z,1.08,1.05,Edge,6);
            // Recessed sockets on the sloping upper facets.
            G.Box({P,S*78.,196.2},{7.4,18.,2.4},Plate,0.,0.,45.*S,.55);
            G.Box({P,S*78.8,197.},{4.1,12.,1.2},Alloy,0.,0.,45.*S,.35);
        }
    }
    for(double S:{-1.,1.})
    {
        const FPoint N=Y*S;
        for(double P:{-145.,-20.5})
        {
            Box({P,S*85.6,151.},{40.,3.,59.},Shade,1.);
            Box({P,S*87.,151.},{38.,2.5,56.},Shell,.85);
            for(double I:{-1.,1.})
            {
                G.Box({P+I*8.6,S*89.,152.},{10.,4.,44.},Sand,0.,0.,0.,1.6);
                Box({P+I*8.6,S*91.,148.},{4.,.75,28.},Shade);
                for(double J:{-1.,1.})
                    Disc({P+I*15.,S*88.,151.+J*23.},N,.88,1.,Steel,6);
            }
            Box({P,S*88.9,176.},{23.,2.,3.},Copper,.45);
            G.Box({P,S*75.95,194.65},{40.,22.,3.},Shade,0.,0.,45.*S,.9);
            G.Box({P,S*76.65,195.35},{37.,19.,2.},Shell,0.,0.,45.*S,.7);
            for(int I=0;I<5;++I)
                G.Box({P-11.6+I*5.8,S*78.3,195.6},{2.5,11.,.8},Plate,0.,0.,45.*S);
        }
        // Fleet panel. Mirror the local writing axis, not the glyphs.
        const FPoint Badge{-83.,S*90.2,153.},U=X*(-S);
        Box(Badge-N*3.2,{54.,4.,56.},Ink,1.55);
        Box(Badge-N*.8,{50.,2.,52.},Orange,.62);
        auto Mark=[&](double A,double B,double W,double H)
        {
            Box(Badge+U*A+Z*B+N*.29,{W,.24,H},Ink);
        };
        Mark(-10.,10.5,15.,4.4); Mark(-10.,-10.5,15.,4.4);
        for(double I:{-1.,1.})Mark(-10.+I*5.3,0.,4.4,16.3);
        Mark(10.,10.5,16.5,4.4);
        G.Box(Badge+U*11.+N*.29-Z*2.35,{4.9,.24,20.5},Ink,25.*S,0.,0.);
        for(double D:{-1.,1.}) Mark(0.,D*18.,37.,1.3);
        for(double D:{-1.,1.})for(double H:{-1.,1.})
            Disc(Badge+U*(20.9*D)+Z*(22.*H),N,1.,.75,Steel,6);
        // Longitudinal impact rail, with visible saddles and latch rods.
        for(double H:{111.,115.})
            G.Tube({-177.,S*98.,H},{14.,S*98.,H},1.7,1.7,H>112.?Alloy:Steel,10);
        for(double P:{-169.,-119.6,-46.4,5.})
            Box({P,S*95.5,113.},{6.,11.,11.5},Plate,1.25);
        Box({-83.,S*75.,193.5},{47.,7.,6.},Ink,1.);
        for(double I:{-1.,1.})
            G.Beam({-83.+I*21.,S*75.,193.},{-83.+I*21.,S*78.,201.},3.,3.,Steel,.45);
        G.Tube({-104.,S*78.,201.},{-62.,S*78.,201.},1.6,1.6,Ochre,10);
    }

    Disc({-83.,0.,203.1},Z,35.,3.,Plate,28);
    Disc({-83.,0.,205.9},Z,31.9,2.4,Ink,28);
    Disc({-83.,0.,208.},Z,28.,2.,Alloy,28);
    Disc({-83.,0.,209.8},Z,24.5,1.8,Shade,28);
    Disc({-83.,0.,211.5},Z,12.,1.,Plate,20);
    for(int I=0;I<12;++I)
    {
        const double A=I*Tau/12.;
        const FPoint R{std::cos(A),std::sin(A),0.};
        const FPoint C{-83.,0.,208.1};
        Disc(C+R*30.,Z,1.3,1.2,Edge,6);
        if(I%3==0)
            G.Box(C+R*18.+Z*4.1,{10.,5.,2.5},Orange,0.,30.*I,0.,.6);
    }
    for(double K:{-1.,1.})
        Box({-83.,K*6.,214.1},{3.,3.,4.7},Ink,.6);
    Box({-83.,0.,216.5},{3.5,15.,2.3},Steel,.6);
    for(double P:{-145.,-20.5})for(double S:{-1.,1.})
    {
        Box({P,S*29.,204.4},{39.,51.,3.4},Plate,1.);
        Box({P,S*29.,206.2},{34.,46.,1.},Recess);
        for(int I=0;I<8;++I)
            G.Box({P-14.+I*4.,S*29.,207.1},{2.6,42.,1.3},Alloy,26.);
        for(double D:{-1.,1.})
            Box({P,S*29.+D*15.,207.9},{34.,1.8,1.5},Steel);
    }

    // Armoured cab, raised over the front axle. The front plane runs from
    // (182,139) to (154,193). Glass, wipers and seals use the same basis.
    Box({24.,0.,137.},{13.,145.,77.},Recess,2.);
    Cab(-84.,84.,{{31.,100.},{181.,100.},{182.,139.},{154.,193.},{48.,193.},{31.,155.}},Sand);
    Box({107.,0.,116.},{165.,181.,38.},Steel,5.);
    Box({106.,0.,134.},{163.,182.,10.},Orange,2.4);
    Box({99.,0.,195.},{124.,180.,8.},Plate,2.6);
    Box({101.,0.,199.},{116.,174.,5.},Shell,1.9);
    Box({157.,0.,195.8},{13.,183.,6.},Orange,1.8);
    const double Rake=std::atan2(28.,54.)*360./Tau;
    const FPoint F=Rotate(X,Rake,0.,0.),Up=Rotate(Z,Rake,0.,0.),W{168.,0.,166.};
    auto Wind=[&](double D,double V,double H,FPoint Size,unsigned C,double B)
    {
        G.Box(W+F*D+Y*V+Up*H,Size,C,Rake,0.,0.,B);
    };
    Wind(.45,0.,0.,{3.,166.,59.},Ink,.9);
    Wind(1.95,0.,0.,{2.,161.,55.},Blackout,.55);
    Wind(3.5,0.,0.,{4.,5.6,58.},Plate,.9);
    Wind(5.3,0.,0.,{1.6,2.,54.},Alloy,.5);
    for(double S:{-1.,1.})
    {
        const FPoint N=Y*S;
        Wind(2.84,40.*S,0.,{1.8,73.,51.},Glass,.7);
        Wind(3.82,40.*S,21.,{.46,71.,7.},Blackout,.15);
        for(double K:{-1.,1.})
            Wind(4.2,79.*S,22.*K,{2.4,4.,7.},Alloy,.6);
        const FPoint H=W+N*57.-Up*25.+F*4.4;
        Disc(H,F,2.6,2.,Steel,12);
        G.Beam(H+F*1.6,H+F*1.6-N*20.+Up*9.,1.8,1.6,Tyre,.35);
        G.Beam(H+F*1.6+N*8.+Up*6.,H+F*1.6-N*44.+Up*11.57,2.,1.3,Ink,.36);

        auto Pane=[&](double Inner,double Outer,std::initializer_list<FSection> Shape,unsigned Color)
        {
            Cab(S>0.?Inner:-Outer,S>0.?Outer:-Inner,Shape,Color);
        };
        Pane(83.4,86.,{{40.,139.},{180.,139.},{153.,192.},{50.,192.},{40.,164.}},Ink);
        Pane(85.7,87.,{{44.,144.},{88.,144.},{88.,187.},{53.,187.},{44.,163.}},Tint);
        Pane(85.7,87.,{{94.,144.},{172.,144.},{150.,187.},{94.,187.}},Glass);
        Pane(86.7,87.6,{{95.,181.},{152.,181.},{149.,186.},{95.,186.}},Blackout);
        G.Beam({179.,S*86.,139.},{151.,S*86.,193.},6.,7.,Shell,1.);
        Box({91.,S*86.,166.},{5.,5.,50.},Plate,.8);
        Box({127.,S*90.,115.},{99.,7.,27.},Shell,2.4);
        Box({57.,S*90.,115.},{36.,7.,27.},Sand,2.4);
        Box({91.,S*93.6,121.},{17.,2.,5.},Ink,.8);
        Box({91.,S*95.,121.},{11.,1.4,2.},Alloy,.5);
        for(int I=0;I<5;++I)
            G.Box({46.+I*5.7,S*93.6,114.},{3.1,1.5,15.},Recess,19.);
        for(double D:{-1.,1.})
        {
            Box({164.,S*94.,114.+D*7.},{17.,2.,4.},Steel,.55);
            Disc({169.,S*94.8,114.+D*7.},N,1.3,1.35,Edge,6);
        }
        // Two-point mirror hoops and cameras.
        for(double Ht:{148.,168.})
            G.Beam({161.,S*84.,Ht},{157.,S*104.,Ht+4.},3.5,3.8,Ink,.8);
        Box({155.,S*103.,161.},{9.,15.,29.},Plate,2.6);
        Box({151.,S*103.,161.},{3.,12.,25.},Tint,.9);
        Box({159.,S*103.,161.},{3.,12.,23.},Sand,.9);
        Box({160.7,S*103.,162.},{1.6,11.,4.},Orange,.43);
        Disc({155.,S*103.,148.},-Z,3.,4.,Ink,12);
        Disc({155.,S*103.,144.2},-Z,1.8,1.3,Glass,10);

        // Ribbed cooling tower between the cab and the cargo cradle.
        Box({25.,S*78.,146.},{18.,21.,90.},Plate,2.);
        Box({25.,S*88.8,146.},{14.,2.,75.},Recess,.8);
        for(int I=0;I<12;++I)
            G.Box({25.,S*90.,116.+I*5.5},{12.,3.,1.95},Steel,0.,0.,21.*S);
        G.Tube({24.,S*76.,188.},{24.,S*76.,201.},7.,7.,Ink,16);
        Disc({24.,S*76.,198.},Z,8.,4.,Alloy,16);
        Disc({24.,S*76.,201.6},Z,5.5,1.4,Recess,16);
        const FPoint Grip{37.,S*100.,111.};
        for(double Offset:{0.,55.})
            G.Beam(Grip+Z*Offset-N*14.,Grip+Z*Offset,3.9,4.,Steel,.8);
        G.Tube(Grip,Grip+Z*55.,1.85,1.85,Ochre,10);
    }

    // Radiator, crash bar and a pair of replaceable work light cartridges.
    Box({189.,0.,116.},{11.,126.,36.},Ink,3.);
    Box({194.5,0.,116.},{2.,93.,32.},Recess,.8);
    for(int I=0;I<6;++I)
        G.Box({196.,0.,104.5+I*4.7},{3.,89.,1.9},Steel,17.);
    for(double S:{-1.,1.})
    {
        Box({197.,S*31.,116.},{4.,4.,31.},Plate,.65);
        Box({192.,S*70.,118.},{13.,41.,35.},Shell,3.5);
        Box({198.,S*70.,119.},{5.,36.,25.},Plate,1.65);
        Box({200.,S*70.,119.},{3.,33.,21.},Recess,1.1);
        for(double D:{-1.,1.})
        {
            const FPoint Socket{201.,S*70.+D*7.7,121.5};
            Disc(Socket,X,6.65,1.7,Alloy,16);
            Disc(Socket+X*1.58,X,5.5,1.3,Glass,16);
            Disc(Socket+X*2.7,X,4.2,1.2,Lamp,16);
        }
        Box({202.,S*70.,112.5},{1.7,24.,2.3},Orange,.5);
        Box({196.,S*72.,94.},{15.,49.,14.},Plate,2.);
        Box({202.,S*73.,94.},{5.,32.,8.},Shade,1.);
        Box({196.,S*46.,75.},{10.,16.,32.},Ink,2.);
        Box({201.,S*46.,74.},{5.,12.,22.},Orange,1.);
        Disc({203.,S*46.,73.},X,3.8,1.4,Recess,12);
        Disc({204.,S*46.,73.},X,1.8,1.6,Alloy,8);
        for(double D:{-1.,1.})
            Disc({202.5,S*28.,77.+D*6.},X,1.7,1.5,Alloy,6);
    }
    Box({181.,0.,75.},{32.,109.,36.},Plate,5.);
    Box({196.,0.,77.},{14.,71.,22.},Steel,2.);
    Box({203.,0.,77.},{3.,44.,13.},Recess,1.);
    for(double D:{-1.,1.})
        G.Tube({204.,-19.,77.+D*4.},{204.,19.,77.+D*4.},1.6,1.6,Edge,8);
    Box({198.,0.,94.},{12.,95.,11.},Sand,1.8);
    for(int I=-3;I<=3;++I)
        G.Box({204.15,10.*I,94.},{.9,5.,9.},Ink,0.,0.,-27.);
    // Roof pack, light bar and protected identification beacon.
    Box({87.,0.,203.},{63.,79.,7.},Plate,2.);
    Box({87.,0.,206.6},{55.,71.,3.},Steel,.9);
    for(int I=0;I<8;++I)
        Box({66.+I*6.,0.,208.2},{2.5,61.,1.3},Ink);
    for(double S:{-1.,1.})
    {
        Box({132.,S*50.,203.},{13.,58.,9.},Ink,1.7);
        for(int I=0;I<4;++I)
        {
            const FPoint Chip{139.,S*(29.+I*14.),203.};
            Box(Chip,{3.,12.,7.},Steel,.9);
            Box(Chip+X*1.6,{1.9,9.,4.},Lamp,.65);
        }
        for(double D:{-1.,1.})
            Box({91.+D*31.,S*68.,204.},{10.,11.,6.},Ink,1.5);
        G.Tube({54.4,S*68.,207.},{127.6,S*68.,207.},2.1,2.1,Alloy,10);
    }
    Disc({134.,0.,201.},Z,11.,5.,Ink,16);
    Disc({134.,0.,205.8},Z,8.5,9.,Beacon,16);
    Disc({134.,0.,214.6},Z,9.5,2.4,Plate,16);
    for(double S:{-1.,1.})for(double D:{-1.,1.})
        Disc({134.+S*6.6,D*6.6,205.4},Z,1.,10.,Steel,8);

    // Rear service face, recovery lights, ladder and feed couplings.
    Box({-186.,0.,93.},{19.,181.,12.},Steel,2.);
    Box({-186.,0.,73.},{24.,109.,34.},Plate,4.);
    Box({-198.,0.,76.},{4.,74.,16.},Ink,1.3);
    Box({-182.,0.,151.},{6.,118.,92.},Ink,2.);
    Box({-185.,1.,151.},{5.,109.,85.},Sand,1.7);
    Box({-188.,17.,154.},{3.,57.,60.},Plate,.85);
    for(int I=0;I<8;++I)
        G.Box({-190.,17.,137.+I*5.7},{4.,51.,2.9},Alloy,-17.);
    for(double S:{-1.,1.})
    {
        Box({-185.,S*71.,151.},{11.,20.,55.},Steel,2.);
        Box({-190.5,S*71.,152.},{4.,16.,47.},Recess,1.);
        for(int I=0;I<3;++I)
        {
            const FPoint Lens{-192.,S*71.,138.+I*14.};
            Disc(Lens,-X,6.,2.,Plate,12);
            Disc(Lens-X*1.8,-X,4.4,1.4,I==2?Copper:Stop,12);
        }
        Box({-193.,S*71.,95.},{10.,29.,12.},Ink,1.4);
        Box({-198.,S*71.,95.},{1.6,23.,4.},Stop,.5);
        Box({-200.,S*47.,75.},{3.,12.,19.},Copper,.9);
        Disc({-201.,S*47.,75.},-X,3.8,1.7,Ink,12);
        Disc({-188.,17.+S*18.,120.},-X,6.,7.,Steel,12);
        Disc({-194.,17.+S*18.,120.},-X,4.,2.,Copper,12);
        Disc({-195.8,17.+S*18.,120.},-X,2.4,2.,Gold,10);
        const double L=-32.+S*15.;
        for(double H:{111.,190.})
            G.Beam({-184.,L,H},{-199.,L,H},4.,4.,Plate,.7);
        G.Tube({-198.,L,97.},{-198.,L,203.},1.9,1.9,Orange,10);
        G.Tube({-198.,L,203.},{-171.,L,203.},1.9,1.9,Orange,10);
    }
    for(int I=0;I<6;++I)
        G.Tube({-198.,-47.,104.+I*18.},{-198.,-17.,104.+I*18.},1.5,1.5,Steel,10);
}
}
