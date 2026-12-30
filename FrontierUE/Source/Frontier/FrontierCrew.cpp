#include "FrontierGame.h"
#include "FrontierPlayerController.h"
#include "FrontierWatch.h"
#include "FrontierBotRuns.h"
#include "FrontierCareer.h"
#include "Engine/GameInstance.h"
#include "FrontierMenuSave.h"
#include "FrontierBalance.h"
#include "FrontierAbility.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierRoute.h"
#endif

namespace
{
    enum class ECrewOverlayInput : uint8 { Idle, Status, Dismiss, ToggleLink, Leave, Prev, Next };

    ECrewOverlayInput ReadCrewOverlay(APlayerController& PC,bool Confirm,bool Collapsed)
    {
        int32 W=0,H=0;
        const FFrontierSurface Surface(PC,W,H);
        const float Scale=FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
        float X=0,Y=0;
        const bool Tap=Surface.Tap(X,Y);
        auto Press=[&](float Offset)
        {
            return Tap && FMath::Abs((X-W*.5f)/Scale-Offset)<=98 && FMath::Abs((Y-H*.5f)/Scale-150)<=27;
        };
        const bool Escape=PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::Android_Back);
        const bool Toggle=Escape || PC.WasInputKeyJustPressed(EKeys::P) || PC.WasInputKeyJustPressed(EKeys::O);
        if(Collapsed)
        {
            if(Toggle || (Tap && FMath::Abs((X-W)/Scale+116)<=98 && FMath::Abs(Y/Scale-45)<=27))
                return ECrewOverlayInput::Status;
            const int32 Step=Tap?FrontierWatch::TapDirection((X-W*.5f)/Scale,Y/Scale):0;
            if(Step<0 || PC.WasInputKeyJustPressed(EKeys::Q) || PC.WasInputKeyJustPressed(EKeys::Left))
                return ECrewOverlayInput::Prev;
            if(Step>0 || PC.WasInputKeyJustPressed(EKeys::E) || PC.WasInputKeyJustPressed(EKeys::Right))
                return ECrewOverlayInput::Next;
            return ECrewOverlayInput::Idle;
        }
        if(Press(210)) return ECrewOverlayInput::Leave;
        if(!Confirm && Press(0)) return ECrewOverlayInput::ToggleLink;
        if(Toggle || Press(-210))
            return ECrewOverlayInput::Dismiss;
        return ECrewOverlayInput::Idle;
    }
}

void AFrontierPilot::OnCoopCheckpoint(int32 Stage,const FVector& Location)
{
    if(!HasMissionAuthority() || !CoopSize() || !NetworkDesk || Location.ContainsNaN() ||
       NetworkDesk->Directory.RoomOf(1)!=Shared->Crew.Room ||
       !NetworkDesk->Directory.Checkpoint(Shared->Crew.Room,Stage)) return;
    Shared->Crew.Stage=Stage;
    Shared->Crew.Checkpoint=Location;
    Shared->Crew.Message=3.f;
    if(HasMissionView()) PlayCue(TEXT("Gate"));
}

void AFrontierPilot::CrewWithdraw()
{
    for(auto& Seat:Shared->Crew.Seat)
    {
        if(auto* Actor=Seat.Avatar.Get())
        {
            Actor->SetActorHiddenInGame(true);
            if(!Actor->GetWorld()->bIsTearingDown) Actor->Destroy();
        }
        Seat.Avatar.Reset();
    }
}

bool AFrontierPilot::FinishCoop()
{
    if (!NetworkDesk->Directory.Finish(Shared->Crew.Room,true)) return false;
    CrewWithdraw();
    return true;
}

bool AFrontierPilot::CanClaimCoop() const
{
    return CoopSize() && NetworkDesk->Directory.Eligible(Shared->Crew.Room,1);
}

int32 AFrontierPilot::CoopOwnerDeaths() const
{
    return CoopSize()?FFrontierSquad::LivesPerPlayer-NetworkDesk->Directory.Member(1).Lives:0;
}

