#pragma once

#include "CoreMinimal.h"

class AActor;
class UFrontierCareer;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTexture;

namespace FrontierDeck
{
    // The catalog owns no copies of its items. Only an actual inventory item
    // carries the player's applied finish. This screen never edits a loadout.
    struct FInspection
    {
        struct FEntry
        {
            FString Id;
            int32 Kind,Grade,Livery,Stars,Source,Style;
            bool bNew;
        };
        TArray<FEntry> Entries;
        int32 Index=INDEX_NONE, Grade=0;
        bool bFromStash=false,bCatalog=true,bPan=false;
        float Yaw=24.f,Pitch=-14.f,Zoom=1.f;
        FVector2D Offset=FVector2D::ZeroVector,Previous=FVector2D::ZeroVector;

        ~FInspection();
        bool Open(const UFrontierCareer& Career,bool Stash,bool Collection,int32 Item,int32 CatalogGrade,const FString& Preferred);
        int32 FirstOfKind(int32 Kind) const;
        void Select(int32 NewIndex);
        void ResetView();
        void Drag(FVector2D Pos);
        UTexture* Render(AActor& Owner);
        bool Ready() const { return LastIndex==Index && LastGrade==Grade && Camera.IsValid() && Model.IsValid(); }

    private:
        bool CreateStudio(AActor& Owner);
        TWeakObjectPtr<AActor> Studio;
        TWeakObjectPtr<UStaticMeshComponent> Model;
        TWeakObjectPtr<USceneCaptureComponent2D> Camera;
        int32 LastIndex=INDEX_NONE,LastGrade=INDEX_NONE,Frames=0;
        double LastCapture=-1.;
        float LastYaw=0,LastPitch=0,LastZoom=0;
        FVector2D LastOffset=FVector2D::ZeroVector;
    };
}
