#include "FrontierDeck.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierUnity.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "FrontierMenuSave.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using FDeckAction = FrontierDeck::EAction;
using FDeckPage = FrontierDeck::EPage;

void AFrontierPilot::SetupDeck()
{
    if (bCheckRun) return;
    if (GEngine && !GIsEditor && !FApp::IsBenchmarking()) GEngine->SetMaxFPS(Preferences->FrameRate);
    Deck.Role = RoleIndex;
    Deck.Destination = Preferences->Map;
    if (GetWorld()->URL.HasOption(TEXT("Launch")))
    {
        Deck.Destination = bShip ? 1 : 16;
        Deck.bSuppressFire = true;
        SetDeckOpen(false);
        PlayCue(TEXT("Arrival"));
        return;
    }
    SetDeckOpen(true);
}

void AFrontierPilot::SaveChoices()
{
    if (bCheckRun) return;
    Preferences->bSwap = bSwap;
    Deck.bSaveError = !Preferences->Write();
    if (Deck.bSaveError) UE_LOG(LogTemp,Warning,TEXT("FRONTIER_MENU preferences unavailable, leaving existing save intact"));
}

void AFrontierPilot::OpenPause(bool bOptions)
{
    Deck.bPaused=true;
    Deck.Role=RoleIndex;
    Deck.Destination=bShip?1:16;
    SetDeckOpen(true);
    if (bOptions) Deck.Go(FDeckPage::Options);
}

void AFrontierPilot::SetDeckOpen(bool bOpen)
{
    Pads.Clear();
    Deck.bOpen = bOpen;
    if (!bOpen) Deck.bPaused = false;
    Deck.Go(FDeckPage::Home);
    Deck.bSuppressFire = true;
    Deck.bKeyboard = false;
    GetCharacterMovement()->SetComponentTickEnabled(!bOpen);
    // BeginPlay can precede possession. The local player controller already exists in this case.
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC) PC = UGameplayStatics::GetPlayerController(this,0);
    if (PC)
    {
#if PLATFORM_ANDROID || PLATFORM_IOS
        PC->bShowMouseCursor=bOpen;
        if (!bOpen) PC->SetInputMode(FInputModeGameOnly());
        else
#else
        // Keep the pointer available to drag the on-screen controls on a PC.
        PC->bShowMouseCursor=true;
#endif
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_DECK open=%d pause=%d role=%d map=%d"),
        bOpen,Deck.bPaused,Deck.Role,Deck.Destination);
}

