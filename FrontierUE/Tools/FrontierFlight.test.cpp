#include "../Source/Frontier/FrontierFlight.h"
#include "../Source/Frontier/FrontierScore.h"
#include "../Source/Frontier/FrontierLanding.inl"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <set>

namespace
{
using V=FrontierLanding::FSitePoint;
struct FBounds
{
    V Low,High;
    FBounds(V A,V B,V C,V D):
        Low(std::min({A.X,B.X,C.X,D.X}),std::min({A.Y,B.Y,C.Y,D.Y}),std::min({A.Z,B.Z,C.Z,D.Z})),
        High(std::max({A.X,B.X,C.X,D.X}),std::max({A.Y,B.Y,C.Y,D.Y}),std::max({A.Z,B.Z,C.Z,D.Z})){}
    double Distance(double X,double Y) const
    {
        return std::hypot(X-std::clamp(X,Low.X,High.X),Y-std::clamp(Y,Low.Y,High.Y));
    }
};
struct FInspect
{
    int Map,Segments=0,Triangles=0,Signals=0;
    std::uint64_t Hash=0;
    void operator()(V A,V B,V C,V D,unsigned Paint)
    {
        ++Segments;
        const bool Quad=(C-D).Length()>.00001;
        assert((B-A).Cross(C-A).Length()>.00001);
        assert(!Quad || (C-A).Cross(D-A).Length()>.00001);
        Triangles+=Quad?2:1;
        Signals+=int(Paint==FrontierLanding::Signal || Paint==FrontierLanding::PilotLight);
        for (auto P:{A,B,C,D})
        {
            assert(std::isfinite(P.Length()) && P.Length()<11150.);
            for (double Value:{P.X,P.Y,P.Z}) Hash=Hash*65599u+unsigned(int(std::round(Value)));
        }
        const FBounds Volume(A,B,C,D);
        if (Volume.High.Z<-60.) return;
        // All moving cameras, the open door, hydraulics, skids and pilot.
        assert(Volume.Low.X>935 || Volume.High.X<-1240 || Volume.Low.Y>905 || Volume.High.Y<-905);
        // The entire aircraft fits a 5.85 m horizontal radius at every pitch.
        if (Volume.Distance(0,0)>2600. && Map>=3) return;
        for (bool Pickup:{false,true})
        for (int I=0;I<=180;++I)
        {
            const float Start=I<100?0.f:FrontierFlight::Sealed-3.55f;
            if (!Pickup && I>=100) break;
            const auto Pose=FrontierFlight::Sample(Map,Pickup,Start+.0355f*I);
            if (Volume.High.Z<Pose.Height*100.-70. || Volume.Low.Z>Pose.Height*100.+535.) continue;
            const double Gap=Volume.Distance(Pose.Forward*100.,Pose.Right*100.);
            if (Gap<585.) std::fprintf(stderr,"map %d, t=%.3f near (%.1f,%.1f,%.1f) clearance %.1f\n",
                Map,Start+.0355f*I,A.X,A.Y,A.Z,Gap);
            assert(Gap>=585.);
        }
    }
};
}

