#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FrontierMenuSave.h"

// Inject samples before the same capture and motion logic that receives live fingers.
void AFrontierPilot::InspectSticks(const FrontierTouch::FLayout& Layout, FrontierTouch::FSample& Sample)
{
    using Key=FrontierTouch::EControl;
    Sample=FrontierTouch::FSample{};
    if (StickFrame<0 || StickFrame>=243) return;
    ++StickFrame;
    auto Expect=[&](bool Ok,const TCHAR* Point)
    {
        if (!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_STICKS FAIL %s frame=%d"),Point,StickFrame);
            StickFrame=-1;
        }
    };
    auto Touch=[&](int32 Pointer,FVector2D Pos,bool Fresh)
    {
        Sample.Contacts[Pointer]={Pos,true,Fresh};
    };
    auto Shot=[](){ FScreenshotRequest::RequestScreenshot(false); };
    if (StickFrame==23) Shot();
    if (StickFrame>=29 && StickFrame<60)
        Touch(0,Layout.Hat[0]+FVector2D(0,-Layout.Radius*.83),StickFrame==29);
    if (StickFrame>=43 && StickFrame<64)
        Touch(1,Layout.Hat[1]+FVector2D(Layout.Radius*.43,0),StickFrame==43);
    if (StickFrame==54)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_STICKS both speed=%.1f yaw=%.1f ammo=%d"),GetVelocity().Size2D(),GetActorRotation().Yaw,Ammo);
        Expect(Pads.Held(Key::Left) && Pads.Held(Key::Right) && GetVelocity().Size2D()>5 &&
            GetActorRotation().Yaw>1 && Ammo<Campaign.Classes[RoleIndex].Capacity,TEXT("simultaneous input"));
        Shot();
    }
    if (StickFrame==62) Expect(!Pads.Held(Key::Left) && Pads.Held(Key::Right),TEXT("release"));
    if (StickFrame==73) Expect(Pads.Stick[0].IsNearlyZero() && Pads.Stick[1].IsNearlyZero(),TEXT("center"));
    if (StickFrame==81) Touch(0,Layout.Swap,true);
    if (StickFrame==90)
    {
        Expect(bSwap && Preferences->bSwap && UFrontierMenuSave::Read()->bSwap,TEXT("swap persisted"));
        Shot();
    }
    if (StickFrame>=97 && StickFrame<118)
        Touch(FrontierTouch::FSample::Mouse,Layout.Hat[1]+FVector2D(0,Layout.Radius*.76),StickFrame==97);
    if (StickFrame==109) Expect(GetVelocity().Size2D()>1 && Pads.Held(Key::Right),TEXT("mouse in swapped layout"));
    if (StickFrame==124) Touch(0,Layout.Swap,true);
    if (StickFrame==129) Touch(2,Layout.Jump,true);
    if (StickFrame==135) Expect(GetCharacterMovement()->IsFalling(),TEXT("jump"));
    if (StickFrame==178) Touch(0,Layout.Dodge,true);
    if (StickFrame==186) Expect(PilotMotion.Dodging(),TEXT("dodge"));
    if (StickFrame==221) Touch(1,Layout.Power,true);
    if (StickFrame==234)
    {
        Expect(PowerLeft>0 && !bSwap && !Preferences->bSwap,TEXT("ability and restore"));
        if (StickFrame>0) UE_LOG(LogTemp,Display,TEXT("FRONTIER_STICKS PASS map=%d"),bShip?1:16);
    }
}
#endif
