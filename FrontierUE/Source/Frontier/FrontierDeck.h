#pragma once
#include "CoreMinimal.h"

namespace FrontierDeck
{
    enum class EPage : uint8 { Home, Classes, Maps, Weapons, Options, Profile, Controls, Leave, Exit, Stash, Import };
    enum class EAction : uint8 { None, Home, Classes, Maps, Weapons, Options, Profile, Controls,
        Start, Resume, Leave, Confirm, Quit, Role, Face, Browse, Map, Apply, Language, Swap, Mute, Rate, Camera, Stash, PickItem, Equip, Import, ImportConfirm };

    struct FTarget
    {
        EAction Action;
        int32 Index;
        FBox2D Rect;
    };

    // Coordinates for input and drawing share one letterbox transform.
    struct FLayout
    {
        float Scale;
        FVector2D Offset;
        FLayout(float W, float H)
            : Scale(FMath::Max(.01f,FMath::Min(W/1440.f,H/810.f))),
              Offset((W-1440.f*Scale)/2,(H-810.f*Scale)/2) {}
        FVector2D ToDeck(FVector2D Pos) const { return (Pos-Offset)/Scale; }
    };

    struct FDeck
    {
        EPage Page = EPage::Home;
        TArray<FTarget> Targets;
        int32 Role = 4;
        int32 Destination = 16;
        int32 Focus = INDEX_NONE;
        int32 Item = 0;
        int32 ImportResult = 0;
        bool bEquipError = false;
        FVector2D Pointer = FVector2D(-1,-1);
        bool bOpen = false;
        bool bPaused = false;
        bool bTravel = false;
        bool bSuppressFire = false;
        bool bSaveError = false;
        bool bKeyboard = false;
        static bool Playable(int32 Id) { return Id == 1 || Id == 16; }
        void Go(EPage NewPage)
        {
            Page = NewPage;
            Focus = INDEX_NONE;
            Targets.Reset();
        }
        int32 Hit(FVector2D Point) const
        {
            for (int32 I=Targets.Num()-1; I>=0; --I)
                if (Targets[I].Rect.IsInsideOrOn(Point)) return I;
            return INDEX_NONE;
        }
    };
}
