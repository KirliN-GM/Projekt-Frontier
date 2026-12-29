#pragma once
#include "CoreMinimal.h"
#include "FrontierBaseRules.h"

class AActor;
class UTexture;
class USceneCaptureComponent2D;
class UProceduralMeshComponent;
namespace FrontierJetSurface { struct FColumns; }

namespace FrontierDeck
{
    // One scoped show-only studio. It owns no progression or combat state.
    struct FAres
    {
        ~FAres();
        UTexture* Render(AActor& Owner,const FrontierBase::FState& State,int32 Site,float Yaw,float Zoom);
        FVector2D Markers[6]{};
        int32 Frames=0, LastLevels[6]={-1,-1,-1,-1,-1,-1};
        double Clock=0;
        bool IsBuilding() const { return WorkSite>=0; }
    private:
        bool Init(AActor& Owner);
        TWeakObjectPtr<AActor> Studio;
        TSharedPtr<FrontierJetSurface::FColumns> Jets;
        TWeakObjectPtr<USceneCaptureComponent2D> Camera;
        TWeakObjectPtr<UProceduralMeshComponent> Terrain,Works,Life;
        TWeakObjectPtr<UProceduralMeshComponent> Districts[6];
        int32 WorkSite=INDEX_NONE,LastFocus=INDEX_NONE;
        double LastCapture=-1.,Started=0.,LastYaw=-1000.,LastZoom=0.;
    };
}
