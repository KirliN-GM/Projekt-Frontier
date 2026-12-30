#include "FrontierLink.h"
#include "FrontierC13Roster.h"
#include "FrontierFlight.h"
#include "Misc/FileHelper.h"
#include "Misc/Crc.h"
#include "HAL/FileManager.h"
#include "FrontierAbility.h"
#include "FrontierBalance.h"
#include "FrontierCoopStages.h"
#include "FrontierCatalog.h"
#include "FrontierScatter.h"
#include "FrontierTitanRush.h"
#include "FrontierWeaponClock.h"
#include "FrontierReloadHUD.h"
#include "FrontierWorldRules.h"
#include "Components/StaticMeshComponent.h"
#include "FrontierCodex.h"
#include "FrontierPlayerController.h"
#include "FrontierMissions.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierRewards.h"
#include "FrontierMenuSave.h"
#include "FrontierWatch.h"
#include "FrontierColony.h"
#include "FrontierGlyphs.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "UnrealClient.h"
#include <type_traits>
#include "HAL/PlatformMemory.h"
#include "FrontierLinkQuality.inl"
#include "FrontierLinkGear.inl"

namespace
{
    bool LinkTestDir()
    {
#if WITH_DEV_AUTOMATION_TESTS
        FString Dir;
        if(!FParse::Param(FCommandLine::Get(),TEXT("FrontierNetProbe")) ||
           !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Dir)) return false;
        FPaths::NormalizeDirectoryName(Dir);
        const FString Name=FPaths::GetCleanFilename(Dir);
        return !FPaths::IsRelative(Dir) && Name.StartsWith(TEXT("C9Pilot")) && Name.Mid(7).IsNumeric()
            && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),Dir);
#else
        return false;
#endif
    }

    bool StepOnGround(AFrontierPilot& P,FVector From,FVector& To)
    {
        FCollisionQueryParams Test(SCENE_QUERY_STAT(FrontierLink),false,&P);
        FHitResult Floor;
        UWorld* W=P.GetWorld();
        if(!W->LineTraceSingleByChannel(Floor,To+FVector(0,0,55),To-FVector(0,0,118),ECC_Visibility,Test) ||
            Floor.ImpactNormal.Z<.70 || FMath::Abs(From.Z-Floor.ImpactPoint.Z)>54.) return false;
        const FVector Centre(0,0,98);
        if(W->SweepTestByChannel(From+Centre,Floor.ImpactPoint+Centre,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeCapsule(28.f,72.f),Test)) return false;
        To=Floor.ImpactPoint;
        return true;
    }
}

bool FFrontierLink::TestClient(const AFrontierPilot& P)
{
    return LinkTestDir() && P.GetWorld()->URL.GetOption(TEXT("Link="),nullptr) &&
        FCString::Stricmp(P.GetWorld()->URL.GetOption(TEXT("Link="),TEXT("")),TEXT("Server"))!=0;
}

bool FFrontierLink::Open(AFrontierPilot& P,bool Create)
{
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    if(GIsEditor || !P.Career || !P.NetworkDesk || P.NetworkDesk->Directory.Ban(1) ||
        !FrontierMissions::Playable(P.Lobby.Map) || P.Channel<1 || P.Channel>8 ||
        !FrontierDeferred::Bind(*P.Career)) return false;
    const int32 Port=27890+P.Channel;
    const bool ArenaMode=FrontierLocal::Versus(P.LinkFormat);
    const int32 Mission=ArenaMode?2:P.Lobby.Map;
    const FString Map=Mission==1?TEXT("/Game/Maps/MapOne"):TEXT("/Game/Maps/RedArsenal");
    if(!FrontierLocal::Allowed(P.LinkFormat,P.Lobby.FromPvP)) return false;
    FString Args=FString::Printf(TEXT("Mission=%d?Party=%d?Duel=%d?Port=%d?Pilot=%d?Campaign=%d"),
        Mission,FrontierLocal::Players(P.LinkFormat),int32(P.LinkFormat==FrontierLocal::Duel),Port,P.Deck.Role,int32(!ArenaMode));
    if(ArenaMode)
    {
        const auto& Team=P.NetworkDesk->ArenaParty;
        Args+=FString::Printf(TEXT("?Arena=%d?Rules=%d"),Create?FrontierArena::DrawMap(Team.Last):0,Team.Pick);
    }
    if(Create)
    {
        // The player can leave after elimination without shutting down the authority.
        const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
        FString Mailbox=Folder/TEXT("FrontierDeferred");
        FString Explicit;
        if(FParse::Value(FCommandLine::Get(),TEXT("FrontierMailbox="),Explicit))
        {
            FPaths::NormalizeDirectoryName(Explicit);
            if(!FPaths::IsSamePath(Explicit,FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/FrontierDeferred"))))
                return false;
            Mailbox=Explicit;
        }
        // Check for a busy channel before travelling. Never attach a host to a pre-existing room.
        FFrontierLink Check;
        Check.Authority=true;
        if(!Check.StartSocket(Port)) return false;
        Check.Close();
        FString Cmd=FString::Printf(TEXT("%s?%s?Link=Server -nullrhi -NoSound -nosplash -unattended -NoAnalytics -NoEpicPortal -NoEOS -NoOnlineSubsystem -DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry -NoCrashDialog -NoCrashReportClient -NoSendAnalytics -NoZen -NoSharedDDC -NoAutoSDK -NoTurnkey -NoRemoteShaderCompile -Multiprocess -NoUBA -NoXGE -corelimit=3 -DDC=(EnginePak=InstalledEnginePak,Local) -ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,[CrashReportClient]:bSendUnattendedBugReports=False -ExecCmds=\"t.MaxFPS 40\" -UserDir=\"%s\" -FrontierMailbox=\"%s\""),
            *Map,*Args,*(Folder/FString::Printf(TEXT("LocalServer%d"),Port)),*Mailbox);
#if WITH_EDITOR
        Cmd=FString::Printf(TEXT("\"%s\" %s -game -NoP4"),*FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()),*Cmd);
#endif
        FProcHandle Process=FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(),*Cmd,true,true,true,nullptr,0,nullptr,nullptr);
        if(!Process.IsValid()) return false;
        FPlatformProcess::CloseProc(Process);
    }
    P.Deck.bTravel=true;
    P.Lobby.Close();
    UGameplayStatics::OpenLevel(&P,FName(*Map),true,Args+TEXT("?Link=Join"));
    return true;
#else
    return false;
#endif
}

void FFrontierLink::Poll(AFrontierPilot& P,float Dt)
{
    P.CollectionNotice=FMath::Max(0.f,P.CollectionNotice-Dt);
    if(P.bCheckRun || !P.Career || P.Career->IsTransientCareer() || !P.Career->OwnerId().IsValid()) return;
    if((P.CollectionDelay-=Dt)>0) return;
    P.CollectionDelay=1.5f;
    const auto Result=FrontierDeferred::Collect(*P.Career);
    if(Result.Granted) { P.CollectionNotice=6; P.CollectionCount=Result.Granted; P.RefreshLoadouts(); }
}

void FFrontierLink::Close()
{
    if(!Socket) return;
    Socket->Close();
    if(auto* Sub=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) Sub->DestroySocket(Socket);
    Socket=nullptr;
}
FFrontierLink::~FFrontierLink(){ Close(); }

bool FFrontierLink::StartSocket(int32 BindPort)
{
    auto* Sub=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if(!Sub || BindPort<1024 || BindPort>65535) return false;
    Socket=Sub->CreateSocket(NAME_DGram,TEXT("FrontierLoopback"),FNetworkProtocolTypes::IPv4);
    if(!Socket || !Socket->SetNonBlocking(true)) return false;
    bool Valid=false;
    ServerAddress=Sub->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
    ServerAddress->SetIp(TEXT("127.0.0.1"),Valid);
    ServerAddress->SetPort(BindPort);
    const auto Local=ServerAddress->Clone();
    if(!Authority) Local->SetPort(0);
    return Valid && Socket->Bind(*Local);
}

void FFrontierLink::Fail(const TCHAR* What)
{
    if(Failed) return;
    Failed=true; Error=What;
    UE_LOG(LogTemp,Warning,TEXT("FRONTIER_LINK FAILED %s"),What);
    if(Probe || Headless) FPlatformMisc::RequestExit(false);
}

bool FFrontierLink::Boot(AFrontierPilot& P)
{
    const auto& URL=P.GetWorld()->URL;
    const FString Side=URL.GetOption(TEXT("Link="),TEXT(""));
    if(Side.IsEmpty() || P.bCheckRun || P.CoopSize() || !FrontierMissions::Playable(P.Shared->MapId)) return false;
    P.Link=MakeShared<FFrontierLink>();
    auto& L=*P.Link;
    L.Practice=Side==TEXT("Practice");
#if !(PLATFORM_WINDOWS && !UE_BUILD_SHIPPING)
    if(!L.Practice) { P.Link.Reset(); return false; }
#endif
    L.Probe=!L.Practice && LinkTestDir();
    L.CombatProbe=L.Probe && FParse::Param(FCommandLine::Get(),TEXT("FrontierMatchProbe"));
    L.Trial=L.CombatProbe && FParse::Param(FCommandLine::Get(),TEXT("FrontierC10"));
    L.FullTrial=FParse::Param(FCommandLine::Get(),TEXT("FrontierFullEncounter"));
    L.Born=L.Last=L.Now=FPlatformTime::Seconds();
    L.Headless=Side==TEXT("Server");
    L.Authority=L.Practice || L.Headless || Side==TEXT("Host");
    L.World.Count=FCString::Atoi(URL.GetOption(TEXT("Party="),TEXT("0")));
    const FString DuelOption=URL.GetOption(TEXT("Duel="),TEXT("0"));
    if(DuelOption!=TEXT("0") && (DuelOption!=TEXT("1") || L.World.Count!=2))
    { L.Fail(TEXT("Invalid duel format")); return true; }
    L.World.Duel=int32(DuelOption==TEXT("1"));
    L.World.Map=P.Shared->MapId;
    if(L.Practice)
    {
        if(!P.NetworkDesk || !P.Career || L.World.Map!=2) { L.Fail(TEXT("Missing training profile")); return true; }
        auto& Team=P.NetworkDesk->ArenaParty;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
        int32 Fixture=0; FString QAPath;
        if(FParse::Value(FCommandLine::Get(),TEXT("FrontierArenaTest="),Fixture) && Fixture>=1 && Fixture<=5 &&
           FParse::Value(FCommandLine::Get(),TEXT("UserDir="),QAPath) &&
           FPaths::GetCleanFilename(QAPath).StartsWith(TEXT("ArenaQA")) &&
           FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),QAPath))
        {
            if(!Team.QAVisits++ && !FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaMenu")))
            {
                Team.Roll(P.Career->OwnerId(),Fixture,P.RoleIndex,P.BaseClasses.Num());
                Team.Last=FCString::Atoi(URL.GetOption(TEXT("Arena="),TEXT("0")));
                Team.Pick=FCString::Atoi(URL.GetOption(TEXT("Rules="),TEXT("0")));
            }
            L.Audit=true;
        }
#endif
        if(Team.Owner!=P.Career->OwnerId() || Team.Roles[0]!=P.RoleIndex ||
           (Team.Size!=1 && Team.Size!=3 && Team.Size!=5) || Team.Last!=FCString::Atoi(URL.GetOption(TEXT("Arena="),TEXT("0"))))
        { L.Fail(TEXT("Training party unavailable")); return true; }
        L.World.Count=Team.Size*2;
        L.World.Duel=int32(Team.Size==1);
    }
    if(L.PvP() && URL.GetOption(TEXT("Arena="),nullptr))
    {
        const int32 Number=FCString::Atoi(URL.GetOption(TEXT("Arena="),TEXT("0")));
        const int32 Rules=L.Practice?P.NetworkDesk->ArenaParty.Pick:FCString::Atoi(URL.GetOption(TEXT("Rules="),TEXT("0")));
        if(L.World.Map!=2 || (L.Authority && (Number<1 || Number>FrontierArenas::Count)) || Rules<0 || Rules>4)
        { L.Fail(TEXT("Invalid arena")); return true; }
        L.World.Board.Pick=uint8(Rules);
        if(L.Authority)
        {
            L.World.Board.Id=uint8(Number);
            L.World.Board.Mode=uint8(FrontierArena::DrawMode(Rules));
        }
    }
    L.Expedition=!L.PvP() && FString(URL.GetOption(TEXT("Campaign="),TEXT("0")))==TEXT("1");
    L.World.Route.Campaign=L.Expedition;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierGear")))
    {
        int32 Tier=1;
        FParse::Value(FCommandLine::Get(),TEXT("FrontierGearTier="),Tier);
        if(!L.Probe || !L.Expedition || !L.CombatProbe || (L.Authority && !L.Headless) || Tier<0 || Tier>2)
        { L.Fail(TEXT("Invalid C10 equipment test")); return true; }
        L.World.Route.Gear=uint8(1+Tier);
    }
