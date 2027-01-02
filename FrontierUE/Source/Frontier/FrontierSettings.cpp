#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "Components/ChildActorComponent.h"
#include "FrontierMenuSave.h"
#include "FrontierCallsign.h"
#include "FrontierPlaylist.h"
#include "Engine/GameInstance.h"
#include "FrontierMobile.h"
#include "FrontierGlyphs.h"
#include "Fonts/SlateFontInfo.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Scalability.h"
#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SBoxPanel.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "LegacyScreenPercentageDriver.h"
#include "Misc/AutomationTest.h"
#endif

void AFrontierPilot::PaceDeck(bool Active)
{
    if ((!Deck.bOpen && !bDeckLimited) || !GEngine || !Preferences || GIsEditor ||
        FApp::IsBenchmarking() || bCheckRun) return;
    const int32 Mode=Preferences->BatteryMode;
    const int32 AwakeFPS=FrontierMobile::ActiveFPS(Preferences->FrameRate,Mode);
    const int32 RestFPS=FrontierMobile::MenuFPS(Preferences->FrameRate,Mode);
    if (!bDeckLimited && RestFPS>=AwakeFPS) return;
    const double Now=FPlatformTime::Seconds();
    const bool Defending=Deck.Page==FrontierDeck::EPage::Base && Deck.BaseTab==2 && !Deck.Raid.Done();
    const bool FullMenu=Deck.bOpen && !Deck.bTravel && !Range.Active() && !Shared->Shuttle && !Defending;
    if (Active || !FullMenu) DeckActiveUntil=Now+FrontierMobile::DeckGraceSeconds;
    // Slate covers keyboard, touch and controllers. A held drag also counts as
    // interaction when the finger has stopped moving for several seconds.
    double Idle=FrontierMobile::DeckGraceSeconds;
    if (FSlateApplication::IsInitialized())
    {
        const auto& App=FSlateApplication::Get();
        Idle=App.GetCurrentTime()-App.GetLastUserInteractionTime();
    }
    const bool Limit=FrontierMobile::LimitDeck(AwakeFPS,FullMenu,Active,Now,DeckActiveUntil,Idle,RestFPS);
    if (Limit==bDeckLimited) return;
    // t.MaxFPS=0 is unlimited. Respect an external lower cap even when
    // another system introduces it while the menu is already idle.
    const float Previous=GEngine->GetMaxFPS();
    if (Limit && Previous>0.f && Previous<=RestFPS) return;
    bDeckLimited=Limit;
    if (!Limit && Previous>0.f && Previous<RestFPS) return;
    GEngine->SetMaxFPS(Limit?RestFPS:AwakeFPS);
#if WITH_DEV_AUTOMATION_TESTS
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_MOBILE_IDLE idle=%d fps=%.0f selected=%d mode=%d"),
        Limit,GEngine->GetMaxFPS(),Preferences->FrameRate,Mode);
#endif
}

