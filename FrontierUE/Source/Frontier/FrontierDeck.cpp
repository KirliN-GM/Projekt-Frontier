#include "FrontierDeck.h"
#include "FrontierRecycle.h"
#include "FrontierLink.h"
#include "FrontierVoiceIds.h"
#include "FrontierEncounterRules.h"
#include "FrontierPlayerController.h"
#include "FrontierMobile.h"
#include "FrontierInspection.h"
#include "FrontierAres.h"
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
    if (bCheckRun)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if (FrontierMobile::Enabled() || FParse::Param(FCommandLine::Get(),TEXT("FrontierProfile")))
        {
            ApplyGraphics();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_PROFILE mobile=%d quality=%d targetScale=%d"),
                FrontierMobile::Enabled(), Preferences->Quality, FrontierMobile::RenderPercent(Preferences->Quality,Preferences->BatteryMode));
        }
#endif
        return;
    }
    ApplyGraphics();
    Deck.Role = RoleIndex;
    Deck.Destination = Preferences->Map;
#if WITH_DEV_AUTOMATION_TESTS
    if (bStickProbe && GetWorld()->URL.HasOption(TEXT("Launch")) && Career->IsTransientCareer() &&
        !Career->SoloUnlocked(Shared->MapId) && !Career->CompletePriorForTests(Shared->MapId))
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_STICKS FAIL transient fixture map=%d"),Shared->MapId);
    }
