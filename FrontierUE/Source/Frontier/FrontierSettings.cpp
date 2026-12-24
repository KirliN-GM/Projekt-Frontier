#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierScore.h"
#include "FrontierMobile.h"
#include "FrontierGlyphs.h"
#include "Fonts/SlateFontInfo.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Scalability.h"
#include "Sound/SoundWaveProcedural.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"

void AFrontierPilot::PaceDeck(bool Active)
{
    if (!FrontierMobile::Enabled() || !GEngine || !Preferences || GIsEditor ||
        FApp::IsBenchmarking() || bCheckRun) return;
    if (!Deck.bOpen && !Active && !bDeckLimited) return;
    const double Now=FPlatformTime::Seconds();
    const bool Defending=Deck.Page==FrontierDeck::EPage::Base && Deck.BaseTab==2 && !Deck.Raid.Done();
    const bool FullMenu=Deck.bOpen && !Deck.bTravel && !Range.Active() && !Shuttle && !Defending;
    if (Active || !FullMenu) DeckActiveUntil=Now+FrontierMobile::DeckGraceSeconds;
    // Slate covers keyboard, touch and controllers. A held drag also counts as
    // interaction when the finger has stopped moving for several seconds.
    double Idle=FrontierMobile::DeckGraceSeconds;
    if (FSlateApplication::IsInitialized())
    {
        const auto& App=FSlateApplication::Get();
        Idle=App.GetCurrentTime()-App.GetLastUserInteractionTime();
    }
    const bool Limit=FrontierMobile::LimitDeck(Preferences->FrameRate,FullMenu,Active,Now,DeckActiveUntil,Idle);
    if (Limit==bDeckLimited) return;
    // Do not increase an existing lower cap imposed by the platform.
    if (Limit && GEngine->GetMaxFPS()<=FrontierMobile::IdleFPS) return;
    bDeckLimited=Limit;
    GEngine->SetMaxFPS(Limit?FrontierMobile::IdleFPS:Preferences->FrameRate);
#if WITH_DEV_AUTOMATION_TESTS
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_MOBILE_IDLE idle=%d fps=%.0f selected=%d"),Limit,GEngine->GetMaxFPS(),Preferences->FrameRate);
#endif
}

void AFrontierHUD::TrimMobileDeck(const AFrontierPilot& Pilot)
{
    if (!FrontierMobile::Enabled() || Pilot.Deck.bOpen) return;
    static const FName Controls(TEXT("TouchControls"));
    if (GuideRow==INDEX_NONE && !GuideAtlas && !RosterMaterial &&
        (DeckArt.IsEmpty() || (DeckArt.Num()==1 && DeckArt.Contains(Controls)))) return;
    // Drop strong references only. The engine can reclaim unused textures
    // during normal GC without a forced collection on departure or resume.
#if WITH_DEV_AUTOMATION_TESTS
    int64 Bytes=GuideAtlas?GuideAtlas->CalcTextureMemorySizeEnum(TMC_ResidentMips):0;
    int32 Count=GuideAtlas?1:0;
#endif
    GuideAtlas=nullptr;
    GuideRow=INDEX_NONE;
    RosterMaterial=nullptr;
    for (auto It=DeckArt.CreateIterator();It;++It)
    {
        if (It.Key()==Controls) continue;
#if WITH_DEV_AUTOMATION_TESTS
        if (auto* Texture=It.Value().Get())
        {
            Bytes+=Texture->CalcTextureMemorySizeEnum(TMC_ResidentMips);
            ++Count;
        }
#endif
        It.RemoveCurrent();
    }
#if WITH_DEV_AUTOMATION_TESTS
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_MOBILE_TRIM textureRefs=%d residentMipBytes=%lld controlsKept=%d"),Count,Bytes,DeckArt.Contains(Controls));
#endif
}

void AFrontierPilot::SetMenuBackdropHidden(bool bHide)
{
    if (!FrontierMobile::Enabled()) return;
    // SetDeckOpen and the range both go through here, including when leaving
    // for a flight before HandleDeck can process another input frame.
    PaceDeck(true);
    auto* Viewport=GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (auto* Previous=HiddenBackdrop.Get())
    {
        if (bHide && Previous==Viewport) return;
        Previous->bDisableWorldRendering=false;
        HiddenBackdrop.Reset();
    }
    // The full-screen deck covers the entire 3D view. Its HUD and isolated studio
    // captures remain active. Only restore a flag that we changed ourselves.
    if (bHide && Viewport && !Viewport->bDisableWorldRendering)
    {
        Viewport->bDisableWorldRendering=true;
        HiddenBackdrop=Viewport;
    }
}

