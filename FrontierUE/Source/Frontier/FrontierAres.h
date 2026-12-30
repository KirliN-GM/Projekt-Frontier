#pragma once
#include "CoreMinimal.h"
#include "FrontierBaseRules.h"

class AActor;
class UTexture;
class USceneCaptureComponent2D;
class UProceduralMeshComponent;
namespace FrontierJetSurface { struct FColumns; }
namespace FrontierAres { struct FActivity; }

namespace FrontierDeck
{
    // One scoped show-only studio. It owns no progression or combat state.
    struct FAres
    {
        static constexpr int32 Width=1152,Height=568,Top=96;
        ~FAres();
        int32 Pick(FVector2D Pos) const;
        UTexture* Render(AActor& Owner,const FrontierBase::FState& State,int32 Site,float Yaw,float Zoom,float ExtraWidth,float PixelScale);
        FVector2D Markers[6]{};
        double ViewWidth=Width;
        int32 Samples=0;
        int32 BuildPhase=0;
        int32 Frames=0, LastLevels[6]={-1,-1,-1,-1,-1,-1};
        double Clock=0;
        bool IsBuilding() const { return WorkSite>=0; }
    private:
        bool Init(AActor& Owner);
        TWeakObjectPtr<AActor> Studio;
        TSharedPtr<FrontierJetSurface::FColumns> Jets;
        TSharedPtr<FrontierAres::FActivity> Activity;
        TWeakObjectPtr<USceneCaptureComponent2D> Camera;
        TWeakObjectPtr<UProceduralMeshComponent> Terrain,Works,Life,Receiver,Atmosphere;
        TWeakObjectPtr<UProceduralMeshComponent> Districts[6];
        int32 WorkSite=INDEX_NONE,LastFocus=INDEX_NONE;
        double LastCapture=-1.,LastYaw=-1000.,LastZoom=0.;
    };
}
