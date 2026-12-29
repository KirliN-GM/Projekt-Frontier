#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierPlayerController.h"
#include "FrontierMenuSave.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "FrontierCareer.h"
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
        Side, Main, Use, Help, Close, Key0=340, Defeat=360, Retry, Reward, Reveal, ShipEnd, PrivateRoom, JoinedRoom,
        NameSpace, NamePunctuation, NameAccepted };
    TArray<FStep> Route;
    TSet<int32> Actions, Pages, Entries, Triggered;
    int32 Cursor=0, Taps=0, Samples=0, Errors=0, Blocked=0, Windows=0;
    int32 Target=INDEX_NONE, SliderTap=0;
    C Control=C::None;
    bool Inset=false, Done=false, Slate=false, Extended=false, Holding=false;
    FVector2D HeldPoint=FVector2D::ZeroVector;
    FFrontierTouchAudit(bool Ship,bool Team)
    {
        Inset=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchInset"));
        Slate=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchSlate"));
        Extended=FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchCareer"));
        const auto Push=[&](A Key,int32 Choice=Any) { Route.Add(FStep{Key,Choice}); };
        const auto Panel=[&](int32 Key) { Push(A::None,Key); };
        const auto Action=[&](C Key) { Panel(Pad+int32(Key)); };
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchPrivate")))
        {
            Push(A::CrewOpen); Panel(PrivateRoom); Push(A::CrewJoin);
            for(int32 I=0;I<10;++I) { Push(A::CrewDigit,I); Push(A::CrewDigit,-1); }
            for(int32 I:{8,2,4}) Push(A::CrewDigit,I);
            Push(A::CrewPin); Panel(JoinedRoom); Push(A::CrewLeave); Push(A::CrewBack);
            Push(A::Quit); Push(A::Confirm);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchCrew")))
        {
            if(!Team)
            {
                Push(A::CrewOpen); Push(A::CrewNew);
                for(int32 I=0;I<3;++I) Push(A::CrewMap,1);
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
            if(!Ship) Push(A::Start);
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
            }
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
        Push(A::BaseOrbit,0); Push(A::BaseService,0);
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
        Push(A::Home); Push(A::Profile); Push(A::Portraits); Push(A::Face,8);
        Push(A::Details,1); Push(A::Details,2);
        if(Extended) Push(A::Talent,0);
        Push(A::Details,0); Push(A::Slot,0); Push(A::Home);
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
        Push(A::Stash); Push(A::Rotate,30); Push(A::Collection); Push(A::Fit); Push(A::Filter);
        Push(A::Rarity); Push(A::Sort); Push(A::Collection); Push(A::Home);
        Push(A::CrewPvP); Push(A::CrewBack); Push(A::CrewOpen); Push(A::CrewLoot); Push(A::CrewBack);
        Push(A::CrewNew); Push(A::CrewMap,1); Push(A::CrewLock,1);
        for(int32 I:{0,0,7}) Push(A::CrewDigit,I);
        Push(A::CrewCreate); Push(A::CrewChoose,5); Push(A::CrewBoard); Push(A::CrewJoin);
        Push(A::CrewInvite); Dialog(A::CrewNick); Push(A::CrewOffer,2); Push(A::CrewBack);
        Push(A::CrewKick,2);
        Push(A::CrewLeave); Push(A::CrewBack);
        Push(A::Range);
        for(int32 I=2;I<=13;++I) Panel(Bench+I);
        Panel(Bench+1);
        Push(A::Maps); Push(A::Browse,7); Push(A::Browse,13);
        for(int32 I=17;I<=21;++I)
        {
            if(I==20)Push(A::Browse,20);
            Push(A::Map,I);Push(A::Briefing);Push(A::Briefing);
        }
        Push(A::Browse,13); Push(A::Map,15); Push(A::Briefing); Push(A::Briefing); Push(A::Apply);
        Push(A::Start); Panel(Skip);
        if(Extended) Action(C::Weapon);
        for(C Key:{C::Left,C::Right,C::Fire,C::Jump,C::Dodge,C::Power,C::KitLeft,C::KitMiddle,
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
    if(!TouchAudit) TouchAudit=MakeShared<Q>(Shared->bShip,CoopSize()>0);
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
    if(Id==Q::Fixture)
    {
        if(!Career || !Career->IsTransientCareer() || !Career->EquipTrial(3,1)) return Fail(TEXT("B7 trial"));
        // Unlock conditional construction, raid and talent controls. No
        // profile actions or mutations are allowed on a persistent career.
        Career->Tracks[4].Level=2;
        Career->SiteLevels={5,1,1,1,1,5};
        Career->Materials.Init(1000,6);
        // Fill all fifteen free warehouse slots. Otherwise the next
        // transaction automatically delivers both pending boxes.
        Career->Shelves={250,100,100,100,100,100};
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
    const auto Packet=[&](int32 Finger,FVector2D Pos,ETouchType::Type Type)
    {
        const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        const float Force=Type==ETouchType::Ended?0.f:1.f;
        if(!QA.Slate)
        {
            Client->InputTouch(Viewport,FTouchId(Device,ETouchIndex::Type(Finger)),Type,Pos+Offset,Force,FPlatformTime::Cycles64());
            return true;
        }
        const FVector2D Desktop=Absolute(Pos);
        const FPointerEvent Touch(Device,uint32(Finger),Desktop,Desktop,Force,false);
        const FWidgetPath Path=PathAt(Desktop);
        if(!Path.IsValid() || !Touch.IsTouchEvent()) return false;
        auto& App=FSlateApplication::Get();
        if(Type==ETouchType::Began) return App.RoutePointerDownEvent(Path,Touch).IsEventHandled();
        if(Type==ETouchType::Moved) return App.RoutePointerMoveEvent(Path,Touch,false);
        return App.RoutePointerUpEvent(Path,Touch).IsEventHandled();
    };
    if(Id==Q::DialogConfirm || Id==Q::DialogCancel || (Id>=Q::NameSpace && Id<=Q::NameAccepted))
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
        if(Id>=Q::NameSpace)
        {
            if(!NameInput || !Preferences->Nick.IsEmpty() || !NetworkDesk || !Career->IsTransientCareer())
                return Fail(TEXT("nickname form"));
            const auto Value=Id==Q::NameSpace?TEXT("7Łódź 2"):Id==Q::NamePunctuation?TEXT("7Łódź_2"):TEXT("7ŁÓdź2z");
            NameInput->SetText(FText::FromString(Value));
        }
        const auto& Button=Buttons[Id==Q::DialogCancel?0:1];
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
            (Id==Q::DialogCancel || Id==Q::NameAccepted)==TextOverlay.IsValid()) return Fail(TEXT("dialog validation or cancel"));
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
        if(Index==INDEX_NONE) return Fail(TEXT("missing target"));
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
        Photo=Step.Action==A::Swap || QA.Cursor==0 || (Step.Action==A::Quality && Id==0) || (Step.Action==A::Entry && Id==43);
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
    else if(Id>=Q::Disconnect)
    {
        if(!Career->IsTransientCareer() || Shared->Shuttle) return Fail(TEXT("isolated mission"));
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
            if(Id==Q::CrewEnd && (!Group.Spectating || Group.Status || CanAcceptInput() || ActiveAccount()!=1))
                return Fail(TEXT("spectator ownership"));
            if(Id==Q::ShipEnd && OutcomeAge<FrontierRewards::RevealTime) return Fail(TEXT("chest not revealed"));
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
            // Render-only result fixture, no payout or persistent save.
            Shared->bCleared=bChest=true;
            OutcomeFirst=0; OutcomeAge=0;
            ++QA.Cursor; MenuHold=2; return true;
        }
        if(Id==Q::Defeat || (Id>=Q::Die1 && Id<=Q::Die3))
        {
            if(PilotGear->Life<=0 || Patrol.Panel>=0 || Group.Status) return Fail(TEXT("defeat fixture not ready"));
            PilotGear->Life=0;
            ++QA.Cursor; MenuHold=Id==Q::Defeat?3:65; return true;
        }
        if(Id==Q::Retry || Id==Q::Reveal)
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
        if(QA.Errors || QA.Entries.Num()!=52 || QA.Pages.Num()!=20 || Deck.bOpen || Preferences->bAutoAim)
            return Fail(TEXT("geometry, guide or aim mode"));
        FString Missing, GeometryOnly;
        for(int32 K=1;K<=int32(A::Altitude);++K)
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
        if(!Packet(Finger,Point,ETouchType::Began) || !Packet(Finger,Step.Action==A::BaseOrbit?Point:FVector2D(2,2),ETouchType::Ended))
            return Fail(TEXT("contact packet"));
    }
    ++QA.Taps;
    ++QA.Cursor;
    MenuHold=Step.Action==A::Start?15:2;
    return true;
}
#endif
