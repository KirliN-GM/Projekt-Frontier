#include "FrontierSession.h"
#include "FrontierLink.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierCareer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void UFrontierSession::Pump()
{
    const double Now=FPlatformTime::Seconds();
    if(LastClock>0.) Directory.Tick(Now-LastClock);
    LastClock=Now;
}

UFrontierCareer* UFrontierSession::LocalBotRecipient(int32 Id)
{
    // A seat is identified by account, not by class or the order in which
    // the bots joined. Two AI pilots may use the same class as the owner.
    if(Id<2 || Id>4 || !LaunchRoom || Directory.RoomOf(Id)!=LaunchRoom) return nullptr;
    if(ProfileRoom!=LaunchRoom)
    {
        BotProfiles.Reset();
        ProfileRoom=LaunchRoom;
    }
    auto& Profile=BotProfiles.FindOrAdd(Id);
    if(!Profile) Profile=UFrontierCareer::NewSimulatedProfile();
    return Profile.Get();
}

void UFrontierSession::Open(const FString& Name,int32 DefaultRole,int64 PenaltyUntil)
{
    Pump();
    if(Directory.Member(1).Id==0)
    {
        if(!Directory.Register(1,Name)) Directory.Register(1,TEXT("Pilot01"));
        const TCHAR* Callsigns[]={TEXT("Mira"),TEXT("Atlas"),TEXT("Żmija")};
        for(int32 I=2;I<=4;++I)
            if(!Directory.Register(I,Callsigns[I-2])) Directory.Register(I,FString(Callsigns[I-2])+TEXT("02"));
        Directory.Friend(1,2);
        Directory.Friend(3,4);
        for(int32 I=1;I<=4;++I) Directory.SetGuild(I,I%2+1);
        Choice[1]=DefaultRole;
    }
    else if (!Name.IsEmpty() && !Directory.Member(1).Name.Equals(Name,ESearchCase::CaseSensitive))
        Directory.SetLocalCallsign(Name);
    const int64 Left=PenaltyUntil-FDateTime::UtcNow().ToUnixTimestamp();
    if(Left>0 && !Directory.Ban(1)) Directory.RestorePenalty(1,int32(FMath::Min<int64>(180,Left)));
}

void UFrontierSession::Retire()
{
    if(!LaunchRoom) return;
    auto Room=Directory.Room(LaunchRoom);
    // Returning after a result retires the run, not the party. The menu
    // must not auto-launch this crew when the owner plays another mode.
    if(!Room.bFinished || Directory.RoomOf(1)!=LaunchRoom || !Directory.Regroup(1))
    {
        if(!Room.bFinished) Directory.Finish(LaunchRoom,false);
        for(const auto& M:Room.Members)
            if(Directory.RoomOf(M.Id)==LaunchRoom) Directory.Leave(M.Id);
    }
    LaunchRoom=0; Run.Reset();
}

