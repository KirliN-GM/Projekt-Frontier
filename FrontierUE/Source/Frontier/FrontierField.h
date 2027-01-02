#pragma once
#include "CoreMinimal.h"
#include "FrontierCreature.h"
#include "FrontierDisengage.h"
#include "FrontierAim.h"
#include "FrontierEncounterRules.h"
#include "FrontierCoopStages.h"
#include "FrontierCampaignPressure.h"
namespace FrontierFreighter { struct FView; }
class AFrontierPilot;
class AFrontierHUD;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

// Non-persistent encounter state belongs to a single mission. A retry preserves defeated guards.
struct FFrontierField
{
    void Start(AFrontierPilot& Pilot);
    bool CoopTarget(const AFrontierPilot& P,FVector& Out) const;
    int32 CoopRemaining(const AFrontierPilot& P) const;
    void PresentObjective(AFrontierPilot& P,const FVector& Site,bool bExtraction);
#if WITH_DEV_AUTOMATION_TESTS
    void VerifyAutoAim(AFrontierPilot& Pilot);
    void VerifySurvival(AFrontierPilot& Pilot);
#endif
    bool QueryConsole(AFrontierPilot& P,int32& Id,int32& Code) const;
    FString SideLabel(bool English) const;
    void Retry(AFrontierPilot& Pilot);
    void Tick(AFrontierPilot& Pilot,float Seconds);
    void Present(AFrontierPilot& Pilot);
    void Rush(AFrontierPilot& Pilot,const FVector& Start,const FVector& End,bool bWave,float Damage);
    bool Repel(AFrontierPilot& Pilot,int32 Index,const FVector& Delta);
    void Draw(AFrontierPilot& Pilot,AFrontierHUD& Hud) const;
    static bool BossLane(const AFrontierPilot& Pilot,int32 Map,const FVector& From,const FVector& To);
    bool SideDone() const { return !Optional.IsEmpty() && Progress>=Optional.Num(); }
    float Breakable=0;
    int32 Weight=0,Progress=0;
    TArray<FVector> Optional;
private:
    friend class AFrontierPilot;
    friend class AFrontierHUD;
    friend class AFrontierMissionState;
    friend struct FFrontierWorld;
    friend struct FFrontierHit;
    struct FAgent
    {
        FString ObjectId;
        FVector Home=FVector::ZeroVector,Feet=FVector::ZeroVector,Lock=FVector::ZeroVector,Start=FVector::ZeroVector;
        int32 Id=0,Sector=0,Step=0,Phase=1,Repeat=0;
        int32 Skin=INDEX_NONE;
        int32 RecordId() const {return Skin==INDEX_NONE?Id:Skin;}
        float HitAt=-100.f;
        float SurvivalScale=0,RecycleAt=0,SpawnHP=0;
        FrontierDisengage::FClock Disengage;
        FFrontierCreature Figure;
        float HP=0,Delay=0,Wind=0,Heading=0,Flash=0,Notice=0,Kick=0;
        bool Boss=false,Action=false,Visible=false;
        bool Captain=false;
        FVector LastContact=FVector::ZeroVector, Shelter=FVector::ZeroVector;
        float Memory=0,CoverTime=0,Radio=0,ThinkDebt=0,CoverCooldown=0;
        int32 Lane=1;
        FrontierEncounters::FAttack Move{};
        TArray<FVector,TInlineAllocator<10>> Pattern;
    };
    struct FProjectile
    {
        FVector Position,Velocity;
        float Left,Damage;
        uint32 Salvo=0;
        uint8 Struck=0;
        int32 Source=INDEX_NONE;
    };
    uint32 NextSalvo=0;
    bool FitsBoss(const AFrontierPilot& Pilot,const FVector& From,const FVector& To) const;
    TArray<FAgent> Agents;
    FrontierCampaignPressure::FPressure Pressure;
    struct FCheckpoint
    {
        FrontierCoopStages::FLine Squad;
        TWeakObjectPtr<UStaticMeshComponent> Wall;
        FVector Centre=FVector::ZeroVector;
    };
    FCheckpoint Lines[FrontierCoopStages::Count];
    bool PrepareCoop(AFrontierPilot& P);
    void UnlockCoop(AFrontierPilot& P);
    void HitAgent(AFrontierPilot& P,FAgent& Target,const FVector& Point,const FVector& Ray,float DamageValue);
    FrontierAim::TTarget<FVector> AimTarget(const AFrontierPilot& Pilot,int32 Index) const;
    TArray<FProjectile> Shots;
    TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Batches;
    TWeakObjectPtr<UStaticMeshComponent> Cache;
    TSharedPtr<FrontierFreighter::FView> Freight;
    int32 MainEquipment=INDEX_NONE,SideEquipment=INDEX_NONE;
    void PresentSide(AFrontierPilot& P);
    float Timer=0,Refresh=0;
    int32 Leader=INDEX_NONE, Ambush=INDEX_NONE;
    float Depth=47,ConvoySpeed=0;
    bool Waiting=false;
    void Escort(AFrontierPilot& P,float Dt);
    void SpawnAmbush(AFrontierPilot& P);
    static FString AmbushId(int32 Side);
    void RefreshEscortTarget();
    void Render(AFrontierPilot& P);
    void Think(AFrontierPilot& P, FAgent& A, float Dt, TArrayView<FAgent*> Neighbours);
    void Strike(AFrontierPilot& P, FAgent& A);
    void Damage(AFrontierPilot& P, float Amount);
    void StartSurvival(AFrontierPilot& P);
    void TickSurvival(AFrontierPilot& P,float Dt);
    bool SpawnSurvivorFoe(AFrontierPilot& P);
    void Pursue(AFrontierPilot& P,FAgent& A,float Dt);
};
