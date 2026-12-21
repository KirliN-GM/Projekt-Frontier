#include "FrontierGame.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"

void AFrontierPilot::Tick(float Seconds)
{
    Super::Tick(Seconds);
    auto* PC = Cast<APlayerController>(GetController());
    if (!bReady || !PC || !PC->IsLocalController() || Seconds <= 0) return;
    if (Life <= 0 || bCleared)
    {
        if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::TouchKeys[0]))
        {
            if (bCleared) UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/RedArsenal"));
            else Retry();
        }
        return;
    }
    const FKey Keys[] = { EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five };
    if (JobIndex == 0 && Feet().X < Campaign.Spawn.X + 600)
    {
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Keys)); ++Index)
            if (PC->WasInputKeyJustPressed(Keys[Index])) Choose(Index);
    }
    if (PC->WasInputKeyJustPressed(EKeys::Tab)) bSwap = !bSwap;
#if !UE_BUILD_SHIPPING
    // QA shortcut to the arena without simulating a completed map or granting rewards.
    if (!bCheckpoint && PC->WasInputKeyJustPressed(EKeys::F9))
    {
        JobIndex = Campaign.Jobs.Num();
        bCheckpoint = true;
        Objective->SetVisibility(false);
        Retry();
    }
#endif
    float Forward = float(PC->IsInputKeyDown(EKeys::W)) - float(PC->IsInputKeyDown(EKeys::S));
    float Right = float(PC->IsInputKeyDown(EKeys::D)) - float(PC->IsInputKeyDown(EKeys::A));
    float Turn = float(PC->IsInputKeyDown(EKeys::E)) - float(PC->IsInputKeyDown(EKeys::Q));
    bool bFire = PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::LeftMouseButton);
    bool bJumpNow = PC->WasInputKeyJustPressed(EKeys::F);
    bool bDodgeNow = PC->WasInputKeyJustPressed(EKeys::LeftShift);
    int32 Width = 0, Height = 0;
    PC->GetViewportSize(Width, Height);
    for (int32 Finger = 0; Finger < 5 && Width > 0 && Height > 0; ++Finger)
    {
        float X = 0, Y = 0;
        bool bDown = false;
        PC->GetInputTouchState(static_cast<ETouchIndex::Type>(Finger),X,Y,bDown);
        if (!bDown) continue;
        const bool bNew = PC->WasInputKeyJustPressed(EKeys::TouchKeys[Finger]);
        X /= Width;
        Y /= Height;
        if (Y < .2f && X > .8f)
        {
            if (bNew) bSwap = !bSwap;
            continue;
        }
        if (Y < .47f) continue;
        if (X > .39f && X < .61f)
        {
            if (X < .5f) bJumpNow |= bNew;
            else bDodgeNow |= bNew;
            continue;
        }
        const bool bLeft = X < .5f;
        const float Axis = FMath::Clamp((X - (bLeft ? .16f : .84f)) / .12f,-1.f,1.f);
        if (bLeft != bSwap)
        {
            Right += Axis;
            Forward += FMath::Clamp((.76f-Y)/.17f,-1.f,1.f);
        }
        else
        {
            Turn += FMath::Abs(Axis) > .09f ? Axis : 0.f;
            bFire = true;
        }
    }
    Flash -= Seconds;
    Hurt -= Seconds;
    CueDelay -= Seconds;
    Recovery -= Seconds;
    Roll -= Seconds;
    if (FMath::Abs(Turn) > .01f)
        AddActorWorldRotation(FRotator(0,120.f*Seconds*FMath::Clamp(Turn,-1.f,1.f),0));
    const FVector Motion = (GetActorForwardVector()*Forward + GetActorRightVector()*Right).GetClampedToMaxSize(1);
    if (bDodgeNow && Recovery <= 0 && Roll <= 0)
    {
        Roll = 1.f;
        Recovery = Roll + 8.f;
        RollDirection = Motion.IsNearlyZero() ? GetActorForwardVector() : Motion.GetSafeNormal();
        PlayCue(TEXT("Roll"));
    }
    if (Roll > 0)
    {
        const float Speed = (500.f/.85f)*FMath::Min(1.f,Roll/.3f);
        GetCharacterMovement()->MaxWalkSpeed = Speed;
        AddMovementInput(RollDirection);
    }
    else
    {
        GetCharacterMovement()->MaxWalkSpeed = Campaign.Classes[RoleIndex].Speed * 100;
        AddMovementInput(Motion,Motion.Size());
        if (bJumpNow) Jump();
        else StopJumping();
    }
    Advance(Seconds);
    Shoot(Seconds,bFire);
    UpdateDuel(Seconds);
}