void AFrontierPilot::DeckAction(FDeckAction Action, int32 Choice)
{
    using A = FDeckAction;
    using P = FDeckPage;
    if (Deck.bTravel || Action == A::None) return;
    auto& Pref = *Preferences;
    if (!Deck.bPaused)
    {
        if (Deck.Page == P::Maps && Action != A::Map && Action != A::Browse && Action != A::Apply && Action != A::Start)
            Deck.Destination = Pref.Map;
        if ((Deck.Page == P::Classes || Deck.Page == P::Weapons) && Action != A::Role &&
            Action != A::Classes && Action != A::Weapons && Action != A::Apply && Action != A::Start)
            Deck.Role = Pref.Role;
    }
    if (Action != A::Mute) PlayCue(TEXT("Uplink"));
    switch (Action)
    {
    case A::Home:
        Deck.Role = Deck.bPaused ? RoleIndex : Pref.Role;
        Deck.Destination = Deck.bPaused ? (bShip ? 1 : 16) : Pref.Map;
        Deck.Go(P::Home);
        break;
    case A::Classes: Deck.Go(P::Classes); break;
    case A::Maps: Deck.Go(P::Maps); break;
    case A::Weapons: Deck.Go(P::Weapons); break;
    case A::Camera: CycleCamera(); break;
    case A::Stash:
        Deck.Item=FMath::Max(0,Career->GetItems().Num()-1);
        Deck.bEquipError=false;
        Deck.Go(P::Stash);
        break;
    case A::PickItem:
        if (Deck.Page==P::Stash && Career->GetItems().IsValidIndex(Choice))
        {
            Deck.Item=Choice;
            Deck.bEquipError=false;
        }
        break;
    case A::Equip:
        if (!Deck.bPaused && Deck.Page==P::Stash && Career->CanEquip(Deck.Role,Deck.Item))
        {
            Deck.bEquipError=!Career->ToggleItem(Deck.Role,Deck.Item);
            if (!Deck.bEquipError) RefreshLoadouts();
        }
        break;
    case A::Import:
        if (Deck.Page==P::Profile && !Deck.bPaused && Career->CanImportUnity())
        {
            Deck.ImportResult=0;
            Deck.Go(P::Import);
        }
        break;
    case A::ImportConfirm:
        if (Deck.Page==P::Import && !Deck.bPaused && Career->CanImportUnity())
        {
            const FString Path=FPaths::ProjectSavedDir()/TEXT("Import/FrontierUnity.json");
            const int64 Size=IFileManager::Get().FileSize(*Path);
            FString Body;
            FrontierUnity::FSnapshot Snapshot;
            if (Size<0) Deck.ImportResult=-1;
            else if (!Size || Size>FrontierUnity::MaxBytes || !FFileHelper::LoadFileToString(Body,*Path) ||
                !Career->ImportUnity(Body,&Snapshot)) Deck.ImportResult=-2;
            else
            {
                Deck.ImportResult=1;
                Pref.Role=Deck.Role=FMath::Clamp(Snapshot.Role,0,4);
                Pref.Portrait=FMath::Clamp(Snapshot.Avatar,0,23);
                if (Deck.Playable(Snapshot.LastLanding)) Pref.Map=Deck.Destination=Snapshot.LastLanding;
                bSwap=Snapshot.bSwap;
                Pref.ViewMode=FMath::Clamp(Snapshot.View,0,2);
                Pref.bEnglish=Snapshot.bEnglish;
                Pref.bMuted=Snapshot.bEffectsMuted;
                RefreshLoadouts();
                SaveChoices();
            }
        }
        break;
    case A::Options: Deck.Go(P::Options); break;
    case A::Profile: Deck.Go(P::Profile); break;
    case A::Controls: Deck.Go(P::Controls); break;
    case A::Quit: Deck.Go(P::Exit); break;
    case A::Leave: Deck.Go(P::Leave); break;
    case A::Confirm:
        if (Deck.Page == P::Exit)
            UKismetSystemLibrary::QuitGame(this,Cast<APlayerController>(GetController()),EQuitPreference::Quit,false);
        else if (Deck.Page == P::Leave)
        {
            Deck.bTravel = true;
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true);
        }
        break;
    case A::Resume:
        if (Deck.bPaused) SetDeckOpen(false);
        break;
    case A::Role:
        if (!Deck.bPaused && Campaign.Classes.IsValidIndex(Choice)) Deck.Role = Choice;
        break;
    case A::Face:
        if (Choice >= 0 && Choice < 24) { Pref.Portrait = Choice; SaveChoices(); }
        break;
    case A::Map: case A::Browse:
        if (!Deck.bPaused && Campaign.Maps.IsValidIndex(Choice-1)) Deck.Destination = Choice;
        break;
    case A::Apply:
        if (Deck.bPaused) break;
        if (Deck.Page == P::Classes) Pref.Role = Deck.Role;
        else if (Deck.Page == P::Maps && Deck.Playable(Deck.Destination)) Pref.Map = Deck.Destination;
        else break;
        SaveChoices();
        DeckAction(A::Home);
        break;
    case A::Start:
        if (Deck.bPaused || !Deck.Playable(Deck.Destination)) break;
        Pref.Map = Deck.Destination;
        Pref.Role = Deck.Role;
        SaveChoices();
        if (bShip == (Deck.Destination == 1))
        {
            Choose(Deck.Role); // Refresh health and magazine after loadout changes too.
            SetDeckOpen(false);
            PlayCue(TEXT("Arrival"));
        }
        else
        {
            Deck.bTravel = true;
            const FName Next = Deck.Destination==1 ? TEXT("/Game/Maps/MapOne") : TEXT("/Game/Maps/RedArsenal");
            UGameplayStatics::OpenLevel(this,Next,true,FString::Printf(TEXT("Pilot=%d?Launch"),Deck.Role));
        }
        break;
    case A::Language: Pref.bEnglish = !Pref.bEnglish; SaveChoices(); break;
    case A::Swap: Pads.Clear(); bSwap = !bSwap; SaveChoices(); break;
    case A::Mute: Pref.bMuted = !Pref.bMuted; SaveChoices(); PlayCue(TEXT("Uplink")); break;
    case A::Rate:
        Pref.FrameRate = Pref.FrameRate==60 ? 30 : 60;
        if (GEngine && !GIsEditor && !FApp::IsBenchmarking()) GEngine->SetMaxFPS(Pref.FrameRate);
        SaveChoices();
        break;
    default: break;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_MENU page=%d action=%d role=%d map=%d paused=%d"),
        int32(Deck.Page),int32(Action),Deck.Role,Deck.Destination,Deck.bPaused);
}

