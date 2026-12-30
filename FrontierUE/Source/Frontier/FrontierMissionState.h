#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Components/ActorComponent.h"
#include "FrontierCommand.h"
#include "FrontierMotion.h"
#include "FrontierData.h"
#include "FrontierLoadoutRules.h"
#include "FrontierDebrief.h"
#include "FrontierDuel.h"
#include "FrontierField.h"
#include "FrontierPatrol.h"
#include "FrontierWorld.h"
#include "FrontierSession.h"
#include "FrontierMVP.h"
#include "FrontierSurvival.h"
#include "FrontierMissionState.generated.h"

class AFrontierPilot;
class UFrontierCareer;
class AFrontierMemberState;

// Physical state follows this body, not the global mission clock or account.
UCLASS()
class FRONTIER_API UFrontierPilotKit final : public UActorComponent
{
    GENERATED_BODY()
public:
    FFrontierCommandStream Commands;
    TWeakObjectPtr<AFrontierMemberState> AdmittedMember;
    int32 AdmittedRole=INDEX_NONE;
    FFrontierMotion PilotMotion;
    float Life=0, GunDelay=0, Reload=0, PowerLeft=0, PowerCooldown=0;
    int32 Ammo=0, SecondaryIndex=INDEX_NONE;
    FrontierStash::FMagazines Magazines;
    FFrontierClass Holstered;
    FFrontierClass Primary, Secondary;
};

// One entry per identity, independent of order in the local control roster.
UCLASS()
class FRONTIER_API AFrontierMemberState final : public APlayerState
{
    GENERATED_BODY()
public:
    FrontierMVP::FEntry Contribution;
    // Authority only. A seat is never a save key, even within the same room.
    FGuid BoundProfile;
    UPROPERTY(Transient) TObjectPtr<UFrontierCareer> Recipient;
    int32 ClassIndex=INDEX_NONE;
    FString Callsign;
    int32 LivesRemaining=3;
};

struct FFrontierAssistWindow
{
    double Maximum=0,Lowest=-1.;
    // One target per window. Pending damage is credited only once and
    // expires even if the same attacker keeps firing uninterrupted.
    struct FHit { int32 Account; double At, Fraction; };
    TArray<FHit> Pending;
    TMap<int32,double> LastHit;
};

// These are local authority objects. No replication or account transport yet.
// Every world (including PIE and subsequent OpenLevel) has its own instance.
UCLASS()
class FRONTIER_API AFrontierMissionState final : public AGameStateBase
{
    GENERATED_BODY()
public:
    FFrontierField Field;
    FFrontierSurvival Survival;
    FFrontierWorld WorldFx;
    FFrontierPatrol Patrol;
    FFrontierDuel Duel;
    FString BossId;
    bool CaptureObjects(TArray<uint8>& Bytes);
    bool RestoreObjects(const TArray<uint8>& Bytes);
    // Last complete checkpoint, in memory only. Never part of the player profile.
    int32 CapturedStage=0;
    TArray<uint8> CheckpointObjects;
    FFrontierDebrief Debrief;
    FCrewMission Crew;
    TSharedPtr<struct FFrontierShuttle> Shuttle;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Gate;
    TArray<int32> Defeated;
    int32 MapId=FrontierMissions::Last, JobIndex=0, Deaths=0;
    bool bShip=false, bCheckpoint=false, bCleared=false;

    TWeakObjectPtr<AFrontierPilot> Director;
    TWeakObjectPtr<AFrontierPilot> Pilots[3];
    UPROPERTY(Transient) TArray<TObjectPtr<AFrontierMemberState>> Roster;
    int32 Initializations=0, Landings=0, Departures=0, Settlements=0;
    uint64 LastFrame=MAX_uint64, Updates=0;
    int32 AttackAccount=0;
    bool bFinal=false;
    FrontierMVP::FResult Winner;
    FString WinnerName;
    int32 WinnerRole=INDEX_NONE;

    AFrontierMemberState* Member(int32 Account) const;
    bool BeginFrame(AFrontierPilot& Pilot,uint64 Serial);
    void RecordHit(int32 Account,const FString& Target,double Before,double Damage,double After);
    void CompleteGoal(int32 Account,int32 Key);
    void BreakContact(const FString& Target);
    void LockResult(const FFrontierSquad* Directory);
private:
    TSet<int32> CompletedGoals;
    TMap<FString,FFrontierAssistWindow> Assists;
    bool Catalog(struct FFrontierObjects& Out);
    bool ApplyObjects(const struct FFrontierObjects& In,bool Apply);
    bool bObjectsRestored=false;
};
