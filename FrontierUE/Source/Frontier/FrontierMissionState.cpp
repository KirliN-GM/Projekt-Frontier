#include "FrontierMissionState.h"
#include "FrontierHit.h"
#include "FrontierScatter.h"
#include "FrontierWeaponClock.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierBalance.h"
#include "FrontierAbility.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AFrontierMemberState* AFrontierMissionState::Member(int32 Account) const
{
    for (const auto& Item:Roster)
        if (IsValid(Item.Get()) && Item->Contribution.Id==Account) return Item.Get();
    return nullptr;
}

bool AFrontierMissionState::BeginFrame(AFrontierPilot& Pilot,uint64 Serial)
{
    if (Director.Get()!=&Pilot || Pilots[0].Get()!=&Pilot || LastFrame==Serial ||
        !HasAuthority() || GetNetMode()==NM_Client || !Pilot.HasAuthority()) return false;
    LastFrame=Serial;
    ++Updates;
    return true;
}

void AFrontierMissionState::BreakContact(const FString& Target)
{
    if (auto* Window=Assists.Find(Target))
    {
        Window->Pending.Reset();
        Window->LastHit.Reset();
    }
}

void AFrontierMissionState::RecordHit(int32 Account,const FString& Target,double Before,double Damage,double After)
{
    auto* Attacker=Member(Account);
    if (!Attacker || bFinal || Damage<=0 || !FMath::IsFinite(Damage)) return;
    if (Target.IsEmpty()) return;
    auto& Window=Assists.FindOrAdd(Target);
    Damage=FMath::Min(Damage,FrontierDisengage::Credit(Before,After,Window.Lowest));
    if (!(Damage>0.)) return;
    Window.Lowest=After;
    Attacker->Contribution.Damage+=Damage;
    if (Roster.Num()<2)
    {
        if (After<=0.) Assists.Remove(Target);
        return;
    }

    // One point for a target's full pool of coordinated damage. No repeated
    // credit for a prior hit, no double points for three shooters or pellets.
    Window.Maximum=FMath::Max(Window.Maximum,Before);
    const double Now=Debrief.ActiveSeconds;
    Window.Pending.RemoveAllSwap([Now](const auto& H){ return Now-H.At>3.; });
    const double Fraction=Damage/FMath::Max(1.,Window.Maximum);
    bool Joint=false;
    for (const auto& Pair:Window.LastHit)
        if (Pair.Key!=Account && Now-Pair.Value<=3.) Joint=true;
    if (Joint)
    {
        Attacker->Contribution.Team+=Fraction;
        for (const auto& H:Window.Pending)
            if (H.Account!=Account)
                if (auto* Partner=Member(H.Account)) Partner->Contribution.Team+=H.Fraction;
        Window.Pending.RemoveAllSwap([Account](const auto& H){ return H.Account!=Account; });
    }
    else Window.Pending.Add(FFrontierAssistWindow::FHit{Account,Now,Fraction});
    Window.LastHit.Add(Account,Now);
    if (After<=0.) Assists.Remove(Target);
}

void AFrontierMissionState::CompleteGoal(int32 Account,int32 Key)
{
    auto* Person=Member(Account);
    if (!Person || bFinal || Key<0 || CompletedGoals.Contains(Key)) return;
    CompletedGoals.Add(Key);
    Person->Contribution.Objectives+=1.;
}

