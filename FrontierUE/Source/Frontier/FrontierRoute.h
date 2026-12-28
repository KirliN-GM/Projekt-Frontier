#pragma once
#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
class AFrontierPilot;

// Local to the verifier pawn. No changes to the cooked mission, controller or save slots.
struct FFrontierRoute
{
    TArray<FVector> Path;
    FVector Destination=FVector::ZeroVector, Anchor=FVector::ZeroVector, Previous=FVector::ZeroVector;
    int32 Waypoint=0, Stalled=0, Attempts=0, Plans=0, Goal=-1, Recovery=-1;
    int32 LastJob=0, LastSector=-1, Respawns=0, DeckJobs=0, DetectedJobs=0;
    uint32 Sectors=0, GameplayTrace=0;
    double Distance=0, LongestStep=0;
    bool HavePrevious=false, Crossed=false, Done=false;
    int32 BlindShots=0;
    float DevicePool=-1;
    int32 BossDryFrames=0;
    float PreviousBossPool=-1;
    int32 AidTrial=-1,SmallUsed=0,LargeUsed=0;
    int32 Powers=0,BossPowers=0,Rushes=0,BossRushes=0,BossKits=0,BossDeaths=0,LastDeaths=0;
    double KitHP=0,ArenaStart=-1,BossSeconds=-1,BossPool=0;
    float LastCooldown=0;
    FVector RushStart=FVector::ZeroVector,SurveyHeading=FVector::ZeroVector;
    bool RushStep=false;
    bool ClearRush(AFrontierPilot& Pilot,const FVector& Here,const FVector& Entry,double Length) const;
    void Restart()
    {
        ++Respawns;
        Goal=-1;
        Recovery=0;
        Path.Reset();
        Stalled=Attempts=0;
        HavePrevious=false;
        RushStep=false;
        LastCooldown=0;
        BossDryFrames=0;
        PreviousBossPool=-1;
    }
};
#endif
