// Standalone MSVC checks. No engine, external dependencies or runtime required.
#include "../Source/Frontier/FrontierGait.h"

namespace GaitTests
{
constexpr float Abs(float A) { return A < 0.f ? -A : A; }

constexpr bool Seam()
{
    FFrontierGait Pose;
    Pose.Phase = .9999f;
    const auto Before = Pose.Foot(false);
    Pose.Phase = .0001f;
    const auto After = Pose.Foot(false);
    if (Abs(After.Depth-Before.Depth)>.03f || Abs(After.Lift-Before.Lift)>.03f) return false;
    Pose.Phase = .5f;
    return Pose.Foot(false).Depth < -30 && Pose.Foot(true).Depth > 30;
}

constexpr FFrontierGait Run(int FPS, bool Heavy=false)
{
    FFrontierGait Pose;
    for (int I=0;I<FPS;++I) Pose.Advance(1.f/FPS,500,0,500,500,0,true,false,Heavy,0);
    return Pose;
}

constexpr bool StartStop()
{
    FFrontierGait Pose;
    Pose.Advance(1.f/30,500,0,500,500,0,true,false,false,0);
    if (Pose.Speed <= 0 || Pose.Speed >= .5f) return false;
    Pose = Run(60);
    if (Pose.Speed < .99f || Pose.Forward < .99f) return false;
    Pose.Advance(1.f/60,0,0,0,500,0,true,false,false,0);
    if (Pose.Speed < .75f || Pose.Speed >= 1.f) return false;
    const float Stopped = Pose.Phase;
    for (int I=0;I<60;++I) Pose.Advance(1.f/60,0,0,0,500,0,true,false,false,0);
    return Pose.Phase == Stopped && Pose.Speed < .001f;
}

constexpr bool Direction()
{
    auto Pose = Run(60);
    Pose.Advance(1.f/30,-500,0,500,500,0,true,false,false,0);
    if (Pose.Forward < 0) return false;
    for (int I=0;I<30;++I) Pose.Advance(1.f/30,-500,0,500,500,0,true,false,false,0);
    if (Pose.Forward > -.99f) return false;
    for (int I=0;I<30;++I) Pose.Advance(1.f/30,0,-500,500,500,0,true,false,false,0);
    return Pose.Side < -.99f && Abs(Pose.Forward) < .001f;
}

constexpr bool Actions()
{
    auto Pose = Run(60);
    const float Start = Pose.Phase;
    for (int I=0;I<30;++I) Pose.Advance(1.f/60,500,0,500,500,0,false,false,false,0);
    if (Pose.Air < .99f || Pose.Phase != Start || Pose.Landing > 0) return false;
    for (int I=0;I<4;++I) Pose.Advance(1.f/60,0,0,0,500,0,true,false,false,0);
    if (Pose.Landing < .9f) return false;
    for (int I=0;I<30;++I) Pose.Advance(1.f/60,0,0,0,500,0,true,true,false,0);
    if (Pose.Air > .001f || Pose.Landing > 0 || Pose.Phase != Start) return false;
    Pose.Fired = true;
    Pose.Advance(1.f/30,0,0,0,500,0,true,false,true,0);
    if (Pose.Fired || Pose.Recoil != 1.f || Pose.Spin <= 0 || Pose.Spin >= 1) return false;
    Pose.Advance(1.f/30,0,0,0,500,0,true,false,true,1);
    if (Pose.Recoil >= 1 || Pose.Recoil <= 0 || Pose.Load <= 0 || Pose.Load >= 1) return false;
    for (int I=0;I<30;++I) Pose.Advance(1.f/30,0,0,0,500,0,true,false,true,0);
    return Pose.Recoil == 0 && Pose.Load < .001f && Pose.Spin < .002f;
}

static_assert(Seam());
static_assert(StartStop());
static_assert(Direction());
static_assert(Actions());
static_assert(Abs(Run(30).Phase-Run(60).Phase) < .01f);
static_assert(Abs(Run(60).Phase-Run(120).Phase) < .01f);
static_assert(Run(60,true).Phase < Run(60).Phase);
static_assert(FFrontierGait::Smooth(0.f)==0.f && FFrontierGait::Smooth(1.f)==1.f);
}
