// Standalone visual tracks. The actual accepted-shot hook is exercised by
// AFrontierPilot::VerifyAutoBalance in the Windows game.
#include "../Source/Frontier/FrontierAvatarMotion.h"
#include "../Source/Frontier/FrontierBodyMotion.h"
#include "../Source/Frontier/FrontierGait.h"
#include "../Source/Frontier/FrontierShowcase.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace
{
using namespace FrontierAvatarMotion;

void ContactCycle(bool Heavy)
{
    for (double Ground:{.245,.30,.42,.57})
    {
        // The airborne foot has already cleared the ground before its world
        // pin fades. The ankle rocks around the heel, then around the toe.
        const auto Start=Sole(0,Ground,1.,0.,.4);
        const auto End=Sole(1,Ground,1.,0.,.4);
        assert(Start.Roll==End.Roll && !Start.Clearance && !End.Clearance);
        assert(Sole(Ground-.05,Ground,1,0.,.3).Roll<0.);
        assert(Sole(Ground+.09,Ground,1.,0.,10.).Anchor==0.);
        for(int I=0;I<1000;++I)
        {
            const double P=I*.001;
            const auto Boot=Sole(P,Ground,1.,0.,1.1);
            assert(Boot.Anchor>=0. && Boot.Anchor<=1. && Boot.Clearance>=0.);
            if (P<=Ground-.027) assert(Boot.Anchor==1. && Boot.Clearance==0.);
            const auto Back=Sole(P,Ground,-1.,0.,1.1);
            assert(std::abs(Boot.Roll+Back.Roll)<1.e-10);
            const auto A=Transfer(P,Ground,1.,1.,0.,Heavy);
            const auto B=Transfer(P+.5,Ground,1.,1.,0.,Heavy);
            assert(std::abs(A.Across+B.Across)<1.e-8);
            assert(std::abs(A.Compression-B.Compression)<1.e-8);
            assert(A.NeckRoll*A.ShoulderRoll<=0. && A.Compression<=1.);
        }
        assert(Transfer(Ground*.5,Ground,1.,1.,0.,Heavy).Across<-2.5);
        assert(Transfer(.5+Ground*.5,Ground,1.,1.,0.,Heavy).Across>2.5);
        assert(Transfer(.25,Ground,0.,1.,0.,Heavy).Compression==0.);
    }
}

void Recovery(int Hz,bool Heavy)
{
    FFrontierGait G;
    for(int I=0;I<Hz*2;++I)
    {
        const double Time=double(I)/Hz;
        G.Fired=I==0 || I==Hz/2;
        const bool Shot=G.Fired;
        const float Prev=G.Brace;
        G.Advance(1.f/Hz,0,0,0,465,0,true,false,Heavy,0);
        assert(!G.Fired && G.Brace>=0 && G.Brace<=1.);
        assert((G.TimeSinceShot()==0)==Shot);
        if(I==0) assert(G.Brace>0 && G.Brace<.5f && G.Recoil==1);
        // Heavy hips settle behind the accepted shot. No frame changes the
        // stance by more than the maximum rate times the frame duration.
        assert(std::abs(Prev-G.Brace)<=(Heavy?15.01:20.01)/Hz);
        if (Time>=.15 && Time<=.25) assert(G.Brace>.86);
        if (Time>=1.32) assert(G.Brace<.001);
    }
    for(int I=0;I<Hz;++I)
    {
        G.Fired=(I%(Hz/10))==0;
        G.Advance(1.f/Hz,0,0,0,465,0,true,false,Heavy,0);
        if(I>Hz/4) assert(G.Brace>.97);
    }
}

// Exercise the real cm/s-driven overlay independently of the sweep and
// collision code. Cross-check both masses and unusually low frame rates.
void BodyMotion(int Hz,bool Heavy)
{
    using namespace FrontierBodyMotion;
    const float Dt=1.f/Hz;
    FFrontierGait G;
    for(int I=0;I<2*Hz;++I)
    {
        G.Advance(Dt,500,0,500,500,0,true,false,Heavy,0);
        const auto Run=Stride(G,1.,0.,Heavy);
        const auto Braced=Stride(G,1.,1.,Heavy);
        assert(Run.Pitch<0. && std::abs(Run.CarryY)<2.16);
        assert(std::abs(Braced.CarryY)<=.161*std::abs(Run.CarryY));
        if(I==0) assert(G.Start>0.);
    }
    assert(std::abs(G.Start)<.001f);
    G.Advance(Dt,0,500,500,500,0,true,false,Heavy,0);
    assert(G.Start<0.f && G.Cut>0.f && Stride(G,1.,0.,Heavy).Bank>0.);
    const float Lead=G.Foot(false).Depth>=G.Foot(true).Depth?-1.f:1.f;
    double Highest=0.;
    const int Frames=int(.7*Hz+.5);
    for(int I=0;I<Frames;++I)
    {
        G.Advance(Dt,0,500,500,500,0,false,false,Heavy,0,1.f-2.f*I/(Frames-1));
        assert(G.Lead==Lead && G.Vertical>=-1.f && G.Vertical<=1.f);
        const FFlight Air(G.Vertical,G.Air);
        const auto Front=Air.Boot(true),Back=Air.Boot(false);
        Highest=std::max(Highest,Front.Z);
        assert(Front.Z>0. && Back.Z>0. && Front.X>Back.X);
        assert(Back.Pitch>=-35. && Front.Pitch<=5.);
        if(I==Frames-1)
            assert(Air.Reach>.97 && Front.Z<2. && Back.Z<4. && Front.Pitch>0.);
    }
    assert(Highest>36.);
    double Low=0.,Lag=0.,Rebound=0.;
    int HipFrame=0,ShoulderFrame=0;
    for(int I=0;I<Hz;++I)
    {
        G.Advance(Dt,0,0,0,500,0,true,false,Heavy,0);
        const auto Stop=Stride(G,1.-G.Air,0.,Heavy);
        if(Stop.HipSink>Low) { Low=Stop.HipSink; HipFrame=I; }
        if(Stop.ShoulderSink>Lag) { Lag=Stop.ShoulderSink; ShoulderFrame=I; }
        Rebound=std::min(Rebound,Stop.Follow);
    }
    assert(ShoulderFrame>=HipFrame && Low>7.5 && Rebound<-.12);
    assert(G.Impact>.95f && G.Landing==0.f && G.Air<.0001f);

    // A short curb drop has much less compression than a full jump.
    for(int I=0;I<Hz/5;++I) G.Advance(Dt,0,0,0,500,0,false,false,Heavy,0,-.16f);
    for(int I=0;I<Hz/2;++I)
    {
        G.Advance(Dt,0,0,0,500,0,true,false,Heavy,0);
        assert(Stride(G,1.-G.Air,0.,Heavy).HipSink<.56*Low);
    }
    double Previous=0.;
    for(int I=0;I<=Hz;++I)
    {
        const double T=double(I)/Hz;
        const FRoll Ahead(T,1.,0.,Heavy),Left(T,0.,-1.,Heavy),Right(T,0.,1.,Heavy);
        assert(Ahead.Turns>=Previous && Ahead.Turns<=1. && Ahead.Turns-Previous<=1.82/Hz);
        assert(Ahead.Tuck>=0. && Ahead.Tuck<=1. && Left.Lead==-Right.Lead);
        assert(Ahead.Sink>=0. && Ahead.Sink<=37.);
        assert(Left.Bank==-Right.Bank && Left.Twist==-Right.Twist);
        if(I==0 || I==Hz) assert(Ahead.Sink==0. && Ahead.Tuck==0. && Ahead.CarryYaw==0.);
        if(T>.25 && T<.68) assert(Ahead.Tuck==1. && Ahead.CarryYaw<-65.);
        const FFall Fall(T);
        assert(Fall.Hand>=Fall.Head && Fall.Knee>=0. && Fall.Knee<=1.);
        if(T==1.) assert(Fall.Head==1. && Fall.Knee==0.);
        Previous=Ahead.Turns;
    }
    assert(Previous==1.);
}

// Estimate the world-space drift of the boot pivot during steady support
// on a flat deck. Sweep both feet and sub-frame plant timings uniformly.
double Slip(bool Heavy,int Heading,int Hz,bool Tailored=true)
{
    const bool Wide=Tailored || Heavy;
    constexpr double Radians=3.141592653589793/180.;
    const double F=std::cos(Heading*Radians),S=std::sin(Heading*Radians);
    const float Speed=Heavy?465.f:540.f;
    FFrontierGait G;
    auto Step=[&](){G.Advance(1.f/Hz,Speed*float(F),Speed*float(S),Speed,Speed,0,true,false,Heavy,0);};
    for(int I=0;I<Hz*2;++I) Step();
    G.Phase=0;
    Step();
    const double Increment=G.Phase;
    const double Stop=StanceEnd(G.ContactEnd(),S);
    assert(std::abs(FootPhase(Stop,G.ContactEnd(),S)-G.ContactEnd())<1.e-6);
    double Error=0;
    int Samples=0;
    for(double Sign:{-1.,1.})
    for(int Offset=0;Offset<100;++Offset)
    {
        double PinX=0,PinY=0;
        const double Yaw=Radians*(Sign*2.+10.*S);
        for(int I=0;;++I)
        {
            const double T=(I+Offset*.01)*Increment;
            if(T>Stop-.006)break;
            const double P=FootPhase(T,G.ContactEnd(),S);
            G.Phase=float(P);
            const auto Keys=G.Foot(false);
            const auto Boot=Sole(P,G.ContactEnd(),F,S,Keys.Lift);
            const double Along=Keys.Depth*(1.+.24*std::min(0.,F));
            const double Y=Sign*(Outward(1.,S,Along,Sign)+(Wide?3.4:0.));
            const double X=-1.4+Along*F+Sign*9.*S;
            const double Lift=Boot.Clearance*(1.-.49*std::abs(S)+.36*std::min(0.,F));
            const double Angle=Radians*std::clamp(Boot.Roll+Along*.48*F*std::min(1.,Lift/10.),-29.,19.);
            const double Toe=Angle<0 ? (Wide?24.55:23.8) : (Wide?-11.75:-11.6);
            const double Rock=-16.26*std::sin(Angle)+Toe*(1.-std::cos(Angle));
            const double WX=X+double(I)*Speed/Hz*F-std::cos(Yaw)*Rock;
            const double WY=Y+double(I)*Speed/Hz*S-std::sin(Yaw)*Rock;
            if(I==0) {PinX=WX;PinY=WY;continue;}
            const double DX=PinX-WX,DY=PinY-WY;
            const double Scale=Boot.Anchor*std::min(1.,(Heavy?23.:20.)/std::max(1.e-6,std::hypot(DX,DY)));
            const double TargetY=Sign*std::max(Wide?11.2:9.3,Sign*(Y+DY*Scale));
            Error+=std::hypot(DX*(1.-Scale),DY-(TargetY-Y));
            ++Samples;
        }
    }
    assert(Samples>0);
    return Error/Samples;
}

void Motion(int Role,int Hz)
{
    FFrontierGait G;
    const bool Heavy=Role>=4;
    FrontierShowcase::FAct Last=FrontierShowcase::Sample(Role,0.);
    for(int I=0;I<=18*Hz;++I)
    {
        const double T=double(I)/Hz;
        const auto Act=FrontierShowcase::Sample(Role,T);
        assert(Act.Attention>=0. && Act.Attention<=1.);
        assert(Act.LowReady>=0 && Act.LowReady<=1.);
        assert(std::abs(Act.LowReady-Last.LowReady)<1.6/Hz);
        if (Role==5 && (T<7.4 || T>=11.3)) assert(Act.LowReady==1);
        if (Role==5 && T>8.5 && T<10.) assert(Act.Check==1 && Act.LowReady==0.);
        if (Role!=5) assert(Act.LowReady==0);
        if (Act.Check==1 || Act.Vest==1) assert(Act.Attention==1);
        Last=Act;

        const float Heading=float(T*2.7),Speed=float(465.*(.5+.5*std::cos(T*1.35)));
        G.Advance(1.f/Hz,Speed*std::cos(Heading),Speed*std::sin(Heading),Speed,465.f,
            std::cos(Heading),T<8 || T>9,T>13 && T<13.7,Heavy,0);
        const float Walk=FFrontierGait::Smooth(G.Speed/.53f)*(1.f-G.Air);
        const auto W=Transfer(G.Phase,G.ContactEnd(),Walk,G.Speed,G.Side*Walk,Heavy);
        assert(std::abs(W.Across)<=3.49 && std::abs(W.ShoulderRoll)<1.7);
        if(T>=8.7 && T<=9.) assert(std::abs(W.Across)<.001);
        for(int Side=0;Side<2;++Side)
        {
            const double Phase=FootPhase(std::fmod(G.Phase+Side*.5,1.),G.ContactEnd(),G.Side*Walk);
            auto Track=G;
            Track.Phase=float(Phase);
            const auto P=Sole(Phase,G.ContactEnd(),
                G.Forward*Walk,G.Side*Walk,Track.Foot(false).Lift);
            assert(std::isfinite(P.Clearance) && P.Clearance>=0 && P.Clearance<40.);
            assert(std::abs(P.Roll)<15. && P.Anchor>=0. && P.Anchor<=1.);
        }
    }
}
}

