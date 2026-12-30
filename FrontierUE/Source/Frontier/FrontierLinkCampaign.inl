// C11 uses the C10 loopback authority and input validation. The extra 48 bytes
// in the snapshot describe the route, never a requested position or outcome.
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"

namespace FrontierCheckpoint
{
    // Private to this build, not a savegame schema. No UObject, socket, pointer,
    // absolute clock, or controller reference may cross a process restart.
    template<typename T>
    bool Image(T& Value,FString Name,bool Load)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto Root=FPaths::ProjectSavedDir()/TEXT("FrontierLink");
        const auto File=Root/Name;
        auto& FS=IFileManager::Get();
        if(Load)
        {
            if(FS.FileSize(*File)!=int64(sizeof(T)+sizeof(uint32))) return false;
            TArray<uint8> Bytes;
            if(!FFileHelper::LoadFileToArray(Bytes,*File) || Bytes.Num()!=int32(sizeof(T)+sizeof(uint32))) return false;
            uint32 Expected;
            FMemory::Memcpy(&Expected,Bytes.GetData()+sizeof(T),sizeof(Expected));
            if(Expected!=FCrc::MemCrc32(Bytes.GetData(),sizeof(T))) return false;
            FMemory::Memcpy(&Value,Bytes.GetData(),sizeof(T));
            return true;
        }
        if(!FS.MakeDirectory(*Root,true)) return false;
        TArray<uint8> Bytes;
        Bytes.Append(reinterpret_cast<const uint8*>(&Value),sizeof(T));
        const uint32 Checksum=FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
        Bytes.Append(reinterpret_cast<const uint8*>(&Checksum),sizeof(Checksum));
        const auto Temp=File+TEXT(".tmp");
        return FFileHelper::SaveArrayToFile(Bytes,*Temp) && FS.Move(*File,*Temp,true);
    }
}

bool FFrontierLink::Remember(AFrontierPilot& P,bool Load)
{
    struct FResume
    {
        FGuid Owner,Ticket;
        int32 Role,Map,Count;
    };
    FResume V{P.Career->OwnerId(),Proof,P.RoleIndex,World.Map,World.Count};
    const auto Name=FString::Printf(TEXT("Pilot_%d_%s.bin"),Port,*V.Owner.ToString(EGuidFormats::Digits));
    if(!FrontierCheckpoint::Image(V,Name,Load) || V.Owner!=P.Career->OwnerId() || V.Map!=World.Map ||
       V.Role!=P.RoleIndex || V.Count!=World.Count || !V.Ticket.IsValid()) return false;
    Proof=V.Ticket;
    return true;
}