TArray<int32> AFrontierPilot::CoopGuestRoles() const
{
    TArray<int32> Guests;
    if(CoopSize())
        for(const auto& M:NetworkDesk->Directory.Room(Shared->Crew.Room).Members)
            if(M.Id!=1 && NetworkDesk->Directory.Eligible(Shared->Crew.Room,M.Id)) Guests.Add(M.Role);
    return Guests;
}

FString AFrontierPilot::CoopRunId() const { return NetworkDesk->Run; }

bool AFrontierPilot::CoopAllyAlive(int32 Slot) const
{
    if(!Shared || !NetworkDesk || Slot<=0 || Slot>=Shared->Crew.Count || Slot>=FFrontierSquad::Capacity ||
       !Shared->Pilots[Slot].IsValid()) return false;
    const auto& Seat=Shared->Crew.Seat[Slot];
    if(Seat.HP<=0 || Seat.Id==ActiveAccount() || Seat.At.ContainsNaN() ||
       Shared->Pilots[Slot]->ActiveAccount()!=Seat.Id || Shared->Pilots[Slot]->GetController() ||
       !Campaign.Classes.IsValidIndex(Seat.Role) || !FrontierAbility::Living(Seat.HP,CrewLoadout(Seat.Role).HP)) return false;
    const auto* Person=Shared->Member(Seat.Id);
    if(!Person || Person->ClassIndex!=Seat.Role) return false;
    const auto& Rules=NetworkDesk->Directory;
    // Disconnected bodies remain valid targets, but cannot spend or fire.
    return Rules.RoomOf(Seat.Id)==Shared->Crew.Room &&
        (Rules.CanAct(Seat.Id) || (Rules.Grace(Seat.Id)>0 && Rules.Member(Seat.Id).Lives>0));
}

FVector AFrontierPilot::CoopAllyFeet(int32 Slot) const
{
    return Slot>0 && Slot<Shared->Crew.Count ? Shared->Crew.Seat[Slot].At:Feet();
}

int32 AFrontierPilot::CoopTargetSlot(const FVector& Attacker) const
{
    int32 Victim=0;
    const FVector Centre(0,0,105);
    const auto Clear=[&](const FVector& Point)
    {
        return !GetWorld()->LineTraceTestByChannel(Attacker+Centre,Point+Centre,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontierThreat),false,this));
    };
    double Nearest=PilotGear->Life>0 && Clear(Feet())?FVector::DistSquared(Attacker,Feet()):TNumericLimits<double>::Max();
    for(int32 I=1;I<Shared->Crew.Count;++I)
    {
        if(!CoopAllyAlive(I)) continue;
        const double D=FVector::DistSquared(Attacker,Shared->Crew.Seat[I].At);
        if(D<Nearest && Clear(Shared->Crew.Seat[I].At)) {Nearest=D;Victim=I;}
    }
    return Victim;
}

void AFrontierPilot::CoopAllyDamage(int32 Slot,float RawDamage)
{
    if(!HasMissionAuthority() || !CoopAllyAlive(Slot) || !FMath::IsFinite(RawDamage) || RawDamage<=0) return;
    auto& Seat=Shared->Crew.Seat[Slot];
    const auto& Kit=CrewLoadout(Seat.Role);
    if(Kit.Id!=Seat.Role || !FMath::IsFinite(Kit.Armor)) return;
    const float Incoming=RawDamage*(1.f-FMath::Clamp(Kit.Armor*.01f,0.f,1.f));
    const bool Guarded=RoleIndex==3 && SupportInRange(Seat);
    const float Loss=Incoming*FrontierBalance::Defence(Seat.Role,false,Guarded);
    if(Guarded) CreditTeam((FMath::Min(Seat.HP,Incoming)-FMath::Min(Seat.HP,Loss))/Kit.HP);
    Seat.HP=FMath::Max(0.f,Seat.HP-Loss);
    SyncEscort(Slot);
    if(Seat.HP>0) return;
    auto& Rules=NetworkDesk->Directory;
    if(!Shared->Crew.Drill && Rules.Die(Seat.Id))
        if(auto* Member=Shared->Member(Seat.Id)) Member->LivesRemaining=Rules.Member(Seat.Id).Lives;
    Seat.Respawn=Rules.Member(Seat.Id).Lives>0?2.f:0.f;
    if(Seat.Avatar.IsValid()) Seat.Avatar->SetActorHiddenInGame(true);
    Seat.Flash=0;
}

