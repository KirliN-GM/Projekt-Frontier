#include "../Source/Frontier/FrontierFlight.h"
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierScore.h"
#include "../Source/Frontier/FrontierLanding.inl"
#include "../Source/Frontier/FrontierKestrel.inl"
#include "../Source/Frontier/FrontierJet.inl"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <set>
#include <vector>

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
    int Map,Segments=0,Triangles=0,Signals=0,Beacons=0;
    std::uint64_t Hash=0;
    std::vector<V> BeaconCentres,LightCentres;
    explicit FInspect(int Site):Map(Site){}
    // Frustum coverage only. Geometry overlap and exposure still require UE captures.
    void CheckView(bool Pickup) const
    {
        const auto dot=[](V A,V B){return A.X*B.X+A.Y*B.Y+A.Z*B.Z;};
        for(double Aspect:{4./3.,16./9.,20./9.})
        {
            int StripFrames=0,BeaconFrames=0;
            for(int I=0;I<90;++I)
            {
                const float T=.4f+I/30.f;
                const auto State=FrontierFlight::Sample(Map,Pickup,T);
                const auto Shot=FrontierKestrel::Frame(Map,Pickup,T,State);
                const V Forward=(Shot.Target-Shot.Eye).Unit();
                const V Right=FrontierLanding::Up.Cross(Forward).Unit(),Up=Forward.Cross(Right);
                const double Tan=std::tan(Shot.Vertical*FrontierLanding::Turn/720.);
                const double Width=std::clamp(Tan*std::max(1.38,Aspect),
                    std::tan(42.*FrontierLanding::Turn/720.),std::tan(123.*FrontierLanding::Turn/720.));
                const auto InShot=[&](V Point)
                {
                    const V Ray=Point-Shot.Eye;
                    const double D=dot(Ray,Forward);
                    return D>100 && std::abs(dot(Ray,Right))<D*Width*.97 &&
                           std::abs(dot(Ray,Up))<D*Width*.97/Aspect;
                };
                StripFrames+=int(std::any_of(LightCentres.begin(),LightCentres.end(),InShot));
                BeaconFrames+=int(std::any_of(BeaconCentres.begin(),BeaconCentres.end(),InShot));
            }
            if(StripFrames<30 || BeaconFrames<15)
                std::fprintf(stderr,"map %d, pickup %d, aspect %.3f, strip %d, beacons %d\n",
                    Map,int(Pickup),Aspect,StripFrames,BeaconFrames);
            assert(StripFrames>=30 && BeaconFrames>=15);
        }
    }
    void operator()(V A,V B,V C,V D,unsigned Paint)
    {
        ++Segments;
        Beacons+=int(Paint==FrontierLanding::PilotLight);
        const bool Quad=(C-D).Length()>.00001;
        assert((B-A).Cross(C-A).Length()>.00001);
        assert(!Quad || (C-A).Cross(D-A).Length()>.00001);
        Triangles+=Quad?2:1;
        Signals+=int(Paint==FrontierLanding::Signal || Paint==FrontierLanding::PilotLight);
        if(FrontierMissions::Voyage(Map))
        {
            const V Centre=Quad?(A+B+C+D)*.25:(A+B+C)*(1./3.);
            if(Paint==FrontierLanding::PilotLight) BeaconCentres.push_back(Centre);
            else if(Paint==FrontierLanding::Signal) LightCentres.push_back(Centre);
        }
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
struct FAssembly
{
    int Triangles=0;
    std::vector<V> Points;
    void operator()(V A,V B,V C,V D,unsigned Paint)
    {
        assert(Paint<=0xFFFFFFu);
        const auto N=(B-A).Cross(C-A);
        assert(N.Length()>.0001);
        const bool Quad=(C-D).Length()>.0001;
        if (Quad)
        {
            const auto M=(C-A).Cross(D-A);
            assert(N.X*M.X+N.Y*M.Y+N.Z*M.Z>0.);
        }
        Triangles+=Quad?2:1;
        Points.insert(Points.end(),{A,B,C,D});
    }
};
void CheckJetFlow()
{
    using namespace FrontierJet;
    // Atlas boundaries stay transparent, the initial hot core brightens
    // towards the axis and the unsupported end vanishes into the air.
    int Soft=0;
    for(int Tile=0;Tile<int(EField::Count);++Tile)
    for(int I=0;I<Extent;++I)
    for(int J=0;J<Extent;++J)
    {
        const auto C=Field(EField(Tile),2.*I/(Extent-1)-1.,double(J)/(Extent-1));
        for(double K:{C.R,C.G,C.B,C.A}) assert(std::isfinite(K) && K>=0. && K<=1.);
        if(!I || I==Extent-1 || J==Extent-1) assert(C.A==0.);
        if(J==0 && Tile!=int(EField::Column)) assert(C.A==0.);
        Soft+=int(C.A>.01 && C.A<.95);
    }
    assert(Soft>30000);
    const auto Hot=Field(EField::Column,0.,.04),Tail=Field(EField::Column,0.,.73);
    assert(Hot.A>.70 && Hot.G>.65 && Tail.A<Hot.A && Tail.G<Hot.G*.45);
    assert(Field(EField::Thread,0.,.44).A>Field(EField::Thread,.80,.44).A);
    std::set<std::uint64_t> Shapes;
    for(const auto& Detail:{Flight,Handheld,Distant})
    {
        assert(Detail.Rows>2 && Detail.Columns>2 && Detail.Points()<=512);
        assert(4*(Detail.Faces()+6)<=2750);
        // An identical frame at another sample rate must yield the same
        // gas column. No two engines share a pressure/shape trajectory.
        for(unsigned Jet=0;Jet<4;++Jet)
        for(int Step=0;Step<240;++Step)
        {
            const double T=Step/30.;
            const double Power=Pressure(T,Jet);
            assert(Power>.65 && Power<1.35);
            assert(std::abs(Power-Pressure((Step*4)/120.,Jet))<1.e-9);
            std::uint64_t Signature=0;
            for(double Impact:{0.,.5,1.})
            for(int L=0;L<2+Detail.Threads;++L)
            {
                double Prior=-1.;
                for(int R=0;R<Detail.Rows;++R)
                {
                    const double U=double(R)/(Detail.Rows-1);
                    const auto S=Slice(T,Jet,L,U,Impact);
                    assert(S.Distance>Prior && S.Distance<=1. && S.Width>0. && S.Width<3.);
                    assert(std::abs(S.Across)<2.65 && std::abs(S.Depth)<2.65);
                    assert(S.Along>=0. && S.Along<=1.);
                    if(!R) assert(S.Distance==0. && S.Along==0.);
                    if(R==Detail.Rows-1)
                    {
                        assert(S.Along==1.);
                        if(Impact==1. || L<2) assert(S.Distance==1.);
                    }
                    assert(S.Width==Slice((Step*4)/120.,Jet,L,U,Impact).Width);
                    Prior=S.Distance;
                    Signature=Signature*65599u+unsigned(int(std::round(S.Across*100.)));
                }
            }
            assert(Shapes.insert(Signature).second);
        }
    }
    std::printf("PASS: four jets, %zu unique frames, %d soft texels, %d/%d/%d triangles\n",Shapes.size(),Soft,
        4*(Flight.Faces()+6),4*(Handheld.Faces()+6),4*(Distant.Faces()+6));
}
V Tilt(V P,double Angle)
{
    const double C=std::cos(Angle),S=std::sin(Angle);
    return {C*P.X-S*P.Z,P.Y,S*P.X+C*P.Z};
}
void CheckAirframe()
{
    using namespace FrontierFlight;
    using Model=FrontierKestrel::TAirframe<FAssembly>;
    FAssembly Hull,Jets,Door,Lights,Skids;
    Model{Hull}.Hull(); Model{Jets}.Turbines(); Model{Door}.Ramp(); Model{Lights}.Status();
    Model{Skids}.Suspension();
    const int Added=Hull.Triangles+Jets.Triangles+Door.Triangles+Lights.Triangles+Skids.Triangles;
    assert(Hull.Triangles>600 && Jets.Triangles>300 && Door.Triangles>100 && Lights.Triangles>0);
    assert(Added==5392 && Added<5400 && Skids.Triangles>0);
    for (const auto& Part:{&Hull,&Lights}) for (V P:Part->Points)
    {
        // The aisle floor, doorway and headroom are clear at every station.
        if (P.X< -117 && P.Z>=92 && P.Z<290) assert(std::abs(P.Y)>52);
    }
    constexpr double Radians=FrontierLanding::Turn/360.;
    for (int Map:{1,2,4,6,9}) for (bool Pickup:{false,true})
    for (int I=0;I<=int(Duration(Pickup)*30);++I)
    {
        const auto State=Sample(Map,Pickup,I/30.f);
        const double R=-State.Roll*Radians;
        auto Check=[&](V P)
        {
            const V Rolled(P.X,P.Y*std::cos(R)-P.Z*std::sin(R),P.Y*std::sin(R)+P.Z*std::cos(R));
            const V At=Tilt(Rolled,State.Pitch*Radians);
            assert(std::isfinite(At.Length()) && std::hypot(At.X,At.Y)<585.);
            assert(At.Z<=535. && At.Z>=-70.);
            assert(At.Z+State.Height*100.>=-.01);
        };
        for (V P:Hull.Points) Check(P);
        for (V P:Jets.Points) Check(Tilt(P,State.Hover()*90.*Radians)+V(-214,0,202.5));
        for (V P:Door.Points) Check(Tilt(P,State.Angle())+V(-300,0,92));
        for (V P:Lights.Points) Check(P);
        for (V P:Skids.Points) Check(P+V(0.,0.,100.*State.Retract()));
        for (double S:{-1.,1.}) for (double X:{-259.,258.})
            Check({X,S*144.,100.*State.Retract()});
    }
    std::printf("PASS: Kestrel Mk III, %d added triangles, airlock, landing struts and swept volumes\n",Added);
}
void CheckCamera(int Map,bool Pickup,float T,const FrontierFlight::FCourse& P)
{
    using namespace FrontierFlight;
    const auto Shot=FrontierKestrel::Frame(Map,Pickup,T,P);
    assert(Shot.Eye.X> -1240 && Shot.Eye.X<935 && std::abs(Shot.Eye.Y)<905 && Shot.Eye.Z>60);
    assert((Shot.Eye-Shot.Target).Length()>300);
    if ((!Pickup && T<Landing) || (Pickup && T>=Sealed)) return;
    // Include the helmet of the tallest suit and the sole closest to camera.
    const double F=std::tan(Shot.Vertical*FrontierLanding::Turn/720.);
    const V Forward=(Shot.Target-Shot.Eye).Unit();
    const V Up=Forward.Cross(FrontierLanding::Up.Cross(Forward)).Unit();
    for (double Z:{0.,206.}) for (double X:{-30.,30.})
    {
        const V Ray=V(100.*P.Walker+X,0,100.*Floor(P.Walker)+Z)-Shot.Eye;
        const double D=Ray.X*Forward.X+Ray.Y*Forward.Y+Ray.Z*Forward.Z;
        const double Screen=(Ray.X*Up.X+Ray.Y*Up.Y+Ray.Z*Up.Z)/(D*F);
        assert(D>200 && Screen>-.75 && Screen<.93);
    }
}
}