#endif
    if (GetWorld()->URL.HasOption(TEXT("Launch")) &&
        (Shared->Survival.Active || CoopSize() || Career->SoloUnlocked(Shared->MapId)))
    {
        Deck.Destination = Shared->MapId;
        Deck.bSuppressFire = true;
        SetDeckOpen(false);
        if(!Shared->Survival.Active) BeginFlight(false);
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

void AFrontierPilot::RebuildInventory()
{
    Deck.ItemOrder=Career->SortedItems(Deck.Role,Deck.Filter,Deck.Sort,Deck.bFit,Preferences->bEnglish,
        Deck.bCollection?-1:Deck.Rarity,Deck.bCollection?Deck.CatalogGrade:-1,Deck.SlotFilter);
    if (!Deck.ItemOrder.Contains(Deck.Item))
        Deck.Item=Deck.ItemOrder.IsEmpty()?INDEX_NONE:Deck.ItemOrder[0];
    Deck.bEquipError=false;
    Deck.Focus=INDEX_NONE;
    Deck.Targets.Reset();
}

void AFrontierPilot::OpenPause(bool bOptions)
{
    if(CoopSize())
    {
        Shared->Crew.Status=!Shared->Crew.Status;
        Shared->Crew.Confirm=false;
        Pads.Clear();
        Deck.bSuppressFire=true;
        return;
    }
    if (CanRecordCareer()) bCareerWriteError|=!Career->FlushLog();
    Deck.bPaused=true;
    Deck.Role=RoleIndex;
    Deck.Destination=Shared->MapId;
    SetDeckOpen(true);
    if (bOptions) Deck.Go(FDeckPage::Options);
}

void AFrontierPilot::SetDeckOpen(bool bOpen)
{
    if (Deck.bPaused && bOpen!=Deck.bOpen) InterruptSpeech();
    Pads.Clear();
    AutoTarget=INDEX_NONE;
    Deck.bOpen = bOpen;
    if (bOpen && !Deck.bPaused && Career && !Career->IsReadOnly() && !Career->EnsureFieldKit()) bCareerWriteError=true;
    SetMenuBackdropHidden(bOpen && !Range.Active());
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
#if PLATFORM_IOS
        constexpr bool TouchOnly=true;
#else
        const bool TouchOnly=FrontierMobile::Enabled();
#endif
        // Keep the pointer available to drag the on-screen controls on a PC.
        PC->bShowMouseCursor=bOpen || !TouchOnly;
        if (!bOpen && TouchOnly) PC->SetInputMode(FInputModeGameOnly());
        else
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
    if (Deck.RecycleRevision>=0)
    {
        if (Action==A::RecycleFlag && Choice>0 && Choice<=FrontierRecycle::KeepTwo && !(Choice & (Choice-1)))
        {
            Deck.RecycleDraft^=Choice;
            Deck.bRecycleError=false;
            Deck.Go(Deck.Page);
        }
        else if (Action==A::Home || Action==A::RecycleSave)
        {
            if (Action==A::RecycleSave && (Deck.bPaused ||
                !Career->ConfigureAutoRecycle(Deck.RecycleDraft,Deck.RecycleRevision)))
            {
                Deck.bRecycleError=true;
                return;
            }
            Deck.RecycleRevision=-1;
            if (Deck.Page==P::Storage) DeckAction(A::Storage);
            else RebuildInventory();
        }
        return;
    }
    if (Action==A::RecycleOpen)
    {
        if ((Deck.Page==P::Storage || Deck.Page==P::Stash) && !Deck.bPaused && !Career->IsReadOnly())
        {
            Deck.RecycleRevision=Career->CurrentRevision();
            Deck.RecycleDraft=Career->AutoRecycleRules();
            Deck.bRecycleError=false;
            Deck.Go(Deck.Page);
        }
        return;
    }
    if (Deck.bSiteOpen)
    {
        if (Action==A::Home) Action=A::BaseClose;
        if (Action!=A::BaseClose && Action!=A::BaseScan && Action!=A::BaseService && Action!=A::Develop) return;
    }
    if (Action==A::Altitude)
    {
        if(Deck.Page!=P::Controls || (Choice!=0 && Choice!=-1 && Choice!=-2)) return;
        // A drag is continuous and persisted once at release. The +/- keys
        // give 25 cm steps, and the default button resets to 12 m.
        using Save = UFrontierMenuSave;
        const float Current=Preferences->TopCameraCm;
        Preferences->TopCameraCm=Choice==-1 || Choice==-2 ?
            FMath::Clamp(Current+(Choice==-1?-25.f:25.f),Save::MinTopCm,Save::MaxTopCm) : Save::DefaultTopCm;
        SaveChoices();
        return;
    }
    if (Action==A::Track)
    {
        if ((Deck.Page==P::Home || Deck.Page==P::Options) && (Choice==-1 || Choice==1))
            ChangeMusic(Choice);
        return;
    }
    if (Action==A::CrewOpen && Choice==1 && !Deck.bPaused && Deck.Page!=P::Coop)
    {
        Deck.Role=Preferences->Role;
        Deck.Destination=Preferences->Map;
        PlayCue(TEXT("Uplink"));
        Deck.Go(P::PvE);
        return;
    }
    if (Deck.Page==P::Home && (Action==A::CrewPvP || Action==A::CrewOpen || Action==A::Start))
    {
        if (!Deck.bPaused)
        {
            PlayCue(TEXT("Uplink"));
            Deck.Go(Action==A::CrewPvP?P::Versus:P::PvE);
        }
        return;
    }
    if(Action==A::ArenaMode)
    {
        if(NetworkDesk && Deck.Page==P::Versus && Choice>=0 && Choice<=FrontierArena::Deathmatch)
            NetworkDesk->ArenaParty.Pick=Choice;
        return;
    }
    if(Action==A::Requeue)
    {
        if(Deck.Page==P::Versus && !Deck.bPaused) FFrontierLink::Requeue(*this);
        return;
    }
    if(Action==A::Train)
    {
        if(Deck.Page==P::Coop && Lobby.FromPvP && Lobby.Mode==ECrewUI::Loot &&
           !FFrontierLink::Train(*this,Deck.RivalSize,Deck.Role))
            Lobby.Notice=Preferences->bEnglish?TEXT("Training unavailable"):TEXT("Trening niedostępny");
        return;
    }
    if (Action==A::Format)
    {
        if (Deck.Page==P::Versus && (Choice==1 || Choice==3 || Choice==5) && !Deck.bPaused)
        {
            Deck.RivalSize=Choice;
            CoopAction(A::CrewPvP,Choice);
        }
        return;
    }
    if (Action==A::Home && (Deck.Page==P::Maps || Deck.Page==P::Endless))
    {
        if (Deck.Page==P::Maps && Deck.bBriefing) { Deck.bBriefing=false; Deck.Go(P::Maps); }
        else { Deck.Destination=Preferences->Map; Deck.Go(P::PvE); }
        return;
    }
    if ((Action>=A::CrewOpen && Action<=A::CrewPvP) || Deck.Page==P::Coop)
    {
        CoopAction(Action,Choice);
        return;
    }
    auto& Pref = *Preferences;
    if (!Deck.bPaused)
    {
        if (Deck.Page == P::Maps && Action != A::Map && Action != A::Browse && Action != A::Apply && Action != A::Start && Action != A::Briefing)
            Deck.Destination = Pref.Map;
        if ((Deck.Page == P::Classes || Deck.Page == P::Weapons) && Action != A::Role && Action!=A::Stash && Action!=A::Profile &&
            Action != A::Classes && Action != A::Weapons && Action != A::Apply && Action != A::Start && Action != A::InspectWeapon &&
            Action != A::Rotate && Action!=A::Dossier && Action!=A::SuitZoom)
            Deck.Role = Pref.Role;
    }
    if (Action==A::Home && Deck.Page==P::Inspection)
    {
        Deck.Go(Deck.Inspector && Deck.Inspector->bFromStash?P::Stash:P::Weapons);
        return;
    }
    if (Action==A::Home && Deck.Page==P::Builds)
    {
        if (Deck.BuildOp) { Deck.BuildOp=0; Deck.Go(P::Builds); }
        else if (Deck.bBuildFromStash) { Deck.Go(P::Stash); RebuildInventory(); }
        else Deck.Go(P::Profile);
        return;
    }
    if (Action==A::Home && Deck.Page==P::Bench)
    {
        if (Deck.BenchRevision>=0) { Deck.BenchRevision=-1; Deck.Go(P::Bench); }
        else { Deck.Go(P::Stash); RebuildInventory(); }
        return;
    }
    if (Action==A::Home && Deck.Page==P::Profile && Deck.bPortraits)
    {
        Deck.bPortraits=false;
        Deck.Go(P::Profile);
        return;
    }
    if (Action==A::Home && Deck.Page==P::Stash && Deck.bFromProfile)
    {
        Deck.bFromProfile=false;
        Deck.Go(P::Profile);
        return;
    }
    if (Action!=A::Mute && Action!=A::Music && Action!=A::Effects && Action!=A::Dialogue && Action!=A::PilotVoice && Action!=A::VoiceSample) PlayCue(TEXT("Uplink"));
    if (Deck.Drag!=A::None && (Action==A::Effects || Action==A::Music || Action==A::Dialogue))
    {
        if (Action==A::Effects) { Pref.bMuted=false; Pref.EffectsLevel=FMath::Clamp(Choice,0,100); }
        else if (Action==A::Dialogue) Pref.DialogueLevel=FMath::Clamp(Choice,0,100);
        else Pref.MusicLevel=FMath::Clamp(Choice,0,100);
        return; // A slider drag saves on release and never logs every pointer sample.
    }
    if (Action==A::Profile)
    {
        Deck.bFromAccount=Deck.Page==P::Account;
        Deck.bPortraits=Deck.bFromAccount;
        Deck.ProfileTab=0;
        Deck.bEquipError=false;
    }
    if (Action==A::Home && Deck.Page==P::Profile && Deck.bFromAccount)
    {
        Deck.bFromAccount=false;
        Deck.Go(P::Account);
        return;
    }
    switch (Action)
    {
    case A::InspectWeapon:
        if ((Deck.Page==P::Stash || Deck.Page==P::Weapons) && Campaign.Classes.IsValidIndex(Deck.Role))
        {
            auto Inspector=MakeShared<FrontierDeck::FInspection>();
            if (Inspector->Open(*Career,Deck.Page==P::Stash,Deck.bCollection,Deck.Item,
                Deck.Page==P::Stash?Deck.CatalogGrade:0,Campaign.Classes[Deck.Role].Weapon))
            {
                Deck.Inspector=Inspector;
                Deck.Go(P::Inspection);
            }
        }
        break;
    case A::InspectKind: case A::InspectGrade: case A::InspectStep: case A::InspectZoom:
    case A::InspectReset: case A::InspectPan: case A::InspectOrbit:
        if (Deck.Page==P::Inspection && Deck.Inspector)
        {
            auto& Inspector=*Deck.Inspector;
            if (Action==A::InspectKind) Inspector.Select(Inspector.FirstOfKind(Choice));
            if (Action==A::InspectGrade && Inspector.bCatalog) Inspector.Grade=FMath::Clamp(Choice,0,5);
            if (Action==A::InspectStep)
            {
                const int32 Count=Inspector.Entries.Num();
                Inspector.Select((Inspector.Index+Count+(Choice>0?1:-1))%Count);
            }
            if (Action==A::InspectReset) Inspector.ResetView();
            if (Action==A::InspectPan) Inspector.bPan=!Inspector.bPan;
            if (Action==A::InspectOrbit) Inspector.Yaw=FMath::UnwindDegrees(Inspector.Yaw+Choice);
            if (Action==A::InspectZoom)
            {
                const float Before=Inspector.Zoom;
                Inspector.Zoom=FMath::Clamp(Before+(Choice>0?.25f:-.25f),.75f,3.f);
                Inspector.Offset*=Inspector.Zoom/Before;
                if (Inspector.Zoom<=1.f) { Inspector.Offset=FVector2D::ZeroVector; Inspector.bPan=false; }
            }
        }
        break;
    case A::Inbound: case A::Outbound:
        if (Deck.Page==P::Storage)
        {
            if (Action==A::Inbound && Deck.Shipments.IsValidIndex(Choice)) Deck.Inbound=Choice;
            if (Action==A::Outbound && Deck.SpareSlots.IsValidIndex(Choice)) Deck.Outbound=Choice;
            Deck.StorageStatus=0;
            Deck.Go(P::Storage);
        }
        break;
    case A::Exchange:
        if (Deck.Page!=P::Storage || Deck.bPaused || !Deck.Shipments.IsValidIndex(Deck.Inbound) ||
            !Deck.SpareSlots.IsValidIndex(Deck.Outbound)) break;
        Deck.StorageStatus=Career->ExchangeCargo(Deck.Shipments[Deck.Inbound],Deck.SpareSlots[Deck.Outbound],Deck.StorageRevision)?1:-1;
        [[fallthrough]];
    case A::Storage:
        if (Action!=A::Exchange) Deck.StorageStatus=0;
        Deck.StorageRevision=Career->CurrentRevision();
        Deck.Inbound=Deck.Outbound=0;
        Deck.Shipments.Reset();
        Deck.SpareSlots.Reset();
        for (int32 N=0;N<6;++N) if (Career->OnShelf(N)>0) Deck.SpareSlots.Add(-1-N);
        for (int32 N=0;N<Career->GetItems().Num();++N)
        {
            const auto& Cargo=Career->GetItems()[N];
            if (Cargo.bPending) Deck.Shipments.Add(N);
            else if (!Cargo.OnRack() && !Cargo.RoleMask && !Cargo.SideMask && !Cargo.bFavorite && !Career->InBuild(N)) Deck.SpareSlots.Add(N);
        }
        Deck.Go(P::Storage);
        break;
#include "FrontierBaseActions.inl"
#include "FrontierWorkshopActions.inl"
    case A::Builds:
        if (Deck.Page!=P::Profile && Deck.Page!=P::Stash) break;
        Deck.bBuildFromStash=Deck.Page==P::Stash;
        Deck.BuildOp=Deck.BuildStatus=0;
        Deck.Go(P::Builds);
        break;
    case A::BuildSlot:
        if (Deck.Page!=P::Builds || Choice<0 || Choice>=UFrontierCareer::BuildsPerRole) break;
        Deck.BuildSlot=Choice;
        Deck.BuildOp=Deck.BuildStatus=0;
        Deck.Go(P::Builds);
        break;
    case A::BuildRequest:
        if (Deck.Page!=P::Builds || Deck.bPaused || Career->IsReadOnly() || Deck.BuildOp ||
            Choice<UFrontierCareer::SaveBuild || Choice>UFrontierCareer::ResetTalents) break;
        Deck.BuildRevision=Career->CurrentRevision();
        Deck.BuildOp=Choice;
        Deck.BuildStatus=0;
        Deck.Go(P::Builds);
        break;
    case A::BuildConfirm:
        if (Deck.Page!=P::Builds || Deck.bPaused || !Deck.BuildOp) break;
        Deck.BuildStatus=Career->ChangeBuild(Deck.Role,Deck.BuildSlot,Deck.BuildOp,Deck.BuildRevision)?Deck.BuildOp:-1;
        if (Deck.BuildStatus==UFrontierCareer::EquipBuild || Deck.BuildStatus==UFrontierCareer::ResetTalents)
            RefreshLoadouts();
        Deck.BuildOp=0;
        Deck.Go(P::Builds);
        break;
    case A::Guide:
        Deck.GuideMap=Deck.Destination;
        Deck.Go(P::Guide);
        break;
    case A::Entry:
        if (FrontierEncounters::IsUnit(Choice) || (Choice>=26 && Choice<=40) || (Choice>=48 && Choice<=Deck.BossCard(FrontierMissions::Last))) Deck.Entry=Choice;
        Deck.Go(P::Guide);
        break;
    case A::GuideMap:
        if(FrontierMissions::Playable(Choice)) Deck.GuideMap=Choice;
        Deck.Go(P::Guide);
        break;
    case A::Home:
        Deck.Role = Deck.bPaused ? RoleIndex : Pref.Role;
        Deck.Destination = Deck.bPaused ? (Shared->MapId) : Pref.Map;
        Deck.Go(P::Home);
        break;
    case A::Classes: Deck.Go(P::Classes); break;
    case A::Maps: case A::TeamMaps:
        if (!Deck.bPaused && Deck.Page==P::PvE)
        {
            Deck.PreviewLocked=0;
            Deck.bTeamMaps=Action==A::TeamMaps;
            Deck.bBriefing=false;
            Deck.Swipe=0;
            Deck.Destination=Deck.bTeamMaps || Career->SoloUnlocked(Pref.Map) ? Pref.Map : Career->LastUnlockedMap();
            if(Deck.bTeamMaps && NetworkDesk)
            {
                const auto& Directory=NetworkDesk->Directory;
                const auto Room=Directory.Room(Directory.RoomOf(1));
                if(Room.Id && !Room.bStarted) Deck.Destination=Room.Map;
            }
            Deck.Go(P::Maps);
        }
        break;
    case A::Survival:
        if (!Deck.bPaused && Deck.Page==P::PvE) Deck.Go(P::Endless);
        break;
    case A::Deploy:
        if (!Deck.bPaused && Deck.Page==P::Endless)
        {
            Deck.bTravel=true;
            UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true,
                FString::Printf(TEXT("Pilot=%d?Mission=19?Launch?Survival=1"),Deck.Role));
        }
        break;
    case A::Briefing:
        if (Deck.Page==P::Maps) Deck.bBriefing=!Deck.bBriefing;
        break;
    case A::Weapons: Deck.Go(P::Weapons); break;
    case A::AimMode:
        if (Choice!=0 && Choice!=1) break;
        Pref.bAutoAim=Choice==0;
        AutoTarget=INDEX_NONE;
        Deck.bSuppressFire=true;
        Pads.Clear();
        SaveChoices();
        break;
    case A::AimPriority:
        if (!Pref.bAutoAim) break;
        Pref.AimPriority=(Pref.AimPriority+1)%4;
        AutoTarget=INDEX_NONE;
        SaveChoices();
        break;
    case A::CrewReplies:
        Pref.bCrewReplies=!Pref.bCrewReplies;
        SaveChoices();
        break;
    case A::Sticks:
        Pads.Clear();
        Deck.Drag=A::None;
        StickEditor.Begin(Preferences);
        Deck.Go(P::Sticks);
        break;
    case A::PilotVoice:
        if (!FrontierPilotVoice::ValidVoice(Choice)) break;
        Pref.PilotVoice=Choice;
        SaveChoices();
        PreviewPilotVoice(Deck.Role);
        break;
    case A::VoiceSample:
        PreviewPilotVoice(Deck.Role);
        break;
    case A::Camera: CycleCamera(); break;
    case A::Range:
        if (!Deck.bPaused && Deck.Page==P::Home) Range.Start(*this);
        break;
    case A::Portraits:
        Deck.bPortraits=!Deck.bPortraits;
        Deck.Go(P::Profile);
        break;
    case A::SuitZoom:
        if(Deck.Page==P::Classes && !Deck.bDossier)
        {
            Deck.bSuitZoom=!Deck.bSuitZoom;
            Deck.Go(Deck.Page);
        }
        break;
    case A::Dossier:
        if(Campaign.Classes.IsValidIndex(Deck.Role) && (Deck.Page==P::Classes || Deck.Page==P::Profile))
        {
            Deck.bSuitZoom=false;
            Deck.bDossier=!Deck.bDossier;
            Deck.Go(Deck.Page);
        }
        break;
    case A::Rotate:
        Deck.bDossier=false;
        Deck.PreviewYaw=FMath::UnwindDegrees(Deck.PreviewYaw+Choice);
        break;
    case A::Details: Deck.ProfileTab=FMath::Clamp(Choice,0,2); Deck.Go(P::Profile); break;
    case A::Talent:
        if (!Deck.bPaused && Deck.Page==P::Profile && Deck.ProfileTab==2)
        {
            Deck.bEquipError=!Career->Train(Deck.Role,Choice);
            if (!Deck.bEquipError) RefreshLoadouts();
            Deck.Go(P::Profile);
        }
        break;
    case A::Secondary:
        if (!Deck.bPaused && !Deck.bCollection && Deck.Page==P::Stash)
        {
            Deck.bEquipError=!Career->ToggleSecondary(Deck.Role,Deck.Item);
            if (!Deck.bEquipError) RebuildInventory();
        }
        break;
    case A::Favorite:
        if (!Deck.bPaused && !Deck.bCollection && Deck.Page==P::Stash)
        {
            Deck.bEquipError=!Career->Favorite(Deck.Item);
            if (!Deck.bEquipError) RebuildInventory();
        }
        break;
    case A::Filter: case A::Sort: case A::Fit: case A::Rarity: case A::Collection: case A::GradeUp: case A::GradeDown:
        if (Deck.Page!=P::Stash) break;
        if (Action==A::Filter)
        {
            if (Deck.SlotFilter>=0) { Deck.SlotFilter=-1; Deck.Filter=0; }
            else do { Deck.Filter=(Deck.Filter+1)%7; } while (Deck.bCollection && (Deck.Filter==4 || Deck.Filter==5));
        }
        if (Action==A::Collection)
        {
            Deck.bCollection=!Deck.bCollection;
            if (Deck.Filter==4 || Deck.Filter==5) Deck.Filter=0;
            if (Deck.Rarity>=0) Deck.CatalogGrade=Deck.Rarity;
        }
        if (Action==A::Rarity)
        {
            if (Deck.bCollection) Deck.CatalogGrade=(Deck.CatalogGrade+1)%6;
            else Deck.Rarity=(Deck.Rarity+2)%7-1;
        }
        if (Action==A::GradeUp || Action==A::GradeDown)
            Deck.CatalogGrade=(Deck.CatalogGrade+(Action==A::GradeUp?1:5))%6;
        if (Action==A::Sort) Deck.Sort=(Deck.Sort+1)%4;
        if (Action==A::Fit) Deck.bFit=!Deck.bFit;
        Deck.Item=INDEX_NONE;
        RebuildInventory();
        break;
    case A::Slot: case A::Stash:
        Deck.bFromProfile=Deck.Page==P::Profile;
        Deck.bCollection=false;
        Deck.SlotFilter=Action==A::Slot?(Choice==22?0:Choice):INDEX_NONE;
        Deck.Item=Action!=A::Slot?INDEX_NONE:Choice==22?Career->SecondaryAt(Deck.Role):Career->EquippedAt(Deck.Role,Choice);
        Deck.Rarity=INDEX_NONE;
        Deck.Filter=0;
        Deck.bFit=false;
        RebuildInventory();
        Deck.bEquipError=false;
        Deck.Go(P::Stash);
        break;
    case A::PickItem:
        if (Deck.Page==P::Stash && Deck.ItemOrder.Contains(Choice))
        {
            Deck.Item=Choice;
            Deck.bEquipError=false;
        }
        break;
    case A::FieldKit:
        if (!Deck.bPaused && Deck.Page==P::Profile && Deck.ProfileTab==0 && !Deck.bPortraits)
        {
            Deck.bEquipError=!Career->EquipFieldKit(Deck.Role);
            if (!Deck.bEquipError) RefreshLoadouts();
            Deck.Go(P::Profile);
        }
        break;
    case A::Equip:
        if (!Deck.bPaused && !Deck.bCollection && Deck.Page==P::Stash && Career->CanEquip(Deck.Role,Deck.Item))
        {
            Deck.bEquipError=!Career->ToggleItem(Deck.Role,Deck.Item);
            if (!Deck.bEquipError) { RefreshLoadouts(); RebuildInventory(); }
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
                if(!Career->EnsureFieldKit()) bCareerWriteError=true;
                Pref.Role=Deck.Role=FMath::Clamp(Snapshot.Role,0,4);
                Pref.Portrait=FMath::Clamp(Snapshot.Avatar,0,23);
                if (Deck.Playable(Snapshot.LastLanding)) Pref.Map=Deck.Destination=Snapshot.LastLanding;
                bSwap=Snapshot.bSwap;
                Pref.ViewMode=FMath::Clamp(Snapshot.View,0,2);
                Pref.bEnglish=Snapshot.bEnglish;
                Pref.bMuted=Snapshot.bEffectsMuted;
                Pref.EffectsLevel=Snapshot.Volume;
                Pref.MusicLevel=Snapshot.bMusicMuted?0:Snapshot.Volume;
                Pref.bMeter=Snapshot.bMeter;
                if (Snapshot.Quality>=0) Pref.Quality=Snapshot.Quality;
                const bool ImportedName=Pref.Nick.IsEmpty() && Pref.SetFirstNick(Snapshot.Nick);
                Pref.InboxRead|=Snapshot.InboxRead;
                Pref.InboxDeleted|=Snapshot.InboxDeleted;
                Pref.NoticesRead|=Snapshot.NoticesRead;
                ApplyGraphics();
                RefreshLoadouts();
                SaveChoices();
                if (ImportedName && Deck.bSaveError) Pref.Nick.Reset();
                else if (ImportedName && NetworkDesk) NetworkDesk->Open(Pref.Nick,Pref.Role,Pref.CoopBlockedUntil);
            }
        }
        break;
    case A::Quality:
        if (Choice<0 || Choice>3) break;
        Pref.Quality=Choice; ApplyGraphics(); SaveChoices(); break;
    case A::Meter: Pref.bMeter=!Pref.bMeter; SaveChoices(); break;
    case A::Music: case A::Effects: case A::Dialogue:
    {
        const bool Fx=Action==A::Effects;
        int32& Value=Fx?Pref.EffectsLevel:(Action==A::Dialogue?Pref.DialogueLevel:Pref.MusicLevel);
        Value=FMath::Clamp(Choice>=0?Choice:Value+(Choice==-1?-5:5),0,100);
        if (Fx) Pref.bMuted=false;
        SaveChoices();
        if (Fx) PlayCue(TEXT("Uplink"));
        break;
    }
    case A::Account:
        if (Choice==6) { Deck.Go(P::Exit); break; }
        Deck.AccountSection=FMath::Clamp(Choice,0,5);
        Deck.AccountDetail=INDEX_NONE; Deck.bDelete=false; Deck.Feedback=0; Deck.UpdatePage=0;
        Deck.Go(P::Account); break;
    case A::Nick: EditAccount(true); break;
    case A::Links: Deck.AccountDetail=Deck.AccountDetail<0?0:INDEX_NONE; break;
    case A::Read:
        if (Deck.Page==P::Account && Choice>=0 && Choice<=(Deck.AccountSection==1?1:2))
        {
            if (Deck.AccountSection==1) Pref.InboxRead|=1<<Choice;
            else if (Deck.AccountSection==2) Pref.NoticesRead|=1<<Choice;
            else break;
            Deck.AccountDetail=Choice;
            SaveChoices();
        }
        break;
    case A::Remove: Deck.bDelete=!Deck.bDelete; break;
    case A::ConfirmRemove:
        if (Deck.bDelete && Deck.AccountSection==1 && Deck.AccountDetail>=0 && Deck.AccountDetail<2)
        {
            const int32 Previous=Pref.InboxDeleted;
            Pref.InboxDeleted|=1<<Deck.AccountDetail;
            SaveChoices();
            if (Deck.bSaveError) Pref.InboxDeleted=Previous;
            Deck.AccountDetail=INDEX_NONE; Deck.bDelete=false;
        }
        break;
    case A::AccountPage: Deck.UpdatePage=FMath::Clamp(Choice,0,1); break;
    case A::Topic: Deck.Topic=FMath::Clamp(Choice,0,2); Deck.Feedback=0; break;
    case A::Describe: EditAccount(false); break;
    case A::Submit: Deck.Feedback=Deck.Topic<0?1:Deck.Report.Len()<10?2:3; break;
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
        if (!Deck.bPaused && Campaign.Classes.IsValidIndex(Choice))
        {
            if (Deck.Role!=Choice) Deck.bDossier=Deck.bSuitZoom=false;
            Deck.Role=Choice;
            if (Deck.Page==P::Profile || Deck.Page==P::Stash || Deck.Page==P::Builds)
            {
                Pref.Role=Choice;
                SaveChoices();
                if (Deck.Page==P::Stash) RebuildInventory();
                if (Deck.Page==P::Builds)
                {
                    Deck.BuildStatus=Deck.BuildOp=0;
                    Deck.Go(P::Builds);
                }
            }
        }
        break;
    case A::Face:
        if (Choice >= 0 && Choice < 24) { Pref.Portrait = Choice; SaveChoices(); Deck.bPortraits=false; Deck.Go(P::Profile); }
        break;
    case A::Browse:
        if (Deck.bPaused || Deck.Page!=P::Maps || Deck.bBriefing || (Choice!=1 && Choice!=-1)) break;
        if (const int32 NewPage=Deck.MapPage()+Choice; NewPage>=0 && NewPage<Deck.MapPages)
        {
            const int32 First=FrontierMissions::Id(NewPage*Deck.PageSize+1);
            Deck.PreviewLocked=(!Deck.bTeamMaps && !Career->SoloUnlocked(First))?First:0;
            if (!Deck.PreviewLocked) Deck.Destination=First;
            Deck.Go(P::Maps);
        }
        break;
    case A::Map:
        if (!Deck.bPaused && Deck.Page==P::Maps && !Deck.bBriefing && Deck.Playable(Choice) &&
            (FrontierMissions::Ordinal(Choice)-1)/Deck.PageSize==Deck.MapPage() && Campaign.Maps.IsValidIndex(Choice-1))
        {
            Deck.PreviewLocked=(!Deck.bTeamMaps && !Career->SoloUnlocked(Choice))?Choice:0;
            if (!Deck.PreviewLocked) Deck.Destination=Choice;
        }
        break;
    case A::Apply:
        if (Deck.bPaused) break;
        if (Deck.Page == P::Classes) Pref.Role = Deck.Role;
        else break;
        SaveChoices();
        DeckAction(A::Home);
        break;
    case A::Start:
        if (Deck.bPaused || Deck.Page!=P::Maps || Deck.PreviewLocked || !Deck.Playable(Deck.Destination)) break;
        if (Deck.bTeamMaps) { CoopAction(A::CrewOpen,0); break; }
        if (!Career->SoloUnlocked(Deck.Destination)) break;
        Pref.Map = Deck.Destination;
        Pref.Role = Deck.Role;
        SaveChoices();
        if (Shared->MapId == Deck.Destination)
        {
            Choose(Deck.Role); // Refresh health and magazine after loadout changes too.
            SetDeckOpen(false);
            BeginFlight(false);
        }
        else
        {
            Deck.bTravel = true;
            const FName Next = Deck.Destination==1 ? TEXT("/Game/Maps/MapOne") : TEXT("/Game/Maps/RedArsenal");
            UGameplayStatics::OpenLevel(this,Next,true,FString::Printf(TEXT("Pilot=%d?Mission=%d?Launch"),Deck.Role,Deck.Destination));
        }
        break;
    case A::Language: Pref.bEnglish = !Pref.bEnglish; SaveChoices(); break;
    case A::Swap: Pads.Clear(); bSwap = !bSwap; SaveChoices(); break;
    case A::Mute: Pref.bMuted = !Pref.bMuted; SaveChoices(); PlayCue(TEXT("Uplink")); break;
    case A::Rate:
        Pref.FrameRate = Pref.FrameRate==60 ? 30 : 60;
        ApplyGraphics();
        SaveChoices();
        break;
    case A::Battery:
        Pref.BatteryMode=(Pref.BatteryMode+1)%3;
        ApplyGraphics();
        SaveChoices();
        break;
    case A::Adaptive:
        Pref.bAdaptiveResolution=!Pref.bAdaptiveResolution;
        ApplyGraphics();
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
    // Let the result screen close its map picker on Android Back. A pause
    // overlay must never open on top of a completed mission or a wipe.
    if (!Deck.bOpen && (Shared->bCleared || Shared->Crew.Lost ||
        (Shared->Survival.Active && PilotGear->Life<=0))) return false;
    if (TextOverlay.IsValid())
    {
        if (PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::Android_Back)) CloseAccountEditor();
        return true;
    }
    int32 W=0, H=0;
    const FFrontierSurface InputSurface(PC,W,H);
    float X=0,Y=0;
    bool bTouch=false, bTap=false, AnyDown=false;
    // A held movement stick must not make the menu blind to a second finger.
    // Once a drag starts only that finger can move it.
    const bool Capture=(Deck.bDragTouch && Deck.Drag!=A::None) || Deck.Page==P::Sticks;
    int32 NewFinger=INDEX_NONE;
    for (int32 I=0;I<FrontierTouch::FSample::Fingers;++I)
    {
        float U=0,V=0;
        bool Down=false;
        const bool New=InputSurface.Contact(I,U,V,Down);
        AnyDown|=Down;
        if (I==Deck.PointerFinger && Down && !New) { bTouch=true; X=U; Y=V; }
        if (New && NewFinger==INDEX_NONE) NewFinger=I;
    }
    if (NewFinger!=INDEX_NONE && (!Capture || !bTouch))
    {
        Deck.PointerFinger=NewFinger;
        bTap=InputSurface.Contact(NewFinger,X,Y,bTouch);
    }
    if (!bTouch) Deck.PointerFinger=INDEX_NONE;
    const bool bToggle = PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::P)
        || PC.WasInputKeyJustPressed(EKeys::Android_Back);
    PaceDeck(bTouch || bTap || bToggle || PC.IsInputKeyDown(EKeys::LeftMouseButton));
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
            Deck.bSuppressFire = PC.IsInputKeyDown(EKeys::LeftMouseButton) || AnyDown;
        }
        return false;
    }
    // Real time also elapses outside the base and while the app is closed.
    // Settle in the local hangar, never from the renderer or an active mission.
    if (!Deck.bPaused && Career && (Deck.Page==P::Home || Deck.Page==P::Base) && Career->AdvanceConstruction())
    {
        if (Deck.Page==P::Base) Deck.BaseStatus=0;
        RefreshLoadouts();
    }
    if (Deck.Page==P::Base && Deck.BaseTab==2 && !Deck.bPaused) Deck.Raid.Advance(GetWorld()->GetDeltaSeconds());
    // A controller spawned after the avatar may have reset the input mode.
    if (!PC.bShowMouseCursor)
    {
        const auto Page=Deck.Page;
        SetDeckOpen(true);
        Deck.Go(Page);
    }
    if (W<=0 || H<=0) return true;
    if (Deck.Page==P::Sticks)
    {
        // The editor and both sticks use the real viewport, including the
        // extra width outside the 16:9 settings panel on wide phones.
        using Result=FrontierTouch::EStickResult;
        const bool Touch=bTouch || bTap;
        const bool Mouse=!Touch && !AnyDown && InputSurface.Pointer(X,Y);
        const bool Pressed=bTap || (Mouse && PC.WasInputKeyJustPressed(EKeys::LeftMouseButton));
        const bool Down=bTouch || (Mouse && PC.IsInputKeyDown(EKeys::LeftMouseButton));
        const Result Choice=(bToggle || PC.WasInputKeyJustPressed(EKeys::BackSpace)) ?
            Result::Cancel : StickEditor.Input(W,H,FVector2D(X,Y),Pressed,Down);
        if (Choice!=Result::None)
        {
            if (Choice==Result::Apply)
            {
                StickEditor.Apply(Preferences);
                SaveChoices();
            }
            Pads.Clear();
            Deck.bKeyboard=false;
            Deck.bSuppressFire=true;
            Deck.Go(P::Options);
        }
        return true;
    }
    const FrontierDeck::FLayout Layout(W,H);
    auto Invoke = [&](int32 I)
    {
        if (!Deck.Targets.IsValidIndex(I)) return;
        const FrontierDeck::FTarget Target = Deck.Targets[I];
        DeckAction(Target.Action,Target.Index);
    };
    auto DragAt=[&](FVector2D Pos)
    {
        if (Deck.Drag==A::Map)
        {
            Deck.Swipe=FMath::Clamp(float(Pos.X-Deck.DragX),-112.f,112.f);
            return;
        }
        if (Deck.Drag==A::Altitude)
        {
            const float Fraction=FMath::Clamp(float((Pos.X-Deck.HeightStart)/Deck.HeightWidth),0.f,1.f);
            Preferences->TopCameraCm=FMath::Lerp(UFrontierMenuSave::MinTopCm,UFrontierMenuSave::MaxTopCm,Fraction);
            return;
        }
        if (Deck.Drag==A::BaseOrbit)
        {
            if (!Deck.bBaseMoved && (Pos-Deck.BasePress).SizeSquared()<49.) return;
            Deck.bBaseMoved=true;
            Deck.BaseYaw=FMath::UnwindDegrees(Deck.BaseYaw-float(Pos.X-Deck.DragX)*.3f);
            Deck.DragX=Pos.X;
            return;
        }
        if (Deck.Drag==A::InspectOrbit)
        {
            if (Deck.Inspector) Deck.Inspector->Drag(Pos);
            return;
        }
        if (Deck.Drag==A::Rotate)
        {
            Deck.PreviewYaw=FMath::UnwindDegrees(Deck.PreviewYaw+float(Pos.X-Deck.DragX)*.66f);
            Deck.DragX=Pos.X;
            return;
        }
        DeckAction(Deck.Drag,FMath::Clamp(FMath::RoundToInt(100.*(Pos.X-Deck.BarStart)/Deck.BarWidth),0,100));
    };
    if (Deck.Drag!=A::None)
    {
        const bool HeldPointer=Deck.bDragTouch?(bTouch && !bTap):(PC.IsInputKeyDown(EKeys::LeftMouseButton)&&InputSurface.Pointer(X,Y));
        if (HeldPointer && !bToggle) DragAt(Layout.ToDeck({X,Y}));
        else
        {
            if (Deck.Drag==A::Map)
            {
                if (Deck.Page==P::Maps && FMath::Abs(Deck.Swipe)>=55.f)
                {
                    Deck.Destination=Deck.MapOrigin;
                    Deck.PreviewLocked=Deck.PreviewOrigin;
                    if(!bToggle) DeckAction(A::Browse,Deck.Swipe<0?1:-1);
                }
                Deck.Swipe=0;
            }
            if (Deck.Drag==A::BaseOrbit && !Deck.bBaseMoved && !bTap && !bToggle && Deck.Ares)
            {
                const int32 Picked=Deck.Ares->Pick(Deck.BasePress-FVector2D(Deck.BaseLeft,FrontierDeck::FAres::Top));
                if (Picked!=INDEX_NONE) DeckAction(A::BaseSite,Picked);
            }
            const bool Fx=Deck.Drag==A::Effects;
            const bool Spin=Deck.Drag==A::Map || Deck.Drag==A::Rotate || Deck.Drag==A::InspectOrbit || Deck.Drag==A::BaseOrbit;
            Deck.Drag=A::None;
            if (!Spin) SaveChoices();
            if (Fx) PlayCue(TEXT("Uplink"));
        }
        if (!bTap) return true;
    }
    if (bToggle || PC.WasInputKeyJustPressed(EKeys::BackSpace))
    {
        if (Deck.bSiteOpen) DeckAction(A::BaseClose);
        else if (Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::P)) DeckAction(A::Resume);
        else if (Deck.bDossier && !Deck.bPortraits) DeckAction(A::Dossier);
        else if (Deck.bSuitZoom && Deck.Page==P::Classes) DeckAction(A::SuitZoom);
        else if (Deck.Page==P::Account && Deck.bDelete) Deck.bDelete=false;
        else if (Deck.Page==P::Account && Deck.AccountDetail>=0) DeckAction(A::Account,Deck.AccountSection);
        else if (Deck.Page==P::Controls || Deck.Page==P::Account) DeckAction(A::Options);
        else DeckAction(Deck.Page!=P::Home ? A::Home : (Deck.bPaused ? A::Resume : A::Quit));
        return true;
    }
    if (bTap || bTouch || (!AnyDown && InputSurface.Pointer(X,Y)))
    {
        const auto Point=Layout.ToDeck({X,Y});
        if (!Deck.Pointer.Equals(Point,.5)) Deck.bKeyboard=false;
        Deck.Pointer=Point;
        if (bTap || (!AnyDown && PC.WasInputKeyJustPressed(EKeys::LeftMouseButton)))
        {
            Deck.bKeyboard=false;
            const int32 T=Deck.Hit(Point);
#if WITH_DEV_AUTOMATION_TESTS
            if (TouchAudit) AuditTouchHit(T);
#endif
            if (Deck.Page==P::Maps && !Deck.bBriefing && Point.X>=40 && Point.X<=1400 && Point.Y>=140 && Point.Y<=600 &&
                (!Deck.Targets.IsValidIndex(T) || Deck.Targets[T].Action==A::Map))
            {
                Deck.bDragTouch=bTap;
                Deck.Drag=A::Map;
                Deck.DragX=Point.X;
                Deck.Swipe=0;
                Deck.MapOrigin=Deck.Destination;
                Deck.PreviewOrigin=Deck.PreviewLocked;
                Invoke(T);
            }
            else if (Deck.Targets.IsValidIndex(T) && Deck.Targets[T].Action==A::InspectOrbit && !Deck.Targets[T].Index && Deck.Inspector)
            {
                Deck.bDragTouch=bTap;
                Deck.Drag=A::InspectOrbit;
                Deck.Inspector->Previous=Point;
            }
            else if (Deck.Targets.IsValidIndex(T) && Deck.Targets[T].Action==A::BaseOrbit)
            {
                Deck.bDragTouch=bTap;
                Deck.Drag=A::BaseOrbit;
                Deck.BasePress=Point;
                Deck.bBaseMoved=false;
                Deck.DragX=Point.X;
            }
            else if (Deck.Targets.IsValidIndex(T) && Deck.Targets[T].Action==A::Rotate && Deck.Targets[T].Index==0)
            {
                Deck.bDragTouch=bTap;
                Deck.Drag=A::Rotate;
                Deck.DragX=Point.X;
            }
            else if (Deck.Targets.IsValidIndex(T) && Deck.Targets[T].Index==-3 &&
                (Deck.Targets[T].Action==A::Altitude || Deck.Targets[T].Action==A::Music || Deck.Targets[T].Action==A::Effects || Deck.Targets[T].Action==A::Dialogue))
            {
                Deck.bDragTouch=bTap;
                Deck.Drag=Deck.Targets[T].Action;
                DragAt(Point);
            }
            else Invoke(T);
            return true;
        }
    }
    if (Deck.Page==P::Base && Deck.BaseTab==0)
    {
        const float Wheel=PC.GetInputAnalogKeyState(EKeys::MouseWheelAxis);
        if (Wheel!=0) DeckAction(A::BaseCamera,Wheel>0?1:-1);
    }
    if (Deck.Page==P::Inspection && Deck.Inspector)
    {
        const float Wheel=PC.GetInputAnalogKeyState(EKeys::MouseWheelAxis);
        if (Wheel!=0) DeckAction(A::InspectZoom,Wheel>0?1:-1);
        if (PC.WasInputKeyJustPressed(EKeys::PageUp)) DeckAction(A::InspectStep,-1);
        if (PC.WasInputKeyJustPressed(EKeys::PageDown)) DeckAction(A::InspectStep,1);
        if (PC.WasInputKeyJustPressed(EKeys::Q)) DeckAction(A::InspectOrbit,-30);
        if (PC.WasInputKeyJustPressed(EKeys::E)) DeckAction(A::InspectOrbit,30);
        if (PC.WasInputKeyJustPressed(EKeys::R)) DeckAction(A::InspectReset);
    }
    if (Deck.bKeyboard && Deck.Targets.IsValidIndex(Deck.Focus))
    {
        const auto Selected=Deck.Targets[Deck.Focus];
        if (Selected.Action==A::Altitude || Selected.Action==A::Effects || Selected.Action==A::Music || Selected.Action==A::Dialogue)
        {
            if (PC.WasInputKeyJustPressed(EKeys::Left)) {DeckAction(Selected.Action,-1); return true;}
            if (PC.WasInputKeyJustPressed(EKeys::Right)) {DeckAction(Selected.Action,-2); return true;}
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
        else if (Deck.Page==P::Maps) DeckAction(A::Start);
        else if (Deck.Page==P::Classes) DeckAction(A::Apply);
        else DeckAction(A::Home);
        return true;
    }
    if (Deck.Page==P::Home)
    {
        if (!Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::L)) DeckAction(A::CrewOpen);
        if (!Deck.bPaused && Deck.Page==P::Home && PC.WasInputKeyJustPressed(EKeys::M)) DeckAction(A::CrewOpen);
        if (!Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::C)) DeckAction(A::Classes);
        if (PC.WasInputKeyJustPressed(EKeys::O)) DeckAction(A::Options);
        if (PC.WasInputKeyJustPressed(EKeys::I)) DeckAction(A::Stash);
        if (!Deck.bPaused && PC.WasInputKeyJustPressed(EKeys::T)) DeckAction(A::Range);
    }
    if (Deck.Page==P::Stash && !Deck.ItemOrder.IsEmpty())
    {
        const float Wheel=PC.GetInputAnalogKeyState(EKeys::MouseWheelAxis);
        const int32 Dir=Wheel>0 || PC.WasInputKeyJustPressed(EKeys::PageUp)?-1:
            Wheel<0 || PC.WasInputKeyJustPressed(EKeys::PageDown)?1:0;
        if (Dir)
        {
            const int32 Pos=Deck.ItemOrder.IndexOfByKey(Deck.Item);
            DeckAction(A::PickItem,Deck.ItemOrder[FMath::Clamp(Pos+Dir*5,0,Deck.ItemOrder.Num()-1)]);
        }
    }
    if (Deck.Page==P::Classes || Deck.Page==P::Weapons || Deck.Page==P::Profile || Deck.Page==P::Stash || Deck.Page==P::Builds)
    {
        if (Deck.Page==P::Classes || Deck.Page==P::Weapons || Deck.Page==P::Stash || (Deck.Page==P::Profile && !Deck.bPortraits))
        {
            if (PC.WasInputKeyJustPressed(EKeys::Q)) DeckAction(A::Rotate,-30);
            if (PC.WasInputKeyJustPressed(EKeys::E)) DeckAction(A::Rotate,30);
        }
        const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        for (int32 I=0;I<static_cast<int32>(UE_ARRAY_COUNT(Numbers));++I)
            if (PC.WasInputKeyJustPressed(Numbers[I])) DeckAction(A::Role,I);
    }
    return true;
}
