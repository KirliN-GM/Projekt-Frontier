#include "FrontierGame.h"
#include "FrontierMenuSave.h"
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
    if(!CoopSize() || !NetworkDesk->Directory.Checkpoint(Crew.Room,Stage)) return;
    Crew.Stage=Stage;
    Crew.Checkpoint=Location;
    Crew.Message=3.f;
    if(HasMissionView()) PlayCue(TEXT("Gate"));
}

void AFrontierPilot::CrewWithdraw()
{
    for(auto& Seat:Crew.Seat)
    {
        if(auto* Actor=Seat.Avatar.Get())
        {
            Actor->SetActorHiddenInGame(true);
            if(!Actor->GetWorld()->bIsTearingDown) Actor->Destroy();
        }
        Seat.Avatar.Reset();
    }
}

void AFrontierPilot::FinishCoop()
{
    NetworkDesk->Directory.Finish(Crew.Room,true);
    CrewWithdraw();
}

bool AFrontierPilot::CanClaimCoop() const
{
    return CoopSize() && NetworkDesk->Directory.Eligible(Crew.Room,1);
}

int32 AFrontierPilot::CoopOwnerDeaths() const
{
    return CoopSize()?FFrontierSquad::LivesPerPlayer-NetworkDesk->Directory.Member(1).Lives:0;
}

TArray<int32> AFrontierPilot::CoopGuestRoles() const
{
    TArray<int32> Guests;
    if(CoopSize())
        for(const auto& M:NetworkDesk->Directory.Room(Crew.Room).Members)
            if(M.Id!=1 && NetworkDesk->Directory.Eligible(Crew.Room,M.Id)) Guests.Add(M.Role);
    return Guests;
}

FString AFrontierPilot::CoopRunId() const { return NetworkDesk->Run; }

bool AFrontierPilot::CoopAllyAlive(int32 Slot) const
{
    if(Slot<=0 || Slot>=Crew.Count || Crew.Seat[Slot].HP<=0) return false;
    const auto& Rules=NetworkDesk->Directory;
    const int32 Id=Crew.Seat[Slot].Id;
    return Rules.RoomOf(Id)==Crew.Room && (Rules.CanAct(Id) || (Rules.Grace(Id)>0 && Rules.Member(Id).Lives>0));
}

FVector AFrontierPilot::CoopAllyFeet(int32 Slot) const
{
    return Slot>0 && Slot<Crew.Count ? Crew.Seat[Slot].At:Feet();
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
    double Nearest=Life>0 && Clear(Feet())?FVector::DistSquared(Attacker,Feet()):TNumericLimits<double>::Max();
    for(int32 I=1;I<Crew.Count;++I)
    {
        if(!CoopAllyAlive(I)) continue;
        const double D=FVector::DistSquared(Attacker,Crew.Seat[I].At);
        if(D<Nearest && Clear(Crew.Seat[I].At)) {Nearest=D;Victim=I;}
    }
    return Victim;
}

void AFrontierPilot::CoopAllyDamage(int32 Slot,float RawDamage)
{
    if(!CoopAllyAlive(Slot) || RawDamage<=0) return;
    auto& Seat=Crew.Seat[Slot];
    const auto& Kit=Campaign.Classes[Seat.Role];
    Seat.HP=FMath::Max(0.f,Seat.HP-RawDamage*(1.f-FMath::Clamp(Kit.Armor*.01f,0.f,1.f)));
    if(Seat.HP>0) return;
    auto& Rules=NetworkDesk->Directory;
    if(!Crew.Drill) Rules.Die(Seat.Id);
    Seat.Respawn=Rules.Member(Seat.Id).Lives>0?2.f:0.f;
    if(Seat.Avatar.IsValid()) Seat.Avatar->SetActorHiddenInGame(true);
    Seat.Flash=0;
}

