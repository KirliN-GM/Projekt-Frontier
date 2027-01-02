#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierMissions.h"
#include "FrontierMenuSave.generated.h"

// The active HUD still uses the original fields on UFrontierMenuSave. Only the
// other two profiles need additional storage. Auto/Pro and swapping stick roles
// are player-wide choices, independent of touch geometry.
USTRUCT()
struct FFrontierHudProfile
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 MoveSensitivity = 100;
    UPROPERTY(SaveGame) int32 AimSensitivity = 100;
    UPROPERTY(SaveGame) int32 StickOpacity = 100;
    UPROPERTY(SaveGame) int32 ButtonOpacity = 100;
    UPROPERTY(SaveGame) TArray<FVector2D> HudCenters;
    UPROPERTY(SaveGame) TArray<int32> HudSizes;
    UPROPERTY(SaveGame) float StickLX = -1.f;
    UPROPERTY(SaveGame) float StickLY = -1.f;
    UPROPERTY(SaveGame) float StickRX = -1.f;
    UPROPERTY(SaveGame) float StickRY = -1.f;
    UPROPERTY(SaveGame) float StickLSize = 1.5f;
    UPROPERTY(SaveGame) float StickRSize = 1.f;
};

// Launch preferences only. Mission progress and earned items have a separate lifecycle.
UCLASS()
class FRONTIER_API UFrontierMenuSave : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame) int32 Portrait = 4;
    UPROPERTY(SaveGame) int32 Role = 4;
    UPROPERTY(SaveGame) int32 Map = 1;
    // Saved independently of the three joystick layouts.
    static constexpr float MinTopCm=900.f;
    static constexpr float MaxTopCm=1400.f;
    static constexpr float DefaultTopCm=1200.f;
    UPROPERTY(SaveGame) float TopCameraCm = DefaultTopCm;
    UPROPERTY(SaveGame) bool bSwap = false;
    UPROPERTY(SaveGame) bool bEnglish = false;
    UPROPERTY(SaveGame) bool bMuted = false;
    // The old bAutoFire flag only coupled the look stick to the trigger. Old
    // saves have no bAutoAim property and inherit the new default.
    UPROPERTY(SaveGame) bool bAutoAim = true;
    UPROPERTY(SaveGame) int32 AimPriority = 0;
    UPROPERTY(SaveGame) int32 MoveSensitivity = 100;
    UPROPERTY(SaveGame) int32 AimSensitivity = 100;
    UPROPERTY(SaveGame) int32 StickOpacity = 100;
    UPROPERTY(SaveGame) int32 ButtonOpacity = 100;
    UPROPERTY(SaveGame) TArray<FVector2D> HudCenters;
    // Missing in older saves. Empty means the original size for every button.
    UPROPERTY(SaveGame) TArray<int32> HudSizes;
    // Older saves become A. The inactive slots follow alphabetical order.
    UPROPERTY(SaveGame) int32 ActiveHudProfile = 0;
    UPROPERTY(SaveGame) FFrontierHudProfile OtherHudProfiles[2];
    UPROPERTY(SaveGame) int32 DialogueLevel = 85;
    UPROPERTY(SaveGame) bool bCrewReplies = true;
    UPROPERTY(SaveGame) int32 PilotVoice = 0;
    UPROPERTY(SaveGame) float StickLX = -1.f;
    UPROPERTY(SaveGame) float StickLY = -1.f;
    UPROPERTY(SaveGame) float StickRX = -1.f;
    UPROPERTY(SaveGame) float StickRY = -1.f;
    UPROPERTY(SaveGame) float StickLSize = 1.5f;
    UPROPERTY(SaveGame) float StickRSize = 1.f;
    UPROPERTY(SaveGame) int32 FrameRate = 60;
    UPROPERTY(SaveGame) int32 BatteryMode = 1;
    UPROPERTY(SaveGame) bool bAdaptiveResolution = false;
    // Absent in older menu saves, default to the original overhead camera.
    UPROPERTY(SaveGame) int32 ViewMode = 0;

    // Additive fields: v1 slots without these fields retain class defaults.
    UPROPERTY(SaveGame) int32 Quality = 3;
    UPROPERTY(SaveGame) int32 EffectsLevel = 100;
    UPROPERTY(SaveGame) int32 MusicLevel = 35;
    // Older menu saves have no selected track and keep the first title.
    UPROPERTY(SaveGame) int32 MusicTrack = 0;
    UPROPERTY(SaveGame) bool bMeter = false;
    UPROPERTY(SaveGame) FString Nick;
    UPROPERTY(SaveGame) int64 CoopBlockedUntil = 0;
    UPROPERTY(SaveGame) int32 InboxRead = 0;
    UPROPERTY(SaveGame) int32 InboxDeleted = 0;
    UPROPERTY(SaveGame) int32 NoticesRead = 0;
    int32 Unread() const
    {
        const int32 Seen=InboxRead|InboxDeleted;
        return int32(!(Seen&1))+int32(!(Seen&2));
    }
    // The Unity importer only seeds an empty profile. User edits always use SaveNickname.
    bool SetFirstNick(const FString& Value);
    bool SaveNickname(const FString& Value);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    static bool IsNicknameProbe();
#endif
    static UFrontierMenuSave* Read();
    bool Write();

private:
    friend class FFrontierMenuSaveTest;
    static constexpr int32 CurrentVersion = 1;
    UPROPERTY(SaveGame) int32 Version = CurrentVersion;
    bool HasValidSettings() const;
    static UFrontierMenuSave* ReadSlot(const FString& Slot);
    // Older slots start at revision zero. An old open menu cannot undo a later rename.
    UPROPERTY(SaveGame) int64 NickRevision = 0;
    bool WriteSlot(const FString& Slot,const FString* ExpectedNick=nullptr);
    bool SaveNicknameSlot(const FString& Slot,const FString& Value);
};
