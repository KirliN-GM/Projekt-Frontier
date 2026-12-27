#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FrontierPlaylist.generated.h"

namespace FrontierPlaylist
{
    inline constexpr int32 Count=10;
    constexpr bool Valid(int32 Index) { return Index>=0 && Index<Count; }
    constexpr int32 Step(int32 Index,int32 Direction)
    {
        return ((Valid(Index)?Index:0)+Count+(Direction%Count))%Count;
    }
    const TCHAR* Title(int32 Index);
}

// Keep the stereo stream and playback position through OpenLevel. The subsystem
// retains no pointers to a pilot, map, menu or save. Only the local pilot pumps it.
UCLASS()
class FRONTIER_API UFrontierPlaylist final : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    int32 Pump(int32 Choice,int32 Level,int32 Direction);
    virtual void Deinitialize() override;

private:
    void Release(bool Fade);
    UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Player;
    UPROPERTY(Transient) TObjectPtr<class USoundWaveProcedural> Wave;
    TSharedPtr<struct FFrontierTrack> Track;
    int32 Playing=INDEX_NONE;
    uint32 InvalidMask=0;
    double RetryAfter=0.;
};
