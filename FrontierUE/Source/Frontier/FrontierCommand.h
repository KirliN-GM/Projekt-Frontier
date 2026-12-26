#pragma once

#include "CoreMinimal.h"
#include "FrontierAim.h"
#include "FrontierConsole.h"
#include "FrontierMotion.h"

// A single input sample, never a request to advance the game clock. The
// recipient determines ground contact, pose, collisions, loadout and damage.
struct FFrontierIntent
{
    float Forward=0,Right=0,Turn=0;
    float StickForward=0,StickRight=0,StickTurn=0,StickPitch=0,PitchKey=0;
    bool MoveHeld=false,LookHeld=false,Jump=false,Dodge=false;
    bool Fire=false,Power=false,Reload=false,Switch=false;
    int32 Slot=INDEX_NONE;
    bool AllowPitch=false,ResetPitch=false,MouseLook=false,Assist=false;
    int32 Priority=FrontierAim::Balanced;
    double YawDelta=0,PitchDelta=0;
    // Explicit aim from a non-mouse producer (e.g. route pilot).
    bool DirectAim=false;
    double Yaw=0,Pitch=0;

    void ReadAxes(const FFrontierMotion::FInput& Sample)
    {
        Forward=Sample.Forward; Right=Sample.Right; Turn=Sample.Turn;
        StickForward=Sample.StickForward; StickRight=Sample.StickRight; StickTurn=Sample.StickTurn;
        MoveHeld=Sample.bMoveHeld; LookHeld=Sample.bLookHeld;
        Jump=Sample.bJump; Dodge=Sample.bDodge;
    }

    FFrontierMotion::FInput Motion(const FVector& Facing,bool Grounded) const
    {
        FFrontierMotion::FInput Out;
        Out.FacingX=Facing.X; Out.FacingY=Facing.Y; Out.bGrounded=Grounded;
        Out.Forward=Forward; Out.Right=Right; Out.Turn=Turn;
        Out.bMoveHeld=MoveHeld; Out.bLookHeld=LookHeld;
        Out.StickForward=StickForward; Out.StickRight=StickRight; Out.StickTurn=StickTurn;
        Out.bJump=Jump; Out.bDodge=Dodge;
        return Out;
    }

    bool Valid() const
    {
        // Comparisons reject NaNs as well as infinities. Diagonal steering
        // is normalized by the motor after combining the two axes.
        const auto Unit=[](double V){return V>=-1.00001 && V<=1.00001;};
        return Unit(Forward) && Unit(Right) && Unit(Turn) && Unit(StickForward) &&
            Unit(StickRight) && Unit(StickTurn) && Unit(StickPitch) && Unit(PitchKey) &&
            Slot>=INDEX_NONE && Slot<3 && Priority>=0 && Priority<=FrontierAim::HighestThreat &&
            YawDelta>=-180. && YawDelta<=180. && PitchDelta>=-105. && PitchDelta<=105. &&
            Yaw>=-180. && Yaw<=180. && Pitch>=-50. && Pitch<=55.;
    }
};

enum class EFrontierOrder : uint8 { Frame, Terminal, Retry };

struct FFrontierCommand
{
    FGuid Stream;
    uint64 Sequence=0;
    EFrontierOrder Kind=EFrontierOrder::Frame;
    FFrontierIntent Input;
    EFrontierConsoleAction Action{};
    int32 Choice=INDEX_NONE;
};

// One stream per pawn and controlling seat. Never reset on ordinary respawn.
// No network transport or trust is implied by the stream identifier.
class FFrontierCommandStream
{
public:
    void Begin() { Id=FGuid::NewGuid(); Last=0; Pending.Reset(); }
    FFrontierCommand Next() const
    {
        FFrontierCommand Out;
        Out.Stream=Id;
        Out.Sequence=Last+1;
        return Out;
    }
    bool Accept(const FFrontierCommand& Order)
    {
        if (!Id.IsValid() || Order.Stream!=Id || Order.Sequence<=Last ||
            Order.Sequence-Last>4096 || Pending.IsSet()) return false;
        switch (Order.Kind)
        {
        case EFrontierOrder::Frame:
            if (!Order.Input.Valid()) return false;
            Pending=Order.Input;
            break;
        case EFrontierOrder::Terminal:
            if (Order.Action!=EFrontierConsoleAction::Open && Order.Action!=EFrontierConsoleAction::Pick &&
                Order.Action!=EFrontierConsoleAction::Cancel && Order.Action!=EFrontierConsoleAction::Hint) return false;
            break;
        case EFrontierOrder::Retry: break;
        default: return false;
        }
        Last=Order.Sequence;
        return true;
    }
    bool Waiting() const { return Pending.IsSet(); }
    FFrontierIntent Take()
    {
        FFrontierIntent Sample;
        if (Pending.IsSet()) Sample=Pending.GetValue();
        Pending.Reset();
        return Sample;
    }
    void Discard() { Pending.Reset(); }
private:
    FGuid Id;
    uint64 Last=0;
    TOptional<FFrontierIntent> Pending;
};