void AFrontierMissionState::LockResult(const FFrontierSquad* Directory)
{
    if (bFinal) return;
    bFinal=true;
    ++Settlements;
    FrontierMVP::FEntry Rows[3];
    int32 Count=0;
    for (const auto& Person:Roster)
    {
        if (!IsValid(Person.Get()) || Count==3) continue;
        auto& Row=Person->Contribution;
        if (Crew.Count && Directory)
        {
            const auto M=Directory->Member(Row.Id);
            Person->LivesRemaining=M.Lives;
            Row.Eligible=!M.bLeft && (!bCleared || !M.bIdle) && M.Id==Row.Id && Directory->RoomOf(Row.Id)==Crew.Room;
        }
        Rows[Count++]=Row;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_CONTRIBUTION id=%d role=%d damage=%.2f goals=%.0f team=%.4f eligible=%d"),
            Row.Id,Person->ClassIndex,Row.Damage,Row.Objectives,Row.Team,int32(Row.Eligible));
    }
    Winner=FrontierMVP::Select(Rows,Count);
    if (auto* Champ=Member(Winner.Id))
    {
        WinnerName=Champ->Callsign;
        WinnerRole=Champ->ClassIndex;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_MVP map=%d id=%d role=%d score=%.3f players=%d win=%d"),
            MapId,Winner.Id,WinnerRole,Winner.Score,Count,int32(bCleared));
    }
    Assists.Reset();
}

bool AFrontierMode::Resolve(AFrontierPilot& Pilot,bool Victory)
{
    auto* State=GetGameState<AFrontierMissionState>();
    if (!State || !HasAuthority() || State->Director.Get()!=&Pilot || State->bFinal ||
        State->bCleared || State->Shuttle || !Pilot.bReady) return false;
    auto& Squad=State->Crew;
    auto* Desk=Pilot.NetworkDesk.Get();
    if (Squad.Count && (!Desk || !Squad.Room || Desk->Directory.RoomOf(1)!=Squad.Room)) return false;
    if (Victory)
    {
        if (!Pilot.IsMissionRoleValid() || Squad.Spectating || Pilot.PilotGear->Life<=0 || (Squad.Count && (Squad.Stage!=3 || Squad.Status ||
            Squad.Lost || Desk->Directory.Grace(1) || !Desk->Directory.CanAct(Pilot.ActiveAccount()) ||
            Desk->Directory.Room(Squad.Room).bFinished))) return false;
        if (State->bShip)
        {
            const auto& Ship=State->Patrol.Mission;
            if (!Ship.Cleared(4) || !Ship.Main || !Ship.Paid || !Ship.Sealed) return false;
        }
        else if (!State->bCheckpoint || State->JobIndex!=Pilot.Campaign.Jobs.Num() ||
            State->Duel.HP>0 || FVector::Dist2D(Pilot.Feet(),Pilot.Campaign.Exit)>250.) return false;
        if (Squad.Count && !Pilot.FinishCoop()) return false;
        State->bCleared=true;
    }
    else
    {
        if (!Squad.Count) return false;
        const auto Room=Desk->Directory.Room(Squad.Room);
        if (!Room.bFinished || Room.bWon) return false;
        Squad.Lost=true;
    }
    State->LockResult(Desk?&Desk->Directory:nullptr);
    return true;
}

// The first pawn coordinates one simulation. Other seats use real pilot
// actors as offline escorts and cannot create terrain, AI, a second timer,
// a new shuttle or a second local career by joining.
bool AFrontierPilot::JoinWorld()
{
    Shared=GetWorld()->GetGameState<AFrontierMissionState>();
    if (Shared && !Shared->Initializations && !IsCrewProxy() && HasAuthority())
    {
        Shared->Director=this;
        Shared->Pilots[0]=this;
        ++Shared->Initializations;
        return true;
    }
    bMissionView=false;
    View->Deactivate();
    SetActorTickEnabled(false);
    SetActorEnableCollision(false);
    GetCharacterMovement()->DisableMovement();
    GetCharacterMovement()->SetComponentTickEnabled(false);
    if (Shared && CrewSlot>0 && CrewSlot<Shared->Crew.Count &&
        !Shared->Pilots[CrewSlot].IsValid() && GetOwner()==Shared->Director.Get())
    {
        Shared->Pilots[CrewSlot]=this;
        RoleIndex=Shared->Crew.Seat[CrewSlot].Role;
        PilotGear->Commands.Begin();
        bReady=true;
    }
    else
    {
        LoadError=TEXT("No available mission seat");
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_WORLD refused unassigned pilot"));
    }
    return false;
}