bool FFrontierLink::Persist(AFrontierPilot& P,bool Load,int32 Decision)
{
    struct FRecord
    {
        FGuid Owner,Key;
        FVector Origin,Launch,Target,RushAxis;
        double Silent,Respawn,Heal,Dodge,Hop;
        float Delay,RushLeft;
        uint32 Contacts;
        uint8 Departed,Published,Confirmed;
    };
    struct FSave
    {
        FPacket State;
        FTeamLedger Contributions;
        FBrain Enemies[Targets];
        FRecord Pilots[3];
        FVector Centre;
        int64 Saved;
        double Age,PhaseAge;
        uint32 LastFrame;
        int32 Hits,Revivals,Departures;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        int32 Snapshots;
#endif
        int32 Pending,Accounts[3],Lobby;
        uint8 Full;
    };
    FSave V{};
    const auto Name=FString::Printf(TEXT("Route_%d.bin"),Port);
    const auto Time=FDateTime::UtcNow().ToUnixTimestamp();
    if(!Load)
    {
        V.State=World; V.Contributions=Ledger; V.Centre=SectorCentre; V.Pending=Decision;
        V.Full=uint8(FullTrial);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        V.Snapshots=Sent;
        if(LocalRoster)
        {
            V.Lobby=LocalRoster->Lobby;
            for(int32 I=0;I<World.Count;++I) V.Accounts[I]=LocalRoster->Members[I].Account;
        }
#endif
        for(int32 N=0;N<Targets;++N) V.Enemies[N]=Brains[N];
        for(int32 I=0;I<World.Count;++I)
        {
            const auto& S=Seats[I];
            V.Pilots[I]={S.Owner,S.Key,S.Origin,S.Launch,S.LandingSpot,S.RushAxis,
                Now-S.Last,S.Respawn-Now,S.HealUntil-Now,S.DodgeUntil-Now,S.HopUntil-Now,
                S.Delay,S.RushLeft,S.Contacts,uint8(S.Departed),uint8(S.Published),uint8(S.Confirmed)};
        }
        V.Saved=Time; V.Age=Now-Start; V.PhaseAge=Now-PhaseTime; V.LastFrame=Frame;
        V.Hits=HitCount; V.Revivals=Respawns; V.Departures=HostExits;
        NextSave=Now+.5;
        return FrontierCheckpoint::Image(V,Name,false);
    }
    if(!FrontierCheckpoint::Image(V,Name,true) || V.State.Magic!=World.Magic ||
       V.Full!=uint8(FullTrial) || (V.Pending!=-1 && V.Pending!=0 && V.Pending!=2) ||
       V.State.Map!=World.Map || V.State.Count!=World.Count || V.State.Joined!=World.Count ||
       V.State.Cast!=CatalogCode || (V.State.Broken()&~BreakableMask)!=0 ||
       V.State.Route.Campaign!=1 || !V.State.Started || !V.State.Run.IsValid() ||
       V.State.Stage<0 || V.State.Stage>3 || V.State.Route.Phase<Landing || V.State.Route.Phase>Summary ||
       Time<V.Saved || Time-V.Saved>=30 || V.Centre.ContainsNaN() ||
       !(V.Age>=0 && V.Age<910) || !(V.PhaseAge>=0 && V.PhaseAge<=V.Age+.1)) return false;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(bool(LocalRoster)!=(V.Lobby!=0)) return false;
    if(LocalRoster)
    {
        if(V.State.Run!=World.Run || V.Lobby!=LocalRoster->Lobby) return false;
        int32 Eligible=0;
        for(int32 I=0;I<World.Count;++I)
        {
            auto& A=V.Pilots[I];
            auto& R=V.State.Rows[I];
            if(V.Accounts[I]<=0) return false;
            if(!LocalRoster->Settled)
            {
                auto& Entry=LocalRoster->Members[I];
                if(Entry.Account!=V.Accounts[I] || Entry.Role!=R.Role || (A.Departed && !Entry.Departed)) return false;
                if(Entry.Departed)
                {
                    if(!A.Departed && I==0) ++V.Departures;
                    A.Departed=1; R.Online=0; R.HP=0;
                    if(!Entry.Forfeited) R.Lives=0;
                    else if(!R.Lives) return false;
                }
                Entry.Ticket.Invalidate(); // Existing seats require their personal resume proof.
            }
            else
            {
                FFrontierC13Roster::FEntry Entry;
                Entry.Account=V.Accounts[I]; Entry.Role=R.Role;
                LocalRoster->Members.Add(Entry);
            }
            if(!A.Departed || !R.Lives) ++Eligible;
        }
        const int32 Outcome=V.Pending>=0?V.Pending:V.State.Winner;
        if(LocalRoster->Settled && (Outcome<0 || (Outcome==0)!=LocalRoster->Won ||
           LocalRoster->Paid!=(LocalRoster->Won?Eligible:0))) return false;
        if(!LocalRoster->Settled && V.State.Winner>=0) return false;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 RESTORE seats=%d settled=%d pending=%d"),World.Count,int32(LocalRoster->Settled),V.Pending);
    }
#endif
    for(int32 I=0;I<World.Count;++I)
    {
        const auto& A=V.Pilots[I];
        if(!A.Owner.IsValid() || !A.Key.IsValid() || !P.BaseClasses.IsValidIndex(V.State.Rows[I].Role) ||
           A.Origin.ContainsNaN() || A.Launch.ContainsNaN() || A.Target.ContainsNaN() || A.RushAxis.ContainsNaN() ||
           !FMath::IsFinite(A.RushLeft) || (A.RushLeft>0 && (!A.RushAxis.IsNormalized() || V.State.Rows[I].Role!=4))) return false;
        auto& S=Seats[I];
        S.Owner=A.Owner; S.Key=A.Key; S.Origin=A.Origin; S.Delay=A.Delay;
        S.ReadyToPlay=true; S.Departed=A.Departed!=0; S.Published=A.Published!=0; S.Confirmed=A.Confirmed!=0;
        S.Last=Now-A.Silent-double(Time-V.Saved); S.Respawn=Now+A.Respawn;
        S.HealUntil=Now+A.Heal; S.DodgeUntil=Now+A.Dodge;
        S.HopUntil=A.Hop>0 ? Now+A.Hop : 0.;
        S.Launch=A.Launch; S.LandingSpot=A.Target;
        S.RushAxis=A.RushAxis; S.RushLeft=A.RushLeft; S.Contacts=A.Contacts;
    }
    for(int32 N=0;N<Targets;++N) Brains[N]=V.Enemies[N];
    if(V.State.Route.Gear!=World.Route.Gear) return false;
    if(V.State.Route.Gear)
    {
        for(int32 I=0;I<V.State.Count;++I)
            if(!EquipSeat(P.BaseClasses,I,V.State.Rows[I].Role,V.State,false)) return false;
        if(!MatchLoadouts(P.BaseClasses,V.State)) return false;
    }
    if(V.State.MVP>V.State.Count || V.State.Leader>V.State.Count || V.State.Vacant) return false;
    for(int32 I=0;I<V.State.Count;++I)
    {
        const auto& C=V.Contributions.Players[I];
        if(!(C.Damage>=0 && C.Damage<1.e9 && C.Goals>=0 && C.Goals<=3.001 &&
             C.Support>=0 && C.Support<1.e7)) return false;
    }
    for(double Value:V.Contributions.Remaining) if(!(Value>=0 && Value<1.e8)) return false;
    Ledger=V.Contributions;
    World=V.State; SectorCentre=V.Centre; Start=Now-V.Age; PhaseTime=Now-V.PhaseAge;
    HitCount=V.Hits; Respawns=V.Revivals; HostExits=V.Departures;
    Frame=V.LastFrame+128; SavedRestored=true;
    World.Route.Resumed=0;
    if(World.Broken()) P.Shared->WorldFx.LinkBroken(P,World.Broken());
    if(World.Winner>=0)
    {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        if(LocalRoster)
        {
            uint32 Eligible=0, Received=0;
            if(V.Pending!=-1 || World.Route.Phase!=Summary || V.Snapshots<0) return false;
            for(int32 I=0;I<World.Joined;++I)
            {
                if(!Seats[I].Published) return false;
                const auto& R=World.Rows[I];
                if(Seats[I].Confirmed) Received|=1u<<I;
                if(R.Team==World.Winner && (!Seats[I].Departed || R.Lives==0)) Eligible|=1u<<I;
            }
            if(!LocalRoster->Complete(Eligible,World.Winner==0)) return false;
            Sent=V.Snapshots;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 RECEIPTS saved=%u"),Received);
        }
#endif
        Finish=Now;
    }
    else if(V.Pending>=0)
    {
        End(P,V.Pending);
        if(Failed || !Finish) return false;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 RESTORED stage=%d phase=%d mask=%d"),World.Stage,World.Route.Phase,World.Route.TerminalMask);
    return true;
}

void FFrontierLink::SetPhase(EPhase Phase)
{
    World.Route.Phase=Phase; World.Route.Progress=0; PhaseTime=Now; NextSave=0;
    for(int32 I=0;I<World.Count;++I)
    {
        auto& S=Seats[I];
        S.Motion=FVector::ZeroVector; S.Fire=S.PendingCast=false;
        S.Contacts=0; S.RushLeft=0;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 PHASE id=%d stage=%d terminals=%d"),int32(Phase),World.Stage,World.Route.TerminalMask);
}

// The three sentry posts are anchored on the authored survey. In the late
// colonies, use an actual walkable mezzanine for the middle post. Floors
// are resolved with the same capsule test as movement, never by trusting XY.
bool FFrontierLink::LocateSector(AFrontierPilot& P,int32 Index)
{
    const auto& M=P.Campaign;
    const auto Place=[&](FVector Point)
    {
        FVector Check=Point;
        if(!StepOnGround(P,Point,Check)) return false;
        SectorCentre=Check;
        return true;
    };
    if(Index==0) { SectorCentre=M.Spawn; return true; }
    if(Index==1 && World.Map>=12)
    {
        for(TActorIterator<AActor> It(P.GetWorld()); It; ++It)
        {
            if(!It->GetActorEnableCollision()) continue;
            TInlineComponentArray<UInstancedStaticMeshComponent*> Surfaces(*It);
            for(auto* Mesh:Surfaces)
            {
                if(!Mesh->IsQueryCollisionEnabled() || !Mesh->ComponentHasTag(TEXT("FrontierTraversalHull"))) continue;
                for(int32 N=0;N<Mesh->GetInstanceCount();++N)
                {
                    FTransform T;
                    if(!Mesh->GetInstanceTransform(N,T,true) || !T.GetScale3D().Equals(FVector(18.,5.4,.25),.001)) continue;
                    if(Place(T.GetLocation()+FVector(0,0,12.5))) return true;
                }
            }
        }
    }
    const bool Ship=World.Map==1;
    const double Forward=Ship?FrontierCoopStages::ShipDepth(Index+1):Index==3?M.Boss.X-650.:M.Gate.X*(Index==1?.39:.77);
    for(double Shift:{0.,150.,-150.,350.,-350.,620.,-620.,900.,-900.})
        for(double Side:{0.,100.,-100.,220.,-220.,450.,-450.,700.,-700.})
        {
            const auto Spot=Ship?FVector(800.+Side,Forward+Shift,0):FFrontierColony::Route(World.Map,(Forward+Shift)*.01,Side*.01);
            if(Place(Spot)) return true;
        }
    return false;
}

// Validate the whole capsule path before takeoff. Pawn-only traversal
// guards stop a vault even if the corresponding weapon trace is clear.
// The feet stay on the original floor for targeting while the position in
// the horizontal plane follows the validated arc. No high landing on roofs.
void FFrontierLink::StartHop(AFrontierPilot& P,int32 I,FVector Intent)
{
    auto& S=Seats[I];
    const auto& R=World.Rows[I];
    const auto Origin=R.At();
    const auto Axis=Intent.GetClampedToMaxSize(1.);
    const double Range=Loadout(P,I,R.Role).Speed*100.*FFrontierMotion::JumpSeconds;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierHop),false,&P);
    const auto Shape=FCollisionShape::MakeCapsule(31.f,93.f);
    const FVector Offset(0,0,98);
    for(double Multiplier:{1.,.75,.50,.25,0.})
    {
        FVector End=Origin+Axis*(Range*Multiplier);
        if(!StepOnGround(P,End,End) || FMath::Abs(End.Z-Origin.Z)>42.) continue;
        FVector Previous=Origin+Offset;
        bool Clear=true;
        for(int32 N=1;N<=24;++N)
        {
            const double T=N/24.;
            FVector Next=FMath::Lerp(Origin,End,T)+Offset;
            Next.Z+=4.*FFrontierMotion::JumpHeightCm*T*(1.-T);
            if(P.GetWorld()->SweepTestByChannel(Previous,Next,FQuat::Identity,ECC_Pawn,Shape,Query))
            { Clear=false; break; }
            Previous=Next;
        }
        if(!Clear) continue;
        S.Launch=Origin; S.LandingSpot=End; S.HopUntil=Now+FFrontierMotion::JumpSeconds;
        World.Route.Jumps|=uint8(1u<<I);
        return;
    }
}