void AFrontierPilot::SetupCoop()
{
    if(!GetGameInstance()) return;
    NetworkDesk=GetGameInstance()->GetSubsystem<UFrontierSession>();
    if(!NetworkDesk) return;
    auto& Service=*NetworkDesk;
    Service.Open(Preferences->Nick,RoleIndex,Preferences->CoopBlockedUntil);
    auto& Rules=Service.Directory;
    bool Launch=GetWorld()->URL.HasOption(TEXT("Crew")) && GetWorld()->URL.HasOption(TEXT("Launch"));
#if WITH_DEV_AUTOMATION_TESTS
    int32 Size=0;
    // A series travels within one editor process. Each destructive fixture
    // must release its previous synthetic room before the next Create.
    if(bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierAllMaps"))) Service.Retire();
    if(bCheckRun && FParse::Value(FCommandLine::Get(),TEXT("FrontierCoopTest="),Size) &&
        Size>=1 && Size<=3 && Rules.Create(1,Shared->MapId,RoleIndex))
    {
        Service.LaunchRoom=Rules.RoomOf(1);
        for(int32 I=2;I<=Size;++I) Rules.Join(I,Service.LaunchRoom,Service.Choice[I]);
        Launch=Rules.Start(1);
        if(Launch) Service.Run=Rules.Room(Service.LaunchRoom).Run.ToString();
        Shared->Crew.Drill=FParse::Param(FCommandLine::Get(),TEXT("FrontierCoopDrill"));
    }
#endif
    const auto Active=Rules.Room(Service.LaunchRoom);
    if(!Launch || !Active.bStarted || Active.bFinished || Active.Map!=Shared->MapId ||
       Rules.RoomOf(1)!=Service.LaunchRoom || !Active.Run.IsValid() || Service.Run!=Active.Run.ToString())
    {
        Service.Retire();
        return;
    }
    RoleIndex=Rules.Member(1).Role;
    Shared->Crew.OwnerRole=RoleIndex;
    Shared->Crew.Room=Active.Id;
    Shared->Crew.Count=Active.Members.Num();
    int32 Next=1;
    for(const auto& Member:Active.Members)
    {
        auto& Seat=Shared->Crew.Seat[Member.Id==1?0:Next++];
        Seat.Id=Member.Id;
        Seat.Role=Member.Role;
        Seat.HP=Campaign.Classes[Member.Role].HP;
        Seat.Ammo=Campaign.Classes[Member.Role].Capacity;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW start map=%d size=%d drill=%d"),Shared->MapId,Shared->Crew.Count,Shared->Crew.Drill);
}

namespace
{
    // Only the three fixed offline bots can auto-accept. Their loadouts
    // are chosen by the local simulator, never supplied by a HUD action.
    bool JoinInvitedBot(UFrontierSession& Desk)
    {
        auto& Rules=Desk.Directory;
        const int32 Room=Rules.RoomOf(1);
        for(int32 Bot=2;Bot<=4;++Bot)
            if(Rules.Invited(Room,Bot)) return Rules.Join(Bot,Room,Desk.Choice[Bot]);
        return false;
    }
}

bool AFrontierPilot::InviteByName(const FString& Nick)
{
    if(!NetworkDesk || IsCrewProxy() || !Deck.bOpen || Deck.bPaused || Deck.bTravel || CoopSize() ||
       Lobby.Mode!=ECrewUI::Invite || Deck.Page!=FrontierDeck::EPage::Coop) return false;
    return NetworkDesk->Directory.Invite(1,Nick) && JoinInvitedBot(*NetworkDesk);
}

bool AFrontierPilot::StartCrewMap(int32 Map,bool Rematch)
{
    if(!NetworkDesk || IsCrewProxy() || Deck.bTravel || !FrontierMissions::Playable(Map) ||
       !Campaign.Maps.IsValidIndex(Map-1)) return false;
    auto& Service=*NetworkDesk;
    auto& Rules=Service.Directory;
    const int32 Room=Rules.RoomOf(1);
    if(!Room || Rules.Room(Room).Host!=1 || Rules.Ban(1)) return false;
    if(Rematch)
    {
        FGuid Prior;
        if(!Shared->bFinal || !CoopSize() || Shared->Crew.Room!=Room || Service.LaunchRoom!=Room ||
           !FGuid::Parse(Service.Run,Prior) || !Rules.Relaunch(1,Map,Prior)) return false;
    }
    else if(Service.LaunchRoom || CoopSize() || !Deck.bOpen || Lobby.Mode!=ECrewUI::Lobby ||
            !Rules.SetMap(1,Map) || !Rules.Start(1)) return false;
    Service.LaunchRoom=Room;
    Service.Run=Rules.Room(Room).Run.ToString();
    Deck.bTravel=true;
    Lobby.Close();
    UGameplayStatics::OpenLevel(this,Map==1?FName(TEXT("/Game/Maps/MapOne")):FName(TEXT("/Game/Maps/RedArsenal")),
        true,FString::Printf(TEXT("Pilot=%d?Mission=%d?Launch?Crew"),Rules.Member(1).Role,Map));
    return true;
}

void AFrontierPilot::CoopAction(FrontierDeck::EAction Action,int32 N)
{
    using A=FrontierDeck::EAction;
    using P=FrontierDeck::EPage;
    using V=ECrewUI;
    if(!NetworkDesk || IsCrewProxy() || Deck.bPaused || Deck.bTravel || Shared->Crew.Count || !Deck.bOpen) return;
    auto& Service=*NetworkDesk;
    Service.Pump();
    auto& Rules=Service.Directory;
    constexpr int32 Who=1;
    const auto Current=Rules.Room(Rules.RoomOf(Who));
    const bool EN=Preferences->bEnglish;
    auto& Mode=Lobby.Mode;
    auto SelectDesk=[&](){Mode=Rules.RoomOf(Who)?V::Lobby:V::Board;Lobby.Pin.Reset();};
    Lobby.Notice.Reset();
    if((Action==A::CrewOpen && Deck.Page==P::Maps && Deck.bTeamMaps) || (Action==A::CrewPvP && Deck.Page==P::Versus))
    {
        Lobby.Map=Deck.Destination;
        Lobby.FromPvP=Action==A::CrewPvP;
        if(!Lobby.FromPvP && Current.Host==Who) Rules.SetMap(Who,Lobby.Map);
        if(!Rules.RoomOf(1)) Service.Choice[1]=Deck.Role;
        SelectDesk();
        if(Lobby.FromPvP)
        {
            // On mobile the six PvP rewards remain inspectable without creating a fake session.
            Mode=V::Loot;
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
            if(!GIsEditor && !Current.Id && !Rules.Ban(Who) && (!FrontierMobile::Enabled() || FParse::Param(FCommandLine::Get(),TEXT("FrontierLinkTouch"))))
            {
                Mode=V::Network;
                LinkFormat=Deck.RivalSize==1?FrontierLocal::Duel:2*Deck.RivalSize;
            }
            else if(Current.Id) Lobby.Notice=EN?TEXT("Leave your co-op lobby before entering PvP."):
                TEXT("Aby zagrać w PvP, opuść lobby kooperacji.");
            else if(Rules.Ban(Who)) Lobby.Notice=FString(EN?TEXT("Rejoin in "):TEXT("Blokada dołączenia przez "))+FString::FromInt(Rules.Ban(Who))+TEXT(" s");
#endif
        }
        Deck.Go(P::Coop);
        return;
    }
    if(Deck.Page!=P::Coop) return;
    bool OK=false;
    switch(Action)
    {
    case A::Home: case A::CrewBack:
        if(Mode==V::Board || Lobby.FromPvP)
        {
            const bool bVersus=Lobby.FromPvP;
            Lobby.FromPvP=false;
            Lobby.Close();
            Deck.Go(bVersus?P::Versus:P::Maps);
            return;
        }
        if(Mode==V::Lobby) Mode=V::Board; else SelectDesk();
        Lobby.Pin.Reset();
        OK=true;
        break;
    case A::CrewBoard: Mode=V::Board; OK=true; break;
    case A::CrewSeat: return; // Old UI events cannot change the active account.
    case A::CrewNew:
        if(!Current.Id && !Rules.Ban(Who))
        {
            Mode=V::Create; Lobby.Locked=false; Lobby.Pin.Reset(); OK=true;
        }
        break;
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    case A::CrewNet:
        if(Mode==V::Board && !Current.Id && !Rules.Ban(Who))
        {
            Mode=V::Network;
            if(FrontierLocal::Versus(LinkFormat)) LinkFormat=3;
            Lobby.Map=FrontierMissions::Playable(Lobby.Map)?Lobby.Map:1;
            Lobby.Pin.Reset();
            OK=true;
        }
        break;
    case A::CrewSize:
        if(Mode==V::Network && FrontierLocal::Allowed(N,Lobby.FromPvP))
        {
            LinkFormat=N;
            if(Lobby.FromPvP) Deck.RivalSize=N==FrontierLocal::Duel?1:N/2;
            OK=true;
        }
        break;
    case A::CrewChannel:
        if(Mode==V::Network && N>=1 && N<=8)
        {
            Channel=N;
            OK=true;
        }
        break;
    case A::CrewConnect:
        if(Mode!=V::Network || Current.Id || Rules.Ban(Who) || (N!=0 && N!=1) ||
           !FrontierLocal::Allowed(LinkFormat,Lobby.FromPvP) ||
           Channel<1 || Channel>8 || !FrontierMissions::Playable(Lobby.Map) ||
           !Campaign.Classes.IsValidIndex(Deck.Role)) break;
        if(GIsEditor)
        {
            Lobby.Notice=EN?TEXT("Launch a local UE test session with -game."):
                TEXT("Uruchom lokalną sesję UE z opcją -game.");
            break;
        }
        if(FFrontierLink::Open(*this,N==1)) return;
        Lobby.Notice=EN?TEXT("Could not start. Check the channel and player profile."):
            TEXT("Nie udało się rozpocząć. Sprawdź kanał i profil gracza.");
        break;
#endif
    case A::CrewMap:
        if(Mode==V::Create || Mode==V::Network)
        {
            if(N) Lobby.Map=N>0?FrontierMissions::Next(Lobby.Map):FrontierMissions::Prev(Lobby.Map);
            OK=true;
        }
        break;
    case A::CrewLock:
        Lobby.Locked=N==1; Lobby.Pin.Reset(); OK=true; break;
    case A::CrewDigit:
        if(Mode==V::Pin || (Mode==V::Create && Lobby.Locked))
        {
            if(N<0 && Lobby.Pin.Len()) Lobby.Pin.LeftChopInline(1);
            else if(N>=0 && N<=9 && Lobby.Pin.Len()<3) Lobby.Pin.AppendChar(TCHAR('0'+N));
            OK=true;
        }
        break;
    case A::CrewCreate:
        if(Mode!=V::Create || (Lobby.Locked && Lobby.Pin.Len()!=3)) break;
        OK=Rules.Create(Who,Lobby.Map,Service.Choice[Who],Lobby.Locked?Lobby.Pin:FString());
        if(OK) SelectDesk();
        break;
    case A::CrewJoin:
        if(Current.Id==N && N>0) {SelectDesk();OK=true;break;}
        if(Current.Id) break;
        if(Rules.Room(N).bPrivate && !Rules.Invited(N,Who))
        {
            Lobby.Target=N; Lobby.Pin.Reset(); Mode=V::Pin; OK=true; break;
        }
        OK=Rules.Join(Who,N,Service.Choice[Who]);
        if(OK) SelectDesk();
        break;
    case A::CrewPin:
        if(Mode==V::Pin && Lobby.Pin.Len()==3)
        {
            OK=Rules.Join(Who,Lobby.Target,Service.Choice[Who],Lobby.Pin);
            Lobby.Pin.Reset();
            if(OK) SelectDesk();
            else Lobby.Notice=EN?TEXT("Incorrect PIN or room unavailable"):TEXT("Błędny PIN lub lobby niedostępne");
        }
        break;
    case A::CrewLeave:
        OK=Rules.Leave(Who);
        // A room made up solely of local AI cannot manage itself.
        if(OK) for(const auto& Bot:Current.Members)
            if(Bot.Id>=2 && Bot.Id<=4 && Rules.RoomOf(Bot.Id)==Current.Id) Rules.Leave(Bot.Id);
        SelectDesk(); break;
    case A::CrewChoose:
        OK=Rules.Choose(Who,N);
        if(OK) Service.Choice[Who]=N;
        break;
    case A::CrewKick: OK=Rules.Kick(Who,N); break;
    case A::CrewInvite:
        if(Current.Host==Who) {Mode=V::Invite; OK=true;}
        break;
    case A::CrewOffer:
        if(Mode!=V::Invite || (N!=2 && N!=-3)) break;
        OK=(N>0?Rules.InviteFriend(Who,N):Rules.InviteGuild(Who,-N)) && JoinInvitedBot(Service);
        if(OK) Lobby.Notice=EN?TEXT("AI pilot joined your squad."):TEXT("Pilot SI dołączył do drużyny.");
        break;
    case A::CrewNick: EnterCrewName();return;
    case A::CrewLoot: Mode=V::Loot; OK=true;break;
    case A::CrewStart:
        if(StartCrewMap(Current.Map,false)) return;
        break;
    default: return;
    }
    if(!OK && Lobby.Notice.IsEmpty())
        Lobby.Notice=EN?TEXT("Unavailable. Check access and room capacity."):TEXT("Sprawdź dostęp i liczbę wolnych miejsc.");
    if(Mode!=V::Lobby) for(auto& Rig:Lobby.Stand) Rig.ClosePreview();
    Deck.Go(P::Coop);
    PlayCue(TEXT("Uplink"));
}
