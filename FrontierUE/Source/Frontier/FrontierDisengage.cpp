#include "FrontierDisengage.h"
#include "FrontierGame.h"
#include "FrontierCoopStages.h"
#include "Engine/World.h"

// This runs on the mission authority after damage has resolved. In particular,
// a dead player's location, observer camera or previous checkpoint is never
// a combat target. Do not iterate over presentation components or draw flags.
void AFrontierPilot::RecoverEnemies(float Seconds)
{
    if (!HasMissionAuthority() || bPractice || Link || !PilotGear) return;
    auto& M=*Shared;
    FVector Bodies[3];
    int32 Living=0;
    if (PilotGear->Life>0) Bodies[Living++]=Feet();
    for (int32 I=1;I<FMath::Min(CoopSize(),3);++I)
        if (CoopAllyAlive(I)) Bodies[Living++]=CoopAllyFeet(I);

    // Check geometry only for injured enemies, after the inexpensive range
    // test. A brief roll, reload, cloak or turn behind cover is not a retreat.
    const auto Contact=[&](const FVector& Enemy,double Radius)
    {
        const FVector Up(0,0,105);
        for (int32 I=0;I<Living;++I)
        {
            if (FVector::DistSquared2D(Bodies[I],Enemy)>Radius*Radius) continue;
            if (!GetWorld()->LineTraceTestByChannel(Enemy+Up,Bodies[I]+Up,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(FrontierDisengageSight),false,this))) return true;
        }
        return false;
    };
    if (M.bShip)
    {
        auto& Ship=M.Patrol;
        for (auto& G:Ship.Guards)
        {
            if (!G.Alive() || (G.HP.Life==G.MaxHP && G.HP.Armor==G.MaxArmor)) continue;
            const bool Boss=G.Post.Sector==4;
            const bool Engaged=Ship.Current==G.Post.Sector && Contact(G.Location,
                Boss?FrontierDisengage::BossCm:FrontierDisengage::ShipCm);
            if (!G.Disengage.Restore(G.HP.Life,G.HP.Armor,G.MaxHP,G.MaxArmor,Seconds,Living>0,Engaged)) continue;
            M.BreakContact(G.ObjectId);
            G.HitAt=-100.f;
            G.Tell=G.Burst=G.Memory=G.Red=G.Stun=0.f;
            G.Cooldown=1.f;
            G.TargetSlot=0;
            if (Boss)
            {
                Ship.Regent=FrontierShip::FRegent{};
                Ship.DodgeAge=0.f;
                Ship.DodgeWait=2.f;
            }
        }
        return;
    }

    auto& Arena=M.Field;
    auto& D=M.Duel;
    if (!Living) Arena.Shots.Reset();
    for (int32 Index=0;Index<Arena.Agents.Num();++Index)
    {
        auto& A=Arena.Agents[Index];
        if (A.Boss)
        {
            if (!M.bCheckpoint || D.HP<=0 || (D.HP==D.MaxHP && D.Armor==D.MaxArmor)) continue;
            if (!A.Disengage.Restore(D.HP,D.Armor,D.MaxHP,D.MaxArmor,Seconds,Living>0,
                Contact(A.Feet,FrontierDisengage::BossCm))) continue;
            A.HP=D.HP+D.Armor;
            D.Phase=1;
        }
        else
        {
            if (A.HP<=0) continue;
            // Field integrity already contains both pools. Preserve the exact
            // survival spawn value, even when the next wave uses a higher tier.
            const float Limit=M.Survival.Active?A.SpawnHP:
                FrontierEncounters::Levels[A.Id][M.MapId-1].Integrity*FrontierCoopStages::Scale(CoopSize(),A.Captain);
            if (A.HP>=Limit) continue;
            float Embedded=0.f;
            const bool Engaged=!M.bCheckpoint && Contact(A.Feet,M.Survival.Active || A.Notice>0?
                FrontierDisengage::AlertCm:Arena.Pressure.AlertCm);
            if (!A.Disengage.Restore(A.HP,Embedded,Limit,0.f,Seconds,Living>0,Engaged)) continue;
        }
        Arena.Shots.RemoveAllSwap([Index](const auto& Bolt){return Bolt.Source==Index;});
        M.BreakContact(A.ObjectId);
        A.Step=A.Repeat=0;
        A.Phase=1;
        A.HitAt=-100.f;
        A.Wind=A.Kick=A.Flash=A.Notice=0.f;
        A.Memory=A.CoverTime=A.Radio=A.CoverCooldown=0.f;
        A.Action=false;
        A.Pattern.Reset();
        A.Delay=.75f+float(A.Id%5)*.24f;
        Arena.Refresh=0;
    }
}
