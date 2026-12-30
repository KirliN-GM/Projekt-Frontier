#pragma once

#include "CoreMinimal.h"

class UWorld;
class ACharacter;
struct FFrontierData;

// Local to the colony apron. The reusable world is freshly loaded by travel.
// No map package, actor in the editor or SaveGame is changed by this builder.
struct FFrontierColony
{
    static bool Build(UWorld& World, int32 MapId, FFrontierData& Data, FString& Error, bool bEnglish, bool WithView);
    static void ProtectShip(UWorld& World);
#if WITH_DEV_AUTOMATION_TESTS
    static void VerifyTraversal(ACharacter& Pilot,int32 MapId);
    static TArray<float> ObjectiveHolds(int32 MapId);
#endif
    static void Cutaway(UWorld& World, const FVector& Feet, bool bTopDown);
    static int32 Sector(int32 MapId, double Xcm);
    static FVector Route(int32 MapId, double ForwardMetres, double LateralMetres=0.);
    static TArray<FVector> Posts(int32 MapId, int32 SectorIndex);
    static TArray<FVector> Side(int32 MapId);
};
