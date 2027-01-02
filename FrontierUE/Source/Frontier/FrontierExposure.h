#pragma once

// Multipliers operate on scene-linear colours. The same grade is used on all
// three cameras. It never affects UMG, the canvas, player input or hit tests.
namespace FrontierExposure
{
    struct Stock
    {
        float key, fill, fog, red, blue, saturation, contrast, bloom, lift;
    };

    constexpr Stock Grade(int map)
    {
        switch(map)
        {
        // Light reflected from the ground stays warm. The sky lights the shadows.
        case 2:  return {1.16f,.96f,.92f,1.036f,.977f,.89f,1.039f,.20f, .08f};
        case 11: return {1.14f,.78f,.87f,1.045f,.958f,.920f,1.081f,.21f,-.04f};
        case 7:  return {1.16f,.95f,.91f,1.073f,.934f,.947f,1.022f,.29f,.015f};
        case 13: return {1.18f,.89f,.86f,1.046f,.961f,.901f,1.029f,.26f,.015f};
        // Polar ice, humid littoral, garden, subterranean pools.
        case 6: case 15: return {1.08f,.84f,.83f,1.015f,1.025f,.893f,1.052f,.17f,-.065f};
        case 3: return {1.21f,.98f,.86f,1.014f,1.041f,.927f,1.009f,.214f,.10f};
        case 18: case 21: return {1.21f,.82f,.86f,1.014f,1.041f,.967f,1.061f,.245f,.08f};
        case 5: return {1.15f,.90f,.82f,1.036f,.962f,.944f,1.031f,.19f,.03f};
        case 9: return {1.17f,.81f,.95f,1.006f,1.052f,.982f,1.042f,.325f,.09f};
        // Night signage, industrial decks, high-altitude and orbital colonies.
        case 14: return {1.16f,.72f,.88f,1.025f,1.039f,.905f,1.076f,.36f,.04f};
        case 8: case 10: return {1.14f,.94f,.93f,1.021f,1.025f,.916f,1.023f,.235f,.065f};
        case 1: case 20:
            return {1.14f,.81f,.93f,1.021f,1.025f,.916f,1.058f,.245f,.065f};
        case 4: case 12: case 17: case 19:
            return {1.16f,.80f,.85f,1.041f,1.012f,.946f,1.056f,.21f,.01f};
        default: return {1.f,1.f,1.f,1.f,1.f,1.f,1.f,.18f,0.f};
        }
    }

    // Sampled in the same forward camera, away from HUD elements. Recover the
    // pipework and foliage in covered entrances without boosting signage.
    constexpr float ShadowCurve(int map)
    {
        switch(map)
        {
        case 3: return 1.245f;
        case 5: return 1.14f;
        case 7: return 1.225f;
        case 8: return 1.14f;
        case 9: return 1.105f;
        case 10: return 1.235f;
        case 13: return 1.185f;
        case 18: return 1.16f;
        case 19: return 1.135f;
        case 20: return 1.18f;
        case 21: return 1.13f;
        default: return 1.f;
        }
    }

    // Only the primary source casts a long shadow. The secondary source is
    // bounced sky and stays broad. Independent of combat and weather clocks.
    template<typename Lens>
    void Camera(Lens& s,int map)
    {
        const Stock p=Grade(map);
        s.bOverride_ColorContrast=true;
        s.ColorContrast=decltype(s.ColorContrast){1.f,1.f,1.f,p.contrast};
        s.bOverride_ColorSaturation=true;
        s.ColorSaturation=decltype(s.ColorSaturation){1.f,1.f,1.f,p.saturation};
        s.bOverride_ColorGainShadows=true;
        s.ColorGainShadows=decltype(s.ColorGainShadows){.928f,1.006f,1.082f,1.f};
        s.bOverride_ColorGammaShadows=ShadowCurve(map)>1.f;
        s.ColorGammaShadows=decltype(s.ColorGammaShadows){1.f,1.f,1.f,ShadowCurve(map)};
        s.bOverride_ColorGainHighlights=true;
        s.ColorGainHighlights=decltype(s.ColorGainHighlights){p.red,1.f,p.blue,1.f};
        s.bOverride_AutoExposureBias=true;
        s.AutoExposureBias=p.lift;
        s.bOverride_BloomIntensity=true;
        s.BloomIntensity=p.bloom;
        s.bOverride_BloomThreshold=true;
        s.BloomThreshold=1.18f;
        s.bOverride_AmbientOcclusionIntensity=true;
        s.AmbientOcclusionIntensity=.78f;
        s.bOverride_AmbientOcclusionRadius=true;
        s.AmbientOcclusionRadius=64.f;
        s.bOverride_AmbientOcclusionRadiusInWS=true;
        s.AmbientOcclusionRadiusInWS=true;
        s.bOverride_VignetteIntensity=true;
        s.VignetteIntensity=.235f;
        s.bOverride_MotionBlurAmount=true;
        s.MotionBlurAmount=0.f;
    }
}