void AFrontierPilot::CrewCombat(float Seconds)
{
    if (!HasMissionAuthority() || !(Seconds>0 && Seconds<=.5f) || !NetworkDesk ||
        Shared->Crew.Count<2 || Shared->Crew.Count>3) return;
    const FVector Centre(0,0,94);
    const FCollisionQueryParams Probe(SCENE_QUERY_STAT(FrontierEscort),false,this);
    for(int32 I=1;I<Shared->Crew.Count && !Shared->bCleared;++I)
    {
        auto& Seat=Shared->Crew.Seat[I];
        const auto* Person=Shared->Member(Seat.Id);
        if (!Person || Person->ClassIndex!=Seat.Role || !Campaign.Classes.IsValidIndex(Seat.Role) ||
            !Shared->Pilots[I].IsValid() || Shared->Pilots[I]->ActiveAccount()!=Seat.Id || Shared->Pilots[I]->GetController()) continue;
        if(NetworkDesk->Directory.RoomOf(Seat.Id)!=Shared->Crew.Room)
        {
            Seat.Flash=Seat.Respawn=Seat.HP=0;
            if(Seat.Avatar.IsValid()) Seat.Avatar->SetActorHiddenInGame(true);
            SyncEscort(I);
            continue;
        }
        const auto& Kit=CrewLoadout(Seat.Role);
        Seat.Flash=FMath::Max(0.f,Seat.Flash-Seconds);
        if(Seat.HP<=0)
        {
            if(Seat.Respawn<=0) continue;
            Seat.Respawn-=Seconds;
            if(Seat.Respawn>0) continue;
            Seat.HP=Kit.HP;
            Seat.Ammo=Kit.Capacity;
            Seat.Wait=.35f;
            Seat.At=Shared->Crew.Stage>0?Shared->Crew.Checkpoint:Campaign.Spawn;
            if(Seat.Avatar.IsValid()) Seat.Avatar->SetActorHiddenInGame(false);
        }
        if(!CoopAllyAlive(I) || !NetworkDesk->Directory.CanAct(Seat.Id)) continue;
        const bool InFormation=PilotGear->Life>0 && !Shared->Crew.Spectating;
        if(!Seat.Age) Seat.At=InFormation?Feet():Campaign.Spawn;
        Seat.Age+=Seconds;
        const FVector Old=Seat.At;
        if(InFormation)
        {
            const FVector Aim=Feet()-GetActorForwardVector()*96.+GetActorRightVector()*(I==1?-122.:122.);
            // Prefer a wedge. When a corner closes the outside lane, follow the
            // leader through the gap. Ground the feet and never fire through walls.
            const auto Move=[&](const FVector& Goal)
            {
                const FVector Next=FMath::VInterpConstantTo(Old,Goal,Seconds,Kit.Speed*128.f);
                FHitResult Floor;
                if(!GetWorld()->LineTraceSingleByChannel(Floor,Next+Centre,Next-FVector(0,0,210),ECC_Visibility,Probe) ||
                   Floor.ImpactNormal.Z<.65 || FMath::Abs(Floor.ImpactPoint.Z-Old.Z)>70.) return false;
                if(GetWorld()->SweepTestByChannel(Old+Centre,Floor.ImpactPoint+Centre,FQuat::Identity,
                    ECC_Visibility,FCollisionShape::MakeCapsule(28.f,72.f),Probe)) return false;
                Seat.At=Floor.ImpactPoint;
                return true;
            };
            if(!Move(Aim)) Move(Feet());
            if(FVector::DistSquared(Seat.At,Feet())>FMath::Square(850.) && GetCharacterMovement()->IsMovingOnGround())
            {
                Seat.At=Feet(); // regroup after lifts and locked gates close behind the squad
                Seat.Wait=FMath::Max(.45f,Seat.Wait);
            }
        }
        auto* Escort=Shared->Pilots[I].Get();
        const bool Fired=Escort && Escort->EscortFire(*this,Seconds);
        if (Fired && Seat.HP>0) Seat.Flash=.072f;
        SyncEscort(I);
        if(HasMissionView()) PresentCompanion(Seat,Old,Seconds,Fired);
    }
}