void AFrontierPilot::ApplyGraphics()
{
    if (!FApp::CanEverRender() || !Preferences) return;
    if (!bGraphicsApplied)
    {
        const Scalability::FQualityLevels Old=Scalability::GetQualityLevels();
        RestoreGraphics=[Old](){ Scalability::SetQualityLevels(Old); };
        bGraphicsApplied=true;
    }
    const int32 Preset=FMath::Clamp(Preferences->Quality,0,3);
    auto Levels=Scalability::GetQualityLevels();
    Levels.SetFromSingleQualityLevel(Preset);
    Levels.ResolutionQuality=FrontierMobile::RenderPercent(Preset);
    if (FrontierMobile::Enabled())
    {
        // Keep the HUD at native canvas size. Budget the 3D pass independently.
        Levels.ShadowQuality=Preset==3 ? 1 : 0;
        Levels.GlobalIlluminationQuality=0;
        Levels.ReflectionQuality=0;
        Levels.PostProcessQuality=Preset>=2 ? 1 : 0;
        Levels.AntiAliasingQuality=Preset>=2 ? 1 : 0;
        Levels.EffectsQuality=FMath::Min(Preset,1);
        Levels.ShadingQuality=Preset==3 ? 2 : FMath::Min(Preset,1);
        Levels.FoliageQuality=FMath::Min(Preset,1);
        Levels.TextureQuality=FMath::Min(Preset,2);
    }
    Scalability::SetQualityLevels(Levels);
}

void AFrontierPilot::MixMusic()
{
    if (!Preferences || !FApp::CanEverRenderAudio() || bCheckRun) return;
    if (Preferences->MusicLevel==0)
    {
        if (MusicPlayer && MusicPlayer->IsPlaying()) MusicPlayer->Stop();
        return;
    }
    const float Gain=.005f*Preferences->MusicLevel;
    if (!MusicLoop)
    {
        MusicLoop=NewObject<USoundWaveProcedural>(this);
        MusicLoop->SetSampleRate(FrontierScore::Rate);
        MusicLoop->NumChannels=1;
        MusicLoop->Duration=INDEFINITELY_LOOPING_DURATION;
        MusicLoop->bLooping=false;
        MusicPlayer=UGameplayStatics::CreateSound2D(this,MusicLoop,Gain,1.f,0.f,nullptr,false,false);
    }
    if (!MusicPlayer) return;
    if (MusicLoop->GetAvailableAudioByteCount()<FrontierScore::Rate/2)
    {
        int16 Samples[2048];
        for (int32 Block=0;Block<6 && MusicLoop->GetAvailableAudioByteCount()<FrontierScore::Rate;++Block)
        {
            for (int16& Sample:Samples)
            {
                Sample=FrontierScore::Sample(MusicCursor);
                MusicCursor=(MusicCursor+1)%FrontierScore::Length;
            }
            MusicLoop->QueueAudio(reinterpret_cast<const uint8*>(Samples),sizeof(Samples));
        }
    }
    if (!FMath::IsNearlyEqual(MusicPlayer->VolumeMultiplier,Gain)) MusicPlayer->SetVolumeMultiplier(Gain);
    if (!MusicPlayer->IsPlaying()) MusicPlayer->FadeIn(.32f);
}

void AFrontierPilot::EndPlay(const EEndPlayReason::Type Reason)
{
    SetMenuBackdropHidden(false);
    CloseAccountEditor();
    if (MusicPlayer) MusicPlayer->Stop();
    RadioVoice.Reset();
    if (RestoreGraphics) RestoreGraphics();
    SuitRig.ClosePreview();
    Super::EndPlay(Reason);
}

