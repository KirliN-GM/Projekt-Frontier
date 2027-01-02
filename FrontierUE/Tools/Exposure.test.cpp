#include "../Source/Frontier/FrontierExposure.h"
#include "../Source/Frontier/FrontierMissions.h"
#include <cassert>
#include <cmath>
#include <cstdio>
struct Vector
{
    float x,y,z,w;
    explicit Vector(float a=0,float b=0,float c=0,float d=0) : x(a),y(b),z(c),w(d) {}
};
struct Lens
{
#define FIELD(t,n) bool bOverride_##n=false; t n{}
    FIELD(Vector,ColorContrast);
    FIELD(Vector,ColorSaturation);
    FIELD(Vector,ColorGainShadows);
    FIELD(Vector,ColorGammaShadows);
    FIELD(Vector,ColorGainHighlights);
    FIELD(float,AutoExposureBias);
    FIELD(float,BloomIntensity);
    FIELD(float,BloomThreshold);
    FIELD(float,AmbientOcclusionIntensity);
    FIELD(float,AmbientOcclusionRadius);
    FIELD(bool,AmbientOcclusionRadiusInWS);
    FIELD(float,VignetteIntensity);
    FIELD(float,MotionBlurAmount);
#undef FIELD
};
int main()
{
    int count=0;
    for(int id=0;id<=FrontierMissions::Last+1;++id)
    {
        Lens l;
        const auto g=FrontierExposure::Grade(id);
        FrontierExposure::Camera(l,id);
        assert(l.bOverride_ColorGainShadows && l.bOverride_ColorGainHighlights);
        assert(l.bOverride_ColorGammaShadows==(id==3 || id==5 || (id>=7 && id<=10) || id==13 || id==18 || id==19 || id==20 || id==21));
        assert(l.bOverride_ColorGammaShadows ? (l.ColorGammaShadows.w>1.f && l.ColorGammaShadows.w<1.3f) : l.ColorGammaShadows.w==1.f);
        assert(l.bOverride_ColorContrast && l.bOverride_ColorSaturation && l.bOverride_AutoExposureBias);
        assert(l.bOverride_AmbientOcclusionRadius && l.bOverride_AmbientOcclusionRadiusInWS);
        assert(l.bOverride_AmbientOcclusionIntensity && l.AmbientOcclusionIntensity<=1.f && l.AmbientOcclusionRadiusInWS);
        assert(l.bOverride_VignetteIntensity && l.VignetteIntensity<.28f);
        assert(l.bOverride_MotionBlurAmount && l.MotionBlurAmount==0.f);
        assert(l.bOverride_BloomIntensity && l.bOverride_BloomThreshold && l.BloomThreshold>=1.f);
        assert(l.ColorContrast.w>=1 && l.ColorContrast.w<1.10f && l.ColorSaturation.w>.85f);
        assert(l.BloomIntensity>0 && l.BloomIntensity<.4f);
        assert(std::fabs(l.AutoExposureBias)<=.10f && l.ColorGainShadows.x<l.ColorGainShadows.z);
        if(FrontierMissions::Playable(id))
        {
            assert(g.key>1.f && g.fill<1.f && g.fog>.70f && g.fog<1.f);
            ++count;
        }
        else assert(g.key==1.f && g.fill==1.f && g.lift==0.f);
    }
    assert(count==20 && FrontierExposure::Grade(2).blue<FrontierExposure::Grade(6).blue);
    Lens reused;
    FrontierExposure::Camera(reused,3);
    FrontierExposure::Camera(reused,15);
    assert(!reused.bOverride_ColorGammaShadows && reused.ColorGammaShadows.w==1.f);
    std::printf("PASS: %d missions, neutral arena / retired / invalid fallback, lens bounds\n",count);
}
