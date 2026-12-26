#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "FrontierReports.generated.h"

struct FFrontierGunAudio;

// One stereo UE source for the squad. The audio thread owns its playback
// cursors. It never dereferences a pawn, inventory or other world object.
UCLASS(Transient)
class UFrontierReports final : public USynthComponent
{
    GENERATED_BODY()
public:
    void Bind(const TSharedPtr<FFrontierGunAudio>& In);
protected:
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;
private:
    TSharedPtr<FFrontierGunAudio> Source;
};