void FFrontierLink::CampaignStep(AFrontierPilot& P,float Dt)
{
    auto& Route=World.Route;
    for(int32 I=0;I<World.Joined;++I)
    {
        auto& S=Seats[I];
        if(S.Departed || (World.Vacant&(1u<<I))) continue;
        if(!World.Started && Now-S.Last>.60)
        {
            S.ReadyToPlay=false;
            Route.ReadyMask&=uint8(~(1u<<I));
            if(Now-S.Last>=30. && Replaceable()) Vacate(I);
        }
        else if(World.Started && (Now-S.Last>=30. || ExtractionStalled(I)) && !DepartSeat(I)) return;
    }
    ChooseLeader();
    if(!World.Started)
    {
        if(World.Vacant || World.Joined!=World.Count || Route.ReadyMask!=(1u<<World.Count)-1u) return;
        for(int32 I=0;I<World.Count;++I) if(!Seats[I].ReadyToPlay || Now-Seats[I].Last>.6) return;
        World.Started=1; Start=Now; SetPhase(Landing);
    }
    if(SavedRestored)
    {
        for(int32 I=0;I<World.Count;++I)
            if(!Seats[I].Departed && !Seats[I].Address && Now-Seats[I].Last<30.) return;
    }
    const auto Begin=[&](bool Boss)
    {
        Route.TransitMask=0;
        Wave(P,Boss);
        SetPhase(Boss?Finale:Defence);
    };
    if(Route.Phase==Landing || Route.Phase==Extraction)
    {
        const bool Pickup=Route.Phase==Extraction;
        const double Duration=ShortFixture()?.72:FrontierFlight::Duration(Pickup);
        Route.Progress=float(FMath::Min(1.,(Now-PhaseTime)/Duration));
        if(Route.Progress>=1)
        {
            if(Pickup)
            {
                // A just-disconnected player may still be inside the normal input
                // jitter window. Require one fresh view of the completed extraction.
                // Input alone cannot renew the final snapshot deadline.
                if(!ExtractionFrame) { ExtractionFrame=Frame+1; ExtractionLimit=Now+30.; }
                if(!AwaitingReturn()) { End(P,World.Leader?0:2); return; }
            }
            else Begin(false);
        }
    }
    else
    {
        if(Probe && !FullTrial && World.Stage==2 && !Route.Retries && Route.Phase==Defence)
        {
            // Isolated death fixture. Recovery must use the SECOND post,
            // not the landing pad. Enemies still require validated shots.
            Hit(P,World.Count-1,1.e7f); ++Route.Retries;
        }
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        // Force two more deaths through real respawns only in the isolated
        // observer fixture. Subsequent camera changes and exit use the client.
        if(LocalRoster && ShortFixture() && World.Stage>=2 && Route.Retries &&
           FParse::Param(FCommandLine::Get(),TEXT("FrontierC13Observer")) &&
           World.Rows[World.Count-1].HP>0 && World.Rows[World.Count-1].Lives>0)
            Hit(P,World.Count-1,1.e7f);
#endif
        Engage(P,Dt);
        uint8 Active=0;
        for(int32 I=0;I<World.Count;++I)
            if(!Seats[I].Departed && World.Rows[I].Lives) Active|=uint8(1u<<I);
        if(!Active || Now-Start>=900.) { End(P,2); return; }
        if(Route.Phase==Defence || Route.Phase==Finale)
        {
            EnemyTurn(P,Dt);
            bool Clear=true;
            for(int32 J=0;J<Targets;++J) Clear&=!World.Rows[Max+J].Lives;
            if(Clear && World.FinalBoss) SetPhase(Extraction);
            else if(Clear)
            {
                FVector Goal=SectorCentre;
                for(int32 J=0;J<24;++J)
                {
                    FVector Spot=SectorCentre+FRotator(0,15.*J,0).Vector()*265.;
                    if(!StepOnGround(P,SectorCentre,Spot) || !ClearPath(P,SectorCentre,Spot)) continue;
                    // A clear path from the squad centre alone can still leave
                    // a side seat behind a terminal rail or a storage rack.
                    // Validate every active pilot's capsule against the same
                    // geometry as Walk. The centre remains the safe fallback.
                    bool Reachable=true;
                    for(int32 SeatIndex=0;SeatIndex<World.Count && Reachable;++SeatIndex)
                    {
                        if(!(Active&(1u<<SeatIndex))) continue;
                        const auto& Pilot=World.Rows[SeatIndex];
                        const FVector Origin=Pilot.HP>0?Pilot.At():Seats[SeatIndex].Origin;
                        FVector Destination=Spot;
                        Reachable=StepOnGround(P,Origin,Destination) && ClearPath(P,Origin,Spot);
                    }
                    if(Reachable) { Goal=Spot; break; }
                }
                if(Quality)
                {
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C12 TERMINAL map=%d stage=%d dx_cm=%.0f dy_cm=%.0f"),
                        World.Map,World.Stage,Goal.X-SectorCentre.X,Goal.Y-SectorCentre.Y);
                }
                Route.Mark(Goal); SetPhase(Uplink);
            }
        }
        else if(Route.Phase==Uplink)
        {
            uint8 Occupied=0;
            for(int32 I=0;I<World.Count;++I)
            {
                const auto& R=World.Rows[I];
                if(FrontierLinked::Live(R) && !Seats[I].Menu && Now-Seats[I].Last<.35 &&
                   FVector::Dist(R.At(),Route.Goal())<=155. && ClearPath(P,R.At(),Route.Goal())) Occupied|=uint8(1u<<I);
            }
            Route.Progress=Occupied?FMath::Min(1.f,Route.Progress+Dt/(ShortFixture()?.38f:1.75f)):0.f;
            if(Route.Progress>=1)
            {
                const double Share=1./FMath::CountBits(uint32(Occupied));
                for(int32 I=0;I<World.Count;++I) if(Occupied&(1u<<I)) Ledger.Players[I].Goals+=Share;
                Route.TerminalMask|=uint8(1u<<(World.Stage-1));
                if(!LocateSector(P,World.Stage)) { Fail(TEXT("No valid landing on destination deck")); return; }
                SetPhase(Transit);
            }
        }
        else if(Route.Phase==Transit)
        {
            // The field lift carries one survivor at a time. No input from
            // another controller can select the occupant. A silent pilot stays
            // idle, with a 30 second window to reconnect.
            for(int32 I=0;I<World.Count;++I)
            {
                auto& S=Seats[I]; auto& R=World.Rows[I];
                if(!(Active&(1u<<I)) || (Route.TransitMask&(1u<<I)) || R.HP<=0 || S.Menu || Now-S.Last>.35) continue;
                if(Now-PhaseTime<(ShortFixture()?.16:.58)*FMath::CountBits(uint32(Route.TransitMask))) break;
                if(FVector::Dist(R.At(),Route.Goal())>155. || !ClearPath(P,R.At(),Route.Goal())) continue;
                S.Origin=SectorCentre;
                for(double Step:{110.,78.,48.})
                {
                    auto Spot=SectorCentre+FVector(0,Step*(I==2?-1:I),0);
                    if(StepOnGround(P,SectorCentre,Spot)) { S.Origin=Spot; break; }
                }
                R.Place(S.Origin); R.PowerLeft=0; R.Effects=0;
                S.HopUntil=0; Route.Hop[I]=0;
                S.Fire=S.PendingCast=false; S.Motion=FVector::ZeroVector;
                Route.TransitMask|=uint8(1u<<I);
                for(int32 Other=0;Other<World.Count;++Other)
                    if((Active&(1u<<Other)) && FMath::Abs(World.Rows[Other].Z-R.Z)>145.) Route.Split=1;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 LIFT sector=%d seat=%d z=%.1f split=%d"),World.Stage,I,R.Z,Route.Split);
                NextSave=0;
                break;
            }
            if((Route.TransitMask&Active)==Active) Begin(World.Stage==3);
        }
    }
    if(Now>=NextSave && !Persist(P,false)) Fail(TEXT("Could not save campaign checkpoint"));
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    if(Probe && LocalRoster && !SavedRestored && Route.Gear &&
       FParse::Param(FCommandLine::Get(),TEXT("FrontierCrashKit")))
    {
        int32 Used=0;
        for(int32 I=0;I<World.Count;++I) Used+=5-Route.Kits[I];
        if(Used>0)
        {
            if(!Persist(P,false)) { Fail(TEXT("Interrupted gear save")); return; }
            Printed=true;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 CUT kit spent=%d stage=%d"),Used,World.Stage);
            GLog->Flush();
            return;
        }
    }
