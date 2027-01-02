#pragma once

#include "FrontierMobile.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Scalability.h"

// Only the two off-screen, show-only menu studios use these limits.
namespace FrontierStudioCapture
{
    inline int32 Quality()
    {
        // View distance tracks all four presets.
        return FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality,0,3);
    }

    inline void ConfigureMobile(USceneCaptureComponent2D& Lens)
    {
        if (FrontierMobile::ArtDetail()) return;
        Lens.ShowFlags.SetBloom(false);
        Lens.ShowFlags.SetAmbientOcclusion(false);
        Lens.ShowFlags.SetScreenSpaceReflections(false);
        Lens.ShowFlags.SetContactShadows(false);
        Lens.ShowFlags.SetDepthOfField(false);
        Lens.ShowFlags.SetDecals(false);
        Lens.ShowFlags.SetParticles(false);
        Lens.PostProcessSettings.bOverride_AmbientOcclusionIntensity=true;
        Lens.PostProcessSettings.AmbientOcclusionIntensity=0.f;
        Lens.PostProcessSettings.BloomIntensity=0.f;
    }

    inline void Submit(USceneCaptureComponent2D& Lens,bool Immediate)
    {
        // A disabled world view skips the deferred capture queue. The deck
        // still needs its own camera when it covers the gameplay viewport.
        const auto* Viewport=Lens.GetWorld()->GetGameViewport();
        if (Immediate || !Viewport || Viewport->bDisableWorldRendering) Lens.CaptureScene();
        else Lens.CaptureSceneDeferred();
    }

    constexpr double MotionInterval=1./30.;
    // Allow a little clock jitter so a 60 Hz device does not accidentally
    // sample only every third frame while the user is turning an item.
    constexpr bool Ready(double Elapsed,double Interval)
    {
        return Elapsed+.001>=Interval;
    }
}
