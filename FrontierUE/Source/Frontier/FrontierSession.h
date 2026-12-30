#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontierSquad.h"
#include "FrontierRig.h"
#include "FrontierGait.h"
#include "FrontierArenaRules.h"
#include "FrontierSession.generated.h"

class UFrontierCareer;

// Lifetime is per game instance. No static lobbies shared between PIE clients.
// This adapter hosts local seats only. It never trusts a map URL for a roster.
UCLASS()
class FRONTIER_API UFrontierSession final : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    FrontierArena::FParty ArenaParty;
    FrontierArena::FReturn ReturnSeat;
    FFrontierSquad Directory;
    int32 LaunchRoom=0;
    int32 Choice[5]={0,0,2,4,5};
    FString Run;
#if WITH_DEV_AUTOMATION_TESTS
    int32 ContinueStep=0;
    FString PriorCrewRun;
    FGuid ContinueProfiles[3];
#endif
    double LastClock=0;
    void Open(const FString& Name,int32 DefaultRole,int64 PenaltyUntil);
    void Pump();
    void Retire();
    UFrontierCareer* LocalBotRecipient(int32 Id);
private:
    int32 ProfileRoom=0;
    UPROPERTY(Transient) TMap<int32,TObjectPtr<UFrontierCareer>> BotProfiles;
};

// Match selector IDs are not necessarily the number of connected pilots.
// 1 = duel, 2/3 = co-op, 6/10 = team PvP. A two-person co-op is never a duel.
namespace FrontierLocal
{
    constexpr int32 Duel=1;
    constexpr bool Versus(int32 Format) { return Format==Duel || Format==6 || Format==10; }
    constexpr bool Allowed(int32 Format,bool OnlyPvP)
    {
        return Versus(Format) || (!OnlyPvP && (Format==2 || Format==3));
    }
    constexpr int32 Players(int32 Format) { return Format==Duel?2:Format; }
}

enum class ECrewUI : uint8 { Board, Create, Pin, Lobby, Invite, Loot, Network };
struct FCrewDesk
{
    ECrewUI Mode=ECrewUI::Board;
    FString Pin,Notice;
    int32 Target=0,Map=1;
    bool Locked=false,FromPvP=false;
    FFrontierRig Stand[3];
    void Close() { Pin.Reset(); Notice.Reset(); for(auto& Rig:Stand) Rig.ClosePreview(); }
};
struct FCrewSeat
{
    FFrontierRig Rig;
    FFrontierGait Gait;
    TWeakObjectPtr<AActor> Avatar;
    FVector At=FVector::ZeroVector,End=FVector::ZeroVector;
    int32 Id=0,Role=0,Ammo=0,Shots=0;
    float HP=0,Respawn=0,Wait=0,Age=0,Flash=0;
};
struct FCrewMission
{
    int32 Room=0,Count=0,Stage=0,OwnerRole=0;
    FCrewSeat Seat[3]; // The local owner stays in slot zero, even after elimination.
    bool Spectating=false;
    int32 Watching=INDEX_NONE; // camera only
    int32 WatchStep=0;
    bool CanCycle=false,WatchSaveFailed=false;
    FVector Checkpoint=FVector::ZeroVector;
    float Age=0,Down=0,Message=0;
    bool Status=false,Confirm=false,Lost=false,Drill=false,Returned=false;
};
