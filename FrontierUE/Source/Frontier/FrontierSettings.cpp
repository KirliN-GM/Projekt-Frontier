#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierScore.h"
#include "Components/AudioComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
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
    static constexpr float Scale[]={65.f,72.f,80.f,94.f};
    auto Levels=Scalability::GetQualityLevels();
    Levels.SetFromSingleQualityLevel(Preset);
    Levels.ResolutionQuality=Scale[Preset];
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
    auto Input=SNew(SMultiLineEditableTextBox)
        .Text(FText::FromString(bName?FString():Deck.Report)).AutoWrapText(true);
    auto Status=SNew(STextBlock).Text(Warning).AutoWrapText(true).ColorAndOpacity(FLinearColor(.3f,.93f,.87f));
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
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ SNew(STextBlock).Text(Caption).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),16)) ]
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ Status ]
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ SNew(SBox).WidthOverride(520).HeightOverride(bName?52:112)[Input] ]
                +SVerticalBox::Slot().AutoHeight().Padding(4)
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4)[ SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,12))
                        .Text(L(TEXT("Anuluj"),TEXT("Cancel"))).OnClicked_Lambda(Cancel) ]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4)[ SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(8,12))
                        .Text(bName?L(TEXT("Zapisz nick"),TEXT("Save nickname")):L(TEXT("Gotowe"),TEXT("Done"))).OnClicked_Lambda(Confirm) ]
                ]
            ]
        ];
    GetWorld()->GetGameViewport()->AddViewportWidgetContent(TextOverlay.ToSharedRef(),100);
    FSlateApplication::Get().SetKeyboardFocus(Input,EFocusCause::SetDirectly);
}