bool AFrontierPilot::HandleDeck(APlayerController& PC)
{
    using A = FDeckAction;
    using P = FDeckPage;
    if (bCheckRun) return false;
    if (Deck.bTravel) return true;
    int32 W=0, H=0;
    PC.GetViewportSize(W,H);
    float X=0,Y=0;
    bool bTouch = false;
    PC.GetInputTouchState(ETouchIndex::Touch1,X,Y,bTouch);
    const bool bTap = PC.WasInputKeyJustPressed(EKeys::TouchKeys[0]);
    const bool bToggle = PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::P)
        || PC.WasInputKeyJustPressed(EKeys::Android_Back);
    if (!Deck.bOpen)
    {
        const bool Options=PC.WasInputKeyJustPressed(EKeys::O);
        if (bToggle || Options)
        {
            OpenPause(Options);
            return true;
        }
        if (Deck.bSuppressFire)
        {
            Deck.bSuppressFire = PC.IsInputKeyDown(EKeys::LeftMouseButton) || bTouch;
        }
        return false;
    }
    // A controller spawned after the avatar may have reset the input mode.
    if (!PC.bShowMouseCursor)
    {
        const auto Page=Deck.Page;
        SetDeckOpen(true);
        Deck.Go(Page);
    }
    if (W<=0 || H<=0) return true;
    const FrontierDeck::FLayout Layout(W,H);
    auto Invoke = [&](int32 I)
    {
        if (!Deck.Targets.IsValidIndex(I)) return;
        const FrontierDeck::FTarget Target = Deck.Targets[I];
        DeckAction(Target.Action,Target.Index);
    };
    if (bToggle || PC.WasInputKeyJustPressed(EKeys::BackSpace))
    {
        if (Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::P)) DeckAction(A::Resume);
        else if (Deck.Page==P::Controls) DeckAction(A::Options);
        else DeckAction(Deck.Page!=P::Home ? A::Home : (Deck.bPaused ? A::Resume : A::Quit));
        return true;
    }
    if (bTap || PC.GetMousePosition(X,Y))
    {
        const auto Point=Layout.ToDeck({X,Y});
        if (!Deck.Pointer.Equals(Point,.5)) Deck.bKeyboard=false;
        Deck.Pointer=Point;
        if (bTap || PC.WasInputKeyJustPressed(EKeys::LeftMouseButton))
        {
            Deck.bKeyboard=false;
            Invoke(Deck.Hit(Point));
            return true;
        }
    }
    const bool bForward = PC.WasInputKeyJustPressed(EKeys::Tab) || PC.WasInputKeyJustPressed(EKeys::Down) || PC.WasInputKeyJustPressed(EKeys::Right);
    const bool bBack = PC.WasInputKeyJustPressed(EKeys::Up) || PC.WasInputKeyJustPressed(EKeys::Left);
    if ((bForward || bBack) && !Deck.Targets.IsEmpty())
    {
        const int32 Count = Deck.Targets.Num();
        Deck.Focus = (Count+(Deck.Focus<0 ? (bForward ? -1 : 0) : Deck.Focus)+(bForward?1:-1))%Count;
        Deck.bKeyboard=true;
    }
    const bool bAccept=PC.WasInputKeyJustPressed(EKeys::Enter) || PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
    if (bAccept)
    {
        if (Deck.bKeyboard && Deck.Targets.IsValidIndex(Deck.Focus)) Invoke(Deck.Focus);
        else if (Deck.Page==P::Home) DeckAction(Deck.bPaused?A::Resume:A::Start);
        else if (Deck.Page==P::Maps || Deck.Page==P::Classes) DeckAction(A::Apply);
        else DeckAction(A::Home);
        return true;
    }
    if (Deck.Page==P::Home)
    {
        if (!Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::M)) DeckAction(A::Maps);
        if (!Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::C)) DeckAction(A::Classes);
        if (PC.WasInputKeyJustPressed(EKeys::O)) DeckAction(A::Options);
        if (PC.WasInputKeyJustPressed(EKeys::I)) DeckAction(A::Stash);
    }
    if (Deck.Page==P::Classes)
    {
        const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        for (int32 I=0;I<5;++I) if (PC.WasInputKeyJustPressed(Numbers[I])) DeckAction(A::Role,I);
    }
    return true;
}