int main()
{
    using namespace FrontierFlight;
    CheckJetFlow();
    CheckAirframe();
    std::set<std::uint64_t> Geometry;
    for (int Mission=1;Mission<=FrontierMissions::Last;++Mission)
    {
        FInspect Stage{Mission};
        FrontierLanding::TLanding<FInspect>(Stage,Mission).Build();
        assert(Stage.Signals>0 && Stage.Triangles>500 && Stage.Triangles<45000);
        assert(Geometry.insert(Stage.Hash).second);
        if(FrontierMissions::Voyage(Mission))
        {
            assert(Stage.Signals>Stage.Beacons && Stage.Beacons>0 && Stage.Triangles<16000);
            Stage.CheckView(false);Stage.CheckView(true);
            float Low=1.f,High=0.f;
            for(int I=0;I<=1800;++I)
            {
                const float T=I/120.f;
                const float Value=FrontierLanding::BeaconPower(Mission,T);
                assert(Value>=.309f && Value<=.761f);
                Low=std::min(Low,Value);High=std::max(High,Value);
            }
            assert(High-Low>.4f);
        }
        std::printf("Site %02d   %5d triangles   %4d light panels\n",Mission,Stage.Triangles,Stage.Signals);
    }
    std::puts("PASS: 21 distinct 3D sites (20 playable + legacy fixture) and clear touchdown, departure and camera volumes");
    const auto Near=[](float A,float B){return std::abs(A-B)<.00001f;};
    assert(Near(Floor(Cabin),.92f) && Near(Floor(Pad),.03f));
    assert(Near(Floor(Foot()),.03f) && Near(Floor(Hinge),.92f));
    assert(Near(Floor((Foot()+Hinge)*.5f),.475f));
    assert(Near(Sample(9,false,0).Height,7.3f*.67f));
    for (int Map=1;Map<=FrontierMissions::Last;++Map)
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
            CheckCamera(Map,Pickup,T,P);
            assert(P.Brace>=0 && P.Brace<=1 && std::abs(P.Look)<=14 && P.Carry>=-31 && P.Carry<=-10);
            assert(P.BoardingClear()==(T>=Landing && (!Pickup || T<=Sealed)));
            assert(P.Height+P.Retract()>=0);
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
    std::puts("PASS: Kestrel 07 landing, ramp, hydraulics, cabin attachment and departure across 20 maps and the legacy fixture at 15/30/60/120 fps");
    assert(Pitch(40,1,1,false,false,.1f)==0.f);
    assert(Pitch(-37,-1,1,true,true,.1f)==0.f);
    assert(Pitch(10,.09f,0,false,true,.05f)==10.f);
    assert(Pitch(10,-.20f,0,false,true,.1f)==10.f);
    assert(Pitch(10,.20f,0,false,true,.1f)==10.f);
    assert(Pitch(0,.6f,0,false,true,.1f)>1.f && Pitch(0,.6f,0,false,true,.1f)<1.8f);
    assert(Pitch(90,0,0,false,true,.01f)==30.f && Pitch(-90,0,0,false,true,.01f)==-25.f);
    for (int FPS : {30,60,120})
    {
        float Angle=0.f;
        for (int N=0;N<FPS/2;++N) Angle=Pitch(Angle,1,0,false,true,1.f/FPS);
        assert(std::abs(Angle-18.f)<.001f);
        for (int N=0;N<FPS;++N) Angle=Pitch(Angle,0,1,false,true,1.f/FPS);
        assert(Angle==30.f);
        for (int N=0;N<2*FPS;++N) Angle=Pitch(Angle,0,-1,false,true,1.f/FPS);
        assert(Angle==-25.f);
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
