#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierCareer.generated.h"

// IDs follow Unity's FrontierRole, independent of the order of the class buttons.
USTRUCT()
struct FRONTIER_API FFrontierCareerStats
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 ClassId = INDEX_NONE;
    UPROPERTY(SaveGame) int32 Deaths = 0;
    UPROPERTY(SaveGame) int32 Objectives = 0;
    UPROPERTY(SaveGame) int32 Bosses = 0;
    UPROPERTY(SaveGame) int32 Evacuations = 0;
    UPROPERTY(SaveGame) int32 Chests = 0;
    UPROPERTY(SaveGame) int32 Level = 1;
    UPROPERTY(SaveGame) int32 Experience = 0;

    static constexpr int32 MaxLevel = 100;
    int32 Threshold() const;
};

UCLASS()
class FRONTIER_API UFrontierCareer : public USaveGame
{
    GENERATED_BODY()
public:
    static UFrontierCareer* Read();
    const FFrontierCareerStats& ForRole(int32 RoleIndex) const;
    int32 GetCredits() const { return Credits; }
    bool IsReadOnly() const { return bReadOnly; }
    bool UsedBackup() const { return bRecovered; }

    bool RecordDeath(int32 RoleIndex);
    bool RecordObjective(int32 RoleIndex);
    bool RecordBoss(int32 RoleIndex);
    bool RecordEvacuation(int32 RoleIndex, bool bChest, int32 XP = 0, int32 CreditsEarned = 0);

private:
    friend class FFrontierCareerTest;
    static constexpr int32 CurrentVersion = 1;
    static constexpr int32 ClassCount = 5;
    UPROPERTY(SaveGame) int32 Version = CurrentVersion;
    UPROPERTY(SaveGame) int64 Revision = 0;
    UPROPERTY(SaveGame) TArray<FFrontierCareerStats> Tracks;
    UPROPERTY(SaveGame) int32 Credits = 0;
    FString SlotBase;
    bool bReadOnly = false;
    bool bRecovered = false;

    bool Valid() const;
    enum class EEvent : uint8 { Death, Objective, Boss, Evacuation };
    bool Record(int32 ClassId, EEvent Event, bool bChest = false, int32 XP = 0, int32 CreditsEarned = 0);
    static UFrontierCareer* ReadSlot(const FString& Base);
    bool Store();
};
