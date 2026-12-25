#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierBalance.h"
#include "FrontierMenuSave.h"

// Run in a fresh RedArsenal verification world before gameplay starts.
// The pilot stays on one spot on the open deck. This measures weapon-only
// time to kill and incoming pressure, not win rate or a complete mission.
void AFrontierPilot::VerifyAutoBalance()
{
    TGuardValue<bool> Practice(bPractice,true);
    TGuardValue<bool> Check(bCheckRun,false);
    TGuardValue<bool> Automatic(Preferences->bAutoAim,true);
    TGuardValue<bool> Silent(Preferences->bMuted,true);
    TGuardValue<int32> Camera(Preferences->ViewMode,0);
    TGuardValue<int32> Priority(Preferences->AimPriority,0);
    TGuardValue<TArray<FFrontierClass>> Classes(Campaign.Classes,BaseClasses);
    TGuardValue<int32> PilotId(RoleIndex,0);
    TGuardValue<int32> Target(AutoTarget,INDEX_NONE);
    TGuardValue<int32> Rounds(Ammo,0);
    TGuardValue<float> Health(Life,0.f);
    TGuardValue<float> Delay(GunDelay,0.f), Loading(Reload,0.f), AudioDelay(CueDelay,0.f);
    TGuardValue<float> Pitch(AimPitch,0.f), Pulse(Flash,0.f), Ability(PowerLeft,0.f);
    TGuardValue<FVector> End(AimEnd,FVector::ZeroVector), Impact(ShotEnd,FVector::ZeroVector);
    TGuardValue<bool> Fired(Gait.Fired,false), Checkpoint(bCheckpoint,false);
    TGuardValue<FFrontierDuel> Fight(Duel,FFrontierDuel{});
    TGuardValue<FFrontierCommander> Rig(Commander,FFrontierCommander{});
    const FVector Origin=GetActorLocation();
    const FRotator Rotation=GetActorRotation();
    auto Residents=MoveTemp(Field.Agents);
    const auto& Arena=Campaign.Maps[MapId-1];
    const FVector Bench=Campaign.Boss+FVector(-1300,0,98);
    SetActorLocationAndRotation(Bench,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);

    // Four unoccluded targets. The closest sentry is side-on, a little farther
    // away is a forward-facing sentry. A wounded elite and a full-health epic
    // make each of the other preferences unique as well.
    auto AddTarget=[&](int32 Species,double X,double Y,float Fraction)
    {
        auto& A=Field.Agents.AddDefaulted_GetRef();
        A.Id=Species;
        A.Feet=Feet()+FVector(X,Y,0);
        A.Visible=true;
        A.HP=FrontierEncounters::Levels[Species][MapId-1].Integrity*Fraction;
    };
    AddTarget(25,0,-500,1.f);
    AddTarget(24,625,360,.35f);
    AddTarget(22,800,-460,1.f);
    AddTarget(23,600,0,1.f);
    constexpr int32 Expected[]={3,0,1,2};
    int32 Completed=0;
    bool OK=Campaign.Classes.Num()==6 && GetActorLocation().Equals(Bench,1.);
    for (int32 Id=0;Id<Campaign.Classes.Num();++Id)
    for (int32 Hz : {30,60})
    {
        RoleIndex=Id;
        const auto& Kit=Campaign.Classes[Id];
        const float Dt=1.f/Hz;
        // The shotgun range is 9 m. Put the pilot 7 m from the boss and
        // bring the farthest target inside its effective range for this trial.
        if (Id==5)
        {
            const FVector Closer=Bench+FVector(600,0,0);
            SetActorLocation(Closer,false,nullptr,ETeleportType::TeleportPhysics);
            const FVector Offsets[]={{0,-500,0},{625,360,0},{800,-460,0},{600,0,0}};
            for (int32 I=0;I<4;++I) Field.Agents[I].Feet=Feet()+.9*Offsets[I];
            Ammo=0;
            Reload=1.f;
            PowerLeft=PowerCooldown=0.f;
            UpdatePower(.001f,true,FVector::ForwardVector,false);
            OK &= Ammo==Kit.Capacity && Reload<=0 && PowerLeft>0 && IncomingMultiplier()==.65f;
            ClearPower();
            PowerCooldown=0.f;
        }
        Life=Kit.HP;
        bCheckpoint=false;
        int32 Matched=0;
        for (int32 Mode=0;Mode<4;++Mode)
        {
            Preferences->AimPriority=Mode;
            SetActorRotation(FRotator::ZeroRotator);
            AutoTarget=INDEX_NONE;
            bool Aligned=false;
            for (int32 Step=0;Step<Hz && !Aligned;++Step) Aligned=AutoAim(Dt,false);
            AimEnd=TraceAim();
            if (Aligned && AutoTarget==Expected[Mode] && AutoShotClear()) ++Matched;
            else
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTO_PRIORITY role=%d hz=%d mode=%d got=%d want=%d"),
                       Id,Hz,Mode,AutoTarget,Expected[Mode]);
            }
        }

        // The healthiest high-ranked enemy must give up its lock to a
        // lower-ranked one if a sentry crosses the line of fire.
        {
            TGuardValue<FVector> Crossing(Field.Agents[3].Feet,Feet()+FVector(400,-230,0));
            AutoAim(Dt,false);
            if (AutoTarget!=1)
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTO_OCCLUSION role=%d hz=%d got=%d want=1"),Id,Hz,AutoTarget);
                OK=false;
            }
        }

        bCheckpoint=true;
        Preferences->AimPriority=FrontierAim::Balanced;
        auto Restart=[&](float HP,float Armor)
        {
            Life=Kit.HP;
            GunDelay=Reload=AimPitch=0;
            Ammo=Kit.Capacity;
            AutoTarget=INDEX_NONE;
            SetActorRotation(FRotator::ZeroRotator);
            Duel.Reset(Arena.HP,Arena.Armor);
            Duel.HP=HP;
            Duel.Armor=Armor;
            Duel.X=Campaign.Boss.Y*.01f;
            Duel.Z=Campaign.Boss.X*.01f;
            Duel.bActive=true;
        };
        Restart(Arena.HP,Arena.Armor);
        int32 Lost=0,Frames=0,Shots=0;
        float Taken=0;
        const FVector Station=Feet();
        while (Duel.HP>0 && Frames<Hz*400)
        {
            ++Frames;
            const int32 Before=Ammo;
            const bool Locked=AutoAim(Dt,false);
            Gait.Fired=false;
            Shoot(Dt,Locked,true);
            // The benchmark skips UpdatePose. Verify its input for real shots
            // and frames during cooldown/reloads without changing the route.
            OK &= Gait.Fired==(Before>Ammo);
            Shots+=FMath::Max(0,Before-Ammo);
            if (Duel.HP<=0) break;
            // Same attack and mitigation rules as UpdateDuel. Skip cosmetic
            // effects, disable movement, and charge no time for a restart.
            Duel.Step(Dt,Station.Y*.01f,Station.X*.01f);
            if (Duel.DamageDue<=0) continue;
            const float Damage=FrontierBalance::BossDamage(MapId,Duel.DamageDue)*
                (1.f-Kit.Armor*.01f)*IncomingMultiplier();
            Taken+=FMath::Min(Life,Damage);
            Life-=Damage;
            if (Life<=0)
            {
                ++Lost;
                Restart(Duel.HP,Duel.Armor);
            }
        }
        const double Seconds=double(Frames)/Hz;
        const double Damage=Arena.HP+Arena.Armor-Duel.HP-Duel.Armor;
        const bool Cleared=Duel.HP<=0 && Shots>0 && Seconds>0;
        if (Cleared) ++Completed;
        OK &= Cleared && Matched==4;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUTO_BALANCE role=%d hz=%d class=%s priorities=%d seconds=%.3f shots=%d damage=%.1f dps=%.2f taken=%.2f deaths=%d cleared=%d"),
               Id,Hz,*Kit.NameEN,Matched,Seconds,Shots,Damage,Seconds>0 ? Damage/Seconds : 0.,Taken,Lost,int32(Cleared));
    }
    Field.Agents=MoveTemp(Residents);
    SetActorLocationAndRotation(Origin,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    if (OK) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUTO_BALANCE PASS trials=%d"),Completed); }
    else { UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTO_BALANCE FAIL completed=%d"),Completed); }
}
#endif