#endif
    if(Probe && !SavedRestored && World.Stage==2 && Route.Phase==Transit && Route.TransitMask &&
       FParse::Param(FCommandLine::Get(),TEXT("C11LoseServer")))
    {
        if(!Persist(P,false)) { Fail(TEXT("Interrupted checkpoint save")); return; }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 BREAK server=1"));
        Printed=true; FPlatformMisc::RequestExit(false);
    }
}

void FFrontierLink::CampaignInput(AFrontierPilot& P,FPacket& D)
{
    const auto& R=View.Rows[Self];
    const auto& Route=View.Route;
    if(Route.Phase==Defence || Route.Phase==Finale)
    {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        // Let the enemy begin its real attack before interrupting the leader.
        if(Probe && !Authority && Route.Phase==Finale && (FrontierMissions::Ordinal(View.Map)-1)%4==1 &&
           FParse::Param(FCommandLine::Get(),TEXT("FrontierCycleLeader")) &&
           View.Rows[Max].Fire==0 && View.Rows[Max].PowerLeft<=0) return;
#endif
        CastInput(P,D);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        // Optional human-like comparison for C11. Decisions use the HUD's
        // snapshot only. The client never sets a position, damage or lives.
        static const bool Evade=FParse::Param(FCommandLine::Get(),TEXT("FrontierEvade"));
        if(Evade && FullTrial && Probe && View.FinalBoss && FrontierMilestone::IsMap(View.Map) &&
           FrontierLinked::Live(View.Rows[Max]))
        {
            const auto& T=View.Rows[Max];
            const FVector Here=R.At(), Centre=T.At();
            const auto Attack=FrontierLinked::Move(View.Map,true,T.Role,T.Ammo);
            const auto& Kit=Loadout(P,Self,R.Role);
            const double Preferred=FMath::Clamp(Kit.Range*77.,520.,1120.);
            const double BossDistance=FVector::Dist2D(Centre,Here);
            const double Heading=(Here-Centre).Rotation().Yaw;
            auto SafeDistance=[&](FVector Point)
            {
                if(T.PowerLeft<=0) return 300.;
                if(Attack.Kind==FrontierEncounters::Blast)
                {
                    double Margin=DBL_MAX;
                    FrontierLinked::Zones(T,View.Map,true,Attack,[&](FVector Cell){
                        Margin=FMath::Min(Margin,FVector::Dist2D(Point,Cell)-Attack.Width*100.-36.);
                    });
                    return Margin;
                }
                if(Attack.Kind==FrontierEncounters::Shot)
                {
                    double Margin=DBL_MAX;
                    for(int32 N=0;N<Attack.Count;++N)
                    {
                        const FVector Ray=FRotator(0,T.Yaw+(N-.5*(Attack.Count-1))*Attack.Width,0).Vector();
                        const FVector End=Centre+Ray*(Attack.Reach*100.);
                        Margin=FMath::Min(Margin,FVector::Dist2D(Point,FMath::ClosestPointOnSegment(Point,Centre,End))-57.);
                    }
                    return Margin;
                }
                if(Attack.Kind==FrontierEncounters::Dash)
                    return FVector::Dist2D(Point,FMath::ClosestPointOnSegment(Point,Centre,T.Anchor()))-Attack.Width*100.-32.;
                return FVector::Dist2D(Point,Centre)-Attack.Reach*100.-40.;
            };
            const bool Danger=SafeDistance(Here)<22.;
            const bool Adjust=!D.Firing || BossDistance<Preferred*.78 || BossDistance>Preferred*1.07;
            if(Danger || (Adjust && T.PowerLeft<=0))
            {
                const double Stride=Danger?FMath::Clamp(T.PowerLeft*Kit.Speed*80.,85.,315.):145.;
                double Top=-DBL_MAX;
                FVector Direction=FVector::ZeroVector;
                for(int32 N=0;N<16;++N)
                {
                    const FVector Axis=FRotator(0,Heading+(Self%2?1.:-1.)*N*22.5,0).Vector();
                    FVector Spot=Here+Axis*Stride;
                    if(!StepOnGround(P,Here,Spot) || !ClearPath(P,Spot,Centre)) continue;
                    const double Gap=FVector::Dist2D(Centre,Spot);
                    if(Gap<FMath::Min(370.,BossDistance)) continue;
                    const double Margin=SafeDistance(Spot);
                    double Score=FMath::Min(80.,Margin)*6.-FMath::Abs(Gap-Preferred);
                    for(int32 I=0;I<View.Count;++I)
                        if(I!=Self && FrontierLinked::Live(View.Rows[I]))
                            Score-=FMath::Max(0.,260.-FVector::Dist2D(Spot,View.Rows[I].At()))*.45;
                    if(Score>Top) { Top=Score; Direction=Axis; }
                }
                D.Forward=float(Direction.X); D.Right=float(Direction.Y);
                if(Danger && T.PowerLeft<.65f && !ActionFirst[0]) DodgeTap=true;
            }
        }
#endif
        if(!CastSerial && R.Role!=1 && R.Role!=5) SkillTap=true;
        if(!View.FinalBoss && View.Stage==1 && !(Route.Jumps&(1u<<Self))) JumpTap=true;
        if(!Route.Gear)
        {
            if(R.HP<P.BaseClasses[R.Role].HP*.55f && Route.Kits[Self]) KitTap=true;
        }
        else
        {
            const auto& K=Loadout(P,Self,R.Role);
            if(R.PowerCooldown<=0 && R.PowerLeft<=0 && Now-LastCast>1.) SkillTap=true;
            if(R.HP<K.HP*.53f && Route.Kits[Self] && !ActionFirst[1])
            {
                const auto* Bag=Route.Stock[Self];
                const int32 Small=Bag[0]>=Bag[1]?0:1;
                ChosenPocket=(Bag[2] && (R.HP<=K.HP*.25f || !Bag[Small]))?2:uint8(Small);
                ExpectedStock=Route.Kits[Self];
                KitTap=true;
            }
        }
    }
    else if(Route.Phase==Uplink || (Route.Phase==Transit && !(Route.TransitMask&(1u<<Self))))
    {
        const auto Delta=Route.Goal()-R.At();
        if(Delta.Size2D()>82.)
        {
            // Automated pilots use the ordinary movement input. If the
            // direct sweep clips a corner, seek a short walkable detour.
            FVector Target=Route.Goal();
            if(!StepOnGround(P,R.At(),Target))
            {
                double Best=DBL_MAX;
                const double Heading=Delta.Rotation().Yaw;
                for(double DistanceCm:{90.,150.,225.})
                    for(double Degrees:{45.,-45.,90.,-90.,135.,-135.})
                    {
                        FVector Via=R.At()+FRotator(0,Heading+Degrees,0).Vector()*DistanceCm;
                        FVector Destination=Route.Goal();
                        if(!StepOnGround(P,R.At(),Via) || !StepOnGround(P,Via,Destination)) continue;
                        const double Cost=DistanceCm+FVector::Dist2D(Via,Destination);
                        if(Cost<Best) { Target=Via; Best=Cost; }
                    }
            }
            const auto Axis=(Target-R.At()).GetSafeNormal2D();
            CurrentYaw=float(Axis.Rotation().Yaw); D.Forward=float(Axis.X); D.Right=float(Axis.Y);
        }
    }
}