void AFrontierPilot::PresentCompanion(FCrewSeat& Seat,const FVector& Previous,float Seconds,bool Fired)
{
    if(!Seat.Avatar.IsValid())
    {
        FActorSpawnParameters Opt;
        Opt.Owner=this;
        Opt.ObjectFlags|=RF_Transient;
        Opt.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if(auto* Class=FFrontierRig::ModelClass(Seat.Role))
        {
            if(auto* Actor=GetWorld()->SpawnActor<AActor>(Class,Seat.At,GetActorRotation(),Opt))
            {
                Seat.Avatar=Actor;
                Actor->SetActorEnableCollision(false);
                Actor->SetActorTickEnabled(false);
                TInlineComponentArray<UStaticMeshComponent*> Pieces(Actor);
                auto* const* Match=Pieces.FindByPredicate([](UStaticMeshComponent* Piece)
                    {return Piece->ComponentHasTag(TEXT("weapon"));});
                if(Match)
                {
                    Seat.Rig.BindModel(*this,*Actor,Seat.Role,(*Match)->GetRelativeLocation());
                    Seat.Rig.bCompanion=true;
                    Seat.Rig.ShowModel(true,true);
                }
            }
        }
    }
    if(auto* Actor=Seat.Avatar.Get())
    {
        const auto& Kit=Link.IsValid()?BaseClasses[Seat.Role]:CrewLoadout(Seat.Role);
        if(Fired) Seat.Gait.Fired=true;
        const FVector Heading=Seat.Flash>0 || Seat.Wait>.15f?Seat.End-Seat.At:GetActorForwardVector();
        const FRotator Facing=FMath::RInterpTo(Actor->GetActorRotation(),FRotator(0,Heading.Rotation().Yaw,0),Seconds,16.f);
        Actor->SetActorLocationAndRotation(Seat.At,Facing);
        const FVector Local=Facing.UnrotateVector((Seat.At-Previous)/Seconds).GetClampedToMaxSize(Kit.Speed*100.);
        const float Loading=Seat.Ammo>0?0.f:Seat.Wait;
        Seat.Gait.Advance(Seconds,float(Local.X),float(Local.Y),float(Local.Size2D()),Kit.Speed*100.f,
            0.f,true,false,Seat.Role>=4,Loading);
        if(Seat.Rig.ClassId!=INDEX_NONE)
            Seat.Rig.Solve(*this,Seat.Gait,Seconds,Seat.Age,0,0,Seat.Age*900,Loading,false,false);
        // Linked pilots provide their own fire events. Local companions emit
        // once per trigger here, after the rig has positioned the muzzle.
        if(Fired && !Link.IsValid() && Seat.HP>0)
        {
            const FVector Nozzle=Seat.Rig.ClassId!=INDEX_NONE ?
                Actor->GetActorTransform().TransformPosition(Seat.Rig.Muzzle):
                Seat.At+Facing.Vector()*75.+FVector(0,0,120);
            Shared->WorldFx.LinkTrace(Nozzle,Seat.End,Seat.Role);
        }
    }
}

bool AFrontierPilot::CanEndObservation() const
{
    // Only the local player's own exhausted seat can hand off a bot room.
    if(!HasMissionAuthority() || GetNetMode()!=NM_Standalone || !NetworkDesk || Deck.bTravel ||
       Shared->Crew.Lost || Shared->Crew.Count<2 || Shared->Crew.Count>FFrontierSquad::Capacity ||
       Shared->Crew.Drill || PilotGear->Life>0 || Shared->bFinal ||
       !Career || !Campaign.Maps.IsValidIndex(Shared->MapId-1) || ActiveAccount()!=1) return false;
    const auto& Rules=NetworkDesk->Directory;
    const auto Room=Rules.Room(Shared->Crew.Room);
    if(!Room.bStarted || Room.bFinished || Rules.Grace(1) || Room.Map!=Shared->MapId) return false;
    if(Rules.RoomOf(1)) return IsMissionRoleValid() && Rules.Member(1).Lives==0;
    // A disconnected spectator can time out just before this frame. Only
    // the eliminated original member of this very room is entitled to exit.
    return NetworkDesk->LaunchRoom==Room.Id && Shared->Crew.OwnerRole==RoleIndex &&
        Room.Members.ContainsByPredicate([this](const FFrontierMember& M){
            return M.Id==1 && M.Role==RoleIndex && !M.Lives && !M.bLeft && !M.bIdle;});
}

