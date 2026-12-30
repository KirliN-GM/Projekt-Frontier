#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierPlayerController.h"
#include "FrontierMenuSave.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "FrontierCareer.h"
#include "FrontierRecycle.h"
#include "FrontierWatch.h"
#include "FrontierRewards.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Input/HittestGrid.h"
#include "Layout/WidgetPath.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

// Development-only. No action dispatcher or keyboard bindings. The optional
// advanced character uses the isolated B7 loadout, never a player's career.
struct FFrontierTouchAudit
{
    using A=FrontierDeck::EAction;
    using C=FrontierTouch::EControl;
    struct FStep { A Action; int32 Choice; };
    enum { Any=-99, Pad=100, Bench=200, Skip=300, Finish=301, DialogConfirm=302, DialogCancel=303, Fixture=304,
        Disconnect, Rejoin, AskLeave, CancelLeave, Resume, Die1, Die2, Die3, Next, Prev, Status, Watch, CrewEnd,
        Side, Main, Use, Help, Close, Key0=340, Defeat=360, Retry, Reward, Reveal, WearArmor, WearAgain, WearGun, ShipEnd, PrivateRoom, JoinedRoom,
        NameSpace, NamePunctuation, NameAccepted, SwipeNext, SwipePrev, ModesSummary, SurvivalArrival, LegacyCampaign,
        SurvivalLoss, SurvivalChoice, SurvivalReturned, WearNext, WearArrival,
        NameSetup, NameCancel, NameBadEdit, NameRename, NameRecase, NameRestore, NameCheck };
    FGuid NickOwner;
    int64 NickCareerRevision=0;
    bool NickRestart=false;
    TArray<FStep> Route;
    TSet<int32> Actions, Pages, Entries, Triggered;
    int32 Cursor=0, Taps=0, Samples=0, Errors=0, Blocked=0, Windows=0;
    int32 Target=INDEX_NONE, SliderTap=0, SwipeFrame=0, Swipes=0;
    int32 Selection=0, Format=0, Transfer=0, SwipeCard=0;
    int64 ChestRevision=0;
    TSet<int32> SoloCards, TeamCards, LockedCards, Formats;
    bool Modes=false, Migrated=false;
    // OpenLevel replaces the pawn and all touchscreen state. Only the test process
    // tracks the previous run identity and which post-defeat action it sent.
    inline static int32 SurvivalAttempts=0;
    inline static FGuid PreviousAttempt, WearOwner;
    inline static FString WearPrimary, WearPiece;
    inline static int32 WearRole=INDEX_NONE;
    FVector2D SwipeOrigin=FVector2D::ZeroVector;
    C Control=C::None;
    bool Inset=false, Done=false, Slate=false, Extended=false, Holding=false;
    FVector2D HeldPoint=FVector2D::ZeroVector;
    FFrontierTouchAudit(bool Ship,bool Team,bool Survival)
    {
        Inset=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchInset"));
        Slate=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchSlate"));
        Extended=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchCareer"));
        const auto Push=[&](A Key,int32 Choice=Any) { Route.Add(FStep{Key,Choice}); };
        const auto Panel=[&](int32 Key) { Push(A::None,Key); };
        const auto Action=[&](C Key) { Panel(Pad+int32(Key)); };
        Modes=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchModes"));
        const auto TeamBoard=[&]()
        {
            Push(A::CrewOpen,0); Push(A::TeamMaps); Push(A::Map,1); Push(A::Start);
        };
        const auto ExitBoard=[&]() { Push(A::CrewBack); Push(A::Home); Push(A::Home); };
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchNick")))
        {
            NickRestart=FParse::Param(FCommandLine::Get(),TEXT("FrontierNickRestart"));
            Panel(NameSetup);
            Push(A::Profile); Push(A::Nick);
            if(NickRestart) Panel(NameRestore);
            else
            {
                Panel(NameAccepted);
                Push(A::Nick); Panel(NameCancel);
                Push(A::Nick); Panel(NameBadEdit); Panel(NameRename);
                Push(A::Home); Push(A::Options); Push(A::Account,0);
                Push(A::Nick); Panel(NameRecase);
            }
            Panel(NameCheck);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchPrivate")))
        {
            TeamBoard(); Panel(PrivateRoom); Push(A::CrewJoin);
            for(int32 I=0;I<10;++I) { Push(A::CrewDigit,I); Push(A::CrewDigit,-1); }
            for(int32 I:{8,2,4}) Push(A::CrewDigit,I);
            Push(A::CrewPin); Panel(JoinedRoom); Push(A::CrewLeave); ExitBoard();
            Push(A::Quit); Push(A::Confirm);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchCrew")))
        {
            if(!Team)
            {
                Push(A::CrewOpen,0); Push(A::TeamMaps); Push(A::Browse,1); Push(A::Map,4);
                Push(A::Start); Push(A::CrewNew);
                Push(A::CrewCreate); Push(A::CrewInvite); Push(A::CrewOffer,2); Push(A::CrewOffer,-3);
                Push(A::CrewBack); Push(A::CrewStart);
            }
            else
            {
                Panel(Skip); Action(C::Menu);
                for(int32 I=Disconnect;I<=CrewEnd;++I) Panel(I);
            }
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchShip")))
        {
            if(WearOwner.IsValid()) { Panel(Skip); Panel(WearArrival); }
            else if(!Ship) { Push(A::CrewOpen,0); Push(A::Maps); Push(A::Map,1); Push(A::Start); }
            else
            {
                Panel(Skip);
                for(int32 I:{Side,Main})
                {
                    Panel(I); Panel(Use);
                    for(int32 K=0;K<(I==Side?4:6);++K) Panel(Key0+K);
                    Panel(Help); Panel(Close);
                }
                for(int32 I=Defeat;I<=ShipEnd;++I) Panel(I);
                Panel(WearNext);
            }
            return;
        }
        if(Modes && (Survival || SurvivalAttempts))
        {
            if(Survival)
            {
                Panel(SurvivalArrival); Panel(SurvivalLoss); Panel(SurvivalChoice);
            }
            else Panel(SurvivalReturned);
            return;
        }
        // Verify each branch on a new account before the advanced equipment fixture.
        Push(A::CrewPvP);
        for(int32 Mode:{1,2,3,4,0}) Push(A::ArenaMode,Mode);
        for(int32 Size:{1,3,5}) { Push(A::Format,Size); Push(A::CrewBack); }
        Push(A::Home); Push(A::CrewOpen,1); Push(A::Home); // Footer shortcut is not the artwork.
        Push(A::CrewOpen,0); Push(A::Survival); Push(A::Home);
        for(A Mode:{A::Maps,A::TeamMaps})
        {
            Push(Mode);
            Panel(SwipeNext); Panel(SwipePrev);
            for(int32 Position=1;Position<=FrontierMissions::Count;++Position)
            {
                if(Position>1 && Position%3==1) Push(A::Browse,1);
                const int32 Mission=FrontierMissions::Id(Position);
                Push(A::Map,Mission);
                if(Mission==1 || Mission==FrontierMissions::Last)
                {
                    Push(A::Briefing); Push(A::Briefing);
                }
            }
            if(Mode==A::TeamMaps) { Push(A::Start); ExitBoard(); }
            else
            {
                for(int32 I=0;I<(FrontierMissions::Count-1)/3;++I) Push(A::Browse,-1);
                Push(A::Map,1); Push(A::Home);
            }
        }
        Panel(ModesSummary);
        if(Modes)
        {
            Push(A::CrewOpen,0); Push(A::Survival); Push(A::Deploy);
            return;
        }
        const auto Dialog=[&](A Key)
        {
            if(Slate) { Push(Key); Panel(DialogConfirm); Panel(DialogCancel); }
        };
        Push(A::Track,1); Push(A::Track,-1); Push(A::Options);
        for(int32 I:{0,1,3,2}) Push(A::Quality,I);
        for(A Key:{A::Adaptive,A::Rate,A::Meter,A::Battery,A::Mute,A::Mute,A::AimPriority,
            A::CrewReplies,A::Language,A::Camera}) Push(Key);
        for(A Key:{A::Music,A::Effects,A::Dialogue}) for(int32 I:{-3,-1,-2}) Push(Key,I);
        for(int32 I:{0,1,2}) Push(A::PilotVoice,I);
        Push(A::VoiceSample); Push(A::AimMode,1); Push(A::Sticks);
        for(int32 I:{1,10,11,12,13,14,2,15,16,17,18,19,20,3,15,16,17,18,19,20,
            0,4,5,6,7,9}) Panel(I);
        Push(A::Sticks); Panel(8);
        if(Slate) Push(A::Language);
        Push(A::Controls); Push(A::Swap);
        for(int32 I:{-3,-3,-3,-1,-2,0}) Push(A::Altitude,I);
        Push(A::Options);
        if(Slate) Push(A::Language);
        Push(A::AimMode,0); Push(A::Account,0);
        Push(A::Links); Push(A::Links); Dialog(A::Nick);
        if(Slate) { Push(A::Nick); Panel(NameSpace); Panel(NamePunctuation); Panel(NameAccepted); }
        Push(A::Account,1); Push(A::Read,1); Push(A::Remove); Push(A::Remove);
        Push(A::Remove); Push(A::ConfirmRemove);
        Push(A::Account,2); Push(A::Read,0); Push(A::Account,3); Push(A::AccountPage,1);
        Push(A::Account,4); Push(A::Account,5); Push(A::Topic,1); Dialog(A::Describe); Push(A::Submit);
        Push(A::Options); Push(A::Home);
        Push(A::Quit); Push(A::Home);
        Push(A::Profile); Push(A::Import); Push(A::ImportConfirm); Push(A::Profile); Push(A::Home);
        if(Extended) Panel(Fixture);
        Push(A::Base); Push(A::BaseCamera,1); Push(A::BaseCamera,2); Push(A::BaseCamera,-2);
        Push(A::BaseCamera,-1); Push(A::BaseCamera,0);
        Push(A::BaseOrbit,0);
        if(Extended) Push(A::BaseService,0); else Push(A::BaseClose);
        Push(A::BaseSite,3);
        if(Extended) { Push(A::BaseScan,1); Push(A::BaseScan,-1); }
        Push(A::BaseClose); Push(A::BaseSite,2);
        if(Extended) Push(A::Develop); else Push(A::BaseClose);
        Push(A::BaseTab,1); Push(A::BaseRole,5); Push(A::BaseRole,3); Push(A::BaseSlot,0);
        if(Extended) Push(A::Research);
        Push(A::BaseTab,2);
        if(Extended)
        {
            Push(A::RaidStart); Push(A::RaidLane,1); Push(A::RaidRepair); Push(A::RaidBoost); Push(A::RaidShield);
            Push(A::RaidClaim);
        }
        Push(A::Home);
        Push(A::Storage);
        if(Extended) { Push(A::Inbound,1); Push(A::Outbound,1); Push(A::Exchange); }
        Push(A::RecycleOpen);
        for(int32 Bit:{FrontierRecycle::Enabled,FrontierRecycle::Weapons,FrontierRecycle::Armor,
                       FrontierRecycle::Armor,FrontierRecycle::Common,FrontierRecycle::Uncommon,
                       FrontierRecycle::Rare,FrontierRecycle::IncludeEqual,FrontierRecycle::KeepTwo})
            Push(A::RecycleFlag,Bit);
        Push(A::RecycleSave);
        Push(A::RecycleOpen); Push(A::RecycleFlag,FrontierRecycle::Enabled); Push(A::RecycleSave);
        Push(A::Home); Push(A::Profile); Push(A::Portraits); Push(A::Face,8);
        Push(A::Details,1); Push(A::Details,2);
        if(Extended) Push(A::Talent,0);
        Push(A::Details,0); if(Extended) Push(A::FieldKit); Push(A::Slot,0); Push(A::Home);
        Push(A::Builds); Push(A::BuildSlot,1); Push(A::BuildRequest,1); Push(A::BuildConfirm); Push(A::Home); Push(A::Home);
        Push(A::Guide);
        for(int32 I=2;I<=FrontierMissions::Last;++I) if(FrontierMissions::Playable(I))Push(A::GuideMap,I);
        for(int32 I=0;I<26;++I) Push(A::Entry,I);
        for(int32 I=42;I<48;++I) Push(A::Entry,I);
        for(int32 I=26;I<=40;++I) Push(A::Entry,I);
        for(int32 I=48;I<=52;++I) Push(A::Entry,I);
        Push(A::Home); Push(A::Classes);
        for(int32 I=0;I<6;++I) Push(A::Role,I);
        Push(A::SuitZoom); Push(A::SuitZoom); Push(A::Dossier,0); Push(A::Dossier,0);
        Push(A::Role,3); Push(A::Apply); Push(A::Weapons);
        Push(A::InspectWeapon); Push(A::InspectKind,6); Push(A::InspectGrade,4);
        Push(A::InspectZoom,1); Push(A::InspectPan); Push(A::InspectOrbit,30);
        Push(A::InspectStep,1); Push(A::InspectReset); Push(A::Home); Push(A::Home);
        if(Extended)
        {
            Push(A::Profile); Push(A::Slot,0); Push(A::Fit); Push(A::PickItem,3); Push(A::Secondary);
            Push(A::Favorite); Push(A::Favorite); Push(A::Bench);
            Push(A::Recipe,1); Push(A::Variant,2); Push(A::Recipe,2); Push(A::Variant,1);
            Push(A::ConfirmWork); Push(A::CommitWork);
            Push(A::Home); Push(A::Home);
            Push(A::Slot,16); Push(A::Equip); Push(A::Equip); Push(A::Home); Push(A::Home);
        }
        else
        {
            Push(A::Stash); Push(A::PickItem,3); Push(A::Bench); Push(A::Home); Push(A::Home);
        }
        Push(A::Stash); Push(A::RecycleOpen); Push(A::RecycleFlag,FrontierRecycle::Enabled); Push(A::Home);
        Push(A::Rotate,30); Push(A::Collection); Push(A::Fit); Push(A::Filter);
        Push(A::Rarity); Push(A::Sort); Push(A::Collection); Push(A::Home);
        TeamBoard(); Push(A::CrewLoot); Push(A::CrewBack);
        Push(A::CrewNew); Push(A::CrewMap,1); Push(A::CrewLock,1);
        for(int32 I:{0,0,7}) Push(A::CrewDigit,I);
        Push(A::CrewCreate); Push(A::CrewChoose,5); Push(A::CrewBoard); Push(A::CrewJoin);
        Push(A::CrewInvite); Dialog(A::CrewNick); Push(A::CrewOffer,2); Push(A::CrewBack);
        Push(A::CrewKick,2);
        Push(A::CrewLeave); ExitBoard();
        Push(A::Range);
        for(int32 I=2;I<=14;++I) Panel(Bench+I);
        Panel(Bench+1);
        Panel(LegacyCampaign); Push(A::Start); Push(A::Maps);
        for(int32 I=0;I<4;++I) Push(A::Browse,1);
        Push(A::Map,15); Push(A::Briefing); Push(A::Briefing);
        Push(A::Start); Panel(Skip);
        if(Extended) Action(C::Weapon);
        for(C Key:{C::Left,C::Right,C::Fire,C::Reload,C::Jump,C::Dodge,C::Power,C::KitLeft,C::KitMiddle,
            C::KitRight,C::Camera,C::Menu}) Action(Key);
        Push(A::Leave); Push(A::Home); Push(A::Resume);
        Action(C::Settings); if(Slate) Push(A::Language);
        Push(A::Controls); Push(A::Swap); Push(A::Options); Push(A::AimMode,1); Push(A::Resume); Action(C::Fire); Panel(Finish);
    }
};

void AFrontierPilot::AuditTouchHit(int32 Index)
{
    if(Index==INDEX_NONE || Index!=TouchAudit->Target) { ++TouchAudit->Errors; return; }
    TouchAudit->Target=INDEX_NONE;
    if(Deck.Page==FrontierDeck::EPage::Exit && Deck.Targets[Index].Action==FrontierDeck::EAction::Confirm)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH exit-confirm taps=%d probes=%d errors=%d slate=%d"),
            TouchAudit->Taps,TouchAudit->Samples,TouchAudit->Errors,int32(TouchAudit->Slate));
    }
}

void AFrontierPilot::AuditTouchControl()
{
    if(TouchAudit->Control!=FrontierTouch::EControl::None && Pads.Held(TouchAudit->Control))
        TouchAudit->Control=FrontierTouch::EControl::None;
}

bool AFrontierPilot::AuditTouch()
{
    using Q=FFrontierTouchAudit;
    using A=Q::A;
    using C=Q::C;
    using P=FrontierDeck::EPage;
    if(!TouchAudit) TouchAudit=MakeShared<Q>(Shared->bShip,CoopSize()>0,Shared->Survival.Active);
    auto& QA=*TouchAudit;
    if(QA.Done) return false;
    if(!QA.Route.IsValidIndex(QA.Cursor)) return true;
    if(MenuHold>0) { --MenuHold; return true; }
    if(++MenuFrame<7) return true;
    const auto Step=QA.Route[QA.Cursor];
    const int32 Id=Step.Choice;
    if(Id==Q::Skip && MenuFrame<17) return true;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_TOUCH FAIL step=%d page=%d wanted=%d:%d priorTarget=%d priorPad=%d reason=%s"),
            QA.Cursor,int32(Deck.Page),int32(Step.Action),Id,QA.Target,int32(QA.Control),Why);
        QA.Done=true;
        FPlatformMisc::RequestExit(false);
        return false;
    };
    if(!FrontierMobile::Enabled() || !bMenuProbe || !Preferences || Deck.bSaveError)
        return Fail(TEXT("mobile fixture"));
    if(QA.Target!=INDEX_NONE || QA.Control!=C::None) return Fail(TEXT("previous touch not dispatched"));
    auto* PC=Cast<AFrontierPlayerController>(GetController());
    auto* Client=GetWorld()->GetGameViewport();
    if(!PC || !Client || !Client->Viewport) return Fail(TEXT("no local viewport"));
    int32 W=0,H=0;
    const FFrontierSurface InputSurface(*PC,W,H);
    // Construct taps independently of the transform read by the controller.
    const FVector2D Offset=QA.Inset?FVector2D(64,21):FVector2D::ZeroVector;
    const FIntPoint Raw=Client->Viewport->GetSizeXY();
    if(!InputSurface.Origin.Equals(Offset,.05) || W!=Raw.X-(QA.Inset?80:0) || H!=Raw.Y-(QA.Inset?32:0))
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_TOUCH canvas=%dx%d at %.2f %.2f raw=%dx%d"),W,H,InputSurface.Origin.X,InputSurface.Origin.Y,Raw.X,Raw.Y);
        return Fail(TEXT("wrong canvas"));
    }
    const auto HasButton=[&](A Action,int32 Choice=Q::Any)
    {
        return Deck.Targets.ContainsByPredicate([&](const FrontierDeck::FTarget& T)
        {
            return T.Action==Action && (Choice==Q::Any || Choice==T.Index);
        });
    };
    if(QA.Selection)
    {
        // Check the actual selection and the launch affordance on the NEXT draw.
        const int32 Mission=QA.Selection;
        const bool Available=Deck.bTeamMaps || QA.Migrated || Mission==1;
        if(!Deck.bOpen || Deck.Page!=P::Maps || Deck.bTravel ||
            (Available?(Deck.Destination!=Mission || Deck.PreviewLocked!=0):
                (Deck.PreviewLocked!=Mission || Deck.Destination!=1)) ||
            !FrontierMissions::Playable(Mission) || HasButton(A::Start)!=Available ||
            (!Deck.bTeamMaps && (!Career || Career->SoloUnlocked(Mission)!=Available)))
            return Fail(TEXT("mission selection, lock or launch control"));
        (Deck.bTeamMaps?QA.TeamCards:QA.SoloCards).Add(Mission);
        if(!Available) QA.LockedCards.Add(Mission);
        QA.Selection=0;
    }
    if(QA.Transfer)
    {
        if(!Deck.bOpen || Deck.Page!=P::Coop || Lobby.Mode!=ECrewUI::Board || Lobby.FromPvP ||
            Deck.bTravel || Lobby.Map!=QA.Transfer || !NetworkDesk || NetworkDesk->Directory.RoomOf(1))
            return Fail(TEXT("wrong team map or premature room"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH team board map=%d"),Lobby.Map);
        QA.Transfer=0;
    }
    if(QA.Format)
    {
        const int32 Expected=QA.Format==1?FrontierLocal::Duel:QA.Format*2;
        const bool Local=FParse::Param(FCommandLine::Get(),TEXT("FrontierLinkTouch"));
        if(!Deck.bOpen || Deck.Page!=P::Coop || !Lobby.FromPvP || Deck.bTravel ||
            Deck.RivalSize!=QA.Format || (Local && LinkFormat!=Expected) ||
            Lobby.Mode!=(Local?ECrewUI::Network:ECrewUI::Loot) || !NetworkDesk || NetworkDesk->Directory.RoomOf(1) ||
            HasButton(A::CrewConnect)!=Local || HasButton(A::CrewSize,2) || HasButton(A::CrewSize,3))
            return Fail(TEXT("wrong PvP format, preview or local controls"));
        QA.Formats.Add(QA.Format);
        QA.Format=0;
    }
    if(QA.SwipeCard)
    {
        if(!Deck.bOpen || Deck.Page!=P::Maps || Deck.bTravel || Deck.bBriefing || !HasButton(A::Map,QA.SwipeCard) ||
            HasButton(A::Map,QA.SwipeCard==1?4:1))
            return Fail(TEXT("swipe did not change page exactly once"));
        ++QA.Swipes;
        QA.SwipeCard=0;
    }
    if(Id==Q::ModesSummary)
    {
        if(QA.Errors || Deck.Page!=P::Home || !Deck.bOpen || Deck.bPaused || Deck.bTravel ||
            QA.SoloCards.Num()!=FrontierMissions::Count || QA.TeamCards.Num()!=FrontierMissions::Count ||
            QA.LockedCards.Num()!=FrontierMissions::Count-1 || QA.Formats.Num()!=3 || QA.Swipes!=4 ||
            !Career || !Career->IsTransientCareer() || Career->LastUnlockedMap()!=1)
            return Fail(TEXT("incomplete coverage or campaign changed while browsing"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH MODES PASS solo=%d locked=%d team=%d formats=%d swipes=%d taps=%d probes=%d"),
            QA.SoloCards.Num(),QA.LockedCards.Num(),QA.TeamCards.Num(),QA.Formats.Num(),QA.Swipes,QA.Taps,QA.Samples);
        ++QA.Cursor;
        return true;
    }
    if(Id==Q::SurvivalArrival)
    {
        if(QA.Errors || !Shared->Survival.Active || Shared->MapId!=19 || Shared->Shuttle || CoopSize() ||
            Deck.bOpen || Deck.bTravel || !PilotGear || PilotGear->Life<=0 || !Career || !Career->IsTransientCareer())
            return Fail(TEXT("survival travel or pilot"));
        if(Q::SurvivalAttempts>1 || !SoloRunId.IsValid() || Q::PreviousAttempt==SoloRunId ||
            Shared->Survival.Round || Shared->Survival.Paid || Shared->Survival.Kills ||
            Career->LastUnlockedMap()!=1 || Shared->bFinal)
            return Fail(TEXT("Survival relaunch identity or progress leak"));
        Q::PreviousAttempt=SoloRunId;
        ++Q::SurvivalAttempts;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH survival entered=%d"),Q::SurvivalAttempts);
        FScreenshotRequest::RequestScreenshot(false);
        ++QA.Cursor; MenuHold=4;
        return true;
    }
    if(Id==Q::SurvivalLoss)
    {
        if(!Career || !Career->IsTransientCareer() || !Shared->Survival.Active || PilotGear->Life<=0 ||
            Shared->Survival.Age<=0.f || Shared->bCleared)
            return Fail(TEXT("survival fixture unavailable or not advancing"));
        PilotGear->Life=0;
        ++QA.Cursor; MenuHold=3;
        return true;
    }
    if(Id==Q::SurvivalReturned)
    {
        if(Q::SurvivalAttempts!=2 || Deck.Page!=P::Home || !Deck.bOpen || Deck.bPaused || Deck.bTravel ||
            Shared->Survival.Active || Shared->Shuttle || !HasButton(A::CrewPvP) || !HasButton(A::CrewOpen) ||
            !Career || !Career->IsTransientCareer() || Career->LastUnlockedMap()!=1)
            return Fail(TEXT("Survival return to main menu"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH PASS raw=%dx%d inset=%d survival=19 retry=1 menu=1 slate=%d dialogButtons=0 career=0"),
            Raw.X,Raw.Y,int32(QA.Inset),int32(QA.Slate));
        QA.Done=true;
        FPlatformMisc::RequestExit(false);
        return false;
    }
    if(Id==Q::LegacyCampaign)
    {
        if(!Career || !Career->IsTransientCareer() || !Career->CompletePriorForTests() ||
            !Career->SoloUnlocked(15) || Shared->MapId!=15)
            return Fail(TEXT("legacy campaign fixture"));
        QA.Migrated=true;
        ++QA.Cursor;
        return true;
    }
    if(Id==Q::PrivateRoom || Id==Q::JoinedRoom)
    {
        if(!Career || !Career->IsTransientCareer() || !NetworkDesk || Deck.Page!=P::Coop)
            return Fail(TEXT("isolated lobby"));
        auto& Directory=NetworkDesk->Directory;
        if(Id==Q::PrivateRoom)
        {
            if(!Directory.Create(2,1,1,TEXT("824"))) return Fail(TEXT("private fixture"));
        }
        else if(!Directory.RoomOf(1) || Directory.RoomOf(1)!=Directory.RoomOf(2) ||
            Directory.Room(Directory.RoomOf(1)).Host!=2 || ActiveAccount()!=1)
            return Fail(TEXT("private lobby not joined"));
        else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH joined private room")); }
        ++QA.Cursor;
        MenuHold=2;
        return true;
    }
#if WITH_EDITOR && PLATFORM_WINDOWS
    if(Id==Q::NameSetup || Id==Q::NameCheck)
    {
        if(!UFrontierMenuSave::IsNicknameProbe() || !QA.Slate || !NetworkDesk || !Career ||
            Career->IsTransientCareer() || Career->IsReadOnly() || !Deck.bOpen || TextOverlay || QA.Errors)
            return Fail(TEXT("nickname sandbox"));
        if(Id==Q::NameSetup)
        {
            // Reserve a single synthetic receipt before editing a name. On the second
            // launch the old receipt must still belong to this exact account.
            using FrontierPersonalLoot::EClaim;
            const FGuid Receipt(20261230,17,1,1);
            if(!Career->EnsureSavedOwner() ||
                Career->SettleTraining(Career->OwnerId(),Receipt,RoleIndex,true,1,1)!=
                    (QA.NickRestart?EClaim::AlreadyClaimed:EClaim::Granted) ||
                (QA.NickRestart?!Preferences->Nick.Equals(TEXT("mIrA"),ESearchCase::CaseSensitive):!Preferences->Nick.IsEmpty()))
                return Fail(TEXT("nickname career or preference restart"));
            QA.NickOwner=Career->OwnerId();
            QA.NickCareerRevision=Career->CurrentRevision();
            ++QA.Cursor;
            return true;
        }
        const FString Required=QA.NickRestart?TEXT("7Łódź42"):TEXT("mIrA");
        const auto* SavedPreferences=UFrontierMenuSave::Read();
        const auto* SavedProfile=UFrontierCareer::Read();
        if(!HasButton(A::Nick) || !SavedPreferences || !SavedProfile ||
            !SavedPreferences->Nick.Equals(Required,ESearchCase::CaseSensitive) ||
            !NetworkDesk->Directory.Member(1).Name.Equals(Required,ESearchCase::CaseSensitive) ||
            SavedProfile->OwnerId()!=QA.NickOwner || Career->OwnerId()!=QA.NickOwner ||
            SavedProfile->CurrentRevision()!=QA.NickCareerRevision || Career->CurrentRevision()!=QA.NickCareerRevision ||
            SavedProfile->GetCredits()!=Career->GetCredits() || SavedProfile->GetCredits()<=0 ||
            SavedProfile->ForRole(RoleIndex).Experience!=Career->ForRole(RoleIndex).Experience ||
            SavedProfile->GetItems().Num()!=Career->GetItems().Num() || SavedProfile->GetMaterials()!=Career->GetMaterials())
            return Fail(TEXT("rename changed career, failed to persist or removed editor"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH NAME PASS restart=%d owner=1 receipt=1 lobby=1 taps=%d checks=%d"),
            int32(QA.NickRestart),QA.Taps,QA.Samples);
        QA.Done=true;
        FPlatformMisc::RequestExit(false);
        return false;
    }
#endif
    if(Id==Q::Fixture)
    {
        if(!Career || !Career->IsTransientCareer() || !Career->EquipTrial(3,1)) return Fail(TEXT("B7 trial"));
        // Unlock conditional construction, raid and talent controls. No
        // profile actions or mutations are allowed on a persistent career.
        Career->Tracks[4].Level=2;
        if(!Career->EnsureFieldKit()) return Fail(TEXT("level issue setup"));
        Career->SiteLevels={5,1,1,1,1,5};
        Career->Materials.Init(1000,6);
        // Fill all remaining slots, excluding issued equipment and starters
        // on the pilot's rack. Keep multiple stacks for the swap selector.
        Career->Shelves.Init(0,6);
        const int32 FreeSlots=FrontierBase::Capacity(Career->SiteLevels[1])-Career->StorageUsed();
        if (FreeSlots<2) return Fail(TEXT("warehouse setup"));
        for (int32 I=0;I<FreeSlots;++I) Career->Shelves[I%6]+=50;
        for(int32 I=0;I<2;++I)
        {
            auto Cargo=Career->Items[7+I];
            Cargo.RoleMask=Cargo.SideMask=0;
            Cargo.InstanceId=FString::Printf(TEXT("touch-box-%d"),I);
            Cargo.bPending=true;
            Career->Items.Add(Cargo);
        }
        Career->Credits=10000;
        RefreshLoadouts();
        ++QA.Cursor;
        return true;
    }
    auto* Viewport=Client->GetGameViewport();
    const auto Window=Client->GetWindow();
    const auto Widget=Client->GetGameViewportWidget();
    if(!Window || !Widget || !Viewport) return Fail(TEXT("game window missing"));
    const auto& Geometry=Widget->GetTickSpaceGeometry();
    const auto Absolute=[&](FVector2D Pixel)
    {
        return FVector2D(Geometry.LocalToAbsolute((Pixel+Offset)*FVector2D(Geometry.GetLocalSize())/FVector2D(Raw)));
    };
    auto PathAt=[&](FVector2D Desktop)
    {
        auto Path=Window->GetHittestGrid().GetBubblePath(Desktop,0.f,false);
        return FWidgetPath(MakeArrayView(Path));
    };
    const auto Packet=[&](int32 Finger,FVector2D Pos,ETouchType::Type Type,FVector2D Previous=FVector2D(-1.,-1.))
    {
        const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        const float Force=Type==ETouchType::Ended?0.f:1.f;
        if(!QA.Slate)
        {
            Client->InputTouch(Viewport,FTouchId(Device,ETouchIndex::Type(Finger)),Type,Pos+Offset,Force,FPlatformTime::Cycles64());
            return true;
        }
        const FVector2D Desktop=Absolute(Pos);
        const FPointerEvent Touch(Device,uint32(Finger),Desktop,Previous.X<0?Desktop:Absolute(Previous),Force,false);
        const FWidgetPath Path=PathAt(Desktop);
        if(!Path.IsValid() || !Touch.IsTouchEvent()) return false;
        auto& App=FSlateApplication::Get();
        if(Type==ETouchType::Began) return App.RoutePointerDownEvent(Path,Touch).IsEventHandled();
        if(Type==ETouchType::Moved) return App.RoutePointerMoveEvent(Path,Touch,false);
        return App.RoutePointerUpEvent(Path,Touch).IsEventHandled();
    };
    const bool RenameEdit=Id>=Q::NameCancel && Id<=Q::NameRestore;
    if(Id==Q::DialogConfirm || Id==Q::DialogCancel || (Id>=Q::NameSpace && Id<=Q::NameAccepted) || RenameEdit)
    {
        if(!TextOverlay) return Fail(TEXT("text dialog missing"));
        TArray<TSharedRef<SWidget>> Buttons;
        TSharedPtr<SEditableTextBox> NameInput;
        TFunction<void(TSharedRef<SWidget>)> Visit=[&](TSharedRef<SWidget> Node)
        {
            if(Node->GetType()==FName(TEXT("SEditableTextBox"))) { NameInput=StaticCastSharedRef<SEditableTextBox>(Node); return; }
            if(Node->GetType()==FName(TEXT("SButton"))) { Buttons.Add(Node); return; }
            if(auto* Children=Node->GetChildren())
                for(int32 I=0;I<Children->Num();++I) Visit(Children->GetChildAt(I));
        };
        Visit(TextOverlay.ToSharedRef());
        if(Buttons.Num()!=2) return Fail(TEXT("dialog buttons missing"));
        const auto OldName=Preferences->Nick;
        if(RenameEdit)
        {
            const FString Expected=Id==Q::NameRestore?TEXT("mIrA"):Id==Q::NameRecase?TEXT("Mira"):TEXT("7ŁÓdź2z");
            if(!NameInput || !QA.NickOwner.IsValid() || !OldName.Equals(Expected,ESearchCase::CaseSensitive) ||
                !NameInput->GetText().ToString().Equals(Id==Q::NameRename?TEXT("Bad Nick"):Expected,ESearchCase::CaseSensitive))
                return Fail(TEXT("rename did not prefill previously saved name or retain invalid draft"));
            const auto Value=Id==Q::NameCancel?TEXT("Discarded"):Id==Q::NameBadEdit?TEXT("Bad Nick"):
                Id==Q::NameRename?TEXT("Mira"):Id==Q::NameRecase?TEXT("mIrA"):TEXT("7Łódź42");
            NameInput->SetText(FText::FromString(Value));
        }
        else if(Id>=Q::NameSpace)
        {
            if(!NameInput || !Preferences->Nick.IsEmpty() || !NetworkDesk ||
                (!Career->IsTransientCareer() && !QA.NickOwner.IsValid()))
                return Fail(TEXT("nickname form"));
            const auto Value=Id==Q::NameSpace?TEXT("7Łódź 2"):Id==Q::NamePunctuation?TEXT("7Łódź_2"):TEXT("7ŁÓdź2z");
            NameInput->SetText(FText::FromString(Value));
        }
        const bool Cancel=Id==Q::DialogCancel || Id==Q::NameCancel;
        const auto& Button=Buttons[Cancel?0:1];
        const auto Box=Button->GetTickSpaceGeometry();
        const FVector2D Size=Box.GetLocalSize();
        for(double X:{2.,Size.X*.5,Size.X-2.})
        for(double Y:{2.,Size.Y*.5,Size.Y-2.})
        {
            ++QA.Samples;
            if(!PathAt(Box.LocalToAbsolute(FVector2D(X,Y))).ContainsWidget(&Button.Get()))
                return Fail(TEXT("dialog hit test"));
        }
        const FVector2D Local=Geometry.AbsoluteToLocal(Box.LocalToAbsolute(Size-FVector2D(2,2)));
        const FVector2D Pos=Local*FVector2D(Raw)/FVector2D(Geometry.GetLocalSize())-Offset;
        if(!Packet(0,Pos,ETouchType::Began) || !Packet(0,Pos,ETouchType::Ended) ||
            (Cancel || Id==Q::NameAccepted || (RenameEdit && Id!=Q::NameBadEdit))==TextOverlay.IsValid())
            return Fail(TEXT("dialog validation or cancel"));
        if(RenameEdit)
        {
            const FString Wanted=Id==Q::NameRename?TEXT("Mira"):Id==Q::NameRecase?TEXT("mIrA"):
                Id==Q::NameRestore?TEXT("7Łódź42"):OldName;
            if(Deck.bSaveError || !Preferences->Nick.Equals(Wanted,ESearchCase::CaseSensitive) ||
                !NetworkDesk->Directory.Member(1).Name.Equals(Wanted,ESearchCase::CaseSensitive) ||
                !UFrontierMenuSave::Read()->Nick.Equals(Wanted,ESearchCase::CaseSensitive))
                return Fail(TEXT("rename validation, persistence or lobby"));
        }
        if(Id==Q::NameAccepted)
        {
            if(Deck.bSaveError || !Preferences->Nick.Equals(TEXT("7ŁÓdź2z"),ESearchCase::CaseSensitive) ||
                !NetworkDesk->Directory.Member(1).Name.Equals(Preferences->Nick,ESearchCase::CaseSensitive))
                return Fail(TEXT("nickname spelling or lobby"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH nickname PASS invalid=2 accepted=1 lobby=1"));
        }
        ++QA.Windows;
        ++QA.Taps;
        ++QA.Cursor;
        MenuHold=2;
        return true;
    }
    const auto Scan=[&](const FBox2D& Rect,const auto& Test)
    {
        const auto Mid=Rect.GetCenter();
        for(double X:{Rect.Min.X+1.,Mid.X,Rect.Max.X-1.})
            for(double Y:{Rect.Min.Y+1.,Mid.Y,Rect.Max.Y-1.})
            {
                ++QA.Samples;
                const auto Screen=FVector2D(X,Y)+Offset;
                const FVector2D Pixel=Screen-InputSurface.Origin;
                if(Pixel.X<0 || Pixel.X>=W || Pixel.Y<0 || Pixel.Y>=H || !Test(Pixel) ||
                    (QA.Slate && !PathAt(Absolute(Pixel)).ContainsWidget(Widget.Get())))
                {
                    if(QA.Errors++<8)
                        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_TOUCH uncovered step=%d page=%d xy=%.2f %.2f"),QA.Cursor,int32(Deck.Page),X,Y);
                }
            }
    };
    FVector2D Point=FVector2D::ZeroVector;
    bool Photo=false;
    const auto Aim=[&](const FBox2D& Rect)
    {
        return FVector2D((QA.Cursor&1)?Rect.Min.X+2:Rect.Max.X-2,(QA.Cursor&2)?Rect.Min.Y+2:Rect.Max.Y-2);
    };
    if(Deck.bOpen && !Range.Active()) QA.Pages.Add(int32(Deck.Page));
    if(Id==Q::SwipeNext || Id==Q::SwipePrev)
    {
        // A real held contact across frames, from the middle card across its edge.
        // Never inject navigation actions in place of finger movement.
        if(!Deck.bOpen || Deck.Page!=P::Maps || Deck.bTravel || Deck.bBriefing)
            return Fail(TEXT("map carousel unavailable"));
        const FrontierDeck::FLayout Layout(W,H);
        if(!QA.SwipeFrame)
        {
            const int32 Middle=Id==Q::SwipeNext?2:5;
            const int32 Target=Deck.Targets.IndexOfByPredicate([&](const FrontierDeck::FTarget& T)
            {
                return T.Action==A::Map && T.Index==Middle;
            });
            if(Target==INDEX_NONE || Deck.Hit(Deck.Targets[Target].Rect.GetCenter())!=Target)
                return Fail(TEXT("middle card missing or occluded"));
            QA.Target=Target;
            QA.SwipeOrigin=Layout.Offset+Deck.Targets[Target].Rect.GetCenter()*Layout.Scale;
        }
        const int32 Frame=QA.SwipeFrame++;
        const FVector2D Delta((Id==Q::SwipeNext?-125.:125.)*Layout.Scale,0.);
        const auto Stage=Frame==0?ETouchType::Began:Frame==4?ETouchType::Ended:ETouchType::Moved;
        if(!Packet(2,QA.SwipeOrigin+Delta*double(FMath::Min(Frame,3)),Stage,QA.SwipeOrigin+Delta*double(FMath::Max(Frame-1,0))))
            return Fail(TEXT("swipe contact"));
        // The controller may latch the press only on the following input tick.
        if(Stage==ETouchType::Began) MenuHold=1;
        if(Stage==ETouchType::Ended)
        {
            QA.SwipeCard=Id==Q::SwipeNext?4:1;
            QA.SwipeFrame=0;
            ++QA.Cursor;
            MenuHold=2;
        }
        return true;
    }
    if(Step.Action!=A::None)
    {
        if(!Deck.bOpen || Range.Active() || Deck.Page==P::Sticks) return Fail(TEXT("deck unavailable"));
        if((Step.Action==A::RaidRepair && !Deck.Raid.Done() && Deck.Raid.Health==Deck.Raid.Stats.Health) ||
            (Step.Action==A::RaidClaim && !Deck.Raid.Done())) return true;
        const FrontierDeck::FLayout Layout(W,H);
        const auto Rect=[&](const FrontierDeck::FTarget& T)
        {
            return FBox2D(Layout.Offset+T.Rect.Min*Layout.Scale,Layout.Offset+T.Rect.Max*Layout.Scale);
        };
        if(Step.Action==A::Altitude && (Id==-3 || Id==-1) && QA.SliderTap>0)
        {
            constexpr float Expected[]={900.f,1400.f,1150.f};
            if(QA.SliderTap>3 || FMath::Abs(Preferences->TopCameraCm-Expected[QA.SliderTap-1])>1.5f)
                return Fail(TEXT("camera slider position failed"));
        }
        if(Deck.Page==P::Controls && Step.Action==A::Options && Preferences->TopCameraCm!=UFrontierMenuSave::DefaultTopCm)
            return Fail(TEXT("camera reset failed"));
        if(Step.Action==A::BaseService && Id==0 && (!Deck.bSiteOpen || Deck.BaseSite!=0)) return Fail(TEXT("command pick failed"));
        int32 Index=INDEX_NONE;
        for(int32 K=0;K<Deck.Targets.Num();++K)
        {
            const auto& T=Deck.Targets[K];
            if(T.Action==Step.Action && (Id==Q::Any || T.Index==Id) && Index==INDEX_NONE) Index=K;
            QA.Actions.Add(int32(T.Action));
            const bool Backdrop=T.Action==A::BaseOrbit || (T.Action==A::Rotate && !T.Index) || (T.Action==A::InspectOrbit && !T.Index) ||
                (T.Action==A::Dossier && T.Index==1);
            Scan(Rect(T),[&](FVector2D Pixel)
            {
                const int32 Found=Deck.Hit(Layout.ToDeck(Pixel));
                if(Found==K) return true;
                if(Backdrop && Found>K) { ++QA.Blocked; return true; }
                if(QA.Errors<8) UE_LOG(LogTemp,Warning,TEXT("FRONTIER_TOUCH target=%d:%d hit=%d index=%d"),int32(T.Action),T.Index,Found,K);
                return false;
            });
        }
        if(Index==INDEX_NONE)
        {
            for(const auto& Button:Deck.Targets)
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH available=%d:%d"),int32(Button.Action),Button.Index);
            return Fail(TEXT("missing target"));
        }
        if(Deck.Page==P::Home && (HasButton(A::Maps) || HasButton(A::TeamMaps) ||
            HasButton(A::CrewOpen,0)==Deck.bPaused || HasButton(A::CrewPvP,0)==Deck.bPaused))
            return Fail(TEXT("home mode controls or pause leakage"));
        if(Deck.Page==P::PvE && (!HasButton(A::Maps) || !HasButton(A::TeamMaps) || !HasButton(A::Survival)))
            return Fail(TEXT("missing PvE mode"));
        if(Deck.Page==P::Versus && (!HasButton(A::Format,1) || !HasButton(A::Format,3) || !HasButton(A::Format,5)))
            return Fail(TEXT("missing PvP format"));
        if(Deck.Page==P::Endless && !HasButton(A::Deploy)) return Fail(TEXT("missing survival launch"));
        if(Deck.RecycleRevision>=0 && HasButton(A::RecycleSave)!=FrontierRecycle::Valid(Deck.RecycleDraft))
            return Fail(TEXT("invalid recycle toggle state"));
        if(Deck.Page==P::Stash && Step.Action==A::Rotate && (Career->AutoRecycleRules() & FrontierRecycle::Enabled))
            return Fail(TEXT("automatic recycling remained enabled after cancellation"));
        if(Deck.Page==P::Maps && !Deck.bBriefing)
        {
            // Validate every visible card, including the sparse final page.
            TSet<int32> Visible;
            for(const auto& Button:Deck.Targets)
            {
                if(Button.Action!=A::Map) continue;
                if(!FrontierMissions::Playable(Button.Index) || Visible.Contains(Button.Index) ||
                    (FrontierMissions::Ordinal(Button.Index)-1)/3!=Deck.MapPage())
                    return Fail(TEXT("duplicate, misplaced or retired mission in picker"));
                Visible.Add(Button.Index);
            }
            if(Visible.Num()!=FMath::Min(3,FrontierMissions::Count-3*Deck.MapPage()))
                return Fail(TEXT("wrong map count on page"));
            if(Step.Action==A::Map) QA.Selection=Id;
            if(Step.Action==A::Start && Deck.bTeamMaps) QA.Transfer=Deck.Destination;
        }
        if(Step.Action==A::Format) QA.Format=Id;
        if(Step.Action==A::CrewStart || Step.Action==A::Deploy || Step.Action==A::Start)
        {
            if(QA.Errors) return Fail(TEXT("touch coverage before travel"));
            if(Step.Action==A::CrewStart && (!NetworkDesk ||
                NetworkDesk->Directory.Room(NetworkDesk->Directory.RoomOf(1)).Map!=4))
                return Fail(TEXT("co-op creation lost selected map"));
        }
        QA.Target=Index;
        QA.Triggered.Add(int32(Step.Action));
        if(Step.Action==A::BaseOrbit)
        {
            // Tap the facade itself, well below its floating icon.
            const FVector2D Mid=Rect(Deck.Targets[Index]).GetCenter();
            Point=Mid-FVector2D(0.,22.*Layout.Scale);
            if(Deck.Hit(Layout.ToDeck(Point))!=Index) return Fail(TEXT("3D picking obscured"));
        }
        else if(Step.Action==A::Altitude && Id==-3)
        {
            const FBox2D Track=Rect(Deck.Targets[Index]);
            Point=Track.GetCenter();
            if(QA.SliderTap==0) Point.X=Track.Min.X+2.;
            if(QA.SliderTap==1) Point.X=Track.Max.X-2.;
            ++QA.SliderTap;
        }
        else Point=Aim(Rect(Deck.Targets[Index]));
        Photo=Step.Action==A::Swap || QA.Cursor==0 || (QA.NickOwner.IsValid() && Step.Action==A::Nick) ||
            (Step.Action==A::RecycleSave && (Deck.RecycleDraft & FrontierRecycle::Enabled)) ||
            (QA.Modes && ((Step.Action==A::Format && Id==1) || Step.Action==A::Survival || Step.Action==A::Deploy ||
            (Step.Action==A::Map && (Id==2 || Id==17 || Id==21)))) || (Step.Action==A::Quality && Id==0) || (Step.Action==A::Entry && Id==43);
    }
    else if(Id<Q::Pad)
    {
        if(!Deck.bOpen || Deck.Page!=P::Sticks) return Fail(TEXT("stick editor unavailable"));
        const FrontierTouch::FLayout Layout(W,H,StickEditor.Draft);
        const FrontierTouch::FStickPanel Panel{float(W),Layout.Scale};
        TArray<FBox2D> Keys;
        for(int32 I=0;I<4;++I) Keys.Add(Panel.Tab(I));
        for(int32 I=0;I<3;++I) Keys.Add(Panel.Profile(I));
        for(int32 I=0;I<3;++I) Keys.Add(Panel.Command(I));
        if(StickEditor.Page==1)
            Keys.Append({Panel.Select(true),Panel.Select(false),Panel.SizeStep(true),Panel.SizeStep(false),Panel.SizeSlider()});
        if(StickEditor.Page>=2)
        {
            for(int32 I=0;I<2;++I) Keys.Append({Panel.Step(I,true),Panel.Step(I,false),Panel.Slider(I)});
        }
        const int32 Selected=Id>=15?Id-5:Id;
        if(!Keys.IsValidIndex(Selected)) return Fail(TEXT("stick panel"));
        for(int32 K=0;K<Keys.Num();++K)
            Scan(Keys[K],[&](FVector2D Pixel)
            {
                auto Copy=StickEditor;
                const auto Result=Copy.Input(W,H,Pixel,true,false);
                if(K<4) return Copy.Page==K;
                if(K<7) return Copy.ActiveProfile==K-4;
                if(K==8) return Result==FrontierTouch::EStickResult::Cancel;
                if(K==9) return Result==FrontierTouch::EStickResult::Apply;
                return Keys.IndexOfByPredicate([&](const FBox2D& Box){return Box.IsInsideOrOn(Pixel);})==K;
            });
        Point=Aim(Keys[Selected]);
        Photo=Id==10;
    }
    else if(Id<Q::Bench)
    {
        if(Deck.bOpen || Shared->Shuttle || Range.Active()) return Fail(TEXT("not in gameplay"));
        FrontierTouch::FLayout Layout(W,H,Preferences);
        Layout.WeaponKey=PilotGear->SecondaryIndex!=INDEX_NONE;
        const C Desired=C(Id-Q::Pad);
        if(Desired==C::Weapon && !Layout.WeaponKey) return Fail(TEXT("secondary missing"));
        auto Test=[&](C Key,const FrontierTouch::FLayout::FFootprint& Shape)
        {
            if(Shape.Radius>0)
            {
                for(int32 I=0;I<=16;++I)
                {
                    const double Angle=I*UE_DOUBLE_PI/8.;
                    const FVector2D Pixel=Shape.Center+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*(I?Shape.Radius-1:0.);
                    if(Layout.Hit(Pixel)!=Key || Pixel.X<0 || Pixel.X>=W || Pixel.Y<0 || Pixel.Y>=H ||
                        (QA.Slate && !PathAt(Absolute(Pixel)).ContainsWidget(Widget.Get()))) ++QA.Errors;
                    ++QA.Samples;
                }
            }
            else Scan(FBox2D(Shape.Center-Shape.Half,Shape.Center+Shape.Half),[&](FVector2D Pixel){return Layout.Hit(Pixel)==Key;});
            if(Key==Desired) Point=Shape.Center+(Shape.Radius>0?FVector2D(Shape.Radius-2,0):Shape.Half-FVector2D(2,2));
        };
        for(int32 I=0;I<2;++I) Test(I?C::Right:C::Left,{Layout.Hat[I],{},Layout.StickRadius[I]});
        for(int32 I=0;I<3;++I) Test(C(int32(C::KitLeft)+I),{Layout.Pocket(I),FVector2D(60,48)*Layout.Scale,0});
        Test(C::Reload,Layout.ReloadButton());
        for(int32 I=0;I<FrontierTouch::ButtonCount;++I)
            if(Layout.WeaponKey || FrontierTouch::Buttons[I]!=C::Weapon)
                Test(FrontierTouch::Buttons[I],Layout.Bounds(I,Layout.Position(I)));
        QA.Control=Desired;
        Photo=Desired==C::Left;
    }
    else if(Id<Q::Skip)
    {
        if(!Range.Active()) return Fail(TEXT("range unavailable"));
        TArray<FBox2D> Keys;
        Range.AuditKeys(W,H,Point,&Keys);
        for(int32 I=0;I<Keys.Num();++I)
            Scan(Keys[I],[&](FVector2D Pixel){return Range.AuditKeys(W,H,Pixel)==I+1;});
        Point=Aim(Keys[Id-Q::Bench-1]);
    }
    else if(Id==Q::Skip)
    {
        if(!Shared->Shuttle) return Fail(TEXT("shuttle unavailable"));
        const double Scale=FMath::Min(W/1280.,H/720.);
        Point={W-32*Scale,H-25*Scale};
    }
    else if(Id==Q::SurvivalChoice)
    {
        // Start over once, then return to the menu from the second failure.
        if(!Shared->Survival.Active || Deck.bOpen || Deck.bTravel || PilotGear->Life>0 || Shared->Survival.Paid)
            return Fail(TEXT("survival result not ready"));
        const double Scale=FMath::Min(W/1280.,H/720.);
        using SurvivalPanel=FFrontierSurvival;
        for(int32 Sign:{-1,1})
        {
            const FVector2D Center(W*.5+Sign*SurvivalPanel::ButtonX*Scale,H*.5+SurvivalPanel::ButtonY*Scale);
            const FVector2D Half=FVector2D(SurvivalPanel::ButtonHalf,SurvivalPanel::ButtonHeight)*Scale;
            const FBox2D Rect(Center-Half,Center+Half);
            Scan(Rect,[&](FVector2D Pixel)
            {
                return SurvivalPanel::ResultChoice(float((Pixel.X-W*.5)/Scale),float((Pixel.Y-H*.5)/Scale))==(Sign>0?2:1);
            });
            if((Sign>0)==(Q::SurvivalAttempts==1)) Point=Aim(Rect);
        }
        if(QA.Errors) return Fail(TEXT("survival result coverage"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH survival result action=%d probes=%d"),Q::SurvivalAttempts==1?2:1,QA.Samples);
        Photo=true;
    }
    else if(Id>=Q::Disconnect)
    {
        const bool ReceiptQA=Career && Career->SlotBase==TEXT("FrontierShipReceiptQA");
        if(!Career || (!Career->IsTransientCareer() && !ReceiptQA) || Shared->Shuttle)
            return Fail(TEXT("isolated mission"));
        if(Id==Q::WearArrival)
        {
            if(!ReceiptQA || Shared->MapId!=2 || Deck.bOpen || RoleIndex!=Q::WearRole ||
               Career->OwnerId()!=Q::WearOwner || !Career->SoloStats(1) ||
               Career->SoloStats(1)->Completions!=1 || !Career->SoloUnlocked(2))
                return Fail(TEXT("chest continuation owner or map"));
            const auto& Items=Career->GetItems();
            const int32 Gun=Career->EquippedAt(RoleIndex,0);
            const auto* Plate=Items.FindByPredicate([](const auto& I){return I.InstanceId==Q::WearPiece;});
            if(!Plate || !Plate->IsEquipped(RoleIndex) || !Items.IsValidIndex(Gun) ||
               Items[Gun].InstanceId!=Q::WearPrimary || PilotGear->Primary.Weapon!=Items[Gun].Id)
                return Fail(TEXT("continuation lost issued gear"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH TRAVEL PASS map=2 weapon=1 armor=1 receipts=1"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH PASS raw=%dx%d inset=%d taps=%d extra=%d slate=%d dialogButtons=0 career=0"),Raw.X,Raw.Y,int32(QA.Inset),QA.Taps,Id,int32(QA.Slate));
            QA.Done=true;
            FPlatformMisc::RequestExit(false);
            return false;
        }
        const double Scale=FMath::Min(W/1280.,H/720.);
        auto& Group=Shared->Crew;
        auto& Patrol=Shared->Patrol;
        const auto Card=[&](double X,double Y,double HalfX,double HalfY)
        {
            const FVector2D Center=FVector2D(X,Y)*Scale;
            const FVector2D Half=FVector2D(HalfX,HalfY)*Scale;
            Point=Aim(FBox2D(Center-Half,Center+Half));
        };
        const double Mid=W*.5/Scale;
        if(Id==Q::CrewEnd || Id==Q::ShipEnd)
        {
            if(QA.Errors) return Fail(TEXT("coverage before mission end"));
            if(Id==Q::CrewEnd && (Shared->MapId!=4 || CoopSize()!=3 || !Group.Spectating || Group.Status || CanAcceptInput() || ActiveAccount()!=1))
                return Fail(TEXT("spectator ownership"));
            if(Id==Q::ShipEnd)
            {
                if(OutcomeAge<FrontierRewards::RevealTime || Shared->Debrief.Gear.Num()!=2 ||
                    Career->CurrentRevision()!=QA.ChestRevision+2 || !Career->GetItems().IsValidIndex(OutcomeFirst+1) ||
                    !Career->GetItems()[OutcomeFirst].IsEquipped(RoleIndex) ||
                    Career->EquippedAt(RoleIndex,0)!=OutcomeFirst+1 || Deck.bTravel)
                    return Fail(TEXT("chest equip transaction"));
                if(NextDestination()!=2) return Fail(TEXT("chest continuation locked"));
                Q::WearRole=RoleIndex;
                Q::WearPiece=Career->GetItems()[OutcomeFirst].InstanceId;
                Q::WearPrimary=Career->GetItems()[OutcomeFirst+1].InstanceId;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH EQUIP PASS armor=1 gun=1 repeats=1 writes=2 taps=%d"),QA.Taps);
                ++QA.Cursor; MenuHold=2; return true;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH PASS raw=%dx%d inset=%d taps=%d extra=%d slate=%d dialogButtons=0 career=0"),Raw.X,Raw.Y,int32(QA.Inset),QA.Taps,Id,int32(QA.Slate));
            QA.Done=true;
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if(Id==Q::Side || Id==Q::Main)
        {
            // Fixture: put the pilot at the terminal after its sector has been secured.
            if(Patrol.Panel>=0) return Fail(TEXT("panel still open"));
            const bool Radio=Id==Q::Side;
            Patrol.Truce=20;
            Patrol.Mission.Variant=1;
            Patrol.Mission.Down[0]=FrontierShip::Guards[0];
            if(!Radio) Patrol.Mission.Down[1]=FrontierShip::Guards[1];
            SetActorLocation(Radio?FVector(FrontierShip::SideNorth,FrontierShip::SideEast,100):
                FVector(FrontierShip::MainNorth,FrontierShip::MainEast,100),false,nullptr,ETeleportType::TeleportPhysics);
            GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            ++QA.Cursor; MenuHold=4; return true;
        }
        if(Id==Q::Reward)
        {
            if(PilotGear->Life<=0) return Fail(TEXT("retry failed"));
            // A reproducible reward template for an isolated mission result.
            // Settle, both wear transactions and travel use the regular paths.
            if(!IsMissionRoleValid() || !ReceiptQA || Career->SoloStats(1)) return Fail(TEXT("ship recipient"));
            OutcomeFirst=Career->GetItems().Num();
            FFrontierMapReward Gear;
            Gear.Grade=1; Gear.SourceMap=1; Gear.BonusSeed=937;
            Gear.Credits=150; Gear.XP=10; Gear.Materials.Init(0,6); Gear.Materials[0]=1;
            TGuardValue<int32> Both(FrontierPersonalLoot::ForcedGearMask,3);
            if(!UFrontierCareer::DrawEquippedModels(Gear,RoleIndex)) return Fail(TEXT("ship chest draw"));
            Career->FirstRewards.Add(UFrontierCareer::RewardSlot(1,UFrontierCareer::ERewardMode::Solo),Gear);
            FrontierPersonalLoot::FExtraction Win;
            Win.Role=RoleIndex; Win.Map=1; Win.Players=1; Win.bEligible=true;
            Win.Match=SoloRunId.ToString(); Win.XP=Gear.XP; Win.Credits=Gear.Credits;
            const FFrontierSoloRun Sample{1,1,100.,120.};
            if(Career->Settle(Career->OwnerId(),Win,{},true,&Sample)!=FrontierPersonalLoot::EClaim::Granted)
                return Fail(TEXT("ship chest storage"));
            Shared->bFinal=Shared->bCleared=bChest=true;
            Shared->Debrief.Claim=FrontierPersonalLoot::EClaim::Granted;
            Shared->Debrief.BindLoot(*Career,RoleIndex,OutcomeFirst);
            if (Shared->Debrief.Gear.Num()!=2) return Fail(TEXT("ship gear cards"));
            OutcomeAge=0;
            QA.ChestRevision=Career->CurrentRevision();
            ++QA.Cursor; MenuHold=2; return true;
        }
        if(Id==Q::Defeat || (Id>=Q::Die1 && Id<=Q::Die3))
        {
            if(PilotGear->Life<=0 || Patrol.Panel>=0 || Group.Status) return Fail(TEXT("defeat fixture not ready"));
            PilotGear->Life=0;
            ++QA.Cursor; MenuHold=Id==Q::Defeat?3:65; return true;
        }
        if(Id==Q::WearNext)
        {
            if(NextDestination()!=2 || QA.Errors || Deck.bTravel) return Fail(TEXT("next map after chest"));
            Q::WearOwner=Career->OwnerId();
            Card(Mid+133,H*.5/Scale+FrontierRewards::Center(true),249,28);
            Photo=true;
        }
        else if(Id==Q::WearArmor || Id==Q::WearAgain || Id==Q::WearGun)
        {
            if (OutcomeAge<FrontierRewards::RevealTime || !IsMissionRoleValid() || Deck.bTravel ||
                Career->CurrentRevision()!=QA.ChestRevision+(Id==Q::WearArmor?0:1)) return Fail(TEXT("reward reveal or repeat"));
            const int32 Row=Id==Q::WearGun?1:0;
            constexpr auto Layout=FrontierRewards::ELayout::Mission;
            const auto Button=FrontierRewards::CardAt(Layout,Row,2).Equip(Row);
            const FVector2D Center(W*.5+Button.X*Scale,H*.5+Button.Y*Scale);
            const FVector2D Half(Button.W*Scale*.5,Button.H*Scale*.5);
            const FBox2D Rect(Center-Half,Center+Half);
            Scan(Rect,[&](FVector2D Pixel)
            {
                return FrontierRewards::EquipAt(Layout,2,(Pixel.X-W*.5)/Scale,(Pixel.Y-H*.5)/Scale)==Row;
            });
            Point=Aim(Rect);
            Photo=true;
        }
        else if(Id==Q::Retry || Id==Q::Reveal)
            Card(Mid,H*.5/Scale+FrontierRewards::Center(Id==Q::Reveal),250,28);
        else if(Id>=Q::Use)
        {
            const FrontierDeck::FLayout Layout(W,H);
            if(Id!=Q::Use && Patrol.Panel<0) return Fail(TEXT("console not open"));
            FBox2D Box;
            if(Id==Q::Use) Box=FBox2D({507,627},{933,705});
            else if(Id==Q::Close) Box=FBox2D({1102,74},{1287,143});
            else if(Id==Q::Help) Box=FBox2D({926,640},{1283,718});
            else
            {
                const int32 K=Id-Q::Key0;
                if(K>0 && Patrol.Selection!=K-1) return Fail(TEXT("wrong puzzle key"));
                const FVector2D Top=Patrol.PanelCode<0?FVector2D(K%2?1186:869,265+171*(K/2)):
                    FVector2D(435+192*(K%3),212+192*(K/3));
                Box=FBox2D(Top,Top+(Patrol.PanelCode<0?FVector2D(88,107):FVector2D(186,186)));
                Photo=!K;
            }
            Point=Aim(FBox2D(Layout.Offset+Box.Min*Layout.Scale,Layout.Offset+Box.Max*Layout.Scale));
        }
        else if(Id==Q::Next || Id==Q::Prev || Id==Q::Status)
        {
            if(!Group.Spectating || !Group.CanCycle || Group.Watching!=(Id==Q::Prev?2:1))
                return Fail(TEXT("spectator camera"));
            if(Id==Q::Status) Card(W/Scale-116,45,98,27);
            else Card(Mid+(Id==Q::Next?1:-1)*FrontierWatch::ButtonOffset,FrontierWatch::ButtonY,
                FrontierWatch::HalfWidth,FrontierWatch::HalfHeight);
            Photo=Id==Q::Next;
        }
        else
        {
            if(!Group.Status || Group.Confirm!=(Id==Q::CancelLeave) || !NetworkDesk ||
                bool(NetworkDesk->Directory.Grace(1))!=(Id==Q::Rejoin)) return Fail(TEXT("crew panel"));
            Card(Mid+(Id==Q::Disconnect || Id==Q::Rejoin?0:Id==Q::AskLeave?210:-210),H*.5/Scale+150,98,27);
        }
    }
    else
    {
        if(QA.Errors || QA.Entries.Num()!=52 || QA.Pages.Num()!=int32(P::Endless)+1 || Deck.bOpen || Preferences->bAutoAim)
            return Fail(TEXT("geometry, guide or aim mode"));
        FString Missing, GeometryOnly;
        for(int32 K=1;K<=int32(A::Deploy);++K)
        {
            if(!QA.Actions.Contains(K)) Missing+=FString::Printf(TEXT(" %d"),K);
            else if(!QA.Triggered.Contains(K)) GeometryOnly+=FString::Printf(TEXT(" %d"),K);
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH unexposed=%s geometry-only=%s"),*Missing,*GeometryOnly);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TOUCH PASS raw=%dx%d inset=%d taps=%d pages=%d actions=%d activated=%d entries=%d probes=%d occludedBackdrop=%d slate=%d dialogButtons=%d career=%d"),
            Raw.X,Raw.Y,int32(QA.Inset),QA.Taps,QA.Pages.Num(),QA.Actions.Num(),QA.Triggered.Num(),QA.Entries.Num(),QA.Samples,QA.Blocked,int32(QA.Slate),QA.Windows,int32(QA.Extended));
        QA.Done=true;
        FPlatformMisc::RequestExit(false);
        return false;
    }
    if(Deck.Page==P::Guide) QA.Entries.Add(Deck.Entry);
    if(Photo) FScreenshotRequest::RequestScreenshot(false);
    // Keep a movement finger down through aim, fire and jump. Other taps
    // release well outside their target in the same frame as the press.
    const int32 Finger=QA.Holding?1+QA.Cursor%9:QA.Cursor%10;
    if(QA.Holding && !Pads.Held(C::Left)) return Fail(TEXT("movement finger lost"));
    if(QA.Control==C::Left)
    {
        QA.HeldPoint=Point;
        QA.Holding=true;
        if(!Packet(0,Point,ETouchType::Began)) return Fail(TEXT("initial contact"));
    }
    else
    {
        if(QA.Holding)
        {
            if(QA.Control==C::Dodge)
            {
                if(!Packet(0,QA.HeldPoint,ETouchType::Ended)) return Fail(TEXT("release held stick"));
                QA.Holding=false;
            }
            else if(!Packet(0,QA.HeldPoint-FVector2D(8,3),ETouchType::Moved)) return Fail(TEXT("stick drag"));
        }
        if(!Packet(Finger,Point,ETouchType::Began) || !Packet(Finger,(Step.Action==A::BaseOrbit || Step.Action==A::Map)?Point:FVector2D(2,2),ETouchType::Ended))
            return Fail(TEXT("contact packet"));
    }
    ++QA.Taps;
    ++QA.Cursor;
    MenuHold=Step.Action==A::Start?15:2;
    return true;
}
#endif
