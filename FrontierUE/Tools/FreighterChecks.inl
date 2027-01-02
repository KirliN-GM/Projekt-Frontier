// Included after Road, CHECK and the test doubles. Exercise the exact
// production geometry and visual drive, without loading renderer assets.
#include "../Source/Frontier/FrontierFreighterAxle.h"
#include "../Source/Frontier/FrontierFreighterWheel.h"
#include "../Source/Frontier/FrontierFreighterBody.h"
#include <fstream>
#include <iomanip>
namespace CheckFreight
{
using namespace FrontierFreighter;
struct FSink
{
    int Part=0,Count=0;
    double MaxRadius=0.,Low=1000.,High=-1000.;
    void Triangle(FPoint A,FPoint B,FPoint C,unsigned Colour)
    {
        const auto N=Cross(B-A,C-A);
        CHECK(Dot(N,N)>1.e-10 && Colour<=0xffffff);
        ++Count;
        for(const auto& P:{A,B,C})
        {
            CHECK(std::isfinite(P.X+P.Y+P.Z));
            if(!Part)
            {
                CHECK(std::abs(P.X)<207. && std::abs(P.Y)<116. && P.Z>=23. && P.Z<220.);
                CHECK(P.Z>=86. || std::abs(P.Y)<57.);
            }
            else if(Part!=3)
            {
                MaxRadius=std::max(MaxRadius,std::hypot(P.X,P.Z));
                Low=std::min(Low,P.Y);
                High=std::max(High,P.Y);
            }
            else CHECK(P.X>=0. && P.X<=1.);
        }
    }
};
static const FDrive& Track()
{
    static const FDrive Drive(FrontierArena::Road);
    return Drive;
}
static void CheckStops(double D,double Previous)
{
    const auto P=Track().At(D),Before=Track().At(Previous);
    for(int I=0;I<6;++I)
    {
        const auto& A=P.Hubs[I];const auto& B=Before.Hubs[I];
        CHECK(A.Spin<=B.Spin);
        if(D==Previous)
        {
            const auto Gap=A.Center-B.Center;
            CHECK(Dot(Gap,Gap)==0. && A.Spin==B.Spin && A.Heading==B.Heading);
        }
    }
}
static void Survey(bool Write)
{
    CHECK(RoadDetail(5500.,150.,520.3)<516.);
    CHECK(RoadDetail(6221.,330.2,518.2)<515.3);
    CHECK(RoadDetail(5500.,150.,518.)==518.);
    CHECK(RoadDetail(5350.,150.,517.3)==517.3);
    CHECK(RoadDetail(5500.,150.,535.)==535.);
    CHECK(RoadDetail(7200.,510.,Deck(7200.)+10.)-Deck(7200.)<.81);
    CHECK(RoadDetail(7200.,100.,Deck(7200.)+10.)==Deck(7200.)+10.);
    int Total=0;
    for(int Part=0;Part<4;++Part)
    {
        FSink Sink;
        Sink.Part=Part;
        TModel<FSink> Model{Sink};
        if(!Part)Body(Model);
        else if(Part==3)Shaft(Model);
        else Wheel(Model,Part==1?-1:1);
        CHECK(Sink.Count>0);
        if(Part==1 || Part==2)
            CHECK(std::abs(Radius-Sink.MaxRadius)<1.e-6 && Sink.Low==-17.5 && Sink.High==17.5);
        Total+=Sink.Count*(Part==0?1:Part==3?6:3);
    }
    std::ofstream Out;
    if(Write)
    {
        Out.open("contact.csv");
        CHECK(Out.good());
        Out<<std::fixed<<std::setprecision(7);
    }
    double High=-100.,Low=100.,Steer=0.,Left=0.,Right=0.;
    auto Previous=Track().At(47.);
    for(int S=0;S<=60000;++S)
    {
        const double Depth=47.+S*.001;
        const auto P=Track().At(Depth);
        CHECK(std::abs(P.Pitch)<19. && std::abs(P.Roll)<3.);
        CHECK(std::abs(P.Origin.Z-Deck(P.Origin.X))<12.);
        CHECK(std::abs(FrontierArena::Road(Depth).Z-5.-Deck(Depth*100.))<.51);
        for(int J=0;J<6;++J)
        {
            const auto& H=P.Hubs[J];
            const auto& Before=Previous.Hubs[J];
            const auto R=Link(P,J);
            CHECK(H.Spin<=Before.Spin && Before.Spin-H.Spin<.5);
            CHECK(std::abs(H.Heading-Before.Heading)<.1);
            CHECK(std::abs(H.Center.Z-Before.Center.Z)<.1);
            CHECK(R.Length>39. && R.Length<46.);
            const auto Delta=H.Center-Before.Center;
            const double Travel=(Before.Spin-H.Spin)*RadiansPerDegree*Radius;
            CHECK(std::abs(Travel-std::sqrt(Dot(Delta,Delta)))<.03);
            CHECK(std::abs(H.Travel)<7. && std::abs(P.Yaw-H.Heading)<=17.001);
            High=std::max(High,H.Travel);Low=std::min(Low,H.Travel);
            Steer=std::max(Steer,std::abs(H.Heading-P.Yaw));
            if(Write) Out<<H.Center.X<<' '<<H.Center.Y<<' '<<H.Center.Z<<' '<<H.Heading<<'\n';
        }
        Left=std::max(Left,P.Hubs[0].Spin-P.Hubs[3].Spin);
        Right=std::max(Right,P.Hubs[3].Spin-P.Hubs[0].Spin);
        Previous=P;
    }
    if(Write){Out.close();CHECK(Out.good());}
    CHECK(Steer>10. && High>4. && Low< -4.);
    CHECK(Left>10. && Right>10.);
    std::printf("PASS: %d vehicle triangles, 360006 wheel positions, travel %.3f to %.3f cm, peak steer %.3f deg.\n",
        Total,Low,High,Steer);
}
}