bool AFrontierPilot::EndLocalObservation()
{
    if(!CanEndObservation() || !GetGameInstance()) return false;
    const auto* OwnerSeat=Shared->Member(1);
    if(!OwnerSeat || OwnerSeat->Recipient!=Career || OwnerSeat->BoundProfile!=Career->OwnerId() ||
       OwnerSeat->LivesRemaining!=0 || OwnerSeat->ClassIndex!=RoleIndex) return false;
    auto& Rules=NetworkDesk->Directory;
    auto& Crew=Shared->Crew;
    FFrontierBotRun Run;
    FGuid Match;
    if(!FGuid::Parse(CoopRunId(),Match)) return false;
    Run.Ticket={Career->OwnerId(),Match,Shared->MapId,RoleIndex,Crew.Count,0,false};
    for(int32 I=1;I<Crew.Count;++I)
    {
        const auto& Seat=Crew.Seat[I];
        if(Rules.RoomOf(Seat.Id)!=Crew.Room || !Rules.CanAct(Seat.Id)) continue;
        if(!Campaign.Classes.IsValidIndex(Seat.Role) || !Shared->Pilots[I].IsValid() ||
           Shared->Pilots[I]->GetController()) return false;
        const auto& Kit=CrewLoadout(Seat.Role);
        auto& Bot=Run.Bots.AddDefaulted_GetRef();
        Bot.Lives=Rules.Member(Seat.Id).Lives;
        Bot.HP=Seat.HP;
        Bot.MaxHP=Kit.HP;
        Bot.Reduction=FMath::Clamp(Kit.Armor*.01f,0.f,1.f);
        Bot.Hit=Kit.Hit;
        Bot.TalentMask=Kit.TalentMask;
        Bot.Rate=Kit.Rate;
        Bot.Reload=Kit.Reload;
        Bot.Capacity=Kit.Capacity;
        Bot.Ammo=Seat.Ammo;
        Bot.Respawn=FMath::Max(0.f,Seat.Respawn);
        if(Bot.Ammo) Bot.Delay=FMath::Max(0.f,Seat.Wait);
        else Bot.Loading=Seat.Wait>0?Seat.Wait:Kit.Reload;
    }
    const auto& Map=Campaign.Maps[Shared->MapId-1];
    const bool Side=Shared->bShip?Shared->Patrol.Mission.Side:Shared->Field.SideDone();
    Run.Reward.XP=Map.MainXP+Map.BossXP+(Side?Map.SideXP:0);
    Run.Reward.Credits=Map.MainCredits+(Side?Map.SideCredits:0);
    Run.Reward.Supplies=Shared->WorldFx.Supplies();
    Run.Reward.Objectives=Shared->bShip?1+int32(Side):FMath::Max(Shared->JobIndex,Campaign.Jobs.Num());
    Run.KillXP=Map.KillXP-Map.BossXP;
    Run.Defeated=Shared->Defeated;
    Run.Transit=2.f+float(3-Crew.Stage)*2.f;
    if(Shared->bShip)
    {
        for(const auto& Post:FrontierRangeRules::Posts)
            Run.Budget+=FrontierEncounters::Species[Post.Id].XP;
        for(const auto& Guard:Shared->Patrol.Guards)
            if(Guard.Alive()) Run.Enemies.Add({Guard.Post.Id,Guard.Post.Sector,
                Guard.HP.Life+Guard.HP.Armor,FMath::Max(0.f,Guard.Cooldown),Guard.MaxHP+Guard.MaxArmor});
    }
    else
    {
        Run.Budget=Shared->Field.Weight;
        for(int32 Job=Shared->JobIndex;Campaign.Jobs.IsValidIndex(Job);++Job)
            Run.Transit+=Campaign.Jobs[Job].Hold;
        for(const auto& Agent:Shared->Field.Agents)
        {
            const float Pool=Agent.Boss?Shared->Duel.HP+Shared->Duel.Armor:Agent.HP;
            const float Limit=Agent.Boss?Shared->Duel.MaxHP+Shared->Duel.MaxArmor:
                FrontierEncounters::Levels[Agent.Id][Shared->MapId-1].Integrity*FrontierCoopStages::Scale(CoopSize(),Agent.Captain);
            if(Pool>0) Run.Enemies.Add({Agent.RecordId(),Agent.Sector,Pool,FMath::Max(0.f,Agent.Delay),Limit});
        }
    }
    Run.Enemies.StableSort([](const auto& A,const auto& B)
    {
        if(A.Sector!=B.Sector) return A.Sector>B.Sector;
        return FrontierEncounters::Unit(A.Id).Rank>FrontierEncounters::Unit(B.Id).Rank;
    });
    if(!Run.Valid()) return false;
#if WITH_DEV_AUTOMATION_TESTS
    if(bCheckRun && (TestRoute || Career->IsTransientCareer()))
    {
        // Never submit an automated route to a player's reward ledger.
        while(Run.State==FFrontierBotRun::EState::Running) Run.Advance();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOT_PROBE map=%d won=%d ticks=%d"),
            Shared->MapId,int32(Run.State==FFrontierBotRun::EState::Victory),Run.Time);
    }
    else
