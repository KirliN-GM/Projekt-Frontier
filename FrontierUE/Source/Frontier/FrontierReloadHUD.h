#pragma once

#include "GameFramework/HUD.h"
#include "FrontierGlyphs.h"
#include "FrontierTouch.h"
#include "FrontierWeaponClock.h"

namespace FrontierTouch
{
    // One magazine and one physical rectangle, shared by local and linked combat.
    inline void DrawMagazine(AHUD& HUD,UCanvas& Canvas,float Scale,bool EN,bool Enabled,
        int32 Ammo,int32 Capacity,float Loading,float Duration)
    {
        const auto Button=FLayout::Magazine(Scale);
        const FVector2D Top=Button.Center-Button.Half;
        const float Width=float(Button.Half.X*2);
        const bool Partial=Enabled && FrontierWeaponClock::CanReload(Capacity,Ammo,Loading);
        const FLinearColor Hue=Loading>0?FLinearColor(1.f,.64f,.15f):
            Partial?FLinearColor(.09f,1.f,.78f):FLinearColor(.54f,.67f,.78f);
        HUD.DrawRect(Partial?FLinearColor(.02f,.14f,.17f,.96f):FLinearColor(.01f,.025f,.05f,.93f),
            Top.X,Top.Y,Width,Button.Half.Y*2);
        const FString State=Loading>0?FString::Printf(TEXT("%.1f s"),Loading):
            Ammo==Capacity?(EN?TEXT("FULL"):TEXT("PEŁNY")):(EN?TEXT("RELOAD"):TEXT("PRZEŁADUJ"));
        FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("%d / %d"),Ammo,Capacity),
            Button.Center-FVector2D(0,11*Scale),Width-10*Scale,18*Scale,FLinearColor::White,.5f);
        FrontierDeck::DrawCaption(Canvas,State,Button.Center+FVector2D(0,13*Scale),Width-10*Scale,12*Scale,Hue,.5f);
        const float Fill=Loading>0?FMath::Clamp(1.f-Loading/FMath::Max(.05f,Duration),0.f,1.f):1.f;
        HUD.DrawRect(Hue,Top.X,Button.Center.Y+Button.Half.Y-3*Scale,Width*Fill,3*Scale);
    }
}
