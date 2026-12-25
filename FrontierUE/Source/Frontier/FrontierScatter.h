#pragma once

#include "CoreMinimal.h"
#include "FrontierBalance.h"

// Use the same rotating pattern for the mission, boss and firing range.
struct FFrontierScatter
{
    FVector Axis,Side,Up;
    double Phase;

    FFrontierScatter(const FVector& Forward,int32 Shots,bool Enabled)
        : Axis(Forward),Phase((Shots%2)*UE_PI/6.)
    {
        if (Enabled) Axis.FindBestAxisVectors(Side,Up);
    }

    FVector Ray(int32 Pellet) const
    {
        if (!Pellet) return Axis;
        const double Angle=(Pellet-1)*UE_PI/3.+Phase;
        return (Axis+.049*(FMath::Cos(Angle)*Side+FMath::Sin(Angle)*Up)).GetSafeNormal();
    }
};