#endif
    {
        auto* Background=GetGameInstance()->GetSubsystem<UFrontierBotRuns>();
        if(!Background || !Background->Detach(*Career,MoveTemp(Run))) return false;
    }
    return Rules.DetachBots(Crew.Room,1);
}

void AFrontierPilot::CrewExit(bool bForfeit)
{
    if(Deck.bTravel) return;
    auto& Rules=NetworkDesk->Directory;
    if(bForfeit && Rules.RoomOf(1)==Shared->Crew.Room) Rules.Leave(1);
    if(HasMissionView() && Rules.Ban(1)>0)
    {
        Preferences->CoopBlockedUntil=FDateTime::UtcNow().ToUnixTimestamp()+Rules.Ban(1);
        SaveChoices();
    }
    CrewWithdraw();
    Deck.bTravel=true;
    if(HasMissionView()) UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/RedArsenal"),true);
}

void AFrontierPilot::CrewStatus(float Seconds)
{
    // An overlay masks only the input. Time, enemy tells, reloads, projectiles
    // and companions keep advancing, including while a seat is disconnected.
    const bool Local=HasMissionView();
    if(Local)
    {
        Pads.Clear();
        Deck.bSuppressFire=true;
    }
    AutoTarget=INDEX_NONE;
    if(PilotGear->Life>0)
    {
        // The menu and terminals suppress intent, not the mission clock.
        FFrontierIntent Idle;
        Idle.AllowPitch=true;
        FFrontierMotion::FStep Step;
        SimulateMission(Seconds,Idle,Step,true);
        if(Local)
        {
            if(Shared->bShip) Shared->Patrol.Present(*this,Seconds);
            else Shared->Field.Present(*this);
            if(!Shared->Shuttle) UpdatePose(Seconds,Step);
            Shared->WorldFx.Present(*this);
        }
    }
    else
    {
        // The living pilots and the assist window continue while the owner is down.
        Shared->Debrief.ActiveSeconds+=Seconds;
        Shared->WorldFx.Tick(*this,Seconds);
        Flash-=Seconds; Hurt-=Seconds; CueDelay-=Seconds;
        if(Local && !Shared->Crew.Spectating) Shared->WorldFx.Fall(*this,Seconds);
        if(Shared->bShip) Shared->Patrol.Tick(*this,Seconds);
        else Shared->Field.Tick(*this,Seconds);
        RecoverEnemies(Seconds);
        if(Local)
        {
            if(Shared->bShip) Shared->Patrol.Present(*this,Seconds);
            else Shared->Field.Present(*this);
            if(Shared->Crew.Spectating) Shared->WorldFx.Present(*this);
        }
    }
}

