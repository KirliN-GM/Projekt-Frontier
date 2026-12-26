#include "FrontierGame.h"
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
    enum class ECrewOverlayInput : uint8 { Idle, Dismiss, ToggleLink, Leave, ExitResult };

    ECrewOverlayInput ReadCrewOverlay(APlayerController& PC,bool Lost,bool Confirm)
    {
        int32 W=0,H=0;
        PC.GetViewportSize(W,H);
        const float Scale=FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
        float X=0,Y=0;
        bool Tap=false;
        if(PC.WasInputKeyJustPressed(EKeys::TouchKeys[0])) PC.GetInputTouchState(ETouchIndex::Touch1,X,Y,Tap);
        if(!Tap && PC.WasInputKeyJustPressed(EKeys::LeftMouseButton)) Tap=PC.GetMousePosition(X,Y);
        auto Press=[&](float Offset)
        {
            return Tap && FMath::Abs((X-W*.5f)/Scale-Offset)<=98 && FMath::Abs((Y-H*.5f)/Scale-150)<=27;
        };
        const bool Escape=PC.WasInputKeyJustPressed(EKeys::Escape) || PC.WasInputKeyJustPressed(EKeys::Android_Back);
        if(Lost)
            return Press(0) || Escape || PC.WasInputKeyJustPressed(EKeys::Enter)
                ? ECrewOverlayInput::ExitResult : ECrewOverlayInput::Idle;
        if(Press(210)) return ECrewOverlayInput::Leave;
        if(!Confirm && Press(0)) return ECrewOverlayInput::ToggleLink;
        if(Escape || Press(-210) || PC.WasInputKeyJustPressed(EKeys::P) || PC.WasInputKeyJustPressed(EKeys::O))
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
        if (!Person || Person->ClassIndex!=Seat.Role || !Campaign.Classes.IsValidIndex(Seat.Role)) continue;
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
        if(!Seat.Age) Seat.At=Feet();
        Seat.Age+=Seconds;
        const FVector Old=Seat.At;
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
        const auto& Kit=CrewLoadout(Seat.Role);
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
    }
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
        // Fighting and the assist window continue during a respawn countdown.
        Shared->Debrief.ActiveSeconds+=Seconds;
        Shared->WorldFx.Tick(*this,Seconds);
        Flash-=Seconds; Hurt-=Seconds; CueDelay-=Seconds;
        if(Local) Shared->WorldFx.Fall(*this,Seconds);
        if(Shared->bShip) Shared->Patrol.Tick(*this,Seconds);
        else Shared->Field.Tick(*this,Seconds);
        if(Local)
        {
            if(Shared->bShip) Shared->Patrol.Present(*this,Seconds);
            else Shared->Field.Present(*this);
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
    if(Rules.RoomOf(1)!=Shared->Crew.Room) { CrewExit(true); return true; }
    auto& Active=Shared->Crew.Seat[0];
    // After a local handover the controlled pilot and the original owner can
    // disconnect independently. A timed-out guest cannot spend another life
    // in this room (or a new room) or resume firing from the abandoned body.
    const bool InRoom=Rules.RoomOf(Active.Id)==Shared->Crew.Room;
    if(!InRoom && !Shared->Crew.Lost)
    {
        PilotGear->Life=0.f;
        if(Shared->Crew.Down>0.f) Shared->Crew.Down=Seconds;
    }
    if(!Shared->Crew.Lost) CrewCombat(Seconds);
    if(Shared->Crew.Drill && InRoom && PilotGear->Life<=0)
    {
        if(Rules.CanAct(Active.Id) && !Rules.Grace(1)) return false;
        CrewStatus(Seconds);
        return true;
    }
    Active.At=Feet();
    Active.HP=FMath::Max(0.f,PilotGear->Life);
    if(!Shared->Crew.Lost && PilotGear->Life<=0)
    {
        if(Shared->Crew.Down<=0)
        {
            if(InRoom && Rules.Die(Active.Id))
                if(auto* Member=Shared->Member(Active.Id)) Member->LivesRemaining=Rules.Member(Active.Id).Lives;
            Shared->Crew.Down=InRoom?2.f:0.f;
            if(Local) Pads.Clear();
            ClearPower();
            PilotGear->PilotMotion.Stop();
            GetCharacterMovement()->DisableMovement();
        }
        Shared->Crew.Down-=Seconds;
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
        else if(Shared->Crew.Down<=0)
        {
            if(InRoom && Rules.Member(Active.Id).Lives>0)
            {
                Retry();
                Shared->Crew.Down=0.f;
                Active.HP=PilotGear->Life;
            }
            else
            {
                // In the local simulator only, follow a surviving guest with
                // its existing health, ammo and identity. No revival or new life.
                Shared->Crew.Down=.1f;
                for(int32 I=1;I<Shared->Crew.Count;++I)
                {
                    if(!CoopAllyAlive(I) || !Rules.CanAct(Shared->Crew.Seat[I].Id)) continue;
                    auto& Next=Shared->Crew.Seat[I];
                    if(auto* Actor=Next.Avatar.Get()) Actor->Destroy();
                    Next.Avatar.Reset();
                    // The controller remains the original account. Resolve the controlled
                    // identity via ActiveAccount(), including guest damage and objective work.
                    Swap(Next.Id,Active.Id);
                    PilotGear->Commands.Begin(); // Reject any late commands from the previous seat.
                    Swap(Next.Role,Active.Role);
                    const float CurrentHP=Next.HP;
                    Next.HP=Next.Respawn=Next.Flash=0;
                    SyncEscort(I);
                    Retry();
                    Choose(Active.Role);
                    PilotGear->Life=Active.HP=CurrentHP;
                    PilotGear->Ammo=Next.Ammo;
                    if(!PilotGear->Ammo) PilotGear->Reload=FMath::Max(.01f,Next.Wait);
                    else PilotGear->GunDelay=FMath::Max(0.f,Next.Wait);
                    const FVector Position=Next.At+FVector(0,0,100);
                    if(!GetWorld()->OverlapBlockingTestByChannel(Position,FQuat::Identity,ECC_Pawn,
                        GetCapsuleComponent()->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(FrontierTransfer),false,this)))
                        SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
                    Active.At=Feet();
                    Shared->Crew.Down=0;
                    break;
                }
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
        if(!Shared->Crew.Lost && !Shared->Crew.Status)
        {
            if(PilotGear->Life<=0) CrewStatus(Seconds);
            return true;
        }
    }
    // A disconnected account stays idle until its grace window closes.
    // A missing screen by itself must never hold a reconnected pilot idle.
    if(!Local && !Rules.Grace(1)) Shared->Crew.Status=Shared->Crew.Confirm=false;
    if(!Shared->Crew.Status && !Shared->Crew.Lost && !Rules.Grace(1))
    {
        if(Rules.CanAct(Active.Id)) return false;
        // The guest is idle, not the owner. Keep simulation ticking without
        // opening an owner reconnect overlay that cannot resume this guest.
        CrewStatus(Seconds);
        return true;
    }
    Shared->Crew.Status=!Shared->Crew.Lost;
    const auto Action=Local?ReadCrewOverlay(*PC,Shared->Crew.Lost,Shared->Crew.Confirm):ECrewOverlayInput::Idle;
    if(Shared->Crew.Lost)
    {
        if(Action==ECrewOverlayInput::ExitResult) CrewExit(false);
        return true;
    }
    if(Action==ECrewOverlayInput::Leave)
    {
        if(Shared->Crew.Confirm) {CrewExit(true);return true;}
        Shared->Crew.Confirm=true;
    }
    else if(Action==ECrewOverlayInput::ToggleLink)
    {
        if(Rules.Grace(1)) Rules.Reconnect(1);
        else Rules.Disconnect(1);
    }
    else if(Action==ECrewOverlayInput::Dismiss)
    {
        if(Shared->Crew.Confirm) Shared->Crew.Confirm=false;
        else if(!Rules.Grace(1)) Shared->Crew.Status=false;
    }
    CrewStatus(Seconds);
    return true;
}
