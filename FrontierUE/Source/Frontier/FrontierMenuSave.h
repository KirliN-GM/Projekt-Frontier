#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierMenuSave.generated.h"

// Launch preferences only. Mission progress and earned items have a separate lifecycle.
UCLASS()
class FRONTIER_API UFrontierMenuSave : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame) int32 Portrait = 4;
    UPROPERTY(SaveGame) int32 Role = 4;
    UPROPERTY(SaveGame) int32 Map = 16;
    UPROPERTY(SaveGame) bool bSwap = false;
    UPROPERTY(SaveGame) bool bEnglish = false;
    UPROPERTY(SaveGame) bool bMuted = false;
    UPROPERTY(SaveGame) int32 FrameRate = 60;
    // Absent in older menu saves, default to the original overhead camera.
    UPROPERTY(SaveGame) int32 ViewMode = 0;

    static UFrontierMenuSave* Read();
    bool Write();

private:
    friend class FFrontierMenuSaveTest;
    static constexpr int32 CurrentVersion = 1;
    UPROPERTY(SaveGame) int32 Version = CurrentVersion;
    bool HasValidSettings() const;
    static UFrontierMenuSave* ReadSlot(const FString& Slot);
    bool WriteSlot(const FString& Slot);
};