bool AFrontierPilot::CrewStep(APlayerController* PC,float Seconds)
{
    // The local defeat overlay still needs to accept its exit button.
    if(!Shared || !NetworkDesk || Deck.bTravel || (!HasMissionAuthority() && !Shared->Crew.Lost) ||
       !(Seconds>0.f && FMath::IsFinite(Seconds)) || CoopSize()<1 || CoopSize()>FFrontierSquad::Capacity) return true;
    const bool Local=PC && HasMissionView();
    Shared->Crew.Age+=Seconds;
    Shared->Crew.Message=FMath::Max(0.f,Shared->Crew.Message-Seconds);
    auto& Rules=NetworkDesk->Directory;
    if(Rules.RoomOf(1)!=Shared->Crew.Room)
    {
        if(CanEndObservation())
        {
            if(Shared->Crew.WatchSaveFailed && Shared->Crew.Message>0.f) return true;
            if(EndLocalObservation()) CrewExit(false);
            else
            {
                Shared->Crew.WatchSaveFailed=true;
                Shared->Crew.Status=true;
                // Retry a failed hand-off no more than once per second.
                Shared->Crew.Message=1.f;
            }
        }
        else CrewExit(true);
        return true;
    }
    auto& Active=Shared->Crew.Seat[0];
    if(!IsMissionRoleValid()) { CrewExit(false); return true; }
    if(!Shared->Crew.Lost) CrewCombat(Seconds);
    if(Shared->Crew.Drill && PilotGear->Life<=0)
    {
        if(Rules.CanAct(Active.Id) && !Rules.Grace(1)) return false;
        CrewStatus(Seconds);
        return true;
    }
    Active.At=Feet();
    Active.HP=FMath::Max(0.f,PilotGear->Life);
    if(!Shared->Crew.Lost && PilotGear->Life<=0)
    {
        if(!Shared->Crew.Spectating && Shared->Crew.Down<=0)
        {
            if(Rules.Die(1))
                if(auto* Member=Shared->Member(1)) Member->LivesRemaining=Rules.Member(1).Lives;
            Shared->Crew.Down=2.f;
            if(Local) Pads.Clear();
            ClearPower();
            PilotGear->PilotMotion.Stop();
            GetCharacterMovement()->DisableMovement();
        }
        Shared->Crew.Down=FMath::Max(0.f,Shared->Crew.Down-Seconds);
        if(Rules.Room(Shared->Crew.Room).bFinished)
        {
            auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
            if(!Mode || !Mode->Resolve(*this,false)) return true;
            Shared->Crew.Down=0;
            Shared->Crew.Status=false;
            Shared->Crew.Confirm=false;
#if WITH_DEV_AUTOMATION_TESTS
            if(bCheckRun && TestRoute && !Shared->Crew.Drill)
            {
                bool Empty=true;
                for(const auto& M:Rules.Room(Shared->Crew.Room).Members) Empty &= M.Lives==0;
                if(!Empty || CanClaimCoop() || bChest || Rules.Ban(1))
                {
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_LIMIT invalid defeat"));
                }
                else
                {
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LIMIT defeat map=%d size=%d stage=%d lives=0 rewards=0"),Shared->MapId,Shared->Crew.Count,Shared->Crew.Stage);
                }
                FPlatformMisc::RequestExit(false);
            }
#endif
        }
        else if(!Shared->Crew.Spectating && Shared->Crew.Down<=0)
        {
            if(Rules.Member(1).Lives>0)
            {
                Retry();
                Active.HP=PilotGear->Life;
            }
            else
            {
                Shared->Crew.Spectating=true;
                PilotGear->Commands.Begin();
                PilotGear->AdmittedMember.Reset();
                PilotGear->AdmittedRole=INDEX_NONE;
                SetActorEnableCollision(false);
            }
        }
#if WITH_DEV_AUTOMATION_TESTS
        if(bCheckRun && TestRoute && PilotGear->Life>0)
        {
            TestRoute->Restart();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s"),Shared->MapId,Shared->Deaths,int32(Shared->bCheckpoint),*Feet().ToCompactString());
        }
#endif
        if(Local) Deck.bSuppressFire=true;
        if(!Shared->Crew.Lost && !Shared->Crew.Status && !Shared->Crew.Spectating && !Rules.Grace(1))
        {
            if(PilotGear->Life<=0) CrewStatus(Seconds);
            return true;
        }
    }
    // A spectator can only operate local UI. The watched slot has no bearing
    // on account ownership, contribution attribution or input admission.
    if(!Local && !Rules.Grace(1)) Shared->Crew.Status=Shared->Crew.Confirm=false;
    const bool Observing=Shared->Crew.Spectating && !Shared->Crew.Lost;
    if(Rules.Grace(1) && !Shared->Crew.Lost) Shared->Crew.Status=true;
    if(Shared->Crew.Lost)
    {
        if(Local) ReadResult(PC,Seconds);
        return true;
    }
    const auto Action=Local && (Observing || Shared->Crew.Status)?
        ReadCrewOverlay(*PC,Shared->Crew.Confirm,Observing && !Shared->Crew.Status):
        ECrewOverlayInput::Idle;
    if(Observing)
    {
        auto& Crew=Shared->Crew;
        if(Action==ECrewOverlayInput::Prev) Crew.WatchStep=-1;
        if(Action==ECrewOverlayInput::Next) Crew.WatchStep=1;
        const int32 Current=Crew.Watching>0 && Crew.Watching<Crew.Count ? Crew.Seat[Crew.Watching].Id:INDEX_NONE;
        FrontierWatch::FCandidate List[FFrontierSquad::Capacity-1]{};
        int32 Available=0;
        for(int32 I=1;I<Crew.Count;++I)
        {
            const int32 Id=Crew.Seat[I].Id;
            List[I-1]={Id,0,CoopAllyAlive(I),Rules.RoomOf(Id)==Crew.Room && Rules.CanAct(Id)};
            if(List[I-1].Alive && List[I-1].Connected) ++Available;
        }
        const int32 Selected=FrontierWatch::Select(MakeArrayView(List,Crew.Count-1),1,0,Current,
            Crew.Status?0:Crew.WatchStep);
        Crew.CanCycle=Available>1;
        Crew.WatchStep=0;
        Crew.Watching=INDEX_NONE;
        for(int32 I=1;I<Crew.Count;++I)
            if(Selected!=INDEX_NONE && Crew.Seat[I].Id==Selected) Crew.Watching=I;
        if(Local) ObserverView(Seconds);
#if WITH_DEV_AUTOMATION_TESTS
        if(bCheckRun && TestRoute && CanEndObservation())
        {
            // A route has no human to close the local spectator screen.
            if(!EndLocalObservation() || Rules.Ban(1) || CanClaimCoop() || bChest || CanAcceptInput())
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_LIMIT invalid observer exit"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_LIMIT observer map=%d size=%d stage=%d ownerLives=0 rewards=0"),Shared->MapId,Shared->Crew.Count,Shared->Crew.Stage);
            }
            FPlatformMisc::RequestExit(false);
            return true;
        }
