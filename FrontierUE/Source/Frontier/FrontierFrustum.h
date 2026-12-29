#pragma once
#include "Camera/CameraComponent.h"

// Avoid allocating, skinning and uploading a procedural mesh well outside the
// camera. Use a generous volume so edges, tall weapons and cast shadows remain.
// Never reduce AI sensing, attack warnings, collisions or projectile damage.
struct FFrontierFrustum
{
    const FTransform View;
    const double TanH;
    explicit FFrontierFrustum(const UCameraComponent& Camera)
        : View(Camera.GetComponentTransform()),
          TanH(FMath::Tan(FMath::DegreesToRadians(Camera.FieldOfView*.5))) {}
    bool Outside(const FVector& Feet,double Radius=0.) const
    {
        const FVector V=View.InverseTransformPositionNoScale(Feet+FVector(0,0,105));
        // A wide pressure wave can intersect the screen even if the
        // ruptured tank is outside the usual allowance for a character.
        const double Extra=FMath::Max(385.,Radius);
        if (V.X<-Extra) return true;
        const double Depth=V.X+Extra;
        // Vertical FOV is at most 66 degrees for all three Frontier cameras.
        return FMath::Abs(V.Y)>Extra+Depth*TanH || FMath::Abs(V.Z)>Extra+Depth*.68;
    }
};