void AFrontierPilot::CrewCombat(float Seconds)
{
    const FVector Centre(0,0,94);
    const FCollisionQueryParams Probe(SCENE_QUERY_STAT(FrontierEscort),false,this);
    for(int32 I=1;I<Crew.Count && !bCleared;++I)
    {
        auto& Seat=Crew.Seat[I];
        const auto& Kit=Campaign.Classes[Seat.Role];
        Seat.Flash=FMath::Max(0.f,Seat.Flash-Seconds);
        if(Seat.HP<=0)
        {
            if(Seat.Respawn<=0) continue;
            Seat.Respawn-=Seconds;
            if(Seat.Respawn>0) continue;
            Seat.HP=Kit.HP;
            Seat.Ammo=Kit.Capacity;
            Seat.Wait=.35f;
            Seat.At=Crew.Stage>0?Crew.Checkpoint:Campaign.Spawn;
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
        bool Fired=false;
        Seat.Wait-=Seconds;
        if(Seat.Wait<=0)
        {
            if(Seat.Ammo<=0) Seat.Ammo=Kit.Capacity;
            const FVector Start=Seat.At+FVector(0,0,122);
            const float Power=Kit.Hit;
            const double Reach=100.*Kit.Range;
            Fired=bShip?Patrol.SupportFire(*this,Start,Power,Reach,Seat.End):
                Field.SupportFire(*this,Start,Power,Reach,Seat.End);
            if(Fired)
            {
                Seat.Flash=.072f;
                Seat.Wait=--Seat.Ammo>0 ? 1.f/FMath::Max(Kit.Rate,.1f) : Kit.Reload;
            }
            else Seat.Wait=.14f;
        }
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
        const auto& Kit=Campaign.Classes[Seat.Role];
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
    if(bForfeit && Rules.RoomOf(1)==Crew.Room) Rules.Leave(1);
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
    if(Life>0)
    {
        // The menu and terminals suppress intent, not the mission clock.
        FFrontierIntent Idle;
        Idle.AllowPitch=true;
        FFrontierMotion::FStep Step;
        SimulateMission(Seconds,Idle,Step,true);
        if(Local)
        {
            if(bShip) Patrol.Present(*this,Seconds);
            else Field.Present(*this);
            if(!Shuttle) UpdatePose(Seconds,Step);
            WorldFx.Present(*this);
        }
    }
    else
    {
        Flash-=Seconds; Hurt-=Seconds; CueDelay-=Seconds;
        if(Local) WorldFx.Fall(*this,Seconds);
        if(bShip) Patrol.Tick(*this,Seconds);
        else Field.Tick(*this,Seconds);
        if(Local)
        {
            if(bShip) Patrol.Present(*this,Seconds);
            else Field.Present(*this);
        }
    }
}

bool AFrontierPilot::CrewStep(APlayerController* PC,float Seconds)
{
    if(Deck.bTravel) return true;
    const bool Local=PC && HasMissionView();
    Crew.Age+=Seconds;
    Crew.Message=FMath::Max(0.f,Crew.Message-Seconds);
    auto& Rules=NetworkDesk->Directory;
    if(Rules.RoomOf(1)!=Crew.Room) { CrewExit(true); return true; }
    if(!Crew.Lost) CrewCombat(Seconds);
    if(Crew.Drill && Life<=0) return false;
    auto& Active=Crew.Seat[0];
    Active.At=Feet();
    Active.HP=FMath::Max(0.f,Life);
    if(!Crew.Lost && Life<=0)
    {
        if(Crew.Down<=0)
        {
            Rules.Die(Active.Id);
            Crew.Down=2.f;
            if(Local) Pads.Clear();
            ClearPower();
            PilotMotion.Stop();
            GetCharacterMovement()->DisableMovement();
        }
        Crew.Down-=Seconds;
        if(Rules.Room(Crew.Room).bFinished)
        {
            Crew.Lost=true;
            Crew.Down=0;
            Crew.Status=false;
            Crew.Confirm=false;
#if WITH_DEV_AUTOMATION_TESTS
            if(bCheckRun && TestRoute && !Crew.Drill)
            {
                bool Empty=true;
                for(const auto& M:Rules.Room(Crew.Room).Members) Empty &= M.Lives==0;
                if(!Empty || CanClaimCoop() || bChest || Rules.Ban(1))
                {
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_LIMIT invalid defeat"));
                }
                else
                {
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LIMIT defeat map=%d size=%d stage=%d lives=0 rewards=0"),MapId,Crew.Count,Crew.Stage);
                }
                FPlatformMisc::RequestExit(false);
            }
#endif
        }
        else if(Crew.Down<=0)
        {
            if(Rules.Member(Active.Id).Lives>0)
            {
                Retry();
                Crew.Down=0.f;
                Active.HP=Life;
            }
            else
            {
                // In the local simulator only, follow a surviving guest with
                // its existing health, ammo and identity. No revival or new life.
                Crew.Down=.1f;
                for(int32 I=1;I<Crew.Count;++I)
                {
                    if(!CoopAllyAlive(I) || !Rules.CanAct(Crew.Seat[I].Id)) continue;
                    auto& Next=Crew.Seat[I];
                    if(auto* Actor=Next.Avatar.Get()) Actor->Destroy();
                    Next.Avatar.Reset();
                    Swap(Next.Id,Active.Id);
                    Commands.Begin(); // Reject any late commands from the previous seat.
                    Swap(Next.Role,Active.Role);
                    const float CurrentHP=Next.HP;
                    Next.HP=Next.Respawn=Next.Flash=0;
                    Retry();
                    Choose(Active.Role);
                    Life=Active.HP=CurrentHP;
                    Ammo=Next.Ammo;
                    if(!Ammo) Reload=FMath::Max(.01f,Next.Wait);
                    else GunDelay=FMath::Max(0.f,Next.Wait);
                    const FVector Position=Next.At+FVector(0,0,100);
                    if(!GetWorld()->OverlapBlockingTestByChannel(Position,FQuat::Identity,ECC_Pawn,
                        GetCapsuleComponent()->GetCollisionShape(),FCollisionQueryParams(SCENE_QUERY_STAT(FrontierTransfer),false,this)))
                        SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics);
                    Active.At=Feet();
                    Crew.Down=0;
                    break;
                }
            }
        }
#if WITH_DEV_AUTOMATION_TESTS
        if(bCheckRun && TestRoute && Life>0)
        {
            TestRoute->Restart();
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE respawn map=%d count=%d arena=%d pos=%s"),MapId,Deaths,int32(bCheckpoint),*Feet().ToCompactString());
        }
#endif
        if(Local) Deck.bSuppressFire=true;
        if(!Crew.Lost && !Crew.Status)
        {
            if(Life<=0) CrewStatus(Seconds);
            return true;
        }
    }
    // A disconnected account stays idle until its grace window closes.
    // A missing screen by itself must never hold a reconnected pilot idle.
    if(!Local && !Rules.Grace(1)) Crew.Status=Crew.Confirm=false;
    if(!Crew.Status && !Crew.Lost && !Rules.Grace(1)) return false;
    Crew.Status=!Crew.Lost;
    const auto Action=Local?ReadCrewOverlay(*PC,Crew.Lost,Crew.Confirm):ECrewOverlayInput::Idle;
    if(Crew.Lost)
    {
        if(Action==ECrewOverlayInput::ExitResult) CrewExit(false);
        return true;
    }
    if(Action==ECrewOverlayInput::Leave)
    {
        if(Crew.Confirm) {CrewExit(true);return true;}
        Crew.Confirm=true;
    }
    else if(Action==ECrewOverlayInput::ToggleLink)
    {
        if(Rules.Grace(1)) Rules.Reconnect(1);
        else Rules.Disconnect(1);
    }
    else if(Action==ECrewOverlayInput::Dismiss)
    {
        if(Crew.Confirm) Crew.Confirm=false;
        else if(!Rules.Grace(1)) Crew.Status=false;
    }
    CrewStatus(Seconds);
    return true;
}