#endif
    }
    if(!Shared->Crew.Status && !Shared->Crew.Lost && !Rules.Grace(1) && !Observing)
    {
        if(Rules.CanAct(1)) return false;
        CrewStatus(Seconds);
        return true;
    }
    if(Action==ECrewOverlayInput::Status) Shared->Crew.Status=true;
    if(Action==ECrewOverlayInput::Leave)
    {
        if(Rules.Grace(1) && !Rules.Member(1).Lives) Rules.Reconnect(1);
        if(Shared->Crew.Confirm)
        {
            if(Rules.Member(1).Lives>0) CrewExit(true);
            else if(CanEndObservation())
            {
                if(EndLocalObservation()) CrewExit(false);
                else Shared->Crew.WatchSaveFailed=true;
            }
            else Shared->Crew.Confirm=false;
            return true;
        }
        Shared->Crew.Confirm=true;
    }
    else if(Action==ECrewOverlayInput::ToggleLink)
    {
        if(Rules.Grace(1)) Rules.Reconnect(1);
        else Rules.Disconnect(1);
    }
    else if(Action==ECrewOverlayInput::Dismiss)
    {
        Shared->Crew.WatchSaveFailed=false;
        if(Shared->Crew.Confirm) Shared->Crew.Confirm=false;
        else if(!Rules.Grace(1)) Shared->Crew.Status=false;
    }
    CrewStatus(Seconds);
    return true;
}