bool AFrontierPilot::RegisterTeam()
{
    if (!NetworkDesk || Shared->Director.Get()!=this || Shared->Roster.Num()) return false;
    const int32 Count=FMath::Max(1,CoopSize());
    if (Count>3) return false;
    for (int32 I=0;I<Count;++I)
    {
        auto& Seat=Shared->Crew.Seat[I];
        if (!CoopSize()) { Seat.Id=1; Seat.Role=RoleIndex; }
        if (Shared->Member(Seat.Id) || Seat.Id<=0 || (I==0)!=(Seat.Id==1)) return false;
        // A probe intentionally removes the startup LocalPlayer. Its short
        // lived controller must never own the persistent simulation identity.
        auto* Person=I==0 && HasMissionView()?GetPlayerState<AFrontierMemberState>():nullptr;
        if (!Person) Person=GetWorld()->SpawnActor<AFrontierMemberState>();
        if (!Person) return false;
        Person->Contribution.Id=Seat.Id;
        Person->ClassIndex=Seat.Role;
        Person->Callsign=NetworkDesk->Directory.Member(Seat.Id).Name;
        if (Person->Callsign.IsEmpty()) Person->Callsign=FString::Printf(TEXT("Pilot %02d"),Seat.Id);
        Shared->Roster.Add(Person);
        if (!I) continue;
        const FTransform Spawn(GetActorRotation(),GetActorLocation());
        auto* Proxy=GetWorld()->SpawnActorDeferred<AFrontierPilot>(StaticClass(),Spawn,this,nullptr,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Proxy) return false;
        Proxy->CrewSlot=I;
        Proxy->AutoPossessAI=EAutoPossessAI::Disabled;
        Proxy->AutoPossessPlayer=EAutoReceiveInput::Disabled;
        Proxy->BoundAccount=Seat.Id;
        Proxy->SetPlayerState(Person);
        Proxy->SetActorEnableCollision(false);
        Proxy->FinishSpawning(Spawn);
        if (Shared->Pilots[I].Get()!=Proxy || Proxy->Shared!=Shared) return false;
        Proxy->PilotGear->Primary=Campaign.Classes[Seat.Role];
        SyncEscort(I);
    }
    return true;
}

int32 AFrontierPilot::ActiveAccount() const
{
    return BoundAccount;
}

void AFrontierPilot::CreditDamage(float BeforePool,float AfterPool,const FString& Target)
{
    if (!Shared || Shared->bFinal || !HasAuthority() || !FMath::IsFinite(BeforePool) || !FMath::IsFinite(AfterPool)) return;
    const int32 Account=Shared->AttackAccount?Shared->AttackAccount:ActiveAccount();
    const double Net=FrontierMVP::EffectiveDamage(BeforePool,0.,AfterPool,0.);
    Shared->RecordHit(Account,Target,BeforePool,Net,AfterPool);
}

void AFrontierPilot::CreditTeam(float Points)
{
    if (!Shared || Shared->bFinal || !HasAuthority() || !FMath::IsFinite(Points) || Points<=0) return;
    if (auto* Person=Shared->Member(ActiveAccount())) Person->Contribution.Team+=Points;
}

bool AFrontierPilot::SupportInRange(const FCrewSeat& Seat) const
{
    if (!HasMissionAuthority() || !IsMissionRoleValid() || (RoleIndex!=2 && RoleIndex!=3) ||
        !NetworkDesk || PilotGear->PowerLeft<=0 || Shared->Shuttle || Range.Active() ||
        !FrontierAbility::Valid(RoleIndex,Campaign.Classes[RoleIndex],*PilotGear) ||
        CoopSize()<2 || CoopSize()>FFrontierSquad::Capacity) return false;
    // Only the authoritative seat object is eligible. A stale copy (or a
    // position supplied by a caller) cannot redirect a pulse or earn MVP.
    int32 Target=INDEX_NONE;
    for (int32 I=1;I<CoopSize();++I)
        if (&Seat==&Shared->Crew.Seat[I]) { Target=I; break; }
    if (!CoopAllyAlive(Target)) return false;
    const FVector Origin=RoleIndex==2 ? FieldAnchor : Feet();
    if (!FrontierBalance::InsideField(RoleIndex,FVector::DistSquared(Origin,Seat.At),Seat.At.Z-Origin.Z)) return false;
    const FVector Up(0,0,85);
    return !GetWorld()->LineTraceTestByChannel(Origin+Up,Seat.At+Up,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontierTeamAid),false,this));
}