#endif
    L.SectorCentre=P.Campaign.Spawn;
    L.SideName=Side;
    L.Port=FCString::Atoi(URL.GetOption(TEXT("Port="),TEXT("0")));
    if(L.Probe)
    {
        L.LastMap=FCString::Atoi(URL.GetOption(TEXT("Through="),TEXT("0")));
        if(L.LastMap && (!FrontierMissions::Playable(L.LastMap) || L.LastMap<L.World.Map))
        { L.Fail(TEXT("Invalid test sequence")); return true; }
    }
    const int32 Count=L.World.Count;
    if((Count!=2 && Count!=3 && Count!=6 && Count!=10) || (!L.Practice && !L.Probe && Side!=TEXT("Join") && !L.Headless)
        || (FParse::Param(FCommandLine::Get(),TEXT("FrontierNetProbe")) && !L.Probe))
    { L.Fail(TEXT("Invalid session or test directory")); return true; }
    if(!L.Practice && !L.Headless && (!P.Career || !FrontierDeferred::Bind(*P.Career) ||
        P.Preferences->CoopBlockedUntil>FDateTime::UtcNow().ToUnixTimestamp()))
    { L.Fail(TEXT("Profile unavailable or suspended")); return true; }
    if(L.Probe && Side==TEXT("Collect"))
    {
        const auto Outcome=FrontierDeferred::Collect(*P.Career);
        if(Outcome.Granted!=1 || Outcome.Failed || FrontierDeferred::Collect(*P.Career).Granted)
            L.Fail(TEXT("Pending result not granted once"));
        else
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK GRANTED once"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK PASS map=%d party=%d receipt=1"),L.World.Map,Count);
            L.Printed=true;
            FPlatformMisc::RequestExit(false);
        }
        return true;
    }
    if(L.CombatProbe && L.Expedition && (L.Headless || !L.Authority) && FParse::Param(FCommandLine::Get(),TEXT("FrontierC12")))
    {
        L.Quality=MakeShared<FFrontierLineQuality>(L.World.Map,Count,L.Headless?-1:P.RoleIndex,L.Now);
    }
    if(!L.Practice && !L.StartSocket(L.Port))
    { L.Fail(TEXT("Local port unavailable")); return true; }
    if(!URL.GetOption(TEXT("Arena="),nullptr))
    {
        P.Shared->WorldFx.PrepareObjects(P);
        uint32 Props=0;
        if(!P.Shared->WorldFx.LinkCatalog(P,L.World.Map,Props,L.BreakableMask))
        { L.Fail(TEXT("Invalid mission object table")); return true; }
        L.CatalogCode=FrontierCatalog::Campaign(L.World.Map,Props,P.Campaign.Spawn,P.Campaign.Exit,P.Campaign.Gate);
        FrontierCatalog::FStamp Stamped{L.CatalogCode};
        for(const auto& Job:P.Campaign.Jobs) Stamped.At(Job.Point);

        L.World.Cast=L.CatalogCode=Stamped.Result();
        if (L.Probe) UE_LOG(LogTemp,Display,TEXT("FRONTIER_CATALOG map=%d code=%08X props=%d"),
            L.World.Map,L.CatalogCode,int32(FMath::CountBits(L.BreakableMask)));
    }
    P.Deck.bOpen=false;
    P.GetCharacterMovement()->DisableMovement();
    P.SetActorEnableCollision(false);
    // Hide the local suit only. Enemy meshes use the pilot as their component owner.
    if(P.Suit && P.Suit->GetChildActor()) P.Suit->GetChildActor()->SetActorHiddenInGame(true);
    if(P.Suit) P.Suit->SetVisibility(false,true);
    if(P.HasMissionView())
    {
        P.ApplyGraphics();
        if(auto* PC=UGameplayStatics::GetPlayerController(&P,0))
        {
            PC->bShowMouseCursor=true;
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    const bool DirectoryArena=FParse::Param(FCommandLine::Get(),TEXT("FrontierDirectoryArena"));
    if(DirectoryArena || FParse::Param(FCommandLine::Get(),TEXT("FrontierDirectoryMission")))
    {
        const bool Match=DirectoryArena?
            (L.PvP() && L.World.Board.Pick && URL.GetOption(TEXT("Arena="),nullptr) &&
             FParse::Param(FCommandLine::Get(),TEXT("FrontierQueueTest")) && !URL.HasOption(TEXT("Requeue"))):
            (L.Expedition && L.CombatProbe && L.LastMap==L.World.Map);
        if(!L.Probe || !Match ||
            (!L.Headless && (L.Authority || URL.HasOption(TEXT("Restore=")))))
        { L.Fail(TEXT("Invalid C13 mission configuration")); return true; }
        if(L.Headless)
        {
            L.LocalRoster=MakeShared<FFrontierC13Roster>();
            if(!L.LocalRoster->Load(DirectoryArena?int32(L.World.Board.Id):L.World.Map,Count,L.World.Run,
               FString(URL.GetOption(TEXT("Restore="),TEXT("0")))==TEXT("1"),DirectoryArena?int32(L.World.Board.Mode):0))
            { L.Fail(TEXT("Directory roster mismatch")); return true; }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 HANDOFF map=%d seats=%d replayBlocked=1"),DirectoryArena?int32(L.World.Board.Id):L.World.Map,Count);
        }
        else if(!FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_SERVER_KEY")).IsEmpty() ||
                !FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_CLAIM")).IsEmpty() ||
                !FFrontierC13Roster::ReadTicket(FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_TICKET")),L.Proof))
        { L.Fail(TEXT("Invalid individual C13 credentials")); return true; }
#if PLATFORM_WINDOWS
        if(DirectoryArena && !L.Headless && FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaSeats")))
        {
            if(P.HasMissionView() || Count!=10 || L.Authority)
            { L.Fail(TEXT("Grouped clients require an isolated 5v5 test")); return true; }
            for(int32 N=1;N<5;++N)
            {
                auto& Seat=L.ProbeSeats.AddDefaulted_GetRef();
                Seat.Connection=MakeShared<FFrontierLink>();
                FFrontierLink& Client=*Seat.Connection;
                Client.IsProbeSeat=Client.Probe=true;
                Client.World.Count=Count;
                Client.World.Map=L.World.Map;
                Client.World.Board.Pick=L.World.Board.Pick;
                Client.Port=L.Port;
                Client.Born=Client.Now=Client.Last=L.Now;
                Seat.Profile.Reset(UFrontierCareer::ReadSlot(FString::Printf(TEXT("FrontierQA_Arena%d"),N)));
                const FString Token=FPlatformMisc::GetEnvironmentVariable(*FString::Printf(TEXT("FRONTIER_C13_TICKET_%d"),N));
                const FString Job=FPlatformMisc::GetEnvironmentVariable(*FString::Printf(TEXT("FRONTIER_C13_ROLE_%d"),N));
                if(!Seat.Profile.IsValid() || !FrontierDeferred::Bind(*Seat.Profile.Get()) ||
                   !FFrontierC13Roster::ReadTicket(Token,Client.Proof) || !LexTryParseString(Seat.Role,*Job) ||
                   !P.Campaign.Classes.IsValidIndex(Seat.Role) || !Client.StartSocket(Client.Port))
                { L.Fail(TEXT("Invalid synthetic client")); return true; }
            }
        }
#endif
    }
#endif
    if(L.Authority)
    {
        if(L.World.Board.Id) L.BeginArena(P,L.World.Board);
        if(!L.Arena && L.IsDuel() && !L.DuelSpawns(P)) { L.Fail(TEXT("No valid duel positions")); return true; }
        if(!L.World.Run.IsValid()) L.World.Run=FGuid::NewGuid();
        if(L.Expedition && FString(URL.GetOption(TEXT("Restore="),TEXT("0")))==TEXT("1") && !L.Persist(P,true))
        { L.Fail(TEXT("Invalid campaign checkpoint")); return true; }
        if(!L.Headless) L.Register(P,P.Career->OwnerId(),P.RoleIndex,nullptr);
        if(L.Practice)
        {
            const auto& Team=P.NetworkDesk->ArenaParty;
            for(int32 I=1;I<L.World.Count;++I)
                L.Register(P,I%2?FGuid::NewGuid():Team.Allies[I/2],Team.Roles[I],nullptr);
            if(!L.Arena || L.World.Joined!=L.World.Count) { L.Fail(TEXT("Invalid training roster")); return true; }
            L.Born=L.Last=L.Now=FPlatformTime::Seconds();
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK READY map=%d party=%d server=%d"),L.World.Map,Count,int32(L.Headless));
    }
    else if(URL.HasOption(TEXT("Requeue")))
    {
        if(!P.NetworkDesk || !L.PvP() || !P.NetworkDesk->ReturnSeat.Valid(P.Career->OwnerId()))
        { L.Fail(TEXT("Squad expired")); return true; }
        const auto& Saved=P.NetworkDesk->ReturnSeat;
        if(Saved.Port!=L.Port || Saved.Count!=L.World.Count || Saved.Role!=P.RoleIndex)
        { L.Fail(TEXT("Invalid squad")); return true; }
        L.Proof=Saved.Ticket;
        L.Reforming=true;
    }
    else if(L.Expedition) L.Remember(P,true);
    return true;
} // Boot

void FFrontierLink::Send(const FPacket& Data,const FInternetAddr& To)
{
    static_assert(sizeof(FPacket)<1200 && std::is_trivially_copyable_v<FPacket>);
    int32 Bytes=0;
    // Pack the fixed-width prefix and only the rows identified by the bit mask.
    // Empty frames (inputs, acks, leaves) never carry position payloads.
    static_assert(std::is_standard_layout_v<FPacket> && sizeof(FPacket)==offsetof(FPacket,Rows)+sizeof(FRow)*(Max+Targets));
    FPacket Packed=Data;
    int32 Used=0;
    if(Data.Op==State)
    {
        for(int32 I=0;I<Max+Targets;++I)
            if(Data.Mask&(1u<<I)) Packed.Rows[Used++]=Data.Rows[I];
    }
    else if(Data.Op==Hello) Used=1;
    const int32 Size=int32(offsetof(FPacket,Rows)+Used*sizeof(FRow));
    const auto* Payload=reinterpret_cast<const uint8*>(&Packed);
    if(Quality) Quality->Send(*Socket,Payload,Size,To,Now);
    else Socket->SendTo(Payload,Size,Bytes,To);
}

// Find a walkable pair before accepting either duellist. Never stack pilots
// when one side of the landing pad backs onto a wall.
bool FFrontierLink::DuelSpawns(AFrontierPilot& P)
{
    const FVector Centre=P.Campaign.Spawn;
    for(double Gap:{800.,650.,500.,350.})
    for(double Split:{.5,.25,.75,0.,1.})
    for(int32 N=0;N<8;++N)
    {
        const auto Axis=FRotator(0.,90.+22.5*N,0.).Vector();
        FVector A=Centre-Axis*(Gap*Split), B=Centre+Axis*(Gap*(1.-Split));
        if(!StepOnGround(P,Centre,A) || !StepOnGround(P,Centre,B) || !ClearPath(P,A,B)) continue;
        Seats[0].Origin=A; Seats[1].Origin=B;
        if(Probe) UE_LOG(LogTemp,Display,TEXT("FRONTIER_DUEL READY gap=%.0f"),FVector::Dist2D(A,B));
        return true;
    }
    return false;
}

void FFrontierLink::Register(AFrontierPilot& P,const FGuid& Owner,int32 Role,TSharedPtr<FInternetAddr> From,FGuid PreviousKey,uint32 ResumeCast)
{
    if(!Owner.IsValid() || !P.Campaign.Classes.IsValidIndex(Role)) return;
    for(int32 I=0;I<World.Joined;++I)
    {
        auto& S=Seats[I];
        if(From && S.Address && *S.Address==*From && (!Expedition || S.Owner!=Owner || PreviousKey!=S.Key)) return;
        if(S.Owner==Owner)
        {
            // Possessing a public pilot ID never suffices to take control of a seat.
            if(Expedition && From && !S.Departed && !S.Confirmed && S.Key==PreviousKey &&
               PreviousKey.IsValid() && Now-S.Last<30. && Role==World.Rows[I].Role)
            {
                if(!S.Address || !(*S.Address==*From))
                {
                    if(Quality) Quality->Rebind(From->GetPort(),!S.Fire && !S.PendingCast && S.Motion.IsNearlyZero() && Now-S.Last>.30);
                    S.Address=From; S.Last=Now; S.Fire=S.PendingCast=false;
                    S.Motion=FVector::ZeroVector; S.Ack=0; S.Seen=0;
                    // Rebinding the same pilot must not auto-cast a historic skill.
                    // Fresh processes restart their cast counter at zero.
                    S.Cast=ResumeCast;
                    World.Route.Resumed|=uint8(1u<<I);
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 REJOIN seat=%d stage=%d lives=%d"),I,World.Stage,World.Rows[I].Lives);
                }
                return;
            }
            if(From) { FPacket Denied; Denied.Op=Busy; Send(Denied,*From); }
            return;
        }
    }
    if(World.Started || (World.Joined>=World.Count && !World.Vacant))
    {
        if(From) { FPacket Denied; Denied.Op=Busy; Send(Denied,*From); }
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(LocalRoster)
    {
        const int32 Slot=LocalRoster->Resolve(PreviousKey,Role);
        if(Slot==INDEX_NONE || Slot<World.Joined)
        {
            if(From) { FPacket Denied; Denied.Op=Busy; Send(Denied,*From); }
            return;
        }
        // The host and the advertised order are authoritative. Later hellos
        // retry automatically if their seat's predecessor has not arrived yet.
        if(Slot!=World.Joined) return;
        LocalRoster->Members[Slot].Ticket.Invalidate();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 ADMIT seat=%d role=%d"),Slot,Role);
    }
#endif
    if(Reforming)
    {
        // Keep the entire side even if the last seat arrives before its leader.
        // A fresh player may only fill a vacancy, never claim an ally's key.
        int32 Slot=INDEX_NONE;
        for(int32 J=0;J<World.Count;++J)
            if(Owner==LastOwners[J] && LastKeys[J].IsValid() && PreviousKey==LastKeys[J] && Role==LastRoles[J]) Slot=J;
        if(Slot==INDEX_NONE)
        {
            if(PreviousKey.IsValid()) return;
            for(int32 J=0;J<World.Count;++J) if(Owner==LastOwners[J] && LastKeys[J].IsValid()) return;
            if(LastKeys[World.Joined].IsValid()) return;
        }
        else if(Slot!=World.Joined) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_QUEUE accepted seat=%d team=%d retained=%d"),World.Joined,World.Joined%2,int32(Slot>=0));
    }
    const int32 I=World.Vacant?int32(FMath::CountTrailingZeros(uint32(World.Vacant))):World.Joined++;
    World.Vacant&=uint8(~(1u<<I));
    auto& S=Seats[I];
    S.Owner=Owner; S.Key=FGuid::NewGuid(); S.Address=From; S.Last=Now;
    auto& Row=World.Rows[I];
    Row.Role=Role; Row.Team=PvP()?I%2:0;
    Row.Yaw=Row.Team?180.f:0.f;
    if(World.Route.Gear)
    {
        if(!EquipSeat(P.BaseClasses,I,Role,World,true)) { Fail(TEXT("Invalid server equipment")); return; }
        World.Route.LoadoutCRC=GearDigest(World.Joined);
    }
    const auto& Gear=Loadout(P,I,Role);
    Row.HP=Gear.HP;
    Row.Ammo=uint16(Gear.Capacity);
    if(Arena) S.Origin=Arena->Layout.Spawn(Row.Team,I/2);
    else if(IsDuel()) Row.Yaw=float((Seats[1-I].Origin-S.Origin).Rotation().Yaw);
    else
    {
        S.Origin=P.Campaign.Spawn;
        const auto Offset=PvP()?FVector(Row.Team?350.:-350.,(I/2-World.Count/4)*110.,0):FVector(0,110.*(I==2?-1:I),0);
        for(double Multiplier:{1.,.75,.5,.25,0.})
        {
            FVector Pos=S.Origin+Offset*Multiplier;
            if(StepOnGround(P,S.Origin,Pos)) { S.Origin=Pos; break; }
        }
    }
    Row.Place(S.Origin);
    Row.Online=1;
    if(Expedition) ChooseLeader();
    if(!From) { if(!Practice || !I) Self=I; S.ReadyToPlay=true; }
}

FrontierDeferred::FTicket FFrontierLink::Ticket(int32 I) const
{
    const FRow& R=World.Rows[I];
    return {Seats[I].Owner,World.Run,World.Board.Id?int32(World.Board.Id):World.Map,R.Role,PvP()?World.Count/2:World.Count,R.Team,PvP()};
}

// Validate the envelope before touching heartbeat, sequence or pawn state.
// Snapshot acknowledgements refer to frames this authority has already sent.
bool FFrontierLink::ValidOrder(const FPacket& D,int32 I) const
{
    if(!Authority || I<0 || I>=World.Joined || World.Joined>World.Count || World.Count>Max ||
       (D.Op!=Input && D.Op!=Leave && D.Op!=Confirm) || D.Magic!=World.Magic ||
       !D.Run.IsValid() || D.Run!=World.Run || !D.Key.IsValid() || D.Seat!=-1 ||
       D.Mask || D.Leader || D.MVP || D.Vacant || D.Started || D.Winner!=-1 || D.Joined ||
       D.Stage || D.FinalBoss || D.BossKills || D.Menu>1 || D.Route.ReadyMask>1 || D.Ack>Frame)
        return false;
    const auto& S=Seats[I];
    if(S.Departed || (World.Vacant&(1u<<I)) ||
       (Expedition && World.Started && !Finish && (Now-S.Last>=30. || ExtractionStalled(I))) ||
       D.Key!=S.Key || D.Sequence<=S.Ack || (S.Ack && D.Sequence-S.Ack>4096) || (S.Confirmed && D.Op!=Confirm))
        return false;
    if(D.Op!=Input)
        return (D.Op==Confirm ? Finish!=0 : !Finish) && !D.Cast && !D.Firing && !D.Menu && !D.Route.Actions &&
            !D.Route.ReadyMask && !D.Ack && D.Forward==0 && D.Right==0 && D.Angle==0;
    return D.Firing>=0 && D.Firing<=1 && D.Cast>=S.Cast && D.Cast-S.Cast<=64 &&
        !(D.Route.Actions & ~(Expedition?15:8)) && FMath::IsFinite(D.Forward) &&
        FMath::IsFinite(D.Right) && FMath::IsFinite(D.Angle) &&
        FMath::Abs(D.Angle)<=360.f && FMath::Abs(D.Forward)<=1.f && FMath::Abs(D.Right)<=1.f;
}

void FFrontierLink::Command(AFrontierPilot& P,const FPacket& D,int32 I)
{
    if(!ValidOrder(D,I)) { ++Rejected; return; }
    auto& S=Seats[I];
    auto& R=World.Rows[I];
    if(Quality && D.Op==Input && D.Ack) Quality->Compare(I,D.Ack,D.BrokenLo);
    S.Ack=D.Sequence; S.Last=Now;
    if(Expedition && D.Op==Input && D.Ack<=Frame) S.Seen=FMath::Max(S.Seen,D.Ack);
    if(!Expedition || (D.Op==Input && D.Route.ReadyMask==1))
    {
        S.ReadyToPlay=true;
        if(Expedition) World.Route.ReadyMask|=uint8(1u<<I);
    }
    if(D.Op==Confirm && Finish)
    {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        const bool NewReceipt=LocalRoster && Expedition && !S.Confirmed;
#endif
        S.Confirmed=true;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        if(NewReceipt)
        {
            // A client may exit as soon as it receives Settled. Never require
            // that client to confirm again after replacing this authority.
            if(!Persist(P,false)) { Fail(TEXT("Could not save final receipt")); return; }
            if(Probe && !SavedRestored && FParse::Param(FCommandLine::Get(),TEXT("FrontierCrashReceipt")))
            {
                Printed=true;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 CUT receipt seat=%d"),I);
                GLog->Flush();
                return;
            }
        }
#endif
        if(S.Address)
        {
            FPacket Reply;
            Reply.Op=Settled; Reply.Run=World.Run; Reply.Key=S.Key; Reply.Ack=S.Ack;
            Send(Reply,*S.Address);
        }
        else Receipt=true;
        return;
    }
    if(D.Op==Leave && !Finish)
    {
        if(!World.Started)
        {
            if(Replaceable()) { Vacate(I); return; }
            // A fixed roster must restart without mutating its reserved seats.
            for(int32 J=0;J<World.Joined;++J) if(Seats[J].Address)
            {
                FPacket Stop; Stop.Op=Busy; Stop.Key=Seats[J].Key; Stop.Run=World.Run;
                Send(Stop,*Seats[J].Address);
            }
            Fail(TEXT("Room closed before start")); return;
        }
        DepartSeat(I);
        return;
    }
    if(D.Op!=Input || !World.Started || Finish || S.Departed) return;
    const bool Pressed=D.Cast>S.Cast;
    S.Cast=D.Cast;
    S.Menu=D.Menu!=0;
    if(S.Menu || R.HP<=0 || !R.Online || !R.Lives)
    {
        S.Motion=FVector::ZeroVector; S.Fire=S.PendingCast=false;
        return;
    }
    if(Expedition)
    {
        if(World.Route.Phase==Landing || World.Route.Phase>=Extraction ||
           (World.Route.Phase==Transit && (World.Route.TransitMask&(1u<<I)))) return;
        if((D.Route.Actions&1) && Now>=S.DodgeUntil) S.DodgeUntil=Now+1.7;
        if(World.Route.Gear && (D.Route.Actions&2)) UseEquippedKit(I,D.Route.Pocket,D.Route.Expected);
        else if((D.Route.Actions&2) && World.Route.Kits[I] && Now>=S.HealUntil && R.HP<P.BaseClasses[R.Role].HP)
        {
            --World.Route.Kits[I];
            const float Life=P.BaseClasses[R.Role].HP;
            R.HP=FMath::Min(Life,R.HP+Life*.5f); S.HealUntil=Now+2.;
        }
        if((D.Route.Actions&4) && Now>=S.HopUntil && S.RushLeft<=0)
            StartHop(P,I,FVector(D.Forward,D.Right,0));
    }
    if(D.Route.Actions&8)
    {
        const auto& Weapon=Loadout(P,I,R.Role);
        FrontierWeaponClock::StartReload(Weapon.Capacity,R.Ammo,Weapon.Reload,R.Reload);
    }
    S.PendingCast|=Pressed;
    S.Motion=FVector(D.Forward,D.Right,0).GetClampedToMaxSize(1.);
    R.Yaw=FRotator::NormalizeAxis(D.Angle);
    S.Fire=D.Firing==1;
}

void FFrontierLink::Accept(AFrontierPilot& P,const FPacket& D)
{
    if(D.Route.Campaign!=uint8(Expedition) || D.Route.Phase>Summary || !(D.Route.Progress>=0 && D.Route.Progress<=1) ||
       D.Route.Goal().ContainsNaN() || D.Route.Goal().GetAbsMax()>1.e7) return;
    if(Quality && D.Op==State && D.Sequence<=View.Sequence) ++Quality->Stale;
    if(D.Op!=State || D.Sequence<=View.Sequence || D.Joined<1 || D.Joined>World.Count ||
       D.Seat<0 || D.Seat>=D.Joined || !D.Key.IsValid() || !D.Run.IsValid() ||
       D.Stage<0 || D.Stage>3 || D.Winner< -1 || D.Winner>2 || !(D.Mask&(1u<<D.Seat)) ||
       D.FinalBoss>1 || D.BossKills>D.FinalBoss || D.Fuel.Bursts>1 || D.Fuel.Bursts<View.Fuel.Bursts ||
       (View.Broken()&~D.Broken())!=0 ||
       D.Fuel.At().ContainsNaN() || D.Fuel.At().GetAbsMax()>1.e7 || !(D.Fuel.HP>=0 && D.Fuel.HP<=50) ||
       (D.Fuel.Bursts && D.Fuel.HP>0) || (D.FinalBoss && (PvP() || D.Stage!=3)) ||
       (View.Key.IsValid() && (D.Key!=View.Key || D.Seat!=Self || D.Run!=View.Run))) return;
    if(Expedition && (D.Leader>D.Joined || D.MVP>D.Joined || (D.Winner<0 && D.MVP) ||
        (D.Vacant && (D.Started || (D.Vacant>>D.Joined) || (D.Vacant&(1u<<D.Seat)))))) return;
    for(int32 I=0;I<Max+Targets;++I)
    {
        if(!(D.Mask&(1u<<I))) continue;
        const auto& R=D.Rows[I];
        if(!FMath::IsFinite(R.X) || !FMath::IsFinite(R.Y) || !FMath::IsFinite(R.Z) ||
           !FMath::IsFinite(R.Yaw) || !FMath::IsFinite(R.HP) || R.HP<0 || R.HP>1.e7f ||
           R.At().GetAbsMax()>1.e7 || FMath::Abs(R.Yaw)>360 || R.Lives<0 || R.Lives>3 ||
           R.Anchor().ContainsNaN() || R.Anchor().GetAbsMax()>1.e7 || R.Fire<0 || !(R.TraceCm>=0 && R.TraceCm<1.e7f) ||
           !(R.PowerLeft>=0 && R.PowerLeft<=120 && R.PowerCooldown>=0 && R.PowerCooldown<=120 &&
             R.Reload>=0 && R.Reload<=60 && R.Armor>=0 && R.Armor<=1.e7f) || R.Ammo>1024 ||
           (I>=Max && R.HP>0 && !(D.FinalBoss ? I==Max && R.Role==FrontierMissions::BossPage(D.Map) : FrontierEncounters::IsUnit(R.Role))) ||
           (R.Online!=0 && R.Online!=1) || (I<Max && (R.Team!=(PvP()?I%2:0) ||
             !P.BaseClasses.IsValidIndex(R.Role)))) return;
    }
    if(D.Board.Id)
    {
        if(!Arena && D.Board.Id<=FrontierArenas::Count)
        {
            FrontierArenas::FLayout Local;
            Local.Build(D.Board.Id);
            CatalogCode=FrontierCatalog::Arena(Local);
        }
    }
    if(!CatalogCode || D.Cast!=CatalogCode || (D.Broken()&~BreakableMask)!=0)
    { Fail(TEXT("Mission object table mismatch")); return; }
    if(D.Route.Gear!=World.Route.Gear || (D.Route.Gear && !MatchLoadouts(P.BaseClasses,D)))
    { Fail(TEXT("Equipment snapshot mismatch")); return; }
    if(D.Board.Id)
    {
        if(!PvP() || !D.Board.Valid(World.Count) || !P.GetWorld()->URL.GetOption(TEXT("Arena="),nullptr) ||
           (View.Board.Id && (View.Board.Id!=D.Board.Id || View.Board.Mode!=D.Board.Mode || (View.Board.Bursts&~D.Board.Bursts)))) return;
        if(Reforming && P.NetworkDesk && (D.Run==P.NetworkDesk->ReturnSeat.Run ||
            D.Board.Id==P.NetworkDesk->ReturnSeat.Map || D.Seat!=P.NetworkDesk->ReturnSeat.Seat)) return;
        if(!Arena) BeginArena(P,D.Board);
    }
    else if(Arena || P.GetWorld()->URL.GetOption(TEXT("Arena="),nullptr)) return;
    const auto Previous=View;
    Self=D.Seat; View=D;
    for(int32 I=0;I<Max+Targets;++I)
        if(!(D.Mask&(1u<<I))) View.Rows[I]=Previous.Rows[I];
    const auto& Me=View.Rows[Self];
    if(!Previous.Key.IsValid())
    {
        Claim={P.Career->OwnerId(),View.Run,View.Board.Id?int32(View.Board.Id):View.Map,Me.Role,PvP()?World.Count/2:World.Count,Me.Team,PvP()};
        CurrentYaw=Me.Yaw;
        if(Expedition)
        {
            ReadyVote=(View.Route.ReadyMask&(1u<<Self))!=0;
            Proof=View.Key;
            if(!Remember(P,false)) { Fail(TEXT("Cannot save reconnect ticket")); return; }
        }
    }
    if(Claim.Role!=Me.Role || Claim.Team!=Me.Team) { Fail(TEXT("Identity mismatch")); return; }
    if(Quality) Quality->Accept(Now,View.Ack);
    LastState=Now;
    if(View.Started && !Start) Start=Now;
    if(View.Started && View.Ack)
    {
        const double Delta=FVector::Distance(Predicted,Me.At());
        if(Quality)
        {
            // The final lift clears TransitMask on the same step as the last
            // passenger teleports. Both sides of that lift are still stage 3.
            const bool Continuous=Previous.Started && View.Stage==Previous.Stage &&
                Previous.FinalBoss==View.FinalBoss && Me.HP>0 &&
                Previous.Rows[Self].HP>0 && Previous.Rows[Self].Lives==Me.Lives &&
                !((Previous.Route.TransitMask^View.Route.TransitMask)&(1u<<Self));
            Quality->Correct(Delta,Continuous);
        }
        Distance+=float(FVector::Distance(Previous.Rows[Self].At(),Me.At()));
        Turn+=FMath::Abs(FMath::FindDeltaAngleDegrees(Previous.Rows[Self].Yaw,Me.Yaw));
        if(Injected && !Fixed && Delta>350.) Fixed=true;
        ++Seen;
    }
    Predicted=Me.At();
}

void FFrontierLink::Receive(AFrontierPilot& P)
{
    const auto From=ServerAddress->Clone();
    for(int32 N=0;N<128;++N)
    {
        uint32 Available=0;
        if(!Socket->HasPendingData(Available)) break;
        uint8 Buffer[sizeof(FPacket)+1];
        int32 Bytes=0;
        constexpr int32 Prefix=int32(offsetof(FPacket,Rows));
        if(!Socket->RecvFrom(Buffer,sizeof(Buffer),Bytes,*From) || Bytes<Prefix || Bytes>int32(sizeof(FPacket))) continue;
        FPacket D;
        if(Quality) Quality->Rx+=Bytes;
        FMemory::Memcpy(&D,Buffer,Prefix);
        if(D.Magic!=World.Magic || D.Mask>=(1u<<(Max+Targets)) || D.Op<Hello || D.Op>Confirm) continue;
        const uint32 Bits=D.Op==State?D.Mask:D.Op==Hello?1u:0u;
        if(Bytes!=Prefix+int32(FMath::CountBits(Bits)*sizeof(FRow))) continue;
        int32 Cursor=Prefix;
        for(int32 I=0;I<Max+Targets;++I)
        {
            if(!(Bits&(1u<<I))) continue;
            FMemory::Memcpy(&D.Rows[I],Buffer+Cursor,sizeof(FRow));
            Cursor+=sizeof(FRow);
        }
        if(!Authority)
        {
            if(!(*From==*ServerAddress)) continue;
            if(D.Op==Settled && Collected && D.Run==View.Run && D.Key==View.Key)
            { Receipt=true; continue; }
            if(D.Op==Busy && (Self<0 || (D.Key==View.Key && D.Run==View.Run)))
            { Fail(TEXT("Room closed, full or profile in use")); return; }
            if(D.Count==World.Count && D.Map==World.Map && D.Duel==World.Duel) Accept(P,D);
        }
        else if(D.Op==Hello)
        {
            if(Arena && Finish) continue;
            if((Arena || D.BrokenLo==CatalogCode) && D.Count==World.Count && D.Map==World.Map && D.Duel==World.Duel && D.Route.Campaign==uint8(Expedition)
               && (!Arena || (!D.Board.Pick || D.Board.Pick==World.Board.Mode || D.Board.Pick==World.Board.Pick)))
                Register(P,D.Key,D.Rows[0].Role,From->Clone(),D.Run,D.Cast);
            else { FPacket Refusal; Refusal.Op=Busy; Send(Refusal,*From); }
        }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        else if(LocalRoster && SavedRestored && Finish && D.Op==Confirm)
        {
            // After collecting a reward the client only resends Confirm.
            // Rebind this receipt only. Never accept movement or a new identity.
            if(D.Run!=World.Run || !D.Key.IsValid()) continue;
            for(int32 I=0;I<World.Joined;++I)
            {
                auto& S=Seats[I];
                if(S.Departed || !S.Published || S.Key!=D.Key || D.Sequence<=S.Ack) continue;
                if(!S.Address)
                {
                    S.Address=From->Clone();
                    World.Route.Resumed|=uint8(1u<<I);
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 REJOIN seat=%d receipt=1"),I);
                }
                if(*From==*S.Address) Command(P,D,I);
                break;
            }
        }
#endif
        else
        {
            for(int32 I=0;I<World.Joined;++I)
                if(Seats[I].Address && *From==*Seats[I].Address) { Command(P,D,I); break; }
        }
        if(Printed || Failed) return;
    }
}

void FFrontierLink::Snapshot(AFrontierPilot& P)
{
    ++Frame;
    for(int32 I=0;I<World.Joined;++I)
    {
        auto& S=Seats[I];
        if(S.Departed || (World.Vacant&(1u<<I)) || S.Confirmed || (Practice && I!=Self)) continue;
        FPacket D=World;
        D.Op=State; D.Key=S.Key; D.Seat=I; D.Sequence=Frame; D.Ack=S.Ack;
        for(int32 J=0;J<Max+Targets;++J)
        {
            if(J>=World.Joined && J<Max) continue;
            if(J>=Max && PvP()) continue;
            const auto& R=World.Rows[J];
            const auto& Previous=LastSent.Rows[J];
            const bool Changed=Previous.Effects!=R.Effects || Previous.Lives!=R.Lives || Previous.Fire!=R.Fire ||
                (Previous.HP>0)!=(R.HP>0) || (R.PowerLeft>0)!=(Previous.PowerLeft>0);
            const bool Distant=FVector::DistSquared2D(World.Rows[I].At(),R.At())>FMath::Square(Probe?165.:1600.);
            // Only active opponents at distance may have their movement throttled.
            // Death, departure, friendly observer targets, roster and results are immediate.
            if(!Practice && J!=I && !Changed && Distant && R.HP>0 && R.Online && World.Started && !Finish && Frame>6 &&
               (PvP() || (Probe && !CombatProbe)) &&
               (J>=Max || (R.Team!=World.Rows[I].Team && World.Rows[I].Lives)) && Frame%6!=0)
            { D.Rows[J]=FRow{}; ++Skipped; continue; }
            D.Mask|=1u<<J;
        }
        ++Sent;
        if(Quality) Quality->Publish(I,Frame,Now,D.Rows[I].At(),D.Winner>=0,FCrc::MemCrc32(D.Rows,sizeof(D.Rows)));
        if(S.Address) Send(D,*S.Address);
        else if(I==Self) Accept(P,D);
    }
    LastSent=World;
} // Snapshot

#include "FrontierLinkAuthority.inl"
#include "FrontierLinkBattle.inl"
#include "FrontierLinkRush.inl"
#include "FrontierLinkEnemies.inl"
#include "FrontierLinkCampaign.inl"
#include "FrontierLinkPads.inl"
#include "FrontierLinkArena.inl"

void FFrontierLink::Hit(AFrontierPilot& P,int32 Target,float Damage)
{
    auto& R=World.Rows[Target];
    if(R.HP<=0 || R.Lives<=0 || !R.Online) return;
    if (!PvP() && Target>=Max && Target<Max+Targets && Damage>0)
        Brains[Target-Max].Disengage.Contact();
    const float Taken=FMath::Min(R.Armor,Damage);
    R.Armor-=Taken;
    R.HP=FMath::Max(0.f,R.HP-(Damage-Taken));
    if(R.HP>0) return;
    --R.Lives;
    if(Arena && World.Board.Mode==FrontierArena::Deathmatch && Target<World.Count) ++World.Board.Score[1-R.Team];
    if(Expedition && Target<World.Count)
    {
        Seats[Target].HopUntil=0;
        World.Route.Hop[Target]=0;
    }
    R.PowerLeft=0; R.Effects=0;
    if(Target>=Max) { if(World.FinalBoss) ++World.BossKills; return; }
    auto& S=Seats[Target];
    S.RushLeft=0;
    S.Respawn=Now+(Probe && !FullTrial?.35:2.5);
    S.Motion=FVector::ZeroVector; S.Fire=S.PendingCast=false;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK DEATH seat=%d team=%d lives=%d"),Target,R.Team,R.Lives);
}

void FFrontierLink::End(AFrontierPilot& P,int32 WinningTeam)
{
    if(Finish) return;
    if(Practice) { World.Winner=WinningTeam; Finish=Now; return; }
    if(Expedition) CloseLedger();
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    // Journal the outcome before either the personal mailboxes or the directory
    // can observe it. A replacement authority will replay the same decision.
    if(LocalRoster && Expedition && !Persist(P,false,WinningTeam)) { Fail(TEXT("Could not save result decision")); return; }
#endif
    const auto& Map=P.Campaign.Maps[World.Map-1];
    TArray<int32> Kills;
    if(Expedition && WinningTeam==0)
    {
        for(int32 Stage=1;Stage<=3;++Stage)
            for(int32 J=0;J<Targets;++J)
            {
                const int32 Species=FrontierCoopStages::SpeciesFor(World.Map,Stage,J);
                if(FrontierEncounters::IsDrop(Species)) Kills.Add(Species);
            }
        if(FrontierEncounters::IsDrop(Map.BossId)) Kills.Add(Map.BossId);
    }
    bool Complete=true;
    for(int32 I=0;I<World.Joined;++I)
    {
        auto& S=Seats[I];
        if(S.Published) continue;
        const auto& R=World.Rows[I];
        // A completed PvP match pays the participation chest on either side.
        // PvE retains the campaign victory rule. Quitting with lives forfeits it.
        const bool Won=(PvP() || R.Team==WinningTeam) && (!S.Departed || R.Lives==0);
        FrontierPersonalLoot::FExtraction Reward;
        Reward.Deaths=3-R.Lives;
        if(!PvP())
        {
            Reward.bEligible=Won;
            Reward.XP=Map.MainXP+Map.BossXP;
            Reward.Credits=Map.MainCredits;
            Reward.Objectives=3;
            Reward.Supplies=3;
        }
        S.Published=FrontierDeferred::Publish(Ticket(I),Won,Reward,Kills,PvP()?int32(World.Run.A%6):0);
        Complete&=S.Published;
    }
    if(!Complete) { Fail(TEXT("Could not save result")); return; }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(LocalRoster && Arena)
    {
        int32 Eligible=0;
        for(int32 I=0;I<World.Joined;++I) if(!Seats[I].Departed || World.Rows[I].Lives==0) ++Eligible;
        if(World.Joined!=World.Count || !LocalRoster->CompleteArena(WinningTeam,Eligible))
        { Fail(TEXT("PvP directory settlement mismatch")); return; }
    }
    else if(LocalRoster)
    {
        uint32 Eligible=0;
        for(int32 I=0;I<World.Joined;++I)
        {
            const auto& R=World.Rows[I];
            if(R.Team==WinningTeam && (!Seats[I].Departed || R.Lives==0)) Eligible|=1u<<I;
        }
        if(World.Joined!=World.Count || !LocalRoster->Complete(Eligible,WinningTeam==0))
        { Fail(TEXT("Directory settlement mismatch")); return; }
        if(Probe && !SavedRestored && FParse::Param(FCommandLine::Get(),TEXT("FrontierCrashCommit")))
        {
            // Stop the supervisor's dedicated test process after the service
            // has committed but before clients can see the final snapshot.
            Printed=true;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 CUT commit"));
            GLog->Flush();
            return;
        }
    }
#endif
    World.Winner=WinningTeam;
    Finish=Now;
    if(Expedition) { SetPhase(Summary); if(!Persist(P,false)) Fail(TEXT("Could not save final state")); }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK RESULT winner=%d published=%d"),WinningTeam,World.Joined);
}

void FFrontierLink::Simulate(AFrontierPilot& P,float Dt)
{
    if(Finish) return;
    if(Expedition) { CampaignStep(P,Dt); return; }
    if(!World.Started)
    {
        if(World.Joined!=World.Count) return;
        for(int32 I=0;I<World.Count;++I) if(!Seats[I].ReadyToPlay) return;
        World.Started=1; Start=Now;
        if(Trial && !VerifyFields(P)) { Fail(TEXT("Support recipients")); return; }
        if(!PvP()) Wave(P);
    }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    if(Audit && !Printed)
    {
        if(++AuditTicks==100) FScreenshotRequest::RequestScreenshot(false);
        if(AuditTicks==540) Start=Now-181.;
    }
#endif
    const double Age=Now-Start;
    if(Practice) TrainBots(P,Dt);
    Engage(P,Dt);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    if(Probe && Arena && FParse::Param(FCommandLine::Get(),TEXT("FrontierQueueTest")))
    {
        if(Age>3.) End(P,Arena->Tick(World.Board,World.Rows,World.Count,Dt,181.));
        else Arena->Tick(World.Board,World.Rows,World.Count,Dt,Age);
        return;
    }
#endif
    if(Probe && !CombatProbe)
    {
        // Fixed test events run only in isolated profiles. Inputs and movement still use the real transport.
        if(StageHits<3 && Age>=1.8+.8*StageHits && World.Rows[0].HP>0)
        { Hit(P,0,1.e7f); ++StageHits; }
        if(Age>5.6 && World.Rows[0].Lives==0 && (!Headless || Seats[0].Departed))
            End(P,PvP() ? World.Map%2 : 0);
        return;
    }
    int32 Survivors[2]={};
    for(int32 I=0;I<World.Count;++I) if(!Seats[I].Departed && World.Rows[I].Lives)
        ++Survivors[World.Rows[I].Team];
    if(!Survivors[0] || (PvP() && !Survivors[1]))
    { End(P,Survivors[0]?0:(Survivors[1]?1:2)); return; }
    if(Arena)
    {
        const int32 Outcome=Arena->Tick(World.Board,World.Rows,World.Count,Dt,Age);
        if(Outcome>=0) End(P,Outcome);
        return;
    }
    if(Age>900.) { End(P,2); return; }
    if(PvP()) return;
    if(!Trial || FirstVolley) EnemyTurn(P,Dt);
    for(int32 J=0;J<Targets;++J) if(World.Rows[Max+J].Lives) return;
    if(World.FinalBoss) End(P,0);
    else Wave(P,World.Stage==3);
} // Simulate

void FFrontierLink::Return(AFrontierPilot& P,bool Final)
{
    if(Returning) return;
    if(Practice && !Final && !Failed && View.Started && Self>=0 && View.Rows[Self].Lives && !ConfirmingExit) { ConfirmingExit=true; return; }
    if(!Practice && !Final && !Failed && View.Started && Self>=0)
    {
        const auto& R=View.Rows[Self];
        if(!R.Lives)
        {
            if(!FrontierDeferred::Queue(*P.Career,Claim,R.Lives))
            { Error=TEXT("Cannot save the reward request. Retry."); return; }
            if(Probe && FrontierDeferred::Collect(*P.Career).Waiting==0)
            { Fail(TEXT("Expected pending reward")); return; }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK LEFT team=%d lives=0 penalty=0"),R.Team);
        }
        else
        {
            if(!ConfirmingExit) { ConfirmingExit=true; return; }
            P.Preferences->CoopBlockedUntil=FDateTime::UtcNow().ToUnixTimestamp()+180;
            P.SaveChoices();
        }
    }
    if(!Final && !Failed && Self>=0 && !Authority)
    {
        for(int32 N=0;N<3;++N)
        {
            FPacket Out; Out.Op=Leave; Out.Key=View.Key; Out.Run=View.Run; Out.Sequence=++Serial;
            Send(Out,*ServerAddress);
        }
    }
    Returning=true;
    Close();
    if(Probe)
    {
        if(LeftForTest && Expedition && !Final)
        {
            if(P.Preferences->CoopBlockedUntil-FDateTime::UtcNow().ToUnixTimestamp()<179)
            { Fail(TEXT("No host penalty")); return; }
            Printed=true;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 HOST LEFT penalty=180"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(LastMap && !Final) { WaitingForTeam=true; LastReport=Now; }
        else Report(P);
        return;
    }
    P.Deck.bTravel=true;
    UGameplayStatics::OpenLevel(&P,TEXT("/Game/Maps/RedArsenal"),true);
}

void FFrontierLink::Controls(AFrontierPilot& P,APlayerController* PC,float Dt)
{
    const auto Pressed=[PC](FKey Key){ return PC && PC->WasInputKeyJustPressed(Key); };
    const auto Held=[PC](FKey Key){ return PC && PC->IsInputKeyDown(Key); };
    int32 W=0,H=0; float X=0,Y=0;
    bool Tap=false;
    if(PC)
    {
        const FFrontierSurface Surface(*PC,W,H);
        Tap=Surface.Tap(X,Y);
    }
    const float Scale=FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
    X=(X-.5f*W)/Scale; Y/=Scale;
    const bool Exit=Pressed(EKeys::Escape) || (Tap && X>=423 && X<=622 && Y>=16 && Y<=74);
    if(Failed) { if(Exit || Pressed(EKeys::Enter)) Return(P,true); return; }
    if(Collected)
    {
        // Confirm only a committed receipt. Retrying this message never pays the chest again.
        if(!Receipt && Now-LastSend>=.1)
        {
            ++ConfirmAttempts;
            LastSend=Now;
            if(!Probe || ConfirmAttempts>1)
            {
                FPacket Ack; Ack.Op=Confirm; Ack.Key=View.Key; Ack.Run=View.Run; Ack.Sequence=++Serial;
                if(Authority) Command(P,Ack,Self); else Send(Ack,*ServerAddress);
            }
        }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
        if(Arena && Probe && Receipt && FParse::Param(FCommandLine::Get(),TEXT("FrontierQueueTest")))
        {
            if(Reforming || FParse::Param(FCommandLine::Get(),TEXT("FrontierDirectoryArena")))
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_QUEUE PASS seat=%d id=%d role=%d team=%d receipt=1"),Self,int32(View.Board.Id),View.Rows[Self].Role,View.Rows[Self].Team);
                Printed=true;
#if PLATFORM_WINDOWS
                if(IsProbeSeat || !ProbeSeats.IsEmpty()) return;
#endif
                FPlatformMisc::RequestExit(false);
                return;
            }
            if(Now-Finish>.45)
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_QUEUE first seat=%d id=%d role=%d team=%d receipt=1"),Self,int32(View.Board.Id),View.Rows[Self].Role,View.Rows[Self].Team);
                Tap=true; X=116; Y=447;
            }
        }
        if(Audit && ++AuditTicks==593)
        {
            FScreenshotRequest::RequestScreenshot(false);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA PASS id=%d size=%d mask=%d shots=%d receipt=%d"),int32(View.Board.Id),View.Count,int32(View.Board.Bursts),HitCount,int32(Receipt));
        }
        if(Audit && AuditTicks==601 && FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaChain")))
        {
            auto& Team=P.NetworkDesk->ArenaParty;
            if(Team.QAVisits==1)
            {
                Team.QARun=View.Run;
                Tap=true; X=116; Y=447;
            }
            else
            {
                bool Same=Team.QARun!=View.Run && Team.Size==View.Count/2;
                for(int32 N=0;N<Team.Size;++N)
                    Same&=Team.Allies[N]==Seats[2*N].Owner && Team.Roles[2*N]==View.Rows[2*N].Role;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA CHAIN same=%d visits=%d"),int32(Same),Team.QAVisits);
                if(Same && FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaMenu")))
                { Tap=true; X=-200; Y=447; }
                else FPlatformMisc::RequestExit(false);
            }
        }
#endif
        if(!Practice && !Probe && !RetryAt && Tap && !P.Shared->Shuttle &&
            Now-Finish>=FrontierRewards::RevealTime && Claim.Owner==P.Career->OwnerId() &&
            Claim.Run==View.Run && Self>=0 && Self<View.Joined && Claim.Role==View.Rows[Self].Role)
        {
            auto& Result=P.Shared->Debrief;
            const int32 Row=FrontierRewards::EquipAt(FrontierRewards::ELayout::Link,Result.Gear.Num(),X,Y);
            if(Row!=INDEX_NONE)
            {
                if(P.EquipReward(Result,Claim.Role,Row)) P.PlayCue(TEXT("Uplink"));
                return;
            }
        }
        if(Arena && (!Probe || FParse::Param(FCommandLine::Get(),TEXT("FrontierQueueTest"))))
        {
            if(Exit || (Tap && FMath::Abs(Y-447)<=25 && FMath::Abs(X+200)<=110)) Return(P,true);
            else if(Tap && FMath::Abs(Y-447)<=25 && FMath::Abs(X-116)<=194 && Now-Finish>.35)
            {
                if(Practice) Returning=Train(P,View.Count/2,View.Rows[Self].Role);
                else RetryAt=Now;
            }
            if(!Returning && RetryAt && (Receipt || Now-RetryAt>1.5)) Returning=Requeue(P);
            return;
        }
        const float ButtonY=IsDuel()?401.f:366.f;
        const bool ReturnTap=Tap && FMath::Abs(X)<=280 && FMath::Abs(Y-ButtonY)<=25;
        if(!Probe && (Exit || ReturnTap || Pressed(EKeys::Enter))) Return(P,true);
        return;
    }
    bool InterfaceTap=Tap && X>=423 && X<=622 && Y>=16 && Y<=74;
    if(View.Winner<0)
    {
        const bool LeaveTap=Tap && FMath::Abs(X)<180 && Y>=399 && Y<=457;
        const bool Resume=Tap && FMath::Abs(X)<180 && Y>=328 && Y<=386;
        if(Expedition && !View.Started && (LeaveTap || Pressed(EKeys::Enter) || Probe)) ReadyVote=true;
        if(Exit && !View.Started) { Return(P,false); return; }
        if(Status && (LeaveTap || Pressed(EKeys::Enter))) { Return(P,false); return; }
        if(Exit || (Status && (Resume || Pressed(EKeys::BackSpace))))
        {
            Status=!Status; ConfirmingExit=false; InterfaceTap=true;
            SkillTap=DodgeTap=KitTap=JumpTap=ReloadTap=FireTap=false;
            P.Pads.Clear();
        }
        const bool Action=!UsesTouch() && Tap && X>=380 && X<=614 && Y>=620 && Y<=688;
        InterfaceTap|=Action;
        if(!Held(EKeys::LeftMouseButton)) MouseCaptured=false;
        if(InterfaceTap || Status)
        {
            MouseCaptured=Held(EKeys::LeftMouseButton);
            FireTap=false;
        }
        if(!Status && !Probe && View.Started && Self>=0 && View.Rows[Self].HP>0 &&
            (Pressed(EKeys::C) || Action)) SkillTap=true;
    }
    if(Self<0 || (Expedition && LastState && Now-LastState>.65))
    {
        if(Now-LastSend<.2) return;
        FPacket Join;
        Join.Op=Hello; Join.Key=P.Career->OwnerId(); Join.Rows[0].Role=P.RoleIndex;
        Join.Board.Pick=World.Board.Pick;
        // An arena client learns the server's random arena on the first State.
        Join.BrokenLo=CatalogCode;
        Join.Run=Proof; Join.Cast=CastSerial; Join.Route.Campaign=Expedition;
        Join.Count=World.Count; Join.Map=World.Map; Join.Duel=World.Duel;
        Send(Join,*ServerAddress); LastSend=Now;
        return;
    }
    if(!View.Key.IsValid()) return;
    const auto& R=View.Rows[Self];
    if(Expedition && Probe && View.Stage==2 && View.Route.Phase==Uplink)
    {
        if(Self==0 && FParse::Param(FCommandLine::Get(),TEXT("C11LeaveHost")))
        {
            ConfirmingExit=LeftForTest=true; Return(P,false); return;
        }
    }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(Expedition && Probe && !Authority && Self==0 && !LinkDropAt &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierCycleLeader")))
    {
        const auto Phase=View.Route.Phase;
        const int32 Cut=(FrontierMissions::Ordinal(View.Map)-1)%4;
        if((Cut==0 && Phase==Uplink && View.Stage==2) ||
           (Cut==1 && Phase==Finale && View.Rows[Max].HP>0 && View.Rows[Max].PowerLeft>0) ||
           (Cut==2 && Phase==Extraction && View.BossKills && View.Route.Progress<.5f) ||
           (Cut==3 && Phase==Extraction && View.Route.Progress>=.5f))
        {
            LinkDropAt=Now;
            Close();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_A3 CUT map=%d point=%d hp=%.1f telegraph=%.3f"),
                View.Map,Cut,View.Rows[Max].HP,View.Rows[Max].PowerLeft);
            return;
        }
    }
#endif
    if(Expedition && Probe && !Authority && Self==(FParse::Param(FCommandLine::Get(),TEXT("C11DropLeader"))?0:1) &&
        FParse::Param(FCommandLine::Get(),TEXT("C11LoseClient")))
    {
        FString Cut;
        FParse::Value(FCommandLine::Get(),TEXT("C11Cut="),Cut);
        if(Cut.IsEmpty()) Cut=TEXT("Terminal");
        const auto Phase=View.Route.Phase;
        if((Cut==TEXT("Terminal") && Phase==Uplink && View.Stage==2) ||
           (Cut==TEXT("Boss") && Phase==Finale && View.Rows[Max].HP>0) ||
           (Cut==TEXT("FinalHit") && Phase==Extraction && View.BossKills && View.Route.Progress<.5f) ||
           (Cut==TEXT("Extraction") && Phase==Extraction && View.Route.Progress>=.5f))
        {
            Printed=true; Close();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 BREAK client=1 seat=%d cut=%s"),Self,*Cut);
            FPlatformMisc::RequestExit(false); return;
        }
    }
    if(View.Winner>=0)
    {
        if(Practice)
        {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
            const auto PriorTrack=P.Career->ForRole(R.Role);
            const int32 PriorCredits=P.Career->GetCredits(), PriorItems=P.Career->GetItems().Num();
            auto PriorMaterials=P.Career->GetMaterials();
            const int32 PriorFragments=P.Career->GetFragments(), PriorPremium=P.Career->GetPremium();
            const int32 PriorKits=P.Career->Kits(0)+P.Career->Kits(1)+P.Career->Kits(2);
#endif
            const auto Result=P.Career->SettleTraining(Claim.Owner,View.Run,R.Role,true,View.Board.Id,View.Count/2);
            if(Result!=FrontierPersonalLoot::EClaim::Granted && Result!=FrontierPersonalLoot::EClaim::AlreadyClaimed)
            { Fail(TEXT("Cannot save training reward")); return; }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
            if(Audit)
            {
                using namespace FrontierPersonalLoot;
                const auto& After=P.Career->ForRole(R.Role);
                auto Expected=PriorTrack;
                Expected.AddExperience(TrainingXP);
                if (PriorMaterials.Num()==6) PriorMaterials[0]+=TrainingScrap;
                if(Result!=EClaim::Granted || After.Experience!=Expected.Experience || After.Level!=Expected.Level ||
                    P.Career->GetCredits()-PriorCredits!=TrainingCredits || P.Career->GetMaterials()!=PriorMaterials ||
                    P.Career->GetItems().Num()!=PriorItems || P.Career->GetFragments()!=PriorFragments ||
                    P.Career->GetPremium()!=PriorPremium || P.Career->LastRecycled()!=0 ||
                    P.Career->Kits(0)+P.Career->Kits(1)+P.Career->Kits(2)!=PriorKits ||
                    After.Chests!=PriorTrack.Chests || After.PvPChests!=PriorTrack.PvPChests ||
                    After.TrainingChests!=PriorTrack.TrainingChests || P.Career->ArenaReward(View.Board.Id,View.Count/2,true))
                { Fail(TEXT("Unexpected AI match payout")); return; }
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_AI_PAY PASS arena=%d xp=%d credits=%d scrap=%d chests=0 items=0 rank=0"),
                    int32(View.Board.Id),TrainingXP,TrainingCredits,TrainingScrap);
            }
#endif
            Collected=Receipt=true; Finish=Now;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA RESULT winner=%d score=%d-%d receipt=1"),View.Winner,int32(View.Board.Score[0]),int32(View.Board.Score[1]));
            return;
        }
        if(!FrontierDeferred::QueueFinished(*P.Career,Claim)) { Fail(TEXT("Final receipt unavailable")); return; }
        const auto Tally=FrontierDeferred::Collect(*P.Career,&Claim,&P.Shared->Debrief);
        if(Expedition && Probe)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 CLAIM granted=%d already=%d failed=%d"),Tally.Granted,Tally.Already,Tally.Failed);
            if(FParse::Param(FCommandLine::Get(),TEXT("C11BreakChest")) && Tally.Granted==1)
            {
                Printed=true; Close();
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 BREAK chest=1"));
                FPlatformMisc::RequestExit(false); return;
            }
        }
        if(FrontierDeferred::Pending(Claim) || (Probe && (Tally.Failed ||
           ((PvP() || R.Team==View.Winner) ? Tally.Granted+(Expedition?Tally.Already:0)!=1 : Tally.Lost!=1))))
        { Fail(TEXT("Settlement mismatch")); return; }
        Collected=true;
        Retain(P);
        Screen=false;
        Finish=Now;
        LastSend=0;
        return;
    }
    if(!R.Lives)
    {
        TArray<FrontierWatch::FCandidate,TInlineAllocator<Max>> Choices;
        for(int32 J=0;J<View.Joined;++J)
        {
            const auto& Other=View.Rows[J];
            Choices.Add({J,Other.Team,Other.HP>0 && Other.Lives>0,Other.Online==1});
        }
        const int32 Direction=Status?0:Probe?(Switches<(World.Count==10?4:2)?1:0):Tap?FrontierWatch::TapDirection(X,Y):
            int32(Pressed(EKeys::E))-int32(Pressed(EKeys::Q));
        const int32 Next=FrontierWatch::Select(Choices,Self,R.Team,Watched,Direction);
        if(Next!=INDEX_NONE && (Next==Self || View.Rows[Next].Team!=R.Team || !Choices[Next].Alive || !Choices[Next].Connected))
        { Fail(TEXT("Invalid camera target")); return; }
        if(Watched!=Next)
        {
            if(Watched!=INDEX_NONE && Next!=INDEX_NONE) ++Switches;
            Watched=Next;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK WATCH own=%d target=%d team=%d"),Self,Watched,R.Team);
        }
        Watching=true;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        if(Probe && Expedition && !Authority && Self==World.Count-1 && Watched!=INDEX_NONE &&
           (World.Count==2 || Switches>=1) && FParse::Param(FCommandLine::Get(),TEXT("FrontierC13Observer")))
        { Return(P,false); return; }
#endif
        if(Probe && !Arena && !CombatProbe && !Authority && Self==0 && Now-Start>=4.65 && (World.Count==2 || Switches>=(World.Count==10?4:2)))
        { Return(P,false); return; }
    }
    FPacket D; D.Op=Input; D.Key=View.Key; D.Run=View.Run;
    D.Route.ReadyMask=ReadyVote?1:0;
    if(View.Started && R.Lives && R.HP>0 && !Status)
    {
        if(CombatProbe && Expedition) CampaignInput(P,D);
        else if(CombatProbe) CastInput(P,D);
        else if(Probe)
        {
            const double T=Now-Start;
            D.Forward=float(.72*FMath::Cos(4.*T)); D.Right=float(.72*FMath::Sin(4.*T));
            CurrentYaw=FRotator::NormalizeAxis(float(T*114.));
            if(!Injected && T>.65) { Predicted.X+=750.; Injected=true; }
        }
        else
        {
            D.Forward=float(Held(EKeys::W))-float(Held(EKeys::S));
            D.Right=float(Held(EKeys::D))-float(Held(EKeys::A));
            CurrentYaw=FRotator::NormalizeAxis(CurrentYaw+Dt*150.f*(int32(Held(EKeys::E))-int32(Held(EKeys::Q))));
            if(PC && Held(EKeys::RightMouseButton))
            {
                FVector Origin,Ray;
                if(PC->DeprojectMousePositionToWorld(Origin,Ray) && Ray.Z<-.01)
                    CurrentYaw=float((Origin+Ray*((R.Z+90.-Origin.Z)/Ray.Z)-R.At()).Rotation().Yaw);
            }
            if(!UsesTouch())
            {
                ReloadTap|=Pressed(EKeys::R) && FrontierWeaponClock::CanReload(Loadout(P,Self,R.Role).Capacity,R.Ammo,R.Reload);
                FireTap|=!InterfaceTap && (Pressed(EKeys::LeftMouseButton) || Pressed(EKeys::SpaceBar));
                D.Firing=!InterfaceTap && (FireTap || Held(EKeys::SpaceBar) || (Held(EKeys::LeftMouseButton) && !MouseCaptured));
            }
            if(PC) ReadPads(P,*PC,D,Dt);
        }
        D.Angle=CurrentYaw;
        if(!Probe || Quality)
        {
            Predicted=Walk(P,View,Self,Predicted,FVector(D.Forward,D.Right,0).GetClampedToMaxSize(1.),Dt);
        }
    }
    if(!Probe) D.Menu=Status?1u:0u;
    if(Now-LastSend<.025) return;
    if(SkillTap && View.Started && R.HP>0 && !D.Menu) { ++CastSerial; LastCast=Now; }
    SkillTap=false;
    FireTap=false;
    D.Route.Actions=uint8(int32(DodgeTap)+2*int32(KitTap)+4*int32(JumpTap)+8*int32(ReloadTap));
    DodgeTap=KitTap=JumpTap=ReloadTap=false;
    D.Cast=CastSerial;
    D.Sequence=++Serial;
    if(Expedition) D.Ack=View.Sequence;
    if(Expedition || ActionFirst[3] || (D.Route.Actions&8))
    {
        // Reload is shared with PvP. Retry only until acknowledged or a short loss burst ends.
        for(int32 I=Expedition?0:3;I<4;++I)
        {
            const uint8 Bit=uint8(1u<<I);
            if(D.Menu || Status || !View.Started || !R.Lives || R.HP<=0 ||
               (Expedition && (View.Route.Phase==Landing || View.Route.Phase>=Extraction ||
               (View.Route.Phase==Transit && (View.Route.TransitMask&(1u<<Self))))))
            { ActionFirst[I]=0; D.Route.Actions&=uint8(~Bit); continue; }
            if(ActionFirst[I] && (View.Ack>=ActionFirst[I] || Now>ActionUntil[I])) ActionFirst[I]=0;
            if((D.Route.Actions&Bit) && !ActionFirst[I])
            { ActionFirst[I]=Serial; ActionUntil[I]=Now+.22; }
            if(ActionFirst[I]) D.Route.Actions|=Bit;
        }
    }
    if(View.Route.Gear && (D.Route.Actions&2))
    {
        D.Route.Pocket=ChosenPocket;
        D.Route.Expected=ExpectedStock;
    }
    if(Quality)
    {
        Quality->Input(Serial,Now);
        // QA-only echo in otherwise unused input fields. Never applied to game state.
        D.Ack=View.Sequence;
        D.BrokenLo=FCrc::MemCrc32(View.Rows,sizeof(View.Rows));
    }
    if(Authority) Command(P,D,Self); else Send(D,*ServerAddress);
    if(Probe && Serial%10==0)
    {
        D.Forward=-1; D.Firing=1; D.Seat=(Self+1)%World.Count;
        if(Authority) Command(P,D,Self); else Send(D,*ServerAddress);
    }
    LastSend=Now;
}

void FFrontierLink::Report(AFrontierPilot& P)
{
    if(Printed || Failed) return;
    Printed=true;
    const bool ObserverOK=Self!=0 || (Watching && Watched>=0 && (World.Count==2 || Switches>=(World.Count==10?4:2)));
    const auto ResultOK=[this](const FPacket& V)
    {
        if(!IsDuel()) return V.Winner==0;
        if(V.Count!=2 || V.Duel!=1 || V.Joined!=2 || V.Stage || V.Rows[0].Team!=0 || V.Rows[1].Team!=1) return false;
        const bool A=V.Rows[0].Lives>0,B=V.Rows[1].Lives>0;
        return !(A && B) && V.Winner==(A?0:B?1:2) && V.Rows[0].Online && V.Rows[1].Online;
    };
    const bool ClientOK=Headless || (CombatProbe?(Collected && ResultOK(View)):(Seen>=10 && Fixed && Distance>20 && Turn>20 && ObserverOK));
    const bool ServerOK=!Authority || (Finish && Sent>0 && (CombatProbe?(HitCount>0 && ResultOK(World)):Rejected>0));
    if(CombatProbe && Authority)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK MATCH hits=%d waves=%d winner=%d"),HitCount,World.Stage,World.Winner);
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK METRICS seat=%d cm=%.1f yaw=%.1f corrected=%d received=%d camera=%d switches=%d snapshots=%d skipped=%d rejected=%d"),
        Self,Distance,Turn,int32(Fixed),Seen,Watched,Switches,Sent,Skipped,Rejected);
    if(!ClientOK || !ServerOK) { Fail(TEXT("Motion, correction, camera or authority check failed")); return; }
    if(Trial) CombatAudit();
    if(Expedition) { AuditMission(P); if(Failed) return; }
    if(Quality && !Quality->Report(Self,Now)) { Fail(TEXT("C12 quality or recovery check")); return; }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK PASS map=%d party=%d"),World.Map,World.Count);
    if(LastMap>World.Map)
    {
        TravelAt=Now+(Authority?.05:.70);
        Close();
        return;
    }
    FPlatformMisc::RequestExit(false);
}

void FFrontierLink::ContinueTest(AFrontierPilot& P)
{
    if(!Probe || Failed) return;
    if(WaitingForTeam)
    {
        if(Now-LastReport>25.) { Fail(TEXT("Deferred claim timeout")); return; }
        const auto Outcome=FrontierDeferred::Collect(*P.Career);
        if(Outcome.Waiting) return;
        if(Outcome.Granted!=1 || Outcome.Failed || FrontierDeferred::Collect(*P.Career).Granted)
        { Fail(TEXT("Deferred claim not granted once")); return; }
        WaitingForTeam=false;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK GRANTED once"));
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        if(Expedition && FParse::Param(FCommandLine::Get(),TEXT("FrontierC13Observer")))
        {
            if(!Watching || P.Preferences->CoopBlockedUntil>FDateTime::UtcNow().ToUnixTimestamp() ||
               !P.Career->MapReward(View.Map,false) || FrontierDeferred::Pending(Claim))
            { Fail(TEXT("C13 pending observer reward invalid")); return; }
            Printed=true;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 OBSERVER seat=%d switches=%d granted=1 penalty=0"),Self,Switches);
            FPlatformMisc::RequestExit(false);
            return;
        }
#endif
        Report(P);
    }
    if(!TravelAt || Now<TravelAt) return;
    TravelAt=0;
    P.Deck.bTravel=true;
    UGameplayStatics::OpenLevel(&P,TEXT("/Game/Maps/RedArsenal"),true,
        FString::Printf(TEXT("Mission=%d?Link=%s?Party=%d?Duel=%d?Port=%d?Pilot=%d?Through=%d?Campaign=%d"),
            FrontierMissions::Next(World.Map),*SideName,World.Count,World.Duel,Port+1,P.RoleIndex,LastMap,int32(Expedition)));
}

void FFrontierLink::Step(AFrontierPilot& P,APlayerController* PC,float Dt)
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(LinkDropAt && !Socket && !TravelAt && !Printed && !Failed && !Returning)
    {
        const double Gap=FPlatformTime::Seconds()-LinkDropAt;
        if(Gap<1.6) return;
        if(!StartSocket(Port)) { Fail(TEXT("Reopen test endpoint")); return; }
        LastState=LinkDropAt; LastSend=0;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_A3 REOPEN map=%d seconds=%.3f"),View.Map,Gap);
    }
    if(!ProbeSeats.IsEmpty())
    {
        bool Done=Printed;
        for(auto& Seat:ProbeSeats)
        {
            // No viewport, real accounts, shared addresses or cross-seat commands.
            TGuardValue<TObjectPtr<UFrontierCareer>> Profile(P.Career,Seat.Profile.Get());
            TGuardValue<int32> PilotRole(P.RoleIndex,Seat.Role);
            Seat.Connection->Step(P,nullptr,Dt);
            if(Seat.Connection->Failed) { Fail(TEXT("Grouped arena client failed")); return; }
            Done&=Seat.Connection->Printed;
        }
        if(Done) { FPlatformMisc::RequestExit(false); return; }
    }
#endif
    if(Probe && (WaitingForTeam || TravelAt)) { Now=FPlatformTime::Seconds(); ContinueTest(P); return; }
    if(Printed || Returning) return;
    Now=FPlatformTime::Seconds();
    Dt=FMath::Clamp(float(Now-Last),.0001f,.1f);
    Last=Now;
    if(Practice && Audit) { Dt=1.f/30.f; Now=Born+(AuditTicks+1)/30.; Last=Now; }
    if(!Failed && Quality)
    {
        if(Self==1 && Quality->Interrupt(Now,View.Stage,View.Route.Phase==Uplink || View.Route.Phase==Transit))
        {
            Close();
            return;
        }
        if(!Socket)
        {
            if(!StartSocket(Port)) { Fail(TEXT("C12 rebind failed")); return; }
            Quality->Reopen(Now);
            LastState=Now-.8; LastSend=0;
        }
        Quality->Pump(*Socket,Now);
    }
    if(!Failed && !Practice) Receive(P);
    if(!Failed && Authority)
    {
        Simulate(P,Dt);
        if(Printed || Failed) return;
        if(Practice || Now-LastReport>=.05)
        {
            Snapshot(P);
            LastReport=Now;
        }
    }
    if(!Headless) Controls(P,PC,Dt);
    if(Returning || Failed) return;
    if(!Headless && Expedition && View.Key.IsValid() && !ShortFixture())
    {
        const bool TakingOff=View.Route.Phase==Extraction;
        if(!P.Shared->Shuttle && (TakingOff || View.Route.Phase==Landing) &&
           (TakingOff?!P.Shared->Departures:!P.Shared->Landings))
        {
            for(auto& Pilot:Models) if(auto* Actor=Pilot.Avatar.Get()) Actor->SetActorHiddenInGame(true);
            P.Shared->bFinal=TakingOff;
            if(P.Suit && P.Suit->GetChildActor()) P.Suit->GetChildActor()->SetActorHiddenInGame(false);
            if(P.Suit) P.Suit->SetVisibility(true,true);
            P.BeginFlight(TakingOff);
        }
        if(P.Shared->Shuttle)
        {
            P.Fly(PC,Dt);
            if(!P.Shared->Shuttle)
            {
                if(P.Suit && P.Suit->GetChildActor()) P.Suit->GetChildActor()->SetActorHiddenInGame(true);
                if(P.Suit) P.Suit->SetVisibility(false,true);
            }
        }
    }
    if(PC && View.Key.IsValid() && !P.Shared->Shuttle) Present(P,PC,Dt);
    if(Headless && Reforming && !World.Started && Now-Born>180.)
    { Printed=true; FPlatformMisc::RequestExit(false); return; }
    if(!Start && Now-Born>(Reforming?180.:Probe?390.:Headless?180.:Self<0?22.:185.)) { Fail(TEXT("Connection timeout")); return; }
    if(Probe && !Arena && Start && Now-Start>(CombatProbe?(FullTrial?450.:105.):19.)) { Fail(TEXT("Test session timeout")); return; }
    if(!Authority && !Collected && LastState && Now-LastState>30.) { Fail(TEXT("Server timeout")); return; }
    if(Practice || !Finish) return;
    if(Authority)
    {
        bool Done=true;
        for(int32 I=0;I<World.Joined;++I) Done&=Seats[I].Confirmed || Seats[I].Departed;
        if(!Done && Now-Finish<(Expedition?31.:10.)) return;
        if(Probe && !Done)
        {
            for(int32 I=0;I<World.Joined;++I) if(!Seats[I].Confirmed && !Seats[I].Departed)
            { UE_LOG(LogTemp,Warning,TEXT("FRONTIER_LINK awaiting seat=%d ack=%u"),I,Seats[I].Ack); }
            Fail(TEXT("Missing result acknowledgement")); return;
        }
        if(!AllConfirmedAt) AllConfirmedAt=Now;
        if(Now-AllConfirmedAt<(Quality?.9:.5)) return;
        if(Headless && Arena && !Probe) { ReopenArena(P); return; }
        if(Headless && !Probe) { Printed=true; FPlatformMisc::RequestExit(false); return; }
    }
    if(Probe && Expedition && Collected && PC && !Headless && Now-Finish<3.)
    {
        if(Now-Finish>1.45 && !Screen) { FScreenshotRequest::RequestScreenshot(false); Screen=true; }
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    if(Probe && Arena && FParse::Param(FCommandLine::Get(),TEXT("FrontierQueueTest")))
    {
        if(Headless)
        {
            if(!Reforming && !FParse::Param(FCommandLine::Get(),TEXT("FrontierDirectoryArena"))) ReopenArena(P);
            else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_QUEUE PASS server=%d"),World.Count); Printed=true; FPlatformMisc::RequestExit(false); }
        }
        return;
    }
#endif
    if(Probe && (Headless || (Collected && Receipt))) Report(P);
} // Step

void FFrontierLink::Present(AFrontierPilot& P,APlayerController* PC,float Dt)
{
    if(Self<0) return;
    const auto& R=View.Rows[Self];
    P.TickLinkedVoice(Dt,R.Role,R.HP,R.Ammo,R.PowerLeft>0,R.Reload>0,
        View.Started && View.Winner<0 && R.Online && R.Lives && R.HP>0 && !Status && !Collected);
    const int32 Target=!R.Lives && Watched>=0 ? Watched:Self;
    FVector Focus=View.Rows[Target].At();
    if(Target==Self && R.Lives && !Probe) Focus=Predicted;
    for(int32 I=0;I<View.Joined;++I)
    {
        const auto& Row=View.Rows[I];
        auto& M=Models[I];
        const bool Shown=Row.HP>0 && Row.Online && !(Row.Team!=R.Team && Row.Role==0 && Row.PowerLeft>0);
        if(auto* Actor=M.Avatar.Get()) Actor->SetActorHiddenInGame(!Shown);
        if(!Shown) continue;
        const FVector Before=M.Age>0?M.At:Row.At();
        M.Id=I+1; M.Role=Row.Role; M.Age+=Dt; M.HP=Row.HP;
        M.At=I==Self?Focus:FMath::VInterpTo(Before,Row.At(),Dt,19.f);
        if(Expedition && View.Route.Hop[I])
        {
            const double T=View.Route.Hop[I]/255.;
            M.At.Z=Row.Z+4.*FFrontierMotion::JumpHeightCm*T*(1.-T);
        }
        M.Flash=.1f;
        M.End=M.At+FRotator(0,Row.Yaw,0).Vector()*1000;
        M.Ammo=Row.Ammo; M.Wait=Row.Reload;
        P.PresentCompanion(M,Before,Dt,M.Shots!=Row.Fire);
        M.Shots=Row.Fire;
    }
    if(Arena) Arena->Scene.Tick(float(Now-Born),View.Board.Bursts);
    else P.UpdateCeiling(false);
    if(!Arena && World.Map>1) FFrontierColony::Cutaway(*P.GetWorld(),Focus,true);
    int32 W=0,H=0; PC->GetViewportSize(W,H);
    FVector Offset=FVector::ZeroVector;
    int32 Alive=0;
    if(!PvP() && View.Started)
        for(int32 J=Max;J<Max+Targets;++J) if(View.Rows[J].HP>0)
        {
            Offset+=View.Rows[J].At()-Focus;
            ++Alive;
        }
    Offset.Z=0;
    if(Alive) Offset=(Offset/Alive).GetClampedToMaxSize(850.)*(View.FinalBoss?.35:.27);
    Framing=FMath::VInterpTo(Framing,Offset,Dt,4.f);
    const FVector Framed=Focus+Framing;
    const float HeightCm=P.Preferences->TopCameraCm;
    const auto Eye=Framed+FVector(-FFrontierMotion::TacticalBack(HeightCm),0,HeightCm);
    P.View->SetWorldLocationAndRotation(Eye,(Framed+FVector(0,0,85)-Eye).Rotation());
    P.View->SetFieldOfView(FFrontierMotion::HorizontalFov(H>0?float(W)/H:16.f/9.f));
    PresentCombat(P,Dt);
    if(Probe && !Screen && Watching && Now-Start>=4.0)
    {
        Screen=true;
        FScreenshotRequest::RequestScreenshot(false);
    }
}

bool FFrontierLink::Draw(AFrontierHUD& HUD,AFrontierPilot& P)
{
    if(!P.Link) return false;
    if(P.Shared->Shuttle) { HUD.DrawFlight(P); return true; }
    auto& L=*P.Link;
    auto& Canvas=*HUD.Canvas;
    const bool EN=P.Preferences->bEnglish;
    const float S=FMath::Max(.01f,FMath::Min(Canvas.SizeX/1280.f,Canvas.SizeY/720.f));
    const float C=Canvas.SizeX*.5f;
    const FLinearColor Ink(.009f,.018f,.035f,.94f),Mint(.09f,1,.72f),Gold(1.f,.63f,.19f),Paper(.9f,.95f,1.f),Red(1.f,.21f,.1f);
    const auto Label=[&](float X,float Y,float Width,const FString& Line,FLinearColor Color,float Size=17)
    {
        HUD.DrawRect(Ink,C+(X-Width*.5f)*S,(Y-25)*S,Width*S,50*S);
        FrontierDeck::DrawCaption(Canvas,Line,FVector2D(C+X*S,Y*S),(Width-12)*S,Size*S,Color,.5f);
    };
    const auto& V=L.View;
    const auto& R=V.Rows[FMath::Max(0,L.Self)];
    Label(522,45,190,L.UsesTouch()?(L.Collected?TEXT("MENU"):L.Status?(EN?TEXT("RESUME"):TEXT("WRÓĆ")):(EN?TEXT("PAUSE"):TEXT("PAUZA"))):L.Status && !L.Collected?(EN?TEXT("RESUME"):TEXT("WRÓĆ")):
        V.Started && !L.Collected?(EN?TEXT("PAUSE  /  ESC"):TEXT("PAUZA  /  ESC")):TEXT("MENU  /  ESC"),Paper);
    if(!L.Error.IsEmpty()) { Label(0,322,725,L.Error,Red); return true; }
    if(!V.Started)
    {
        Label(0,338,520,FString::Printf(TEXT("%s    %d / %d"),EN?TEXT("WAITING FOR PILOTS"):TEXT("OCZEKIWANIE NA GRACZY"),
            V.Joined-int32(FMath::CountBits(uint32(V.Vacant))),L.World.Count),Mint,21);
        if(L.Expedition && L.Self>=0)
        {
            Label(0,428,360,L.ReadyVote?(EN?TEXT("READY"):TEXT("GOTOWY")):(EN?TEXT("CONFIRM READY"):TEXT("ZGŁOŚ GOTOWOŚĆ")),L.ReadyVote?Mint:Gold);
            for(int32 I=0;I<V.Joined;++I)
            {
                if(V.Vacant&(1u<<I)) continue;
                const auto& K=P.BaseClasses[V.Rows[I].Role];
                const bool Ready=(V.Route.ReadyMask&(1u<<I))!=0;
                Label((I==2?-1:I)*298,525,286,FString::Printf(TEXT("%s%s   %s"),V.Leader==I+1?TEXT("* "):TEXT(""),*(EN?K.NameEN:K.Name),
                    Ready?TEXT("OK"):TEXT("...")),Ready?Mint:Paper);
            }
        }
        return true;
    }
    if(L.Collected)
    {
        const auto& LootReport=P.Shared->Debrief;
        if(!L.Practice && !L.RetryAt && L.Now-L.Finish>=FrontierRewards::RevealTime)
        {
            for(int32 I=0;I<LootReport.Gear.Num();++I)
            {
                const auto Card=FrontierRewards::CardAt(FrontierRewards::ELayout::Link,I,LootReport.Gear.Num());
                HUD.DrawLootCard(P,R.Role,I,C/S+Card.Left,Card.Top,S);
            }
        }
        if(L.Arena)
        {
            const auto* Prize=L.Practice?nullptr:P.Career->ArenaReward(V.Board.Id,V.Count/2);
            if(L.Practice)
            {
                Label(0,149,620,EN?TEXT("VS AI   /   UNRANKED"):TEXT("MECZ Z SI   /   BEZ RANKINGU"),Mint,22);
                Label(-210,213,200,FString::Printf(TEXT("+%d %s"),FrontierPersonalLoot::TrainingCredits,
                    EN?TEXT("credits"):TEXT("kredytów")),Gold,19);
                Label(0,213,200,FString::Printf(TEXT("+%d XP   (50%%)"),FrontierPersonalLoot::TrainingXP),Mint,19);
                Label(210,213,200,FString::Printf(TEXT("+%d %s"),FrontierPersonalLoot::TrainingScrap,
                    EN?TEXT("scrap"):TEXT("złomu")),Paper,19);
            }
            else if(Prize) HUD.DrawLinkedChest(P,float(L.Now-L.Finish),Prize->Grade,C-162*S,38*S,324*S);
            const auto* Result=V.Winner==2?(EN?TEXT("DRAW"):TEXT("REMIS")):
                V.Winner==R.Team?(EN?TEXT("VICTORY"):TEXT("ZWYCIĘSTWO")):(EN?TEXT("DEFEAT"):TEXT("PORAŻKA"));
            Label(0,289,620,FString::Printf(TEXT("%s   /   %s    %d – %d"),Result,FrontierArena::Title(V.Board.Mode,EN),
                int32(V.Board.Score[R.Team]),int32(V.Board.Score[1-R.Team])),V.Winner==R.Team?Mint:Gold,21);
            if (L.Practice)
                Label(0,349,700,EN?TEXT("AI matches grant no chest or rank points"):TEXT("Mecze z SI bez skrzyń i punktów rankingowych"),Paper);
            else if (Prize)
                Label(0,342,700,FrontierPersonalLoot::PvPChest(Prize->PvPVariant,EN)+
                    (EN?TEXT("   /   Keep your squad"):TEXT("   /   Zachowaj skład")),Paper);
            if (!L.Practice && LootReport.Recycled>0)
                Label(0,393,700,FString::Printf(TEXT("%s %d   ·   %s +%d"),EN?TEXT("Recycled"):TEXT("Rozłożono"),
                    LootReport.Recycled,EN?TEXT("Materials"):TEXT("Materiały"),2*LootReport.Recycled),Mint,15);
            Label(-200,447,220,TEXT("MENU"),Paper);
            Label(116,447,388,L.RetryAt?(EN?TEXT("SEARCHING..."):TEXT("SZUKAM MECZU...")):EN?TEXT("CONTINUE"):TEXT("KONTYNUUJ"),Mint,21);
            return true;
        }
        const auto* MenuTitle=L.UsesTouch()?
            (EN?TEXT("RETURN TO MENU"):TEXT("POWRÓT DO MENU")):
            (EN?TEXT("ENTER    /    RETURN TO MENU"):TEXT("ENTER    /    POWRÓT DO MENU"));
        if(!L.Practice && (V.Winner==R.Team || L.PvP()))
        {
            const auto* Reward=L.PvP()?nullptr:P.Career->MapReward(V.Map,false);
            const int32 Grade=L.PvP()?FrontierPersonalLoot::PvPGrade:Reward?Reward->Grade:0;
            HUD.DrawLinkedChest(P,float(L.Now-L.Finish),Grade,C-162*S,38*S,324*S);
        }
        if(L.IsDuel())
        {
            const bool Drawn=V.Winner==2,Won=V.Winner==R.Team;
            const auto* Result=Drawn?(EN?TEXT("DRAW"):TEXT("REMIS")):
                Won?(EN?TEXT("VICTORY"):TEXT("ZWYCIĘSTWO")):(EN?TEXT("DEFEAT"):TEXT("PORAŻKA"));
            Label(0,293,560,FString::Printf(TEXT("1v1   /   %s   /   %d  -  %d"),Result,R.Lives,V.Rows[1-L.Self].Lives),
                Drawn?Gold:Won?Mint:Red,21);
            Label(0,347,560,EN?TEXT("PERSONAL PVP CHEST RECEIVED"):TEXT("ODEBRANO OSOBISTĄ SKRZYNIĘ PVP"),Gold);
            Label(0,401,560,MenuTitle,Paper);
            return true;
        }
        Label(0,312,560,V.Winner==R.Team?(EN?TEXT("VICTORY   /   REWARD RECEIVED"):TEXT("ZWYCIĘSTWO   /   NAGRODA ODEBRANA")):
            L.PvP()?(EN?TEXT("MATCH OVER  /  PVP REWARD RECEIVED"):TEXT("KONIEC MECZU  /  ODEBRANO NAGRODĘ PVP")):
            (EN?TEXT("DEFEAT"):TEXT("PORAŻKA")),V.Winner==R.Team?Mint:Red,21);
        Label(0,366,560,MenuTitle,Paper);
        if(L.Expedition && V.MVP) Label(-430,210,270,FString::Printf(TEXT("MVP   /   PILOT %02d"),int32(V.MVP)),Gold);
        return true;
    }
    if(!R.Lives)
    {
        if(L.IsDuel()) { Label(0,45,450,EN?TEXT("RESOLVING DUEL"):TEXT("ROZLICZANIE POJEDYNKU"),Mint); return true; }
        Label(0,45,450,L.Watched<0?(EN?TEXT("WAITING FOR AN ALLY"):TEXT("OCZEKIWANIE NA SOJUSZNIKA")):
            FString::Printf(TEXT("%s    /    PILOT %02d"),EN?TEXT("SPECTATING"):TEXT("OBSERWUJESZ"),L.Watched+1),Mint,20);
        Label(-274,45,86,TEXT("<  Q"),Paper);
        Label(274,45,86,TEXT("E  >"),Paper);
        Label(0,676,930,L.Practice?(EN?TEXT("AI   /   Stay for credits, 50% XP and scrap. No chest or rank points."):TEXT("SI   /   Zostań do końca po kredyty, 50% XP i złom. Bez skrzyń i rankingu.")):L.PvP()?(EN?TEXT("You can leave now. Your reward arrives after the match."):
            TEXT("Możesz już wyjść. Nagrodę otrzymasz po zakończeniu meczu.")):
            EN?TEXT("You can leave now. A win will deliver your reward after the match."):
            TEXT("Możesz już wyjść. Jeśli drużyna wygra, odbierzesz nagrodę po meczu."),Mint);
    }
    else if(!R.HP && !L.Status) Label(0,338,360,EN?TEXT("RESPAWNING"):TEXT("ODRODZENIE"),Gold);
    const auto Caption=[&](float X,float Y,float Width,const FString& Line,FLinearColor Hue,float Size=12)
    {
        FrontierDeck::DrawCaption(Canvas,Line,FVector2D(X*S,Y*S),Width*S,Size*S,Hue,0.f);
    };
    const auto& Kit=L.Loadout(P,L.Self,R.Role);
    const float Fraction=FMath::Clamp(R.HP/FMath::Max(1.f,Kit.HP),0.f,1.f);
    HUD.DrawRect(Ink,16*S,16*S,198*S,68*S);
    Caption(26,30,178,FString::Printf(TEXT("%s / %s"),*(EN?Kit.NameEN:Kit.Name),*Kit.Weapon),Paper);
    Caption(26,55,178,FString::Printf(TEXT("HP %d / %d   ·   %s %d"),FMath::CeilToInt(R.HP),
        FMath::CeilToInt(Kit.HP),EN?TEXT("Lives"):TEXT("Życia"),R.Lives),Mint);
    HUD.DrawRect(FLinearColor(.07f,.13f,.19f),26*S,68*S,178*S,7*S);
    HUD.DrawRect(Fraction<=.25f?Red:Mint,26*S,68*S,178*S*Fraction,7*S);
    FrontierTouch::DrawMagazine(HUD,Canvas,S,EN,!L.Status && R.Lives && R.HP>0,R.Ammo,Kit.Capacity,R.Reload,Kit.Reload);
    HUD.DrawRect(Ink,16*S,88*S,312*S,60*S);
    HUD.DrawRect(Mint,16*S,88*S,3*S,60*S);
    if(L.Arena)
    {
        const auto& B=V.Board;
        Caption(26,104,292,FString::Printf(TEXT("%s    %d – %d    /    %d:%02d"),FrontierArena::Title(B.Mode,EN),
            int32(B.Score[R.Team]),int32(B.Score[1-R.Team]),B.Time/60,B.Time%60),Mint,14);
    }
    else
    {
        Caption(26,104,292,L.PvP()?FString::Printf(TEXT("PVP   %d v %d    /    %c"),V.Count/2,V.Count/2,R.Team?'B':'A'):
            V.FinalBoss?TEXT("BOSS"):FString::Printf(TEXT("%s %d / 3"),EN?TEXT("CO-OP   /   WAVE"):TEXT("KOOPERACJA   /   FALA"),V.Stage),Mint,14);
        if(L.PvP()) Caption(26,132,292,EN?TEXT("Eliminate the opposing team"):TEXT("Pokonaj przeciwną drużynę"),Paper);
        else if(!L.Expedition || (V.Route.Phase!=Uplink && V.Route.Phase!=Transit))
        {
            int32 CountLeft=0;
            for(int32 I=0;I<Targets;++I) CountLeft+=V.Rows[Max+I].HP>0;
            Caption(26,132,292,FString::Printf(TEXT("%s  %d"),EN?TEXT("Enemies left"):TEXT("Pozostało przeciwników"),CountLeft),Paper);
        }
    }
    int32 Slot=0;
    for(int32 I=0;I<V.Joined;++I)
    {
        const auto& Other=V.Rows[I];
        if(I==L.Self || Other.Team!=R.Team) continue;
        const float X=16+158*(Slot%2),Y=152+28*(Slot/2);
        ++Slot;
        const auto Color=I==L.Watched?Gold:Other.HP>0?Mint:Paper;
        HUD.DrawRect(Ink,X*S,Y*S,154*S,25*S);
        Caption(X+6,Y+10,142,FString::Printf(TEXT("P%02d    HP %d    × %d"),I+1,FMath::CeilToInt(Other.HP),Other.Lives),Color,11);
        const float Life=FMath::Clamp(Other.HP/FMath::Max(1.f,L.Loadout(P,I,Other.Role).HP),0.f,1.f);
        HUD.DrawRect(Color,(X+6)*S,(Y+19)*S,142*S*Life,3*S);
    }
    auto* PC=Cast<APlayerController>(P.GetController());
    if(PC) for(int32 I=0;I<Max+Targets;++I)
    {
        if(I>=V.Joined && (L.PvP() || I<Max)) continue;
        const auto& Row=V.Rows[I];
        FVector2D At;
        if(Row.HP<=0 || !Row.Online || !HUD.ProjectScene(Row.At()+FVector(0,0,228),At) || At.Y<80*S || (At.X<352*S && At.Y<228*S)) continue;
        const bool Friendly=Row.Team==R.Team;
        if(!Friendly && I<Max && Row.Role==0 && Row.PowerLeft>0) continue;
        HUD.DrawRect(Friendly?Mint:Red,At.X-15*S,At.Y,30*S,3*S);
        if(Friendly) FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("%02d"),I+1),At-FVector2D(0,13*S),42*S,14*S,Paper,.5f);
    }
    if(L.Arena && !L.Status) L.MarkArena(HUD,P);
    L.DrawCombat(HUD,P);
    if(!L.Status && R.Lives && R.HP>0) L.DrawPads(HUD,P);
    if(L.Expedition && !L.Status && L.Self>=0 && R.HP>0 && (V.Route.Phase==Uplink || V.Route.Phase==Transit))
    {
        const bool Moved=(V.Route.TransitMask&(1u<<L.Self))!=0;
        if(Moved) Caption(26,132,292,EN?TEXT("WAITING FOR THE SQUAD"):TEXT("OCZEKIWANIE NA DRUŻYNĘ"),Mint);
        else
        {
            HUD.Arc(V.Route.Goal()+FVector(0,0,9),155.,0.,2.*PI,Mint);
            const auto Delta=V.Route.Goal()-R.At();
            const auto* Target=V.Route.Phase==Transit?(EN?TEXT("LIFT"):TEXT("WINDA")):TEXT("TERMINAL");
            Caption(26,132,292,FString::Printf(TEXT("%s   %.1f m   /   %d%%"),Target,Delta.Size()*.01,int32(100*V.Route.Progress)),Gold);
            const auto Dir=Delta.GetSafeNormal2D();
            HUD.GroundLine(R.At()+FVector(0,0,20),R.At()+FVector(0,0,20)+Dir*FMath::Min(500.,Delta.Size2D()),Gold,3.f);
        }
    }
    if(!L.Status && R.Lives && R.HP>0 && !P.PilotSubtitle.IsEmpty())
        Label(0,604,530,P.PilotSubtitle,Paper,16);
    if(L.Status)
    {
        HUD.DrawRect(Ink,C-251*S,222*S,502*S,266*S);
        if(L.Arena) Label(0,263,480,L.Arena->Layout.Name(EN)+TEXT("   /   ")+L.Arena->Layout.WeatherName(EN),Gold,20);
        else Label(0,263,480,EN?TEXT("MATCH IN PROGRESS"):TEXT("MECZ TRWA"),Gold,21);
        int32 Living=0; for(int32 I=0;I<V.Joined;++I) if(V.Rows[I].Online && V.Rows[I].Team==R.Team && V.Rows[I].HP>0) ++Living;
        Label(0,303,480,FString::Printf(TEXT("%s %02d   /   %s %d   /   %s %d"),EN?TEXT("Sector"):TEXT("Sektor"),
            L.Arena?int32(V.Board.Id):V.Map,EN?TEXT("Team alive"):TEXT("Żywi w drużynie"),Living,EN?TEXT("Lives"):TEXT("Życia"),R.Lives),Paper);
        Label(0,357,360,EN?TEXT("RESUME  /  ESC"):TEXT("WRÓĆ  /  ESC"),Mint,19);
        Label(0,428,360,L.Practice?(L.ConfirmingExit?(EN?TEXT("FORFEIT TRAINING"):TEXT("POTWIERDŹ REZYGNACJĘ")):(EN?TEXT("QUIT AI MATCH"):TEXT("WYJDŹ Z MECZU SI"))):L.ConfirmingExit && R.Lives?(EN?TEXT("CONFIRM  /  NO REWARD, 3 MIN"):TEXT("POTWIERDŹ  /  BEZ NAGRODY, 3 MIN")):
            EN?TEXT("LEAVE  /  ENTER"):TEXT("WYJDŹ  /  ENTER"),Red,17);
    }
    return true;
} // Draw

#include "FrontierLinkView.inl"