int main()
{
    for(int Hz:{20,24,30,45,60,90,120,144}) for(bool Heavy:{false,true}) BodyMotion(Hz,Heavy);
    std::puts("PASS: body inertia, airborne poses, impact, directional roll and stagger at 20-144 Hz.");
    for(bool Heavy:{false,true}) ContactCycle(Heavy);
    for(int Hz:{30,60,120})
    {
        for(bool Heavy:{false,true})
        {
            Recovery(Hz,Heavy);
            double Worst=0;
            for(int Heading=0;Heading<360;++Heading)
            {
                Worst=std::max(Worst,Slip(Heavy,Heading,Hz));
                if(!Heavy) assert(Slip(Heavy,Heading,Hz,false)<2.);
            }
            std::printf("Flat ground sprint estimate %d Hz, heavy=%d, left/right strafe %.3f / %.3f cm, worst mean of 360 headings %.3f cm\n",
                Hz,int(Heavy),Slip(Heavy,270,Hz),Slip(Heavy,90,Hz),Worst);
            assert(Worst<2.);
        }
        for(int Role=0;Role<6;++Role) Motion(Role,Hz);
    }
    std::puts("PASS: heel, toe, opposite support, brace, bursts, 6 portraits, changing direction, jumps and rolls at 30/60/120 Hz.");
}