int main()
{
    using namespace FrontierFlight;
    std::set<std::uint64_t> Geometry;
    for (int Mission=1;Mission<=16;++Mission)
    {
        FInspect Stage{Mission};
        FrontierLanding::TLanding<FInspect>(Stage,Mission).Build();
        assert(Stage.Signals>0 && Stage.Triangles>500 && Stage.Triangles<45000);
        assert(Geometry.insert(Stage.Hash).second);
        std::printf("Site %02d   %5d triangles   %4d light panels\n",Mission,Stage.Triangles,Stage.Signals);
    }
    std::puts("PASS: 16 distinct 3D sites and clear touchdown, departure and camera volumes");
    const auto Near=[](float A,float B){return std::abs(A-B)<.00001f;};
    assert(Near(Floor(Cabin),.92f) && Near(Floor(Pad),.03f));
    assert(Near(Floor(Foot()),.03f) && Near(Floor(Hinge),.92f));
    assert(Near(Floor((Foot()+Hinge)*.5f),.475f));
    assert(Near(Sample(9,false,0).Height,7.3f*.67f));
    for (int Map=1;Map<=16;++Map)
    for (bool Pickup : {false,true})
    for (int FPS : {15,30,60,120})
    {
        const auto A=Sample(Map,Pickup,0),B=Sample(Map,Pickup,Landing),C=Sample(Map,Pickup,Sealed);
        assert(A.Gear==0 && A.Door==0 && A.Height>4 && A.Fade==1 && A.Retract()>.7f);
        assert((A.Right>0)==(Map==6 || Map==8 || Map==10));
        assert(B.Gear==1 && B.Door==1 && B.Thrust==0 && B.Height==0 && B.Retract()==0);
        assert(Near(B.Walker,Pickup?Pad:Cabin) && Near(C.Walker,Pickup?Cabin:Pad));
        assert(Near(Hinge-RampLength*std::sin(B.Angle()),Foot()));
        assert(Near(.92f+RampLength*std::cos(B.Angle()),.03f));
        auto Previous=A;
        const float DurationSec=Duration(Pickup);
        for (int I=1;I<=int(std::ceil(DurationSec*FPS));++I)
        {
            const float T=std::min(DurationSec,float(I)/FPS);
            const auto P=Sample(Map,Pickup,T);
            assert(P.Door>=0 && P.Door<=1 && P.Gear>=0 && P.Gear<=1 && P.Height>=-.039f);
            assert(P.Thrust>=0 && P.Thrust<=1 && P.Hover()>=0 && P.Hover()<=1);
            assert(P.Fade>=0 && P.Fade<=1);
            const float Step=(P.Walker-Previous.Walker)*(Pickup?1:-1);
            assert(Step>=-.00001f && Step<2.66f/FPS);
            if (P.Walker>Pad+.0001f && P.Walker<Cabin-.0001f)
                assert(P.Door==1 && P.Gear==1 && P.Height==0);
            if (T>=Sealed && Pickup && P.Height>0)
                assert(P.Door==0 && Near(P.Walker,Cabin));
            const float Angle=P.Angle();
            const float TipZ=-3.f-1.525f*std::sin(Angle)-.138f*std::cos(Angle);
            const float TipY=.92f+1.525f*std::cos(Angle)-.138f*std::sin(Angle);
            const float Travel=std::hypot(TipZ+3.18f,TipY-1.34f);
            assert(Travel>1.04f && Travel<1.88f);
            Previous=P;
        }
        assert(Previous.Fade==1 && Near(Previous.Walker,C.Walker));
        if (Pickup) assert(Previous.Gear==0 && Previous.Height>13 && Previous.Forward>5);
    }
    std::puts("PASS: Kestrel 07 landing, ramp, hydraulics, cabin attachment and departure across 16 maps at 15/30/60/120 fps");
    assert(Pitch(40,1,1,false,false,.1f)==0.f);
    assert(Pitch(-37,-1,1,true,true,.1f)==0.f);
    assert(Pitch(10,.09f,0,false,true,.05f)==10.f);
    for (int FPS : {30,60,120})
    {
        float Angle=0.f;
        for (int N=0;N<FPS/2;++N) Angle=Pitch(Angle,1,0,false,true,1.f/FPS);
        assert(std::abs(Angle-35.f)<.001f);
        for (int N=0;N<FPS;++N) Angle=Pitch(Angle,0,1,false,true,1.f/FPS);
        assert(Angle==55.f);
        for (int N=0;N<2*FPS;++N) Angle=Pitch(Angle,0,-1,false,true,1.f/FPS);
        assert(Angle==-50.f);
    }
    assert(BossHit(-500,0,123,1,0,0,1000)==370);
    assert(BossHit(-500,0,123,1,0,0,369)<0);
    assert(BossHit(-500,131,123,1,0,0,1000)<0);
    assert(BossHit(-500,0,500,1,0,0,1000)<0);
    assert(BossHit(-500,0,500,.8,0,-.6,1000)>0);
    assert(BossHit(-500,0,123,.8,0,.6,1000)<0);
    assert(BossHit(500,0,123,1,0,0,1000)<0);
    int Peak=0;
    double Energy=0.;
    for(int I=0;I<FrontierScore::Length;++I)
    {
        const int V=FrontierScore::Sample(I);
        Energy+=V*V;
        Peak=std::max(Peak,std::abs(V));
        if (I%FrontierScore::Bar==0) assert(V==0);
    }
    assert(std::abs(FrontierScore::Sample(FrontierScore::Length-1))<10);
    assert(Peak<30000 && Peak>5000 && Energy>1.e10);
    std::printf("PASS: aim 30/60/120 fps, range, barriers, 24 s score (peak %d, RMS %.1f)\n",
        Peak,std::sqrt(Energy/FrontierScore::Length));
}