void FFrontierLink::AuditMission(AFrontierPilot& P)
{
    const auto& V=Authority?World:View;
    const auto& Route=V.Route;
    if(!V.MVP || V.MVP>V.Count || !V.Leader || V.Leader>V.Count || Route.Phase!=Summary || V.Stage!=3 || !V.FinalBoss || !V.BossKills || Route.TerminalMask!=7 ||
       Route.ReadyMask!=(1u<<V.Count)-1u || (Authority && ShortFixture() && !Respawns) ||
       (World.Map>=12 && ShortFixture() && !Route.Split))
    { Fail(TEXT("Campaign incomplete")); return; }
    uint32 Digest=FCrc::MemCrc32(&V.Run,sizeof(V.Run));
    Digest=FCrc::MemCrc32(&V.BrokenLo,sizeof(V.BrokenLo),Digest);
    Digest=FCrc::MemCrc32(&V.BrokenHi,sizeof(V.BrokenHi),Digest);
    Digest=FCrc::MemCrc32(V.Rows,sizeof(V.Rows),Digest);
    // Reconnect bits are delivery metadata and can legitimately change after
    // a different seat's final receipt has already been acknowledged.
    if(Route.Gear && !GearAudit(P.BaseClasses)) { Fail(TEXT("Equipment audit mismatch")); return; }
    auto PublicRoute=Route;
    PublicRoute.Resumed=0;
    Digest=FCrc::MemCrc32(&PublicRoute,sizeof(PublicRoute),Digest);
    Digest=FCrc::MemCrc32(&V.Winner,sizeof(V.Winner),Digest);
    Digest=FCrc::MemCrc32(&V.Leader,sizeof(V.Leader),Digest);
    Digest=FCrc::MemCrc32(&V.MVP,sizeof(V.MVP),Digest);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_A3 PASS map=%d leader=%d mvp=%d"),
        V.Map,int32(V.Leader),int32(V.MVP));
    if(!Authority)
    {
        const auto Revision=P.Career->CurrentRevision();
        if(!P.Career->MapReward(V.Map,false) || !FrontierDeferred::QueueFinished(*P.Career,Claim) ||
           FrontierDeferred::Collect(*P.Career).Already!=1 || P.Career->CurrentRevision()!=Revision)
        { Fail(TEXT("Receipt replay changed personal career")); return; }
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 ACTIONS jumps=%d launches=%d departures=%d replay=%d"),
        Route.Jumps,P.Shared->Landings,P.Shared->Departures,int32(!Authority));
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 PASS map=%d party=%d seat=%d ready=%d terminals=%d boss=%d split=%d deaths=%d resumed=%d restored=%d exits=%d digest=%08X"),
        V.Map,V.Count,Self,Route.ReadyMask,Route.TerminalMask,V.BossKills,Route.Split,Respawns,Route.Resumed,int32(SavedRestored),HostExits,Digest);
}
