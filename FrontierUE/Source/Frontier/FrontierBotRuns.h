#pragma once

#include "CoreMinimal.h"
#include "FrontierDeferred.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "FrontierBotRuns.generated.h"

// A detached standalone party has no pawns, cameras, profile pointers or input
// channel. It advances outside the travel world using the remaining combatants.
struct FFrontierBotRun
{
    struct FFighter
    {
        float HP=0,MaxHP=0,Reduction=0,Hit=0,Rate=0,Reload=0,Delay=0,Loading=0,Respawn=0;
        int32 Capacity=0,Ammo=0,Lives=0,TalentMask=0;
    };
    struct FEnemy
    {
        int32 Id=0,Sector=0;
        float HP=0,Delay=0,SpawnHP=0;
    };
    FrontierDeferred::FTicket Ticket;
    FrontierPersonalLoot::FExtraction Reward;
    TArray<int32> Defeated;
    TArray<FFighter> Bots;
    TArray<FEnemy> Enemies;
    int32 Budget=0,KillXP=0,Time=0,Action=0;
    float Transit=0;
    enum class EState : uint8 { Running, Victory, Defeat };
    EState State=EState::Running;

    bool Valid() const;
    void Advance();
    static constexpr uint32 SnapshotVersion=3;
    bool Serialize(FArchive& Ar,uint32 Version=SnapshotVersion);
};

UCLASS()
class FRONTIER_API UFrontierBotRuns final : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:
    void Resume(UFrontierCareer& Career);
    bool Detach(UFrontierCareer& Career,FFrontierBotRun&& Run);
    virtual void Tick(float DeltaSeconds) override;
    virtual bool IsTickable() const override { return !IsTemplate() && Runs.Num()>0; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual UWorld* GetTickableGameObjectWorld() const override;
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontierBotRuns,STATGROUP_Tickables);
    }

private:
    bool Save(const FGuid& Owner);
    TArray<FFrontierBotRun> Runs;
    TSet<FGuid> Loaded;
    float Debt=0;
};
