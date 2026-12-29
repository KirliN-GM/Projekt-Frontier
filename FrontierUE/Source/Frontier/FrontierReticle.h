#pragma once

#include "CoreMinimal.h"
#include "FrontierGame.h"

namespace FrontierReticle
{
    // World-space centre and radius keep the mark attached to the target in
    // every camera mode. Limit its screen footprint at point-blank range.
    inline void Draw(AFrontierHUD& HUD,const FVector& Center,const FVector& Right,double Radius,
                     double HalfHeight,float Scale,bool Locked)
    {
        const FVector C=HUD.ProjectScene(Center);
        if (C.Z<=0 || C.ContainsNaN()) return;
        const FVector Side=HUD.ProjectScene(Center+Right*Radius);
        if (Side.Z<=0 || Side.ContainsNaN()) return;
        const FVector Top=HUD.ProjectScene(Center+FVector(0,0,HalfHeight));
        const double Width=FMath::Clamp(FMath::Abs(Side.X-C.X)+5.*Scale,17.*Scale,53.*Scale);
        const double Projected=Top.Z>0 && !Top.ContainsNaN() ? FMath::Abs(Top.Y-C.Y) : 0.;
        const double Height=FMath::Clamp(Projected+5.*Scale,Width,69.*Scale);
        const double Arm=FMath::Min(11.*Scale,.42*Width);
        const FLinearColor Signal=Locked ? FLinearColor(.07f,1.f,.82f):FLinearColor(1.f,.63f,.12f);
        // Draw the dark border first so adjacent strokes meet cleanly.
        for (int32 Pass=0;Pass<2;++Pass)
        {
            const FLinearColor Ink=Pass ? Signal : FLinearColor(.003f,.012f,.026f,.92f);
            const float Stroke=FMath::Max(1.f,2.f*Scale)+(Pass ? 0.f:2.5f*Scale);
            for (int32 X : {-1,1})
            {
                for (int32 Y : {-1,1})
                {
                    const double U=C.X+Width*X,V=C.Y+Height*Y;
                    HUD.DrawLine(U,V,U-X*Arm,V,Ink,Stroke);
                    HUD.DrawLine(U,V,U,V-Y*Arm,Ink,Stroke);
                }
                HUD.DrawLine(C.X+X*6*Scale,C.Y-Height-7*Scale,C.X,C.Y-Height-2*Scale,Ink,Stroke);
            }
        }
    }
}
