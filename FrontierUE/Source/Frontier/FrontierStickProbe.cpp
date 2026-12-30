#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FrontierMenuSave.h"
#include "FrontierCareer.h"
#include "Camera/CameraComponent.h"

// Inject samples before the same capture and motion logic that receives live fingers.
void AFrontierPilot::InspectSticks(const FrontierTouch::FLayout& Layout, FrontierTouch::FSample& Sample)
{
    using Key=FrontierTouch::EControl;
    Sample=FrontierTouch::FSample{};
    if (StickFrame<0 || StickFrame>=287) return;
    ++StickFrame;
    if (StickFrame==1) Preferences->bAutoAim=false;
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
    if (StickFrame==23) { Shot(); Touch(2,Layout.ReloadButton().Center,true); }
    if (StickFrame==24) Expect(Pads.ReloadPressed && PilotGear->Reload==0,TEXT("full magazine blocks reload"));
    // Check clear views at spawn before approaching cover in the second pass.
    if (StickFrame>=24 && StickFrame<=26)
    {
        Touch(1,Layout.Camera,true);
        if (StickFrame!=26) Shot();
    }
    if (StickFrame>=29 && StickFrame<60)
        Touch(0,Layout.Hat[0]+FVector2D(0,-Layout.StickRadius[0]*.83),StickFrame==29);
    if (StickFrame>=43 && StickFrame<64)
        Touch(1,Layout.Hat[1]+FVector2D(Layout.StickRadius[1]*.43,0),StickFrame==43);
    if (StickFrame==45) Expect(PilotGear->Ammo==Campaign.Classes[RoleIndex].Capacity,TEXT("Pro aiming alone never fires"));
    if (StickFrame>=46 && StickFrame<54) Touch(2,Layout.Trigger,StickFrame==46);
    if (StickFrame==54)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_STICKS both speed=%.1f yaw=%.1f ammo=%d"),GetVelocity().Size2D(),GetActorRotation().Yaw,PilotGear->Ammo);
        Expect(Pads.Held(Key::Left) && Pads.Held(Key::Right) && GetVelocity().Size2D()>5 &&
            GetActorRotation().Yaw>1 && PilotGear->Ammo<Campaign.Classes[RoleIndex].Capacity,TEXT("simultaneous input"));
        Shot();
    }
    if (StickFrame==55 || StickFrame==56) Touch(2,Layout.ReloadButton().Center,StickFrame==55);
    if (StickFrame==56) Expect(Pads.ReloadPressed && PilotGear->Reload>0 && Pads.Held(Key::Left) &&
        Pads.Held(Key::Right),TEXT("partial reload with movement and aim"));
    if (StickFrame==57) Expect(!Pads.ReloadPressed && PilotGear->Reload>0,TEXT("holding reload does not retrigger"));
    if (StickFrame==62) Expect(!Pads.Held(Key::Left) && Pads.Held(Key::Right),TEXT("release"));
    if (StickFrame==73) Expect(Pads.Stick[0].IsNearlyZero() && Pads.Stick[1].IsNearlyZero(),TEXT("center"));
    if (StickFrame==81)
    {
        Expect(Layout.Hit(Layout.Camera-FVector2D(112*Layout.Scale,0))==Key::None,TEXT("no invisible swap key"));
        DeckAction(FrontierDeck::EAction::Swap,0);
    }
    if (StickFrame==90)
    {
        Expect(bSwap && Preferences->bSwap && UFrontierMenuSave::Read()->bSwap,TEXT("swap persisted"));
        Shot();
    }
    if (StickFrame>=97 && StickFrame<118)
        Touch(FrontierTouch::FSample::Mouse,Layout.Hat[1]+FVector2D(0,Layout.StickRadius[1]*.76),StickFrame==97);
    if (StickFrame==109) Expect(GetVelocity().Size2D()>1 && Pads.Held(Key::Right),TEXT("mouse in swapped layout"));
    if (StickFrame==124) DeckAction(FrontierDeck::EAction::Swap,0);
    if (StickFrame==129) Touch(2,Layout.Jump,true);
    if (StickFrame==135) Expect(GetCharacterMovement()->IsFalling(),TEXT("jump"));
    if (StickFrame==153)
    {
        Preferences->bAutoAim=true;
        // FrontierStickTest always runs with a separate career slot.
        for(int I=0;I<128 && Career->Kits(0)==0;++I)
            if(!Career->RecordEvacuation(RoleIndex,0,0,Shared->MapId))break;
        Expect(Career->Kits(0)>0,TEXT("stock from chest"));
        PilotGear->Life=.25f*Campaign.Classes[RoleIndex].HP;
        PilotGear->Ammo=Campaign.Classes[RoleIndex].Capacity;
        PilotGear->Reload=PilotGear->GunDelay=0;
    }
    if (StickFrame>=154 && StickFrame<=158)
    {
        Touch(0,Layout.Pocket(0),StickFrame==154);
        Touch(1,Layout.Trigger,StickFrame==154);
    }
    if (StickFrame==159)
    {
        Expect(Preferences->bAutoAim && PilotGear->Ammo<Campaign.Classes[RoleIndex].Capacity &&
            AidSlot==0 && AidFeedback>0 && FMath::Abs(PilotGear->Life-Campaign.Classes[RoleIndex].HP*.75f)<.1f,
            TEXT("auto trigger and one small kit while held"));
        Preferences->bAutoAim=false;
    }
    if (StickFrame==178) Touch(0,Layout.Dodge,true);
    if (StickFrame==180 && Campaign.Classes[RoleIndex].Capacity>1)
    {
        Expect(PilotGear->PilotMotion.Dodging() && !PilotGear->Reload,TEXT("dodge before reload"));
        Touch(0,Layout.ReloadButton().Center,true);
    }
    if (StickFrame==186)
    {
        Expect(PilotGear->PilotMotion.Dodging(),TEXT("dodge"));
        if (Campaign.Classes[RoleIndex].Capacity>1)
            Expect(PilotGear->Reload>0,TEXT("reload during dodge"));
    }
    if (StickFrame==221) Touch(1,Layout.Power,true);
    if (StickFrame==234)
    {
        Expect(PilotGear->PowerLeft>0 && !bSwap && !Preferences->bSwap,TEXT("ability and restore"));
    }
    if (StickFrame==236 || StickFrame==245 || StickFrame==254)
        Touch(1,Layout.Camera,true);
    if (StickFrame==242 || StickFrame==251 || StickFrame==260)
    {
        const int32 Mode=StickFrame==242?1:StickFrame==251?2:0;
        Expect(Preferences->ViewMode==Mode && UFrontierMenuSave::Read()->ViewMode==Mode,
            TEXT("camera saved"));
        const FVector Loc=View->GetRelativeLocation();
        const bool Correct=Mode==0?Loc.Z>950 && !bEyes:Mode==1?Loc.X<0 && !bEyes:Loc.X==0 && bEyes;
        Expect(Correct,TEXT("camera transform and visibility"));
        if (Mode!=0) Shot();
    }
    if (StickFrame==264 || StickFrame==274)
    {
        Touch(0,Layout.Hat[0],true);
        Touch(1,StickFrame==264?Layout.Settings:Layout.Menu,true);
        Shot();
    }
    if (StickFrame==284)
    {
        Expect(!Deck.bOpen && !Deck.bPaused && GetCharacterMovement()->IsComponentTickEnabled() &&
            !bEyes && !Deck.bSaveError,TEXT("camera and pause restored"));
    if (StickFrame>0) UE_LOG(LogTemp,Display,TEXT("FRONTIER_STICKS PASS map=%d"),Shared->MapId);
    }
}
#endif