void AFrontierPilot::SyncEscort(int32 Slot)
{
    auto* Proxy=Shared->Pilots[Slot].Get();
    if (!Proxy || Proxy==this) return;
    const auto& Seat=Shared->Crew.Seat[Slot];
    Proxy->PilotGear->Life=Seat.HP;
    Proxy->PilotGear->Ammo=Seat.Ammo;
    Proxy->PilotGear->GunDelay=Seat.Wait;
    Proxy->RoleIndex=Seat.Role;
    Proxy->SetActorLocation(Seat.At+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
}

bool AFrontierPilot::EscortFire(AFrontierPilot& Lead,float Seconds)
{
    if (!IsCrewProxy() || !Shared || !bReady || !HasAuthority() || !Lead.HasMissionAuthority() ||
        Shared!=Lead.Shared || !Lead.NetworkDesk || CrewSlot>=3 || CrewSlot>=Shared->Crew.Count ||
        Shared->Pilots[CrewSlot].Get()!=this || !Lead.CoopAllyAlive(CrewSlot) ||
        GetController() || Shared->Crew.Seat[CrewSlot].Id!=ActiveAccount() ||
        !Lead.NetworkDesk->Directory.CanAct(ActiveAccount())) return false;
    auto& Seat=Shared->Crew.Seat[CrewSlot];
    const auto* Person=Shared->Member(Seat.Id);
    if (!Person || Person->ClassIndex!=Seat.Role || !Lead.Campaign.Classes.IsValidIndex(Seat.Role) ||
        Seat.Role!=RoleIndex || Lead.NetworkDesk->Directory.Member(Seat.Id).Role!=Seat.Role ||
        Seat.At.ContainsNaN() || Seat.Shots<0 || Seat.Shots>MAX_int32-128) return false;
    const auto& Kit=Lead.CrewLoadout(Seat.Role);
    if (!FrontierWeaponClock::Valid(Seat.Role,Kit) || !FrontierWeaponClock::Matches(Kit,PilotGear->Primary)) return false;
    TGuardValue<int32> Source(Shared->AttackAccount,ActiveAccount());
    // The local companion supplies a direction only. Its proxy uses the
    // same timing, capsule origin, muzzle test and pellet resolver as a pilot.
    float Delay=Seat.Ammo>0?Seat.Wait:0.f;
    float Loading=Seat.Ammo>0?0.f:Seat.Wait;
    FVector Axis=FVector::ZeroVector;
    bool NoTarget=false;
    const int32 Count=FrontierWeaponClock::Advance(Seconds,Kit.Capacity,Kit.Rate,Kit.Reload,true,
        Seat.Ammo,Delay,Loading,
        [&](){ NoTarget=!FFrontierHit::Select(Lead,*this,Axis); return Seat.HP>0 && !NoTarget; },
        [&]()
        {
            const bool Scatter=Seat.Role==5;
            const FFrontierScatter Pattern(Axis,++Seat.Shots,Scatter);
            Lead.QueueReport(Seat.Role,Kit,CrewSlot);
            for(int32 I=0;I<(Scatter?FrontierBalance::Pellets:1);++I)
            {
                const FVector End=FFrontierHit::Resolve(Lead,*this,Pattern.Ray(I),
                    Scatter?Kit.Hit*FrontierBalance::Payload(I):Kit.Hit);
                if (!I) Seat.End=End;
                if (Seat.HP<=0 || Shared->bFinal || Shared->bCleared) return false;
            }
            return true;
        });
    Seat.Wait=Seat.Ammo>0?Delay:Loading;
    if (NoTarget) Seat.Wait=.14f;
    return Count>0;
}