void AFrontierPilot::CloseAccountEditor()
{
    if (!TextOverlay.IsValid()) return;
    if (auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(TextOverlay.ToSharedRef());
    TextOverlay.Reset();
    if (FSlateApplication::IsInitialized()) FSlateApplication::Get().SetAllUserFocusToGameViewport();
    Deck.bSuppressFire=true;
}

// The Slate text editor provides IME, clipboard, Polish characters and the native mobile keyboard.
// Never put typed text into UE_LOG. Support stays in memory until a server exists.
void AFrontierPilot::EditAccount(bool bName)
{
    if (TextOverlay.IsValid() || !GetWorld()->GetGameViewport() || !FSlateApplication::IsInitialized()) return;
    if (bName && !Preferences->Nick.IsEmpty()) return;
    const bool EN=Preferences->bEnglish;
    auto L=[EN](const TCHAR* PL,const TCHAR* English){return FText::FromString(EN?English:PL);};
    const auto Caption=bName?L(TEXT("Nick pilota  /  3–20 znaków"),TEXT("Pilot nickname  /  3–20 characters")):
        L(TEXT("Opisz problem  /  10–1000 znaków"),TEXT("Describe the issue  /  10–1000 characters"));
    const auto Warning=bName?L(TEXT("Nick możesz zapisać tylko raz na tym urządzeniu."),TEXT("You can set your nickname only once on this device.")):
        L(TEXT("Nie podawaj haseł ani danych osobowych."),TEXT("Do not enter passwords or personal details."));
    const auto Invalid=bName?L(TEXT("Wpisz od 3 do 20 znaków w jednym wierszu."),TEXT("Enter 3 to 20 characters on one line.")):
        L(TEXT("Wpisz od 10 do 1000 znaków."),TEXT("Enter 10 to 1000 characters."));
    const auto BodyFont=FrontierDeck::CaptionStyle(12.f,false);
    auto Input=SNew(SMultiLineEditableTextBox).Font(BodyFont)
        .Text(FText::FromString(bName?FString():Deck.Report)).AutoWrapText(true);
    auto Status=SNew(STextBlock).Font(BodyFont).Text(Warning).AutoWrapText(true).ColorAndOpacity(FLinearColor(.3f,.93f,.87f));
    TWeakObjectPtr<AFrontierPilot> OwnerPilot(this);
    auto Confirm=[OwnerPilot,Input,Status,bName,Invalid]()
    {
        if (auto* Pawn=OwnerPilot.Get())
        {
            const FString Value=Input->GetText().ToString().TrimStartAndEnd();
            if (bName)
            {
                if (!Pawn->Preferences->SetFirstNick(Value)) { Status->SetText(Invalid); return FReply::Handled(); }
                Pawn->SaveChoices();
                if (Pawn->Deck.bSaveError) Pawn->Preferences->Nick.Reset();
            }
            else
            {
                if (Value.Len()<10 || Value.Len()>1000) {Status->SetText(Invalid); return FReply::Handled();}
                Pawn->Deck.Report=Value;
                Pawn->Deck.Feedback=0;
            }
            Pawn->CloseAccountEditor();
        }
        return FReply::Handled();
    };
    auto Cancel=[OwnerPilot]()
    {
        if (auto* Pawn=OwnerPilot.Get()) Pawn->CloseAccountEditor();
        return FReply::Handled();
    };
    TextOverlay=SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
        .BorderBackgroundColor(FLinearColor(.001f,.005f,.011f,.92f))
        .HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(12)
        [
            SNew(SBox).MaxDesiredWidth(560)
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ SNew(STextBlock).Text(Caption).Font(FrontierDeck::CaptionStyle(16.f)) ]
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ Status ]
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ SNew(SBox).WidthOverride(520).HeightOverride(bName?52:112)[Input] ]
                +SVerticalBox::Slot().AutoHeight().Padding(4)
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4)[ SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,12))
                        .OnClicked_Lambda(Cancel)[ SNew(STextBlock).Font(BodyFont).Text(L(TEXT("Anuluj"),TEXT("Cancel"))) ] ]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4)[ SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,12))
                        .OnClicked_Lambda(Confirm)[ SNew(STextBlock).Font(BodyFont).Text(bName?L(TEXT("Zapisz nick"),TEXT("Save nickname")):L(TEXT("Gotowe"),TEXT("Done"))) ] ]
                ]
            ]
        ];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(TextOverlay.ToSharedRef(),100);
    FSlateApplication::Get().SetKeyboardFocus(Input,EFocusCause::SetDirectly);
}
