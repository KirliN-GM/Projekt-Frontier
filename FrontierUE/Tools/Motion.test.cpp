// From FrontierUE: cl /nologo /W4 /WX /permissive- /std:c++17 /c Tools\Motion.test.cpp /FoSaved\Motion.test.obj
#include "../Source/Frontier/FrontierMotion.h"

namespace MotionTests
{
using Motor = FFrontierMotion;
using Input = Motor::FInput;

constexpr bool Near(float A, float B, float Tolerance = .001f)
{
    return A > B - Tolerance && A < B + Tolerance;
}

constexpr bool RollTiming()
{
    Motor M;
    Input Pad;
    Pad.bDodge = true;
    const auto First = M.Step(.01f,Pad);
    if (!First.bStartedRoll || !First.bRollStep || First.RollCm != 0 || !M.Dodging() || M.Remaining() != 8) return false;
    Pad.bJump = true;
    const auto Mid = M.Step(.5f,Pad);
    if (Mid.bStartedRoll || Mid.bJump || !Near(M.Progress(),.5f) || !Near(M.Remaining(),7.5f)) return false;
    if (!Near(Mid.RollCm, 500.f*.5f/.85f)) return false;
    M.Step(.4999f,Pad);
    if (!M.Dodging()) return false;
    const auto Last = M.Step(.0001f,Pad);
    if (M.Dodging() || !Last.bJump || !Near(M.Remaining(),7)) return false;
    M.Stop();
    if (M.Dodging() || !Near(M.Remaining(),7)) return false;
    Pad.bJump = false;
    if (M.Step(6.9999f,Pad).bStartedRoll || !M.Step(.0001f,Pad).bStartedRoll) return false;
    return Near(M.Remaining(),8);
}

constexpr bool RollProtection()
{
    Motor M;
    Input Pad;
    Pad.bDodge = true;
    Pad.Turn = 1;
    M.Step(.02f,Pad);
    const auto Active = M.Step(.3f,Pad);
    M.BlockRoll();
    const auto Blocked = M.Step(.65f,Pad);
    if (!M.Dodging() || Active.TurnDegrees != 0 || Blocked.TurnDegrees != 0 || Blocked.RollCm != 0) return false;
    const auto End = M.Step(.05f,Pad);
    return !M.Dodging() && Near(End.TurnDegrees,6) && End.RollCm == 0;
}

constexpr bool RollAt(int Fps)
{
    Motor M;
    Input Pad;
    Pad.bDodge = true;
    Pad.Forward = -1;
    Pad.Right = -1;
    M.Step(.0125f,Pad);
    Pad.bDodge = false;
    Pad.FacingX = 0;
    Pad.FacingY = 1;
    Pad.Forward = 1;
    Pad.Right = 0;
    float Distance = 0;
    for (int I = 0; I < Fps; ++I)
    {
        const auto Step = M.Step(1.f / Fps,Pad);
        if (!Step.bRollStep || Step.bStartedRoll || !Near(Step.X,-.707107f) || !Near(Step.Y,-.707107f)) return false;
        if (M.Dodging() != (I+1 < Fps) || Step.RollCm < 0.f) return false;
        Distance += Step.RollCm;
    }
    const auto After = M.Step(.01f,Pad);
    return Near(Distance,500,.002f) && !After.bRollStep && After.X == 0 && After.Y == 1;
}

constexpr bool JumpAt(int Fps)
{
    Motor M;
    Input Pad;
    Pad.bJump = Pad.bDodge = true;
    float Height = 0, Peak = 0;
    bool Ended = false;
    for (int I = 0; I < Fps; ++I)
    {
        Pad.bGrounded = I == 0;
        const auto Step = M.Step(1.f/Fps,Pad);
        if (Step.bStartedRoll || Step.bJump != (I == 0) || (Step.bJumpStep && Ended)) return false;
        if (!Step.bJumpStep) Ended = true;
        Height += Step.JumpDeltaCm;
        if (Height > Peak) Peak = Height;
    }
    if (!Ended || !Near(Peak,300) || !Near(Height,0) || M.Dodging()) return false;
    Pad.bGrounded = true;
    return M.Step(.01f,Pad).bJump;
}

constexpr bool CeilingAndLedge()
{
    Motor M;
    Input Pad;
    Pad.bJump = true;
    if (!M.Step(.1f,Pad).bJump) return false;
    Pad.bGrounded = false;
    M.BlockJump();
    if (M.Step(.1f,Pad).bJumpStep) return false;
    Pad.bJump = false;
    Pad.bDodge = true;
    if (M.Step(.2f,Pad).bStartedRoll) return false;
    Pad.bGrounded = true;
    return M.Step(.01f,Pad).bStartedRoll;
}

constexpr bool ViewRelative()
{
    Motor M;
    Input Pad;
    Pad.FacingX = 0;
    Pad.FacingY = 1;
    Pad.Forward = 1;
    const auto Ahead = M.Step(.1f,Pad);
    Pad.Right = 1;
    const auto Across = M.Step(.1f,Pad);
    Pad.Forward = 0;
    const auto Side = M.Step(.1f,Pad);
    return Ahead.X == 0 && Ahead.Y == 1 && Near(Across.X,-.707107f) && Near(Across.Y,.707107f)
        && Side.X == -1 && Side.Y == 0;
}

constexpr bool StickResponse()
{
    Motor M;
    Input Pad;
    Pad.bMoveHeld = true;
    Pad.StickRight = .08f;
    if (M.Step(.01f,Pad).Y != 0) return false;
    Pad.StickRight = .2f;
    const float Partial = M.Step(.01f,Pad).Y;
    if (!(Partial > 0 && Partial < .2f)) return false;
    Pad.StickRight = .325f;
    if (!Near(M.Step(.01f,Pad).Y,.325f)) return false;
    Pad.StickRight = .5f;
    Pad.MoveSensitivity = 150;
    if (!Near(M.Step(.01f,Pad).Y,.625f)) return false;
    Pad.StickRight = 5;
    return Near(M.Step(.01f,Pad).Y,1);
}

constexpr bool LiveDodge()
{
    Motor M;
    Input Pad;
    Pad.bMoveHeld = Pad.bLookHeld = Pad.bDodge = true;
    Pad.Forward = 1;
    Pad.StickRight = -1;
    Pad.StickForward = -.075f; // Tiny backward drift must not become a back roll.
    Pad.StickTurn = 1;
    const auto Live = M.Step(.01f,Pad);
    return Live.X == 0 && Live.Y == -1;
}

constexpr bool DodgeMemory(float Delay, bool bNewLook, bool bKeys, float X, float Y)
{
    Motor M;
    Input Pad;
    Pad.bMoveHeld = true;
    Pad.StickRight = -1;
    M.Step(.01f,Pad);
    Pad.bMoveHeld = false;
    M.Step(.01f,Pad);
    Pad.StickTurn = 1;
    Pad.bLookHeld = bNewLook;
    Pad.Forward = bKeys ? -1.f : 0.f;
    Pad.bDodge = true;
    const auto Roll = M.Step(Delay,Pad);
    return Roll.bStartedRoll && Near(Roll.X,X) && Near(Roll.Y,Y);
}

constexpr bool Camera()
{
    Motor M;
    const float Start = M.CameraZ(0,true,.016f);
    if (Start != 1400 || M.CameraZ(300,false,.35f) != Start) return false;
    if (M.CameraZ(450,true,.1f) != Start + 80) return false;
    if (M.CameraZ(680,false,.1f) != Start + 160) return false;
    if (M.CameraZ(450,true,1) != 1850 || M.CameraZ(0,true,.1f) != 1770) return false;
    M.Stop();
    return M.CameraZ(0,true,.01f) == Start;
}

constexpr bool Turning()
{
    Motor M;
    Input Pad;
    Pad.Turn = 1;
    if (!Near(M.Step(.33f,Pad).TurnDegrees,6)) return false;
    Pad.bLookHeld = true;
    Pad.StickTurn = -1;
    if (!Near(M.Step(.33f,Pad).TurnDegrees,-7.5f)) return false;
    Pad.StickTurn = .08f;
    if (!Near(M.Step(.025f,Pad).TurnDegrees,3)) return false;
    Pad.StickTurn = 1;
    float Total = 0;
    for (int I = 0; I < 120; ++I) Total += M.Step(1.f/120,Pad).TurnDegrees;
    return Near(Total,150);
}

constexpr bool Pause()
{
    Motor M;
    Input Pad;
    Pad.bDodge = true;
    M.Step(.02f,Pad);
    const auto Paused = M.Step(0,Pad);
    return !Paused.bRollStep && M.Dodging() && M.Remaining() == 8 && M.Progress() == 0;
}

static_assert(RollTiming(), "One second of immunity and eight seconds from activation to re-use");
static_assert(RollProtection(), "Blocked rolls stop displacement but keep immunity and lock rotation");
static_assert(RollAt(20) && RollAt(30), "Roll distance at low frame rates");
static_assert(RollAt(60) && RollAt(90) && RollAt(120), "Roll distance at high frame rates");
static_assert(JumpAt(20) && JumpAt(30), "Sample the apex even between frames");
static_assert(JumpAt(60) && JumpAt(90) && JumpAt(120), "Land without double jump");
static_assert(Near(Motor::JumpHeight(.175f),212.13203f) && Near(Motor::JumpHeight(.525f),212.13203f));
static_assert(Near(Motor::JumpHeight(.35f),300) && Motor::JumpHeight(.7f)==0);
static_assert(Near(Motor::JumpSpeedCm * .35f - 490.f * Motor::GravityScale * .35f * .35f,300));
static_assert(CeilingAndLedge(), "A ceiling interrupts ascent and a ledge denies air dodges");
static_assert(ViewRelative(), "Camera-relative forward, side and normalized diagonal");
static_assert(StickResponse(), "Dead zone, walk curve, sensitivity and saturation");
static_assert(LiveDodge(), "Live movement overrides keyboard and rotation");
static_assert(DodgeMemory(.12f,false,false,0,-1), "Movement retained for 120 ms");
static_assert(DodgeMemory(.121f,false,false,1,0), "Default forward after release grace");
static_assert(DodgeMemory(.04f,true,false,0,1), "Newer look wins over a released stick");
static_assert(DodgeMemory(.04f,true,true,-1,0), "Keyboard overrides released movement and look");
static_assert(Motor::TacticalBack(1400.f)==800.f && Motor::TacticalBack(1200.f)<700.f &&
              Motor::TacticalBack(900.f)>490.f && Motor::TacticalBack(900.f)<500.f);
static_assert(Camera() && Motor::CameraPitch == -55 && Motor::CameraBackCm == 800);
static_assert(Near(Motor::HorizontalFov(16.f/9.f),91.83859f) && Near(Motor::HorizontalFov(1),60.3f));
static_assert(Motor::GroundAxis(.08f) == 0 && Near(Motor::GroundAxis(.54f),.625f));
static_assert(Near(Motor::GroundAxis(-2,150,30),-1.875f));
static_assert(Turning(), "Clamp the turn time to 50 ms, preserve joystick reversal");
static_assert(Pause(), "A paused frame cannot spend cooldown");
}