void AFrontierHUD::TrimMobileDeck(const AFrontierPilot& Pilot)
{
    if (!FrontierMobile::Enabled() || Pilot.Deck.bOpen) return;
    static const FName Controls(TEXT("TouchControls")),Faces(TEXT("FrontierFaces"));
    // The squad HUD uses the existing profile atlas every frame. Keep that
    // single texture alive during the sortie and release it on return to solo.
    const bool KeepFaces=Pilot.CoopSize()>0;
    const int32 Needed=int32(DeckArt.Contains(Controls))+int32(KeepFaces && DeckArt.Contains(Faces));
    if (GuideRow==INDEX_NONE && !GuideAtlas && !RosterMaterial &&
        DeckArt.Num()==Needed) return;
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
        if (It.Key()==Controls || (KeepFaces && It.Key()==Faces)) continue;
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
    // SetDeckOpen and the range both go through here, including when leaving
    // for a flight before HandleDeck can process another input frame. Wake a
    // desktop Saver session too, without changing its world visibility.
    PaceDeck(true);
    if (!FrontierMobile::Enabled()) return;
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

void AFrontierPilot::SetSceneScale(int32 Percent)
{
    // Same priority as Scalability.cpp. Never override a device profile or console lock.
    static auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
    if(CVar && CVar->GetInt()!=Percent && (CVar->GetFlags() & ECVF_SetByMask)<=ECVF_SetByScalability)
        CVar->Set(float(Percent),ECVF_SetByScalability);
}

void AFrontierPilot::TrackFrameTime(double Seconds,int32 Target)
{
    if(SceneScale.Ceiling>0 && SceneScale.Sample(Seconds,Target))
        SetSceneScale(SceneScale.Current);
}

void AFrontierPilot::ApplyGraphics()
{
    if (!Preferences) return;
    const bool Render=FApp::CanEverRender();
    const bool Pace=GEngine && !GIsEditor && !FApp::IsBenchmarking() && !bCheckRun;
    if (!Render && !Pace) return;
    if (!bGraphicsApplied)
    {
        const Scalability::FQualityLevels Old=Scalability::GetQualityLevels();
        const float OldFPS=Pace?GEngine->GetMaxFPS():0.f;
        RestoreGraphics=[Old,Render,OldFPS,Pace]()
        {
            if (Render) Scalability::SetQualityLevels(Old);
            if (Pace && GEngine) GEngine->SetMaxFPS(OldFPS);
        };
        bGraphicsApplied=true;
    }
    const int32 Mode=Preferences->BatteryMode;
    const int32 AwakeFPS=FrontierMobile::ActiveFPS(Preferences->FrameRate,Mode);
    if (Pace)
    {
        // A settings change is an interaction. Cancel the previous idle cap
        // immediately, even when the new active cap is numerically identical.
        bDeckLimited=false;
        DeckActiveUntil=FPlatformTime::Seconds()+FrontierMobile::DeckGraceSeconds;
        GEngine->SetMaxFPS(AwakeFPS);
    }
    if (!Render) return;
    const int32 Preset=FMath::Clamp(Preferences->Quality,0,3);
    auto Levels=Scalability::GetQualityLevels();
    Levels.SetFromSingleQualityLevel(Preset);
    SceneScale.Reset(FrontierMobile::RenderPercent(Preset,Mode));
    Levels.ResolutionQuality=SceneScale.Ceiling;
    if (FrontierMobile::Enabled() && Preset<2)
    {
        // Keep the HUD at native canvas size. Budget the 3D pass independently.
        Levels.ShadowQuality=0;
        Levels.GlobalIlluminationQuality=0;
        Levels.ReflectionQuality=0;
        Levels.PostProcessQuality=0;
        Levels.AntiAliasingQuality=0;
        Levels.EffectsQuality=FMath::Min(Preset,1);
        Levels.ShadingQuality=Preset;
        Levels.FoliageQuality=FMath::Min(Preset,1);
        Levels.TextureQuality=FMath::Min(Preset,2);
    }
    const bool HadFullRig=FrontierMobile::ArtDetail();
    Scalability::SetQualityLevels(Levels);
    // Refresh only an existing live suit. Initial setup, preview captures and
    // level transitions bind their own rig after selecting the role.
    if(HadFullRig!=FrontierMobile::ArtDetail() && Suit && SuitRig.Model.IsValid()
        && SuitRig.Model.Get()==Suit->GetChildActor() && Career && PilotGear
        && Campaign.Classes.IsValidIndex(RoleIndex) && SuitRig.ClassId==RoleIndex)
        SuitRig.Build(*this);
    // A previous adaptive step may have left sg.ResolutionQuality at the preset.
    if(FrontierMobile::Enabled() && !GIsEditor) SetSceneScale(SceneScale.Ceiling);
#if WITH_DEV_AUTOMATION_TESTS
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_BATTERY mode=%d mobile=%d selected=%d active=%d idle=%d scale=%.0f engineCap=%.0f screenPercentage=%.0f"),
        Mode,FrontierMobile::Enabled(),Preferences->FrameRate,AwakeFPS,
        FrontierMobile::MenuFPS(Preferences->FrameRate,Mode),Levels.ResolutionQuality,
        GEngine?GEngine->GetMaxFPS():0.f,100.f*FLegacyScreenPercentageDriver::GetCVarResolutionFraction());
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierScaleTest,"Frontier.Data.RenderBudget",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FFrontierScaleTest::RunTest(const FString&)
{
    using namespace FrontierMobile;
    for (const int32 Limit:{30,60}) for (int32 Preset=0;Preset<4;++Preset)
    for (int32 Mode=0;Mode<=2;++Mode)
    {
        FRenderBudget Budget;
        const int32 Cap=ActiveFPS(Limit,Mode), Max=RenderPercent(Preset,Mode,true);
        Budget.Reset(Max);
        for(int32 N=0;N<8*Cap;++N) Budget.Sample(N==2*Cap?.14:1./Cap,Cap);
        TestEqual(TEXT("One hitch does not blur the game"),Budget.Current,Max);
        for(int32 N=0;N<12*Cap;++N) Budget.Sample(1.48/Cap,Cap);
        TestEqual(TEXT("Sustained pressure respects floor"),Budget.Current,ScaleFloor(Max));
        for(int32 N=0;N<2*Cap;++N) Budget.Sample(1./Cap,Cap);
        TestEqual(TEXT("Wait for stable recovery"),Budget.Current,ScaleFloor(Max));
        Budget.Sample(4.,Cap);
        for(int32 N=0;N<52*Cap;++N) Budget.Sample(1./Cap,Cap);
        TestEqual(TEXT("Restores selected preset"),Budget.Current,Max);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierBatteryModeTest, "Frontier.Data.BatteryMode",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierBatteryModeTest::RunTest(const FString&)
{
    using namespace FrontierMobile;
    for (const bool Mobile : {false,true})
    {
        for (const int32 Selected : {30,60})
        {
            TestEqual(TEXT("Off keeps active preference"),ActiveFPS(Selected,BatteryOff),Selected);
            TestEqual(TEXT("Off never throttles"),MenuFPS(Selected,BatteryOff,Mobile),Selected);
            TestEqual(TEXT("Auto keeps active preference"),ActiveFPS(Selected,BatteryAuto),Selected);
            TestEqual(TEXT("Auto applies only on mobile"),MenuFPS(Selected,BatteryAuto,Mobile),Mobile?30:Selected);
            const int32 Awake=ActiveFPS(Selected,BatterySaver);
            const int32 Rest=MenuFPS(Selected,BatterySaver,Mobile);
            TestEqual(TEXT("Saver active"),Awake,30);
            TestEqual(TEXT("Saver idle"),Rest,20);
            TestFalse(TEXT("No idle cap during live play or travel"),LimitDeck(Awake,false,false,8.,4.,8.,Rest));
            TestFalse(TEXT("Saver respects menu grace"),LimitDeck(Awake,true,false,3.99,4.,8.,Rest));
            TestTrue(TEXT("Saver limits even a 30 FPS selection"),LimitDeck(Awake,true,false,4.,4.,4.,Rest));
            TestFalse(TEXT("Held input wakes Saver"),LimitDeck(Awake,true,true,8.,4.,8.,Rest));
            TestFalse(TEXT("Recent input wakes Saver"),LimitDeck(Awake,true,false,8.,4.,.1,Rest));
            TestFalse(TEXT("Turning off removes idle cap"),
                LimitDeck(Selected,true,false,8.,4.,8.,MenuFPS(Selected,BatteryOff,Mobile)));
        }
        int32 Last=0;
        for (int32 Quality=0;Quality<4;++Quality)
        {
            const int32 Normal=RenderPercent(Quality,BatteryOff,Mobile);
            const int32 Saver=RenderPercent(Quality,BatterySaver,Mobile);
            TestTrue(TEXT("Saver lowers 3D load but preserves the quality steps"),Saver<Normal && Saver>Last);
            TestEqual(TEXT("Leaving Saver restores full preset"),RenderPercent(Quality,BatteryAuto,Mobile),Normal);
            Last=Saver;
        }
    }
    TestEqual(TEXT("Native scene on mobile"),RenderPercent(3,BatteryAuto,true),100);
    TestEqual(TEXT("Native scene on desktop"),RenderPercent(3,BatteryAuto,false),100);
    TestEqual(TEXT("Mobile high"),RenderPercent(2,BatteryAuto,true),94);
    TestEqual(TEXT("Mobile high Saver"),RenderPercent(2,BatterySaver,true),64);
    TestEqual(TEXT("Desktop high"),RenderPercent(2,BatteryAuto,false),96);
    TestEqual(TEXT("Desktop high Saver"),RenderPercent(2,BatterySaver,false),74);
    TestEqual(TEXT("Runtime or QA scale"),RenderPercent(2,BatterySaver),Enabled()?64:74);
    TestEqual(TEXT("Runtime or QA menu rate"),MenuFPS(60,BatteryAuto),Enabled()?30:60);
    return true;
}
#endif

void AFrontierPilot::ChangeMusic(int32 Direction)
{
    if (Direction==-1 || Direction==1) MixMusic(Direction);
}

void AFrontierPilot::MixMusic(int32 Step)
{
    if (!Preferences || !HasMissionView() || bCheckRun || IsCrewProxy()) return;
    int32 Selected=FrontierPlaylist::Step(Preferences->MusicTrack,Step);
    if (FApp::CanEverRenderAudio() && GEngine && GEngine->UseSound() && GetGameInstance())
    {
        if (!MusicPlayer) MusicPlayer=GetGameInstance()->GetSubsystem<UFrontierPlaylist>();
        if (MusicPlayer) Selected=MusicPlayer->Pump(Selected,Preferences->MusicLevel,Step);
    }
    if (Selected!=Preferences->MusicTrack)
    {
        Preferences->MusicTrack=Selected;
        SaveChoices();
    }
}

void AFrontierPilot::EndPlay(const EEndPlayReason::Type Reason)
{
    // Removes this pilot's weak background callbacks. A successful prior
    // flush already cleared the dirty flag and won't save a second time.
    BindSpeechLifecycle(false);
    if (Reason!=EEndPlayReason::Quit && IsInGameThread() && !IsEngineExitRequested() && !IsGarbageCollecting() &&
        ::IsValid(Shared.Get()) && ::IsValid(Career.Get()) && !Career->IsTransientCareer() && CanRecordCareer())
        bCareerWriteError|=!Career->FlushLog();
    Link.Reset();
    SetMenuBackdropHidden(false);
    CloseAccountEditor();
    MusicPlayer=nullptr; // The owning game instance keeps playback across level travel.
    RadioVoice.Reset();
    if (RestoreGraphics) RestoreGraphics();
    SuitRig.ClosePreview();
    Lobby.Close();
    if (Shared && Shared->Director.Get()==this) CrewWithdraw();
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
void AFrontierPilot::EnterCrewName() { EditAccount(false); }

void AFrontierPilot::EditAccount(bool bName)
{
    if (TextOverlay.IsValid() || !GetWorld()->GetGameViewport() || !FSlateApplication::IsInitialized()) return;
    if (!Preferences) return;
    const bool EN=Preferences->bEnglish;
    auto L=[EN](const TCHAR* PL,const TCHAR* English){return FText::FromString(EN?English:PL);};
    const bool bInvite=Deck.Page==FrontierDeck::EPage::Coop;
    const auto Caption=bInvite?L(TEXT("Zaproś po nicku"),TEXT("Invite by nickname")):
        bName?L(TEXT("Nick pilota  /  3–20 znaków"),TEXT("Pilot nickname  /  3–20 characters")):
        L(TEXT("Opisz problem  /  10–1000 znaków"),TEXT("Describe the issue  /  10–1000 characters"));
    const auto Warning=bInvite?L(TEXT("Wielkość liter nie ma znaczenia."),TEXT("Names are case insensitive.")):
        bName?L(TEXT("Litery i cyfry w dowolnej kolejności. Bez spacji."),TEXT("Letters and digits in any order. No spaces.")):
        L(TEXT("Nie podawaj haseł ani danych osobowych."),TEXT("Do not enter passwords or personal details."));
    const auto Invalid=bInvite?L(TEXT("Sprawdź nick i dostępność gracza."),TEXT("Check the name and player availability.")):
        bName?L(TEXT("Wpisz 3–20 liter lub cyfr, bez spacji i znaków specjalnych."),TEXT("Use 3–20 letters or digits without spaces or punctuation.")):
        L(TEXT("Wpisz od 10 do 1000 znaków."),TEXT("Enter 10 to 1000 characters."));
    const auto BodyFont=FrontierDeck::CaptionStyle(12.f,false);
    TSharedPtr<SEditableTextBox> NameInput;
    TSharedPtr<SMultiLineEditableTextBox> ReportInput;
    TSharedPtr<SWidget> Input;
    if (bName || bInvite)
    {
        Input=SAssignNew(NameInput,SEditableTextBox).Font(BodyFont)
            .Text(bName ? FText::FromString(Preferences->Nick) : FText::GetEmpty())
            .SelectAllTextWhenFocused(bName)
            .VirtualKeyboardTrigger(EVirtualKeyboardTrigger::OnAllFocusEvents)
            .VirtualKeyboardType(Keyboard_AlphaNumeric).VirtualKeyboardOptions(FVirtualKeyboardOptions())
            .HintText(FText::FromString(TEXT("7Nova42")));
    }
    else Input=SAssignNew(ReportInput,SMultiLineEditableTextBox).Font(BodyFont)
        .Text(FText::FromString(Deck.Report)).AutoWrapText(true);
    auto Status=SNew(STextBlock).Font(BodyFont).Text(Warning).AutoWrapText(true).ColorAndOpacity(FLinearColor(.3f,.93f,.87f));
    TWeakObjectPtr<AFrontierPilot> OwnerPilot(this);
    auto Confirm=[OwnerPilot,NameInput,ReportInput,Status,bName,Invalid,bInvite,EN]()
    {
        if (auto* Pawn=OwnerPilot.Get())
        {
            if (!Pawn->TextOverlay || !Pawn->Preferences) return FReply::Handled();
            const FString Value=NameInput ? NameInput->GetText().ToString() : ReportInput->GetText().ToString().TrimStartAndEnd();
            if (bInvite)
            {
                if (!Pawn->InviteByName(Value)) { Status->SetText(Invalid); return FReply::Handled(); }
                Pawn->Lobby.Notice=EN?TEXT("AI pilot joined your squad."):TEXT("Pilot SI dołączył do drużyny.");
            }
            else if (bName)
            {
                if (!FrontierCallsign::Valid(Value)) { Status->SetText(Invalid); return FReply::Handled(); }
                Pawn->Deck.bSaveError=!Pawn->Preferences->SaveNickname(Value);
                if (Pawn->Deck.bSaveError)
                {
                    Status->SetText(FText::FromString(EN?TEXT("Save failed. Try again."):TEXT("Zapis się nie udał. Spróbuj ponownie.")));
                    return FReply::Handled();
                }
                if (Pawn->NetworkDesk)
                    Pawn->NetworkDesk->Open(Value,Pawn->RoleIndex,Pawn->Preferences->CoopBlockedUntil);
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
                +SVerticalBox::Slot().AutoHeight().Padding(5)[ SNew(SBox).WidthOverride(520).HeightOverride((bName || bInvite)?52:112)[Input.ToSharedRef()] ]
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

UTexture2D* AFrontierHUD::ClassArt(int32 OperatorIndex)
{
    static const TCHAR* const Portraits[]={TEXT("Pathfinder"),TEXT("Vanguard"),TEXT("Lifeline"),TEXT("Relay"),TEXT("Bulwark"),TEXT("Breacher")};
    if(OperatorIndex<0 || OperatorIndex>=int32(UE_ARRAY_COUNT(Portraits))) return nullptr;
    // Keep at most one 1024 x 1536 decode resident, independent of how many
    // profiles have been inspected. Ordinary navigation only uses the 3D rig.
    if (PortraitOwner!=OperatorIndex)
    {
        ClassPortrait=nullptr;
        PortraitOwner=OperatorIndex;
        TArray<uint8> Encoded;
        const FString File=FPaths::ProjectContentDir()/TEXT("FrontierData")/(FString(Portraits[OperatorIndex])+TEXT(".png"));
        if(FFileHelper::LoadFileToArray(Encoded,*File) && Encoded.Num()<10*1024*1024)
            ClassPortrait=FImageUtils::ImportBufferAsTexture2D(Encoded);
        if (!ClassPortrait) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_ART missing %s"),Portraits[OperatorIndex]); }
        else
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ART %s portrait=%dx%d"),Portraits[OperatorIndex],ClassPortrait->GetSizeX(),ClassPortrait->GetSizeY());
            if(OperatorIndex==5) UE_LOG(LogTemp,Display,TEXT("FRONTIER_BREACHER portrait=%dx%d"),ClassPortrait->GetSizeX(),ClassPortrait->GetSizeY());
        }
    }
    return ClassPortrait.Get();
}
