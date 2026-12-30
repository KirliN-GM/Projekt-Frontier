#include "FrontierShipRegent.h"
#include "FrontierCoopStages.h"
#include "FrontierPatrol.h"

#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

namespace FrontierShip
{
    static FPoint XY(FVector Position) { return {Position.X,Position.Y}; }
    static FVector At(FPoint Point,double Height=12.) { return {Point.X,Point.Y,Height}; }
}

void FFrontierPatrol::AdvanceRegent(AFrontierPilot& P,FGuard& G,float Dt)
{
    using namespace FrontierShip;
    using R=FRegent;
    const auto& Data=P.Campaign.Maps[0];
    const int32 Team=FrontierCoopStages::Size(P.CoopSize());
    auto Position=[&](int32 Slot){ return Slot?P.CoopAllyFeet(Slot):P.Feet(); };
    auto StrikePilot=[&](int32 Slot,float Power,const FVector& From)
    {
        if (Slot) { P.CoopAllyDamage(Slot,Power); return; }
        const float Before=P.PilotGear->Life;
        Damage(P,Power);
        if(P.PilotGear->Life<Before)P.Shared->WorldFx.ArmorHit(P,From,Before-P.PilotGear->Life);
    };
    G.Red-=Dt;
    G.Burst-=Dt;
    if (Truce>0 || !Mission.Sealed) return;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipRegentSight),false,&P);
    auto Clear=[&](FVector Start,FVector Feet)
    {
        return !P.GetWorld()->LineTraceTestByChannel(Start,Feet+FVector(0,0,100),ECC_Visibility,Query);
    };
    auto Slide=[&](FVector Step)
    {
        FVector End=G.Location+Step;
        End.X=FMath::Clamp(End.X,-1143.,2743.);
        End.Y=FMath::Clamp(End.Y,16957.,22843.);
        FHitResult Hit;
        const FVector Lift(0,0,159);
        if (P.GetWorld()->SweepSingleByChannel(Hit,G.Location+Lift,End+Lift,FQuat::Identity,
                ECC_Visibility,FCollisionShape::MakeSphere(155.f),Query))
            End=G.Location+(End-G.Location)*FMath::Max(0.f,Hit.Time-.005f);
        const FVector Delta=End-G.Location;
        G.Location=End;
        return Delta;
    };

    // Do the sweep on the entire segment, not just its end. At 10 fps a rivet
    // travels 1.3 m in one frame, wider than the player's collision capsule.
    for (int32 I=Regent.ShotCount-1;I>=0;--I)
    {
        auto& Shot=Regent.Bolts[I];
        double Length=FMath::Min(Shot.Left,R::Get(R::Rivets).Speed*Dt);
        const FVector Begin=At(Shot.At,100);
        FHitResult Hit;
        const bool Wall=P.GetWorld()->SweepSingleByChannel(Hit,Begin,At(Shot.At+Shot.Axis*Length,100),
            FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(13.8f),Query);
        if (Wall) Length*=Hit.Time;
        int32 Victim=INDEX_NONE;
        double Nearest=TNumericLimits<double>::Max();
        for (int32 Slot=0; Slot<Team; ++Slot)
        {
            if (Slot ? !P.CoopAllyAlive(Slot) : P.PilotGear->Life<=0) continue;
            const auto Body=Position(Slot);
            if (!R::HitsBolt(Shot,Length,XY(Body),Body.Z) || !Clear(Begin,Body)) continue;
            const double Along=FVector::DotProduct(Body-Begin,At(Shot.Axis,0));
            if (Along<Nearest) { Victim=Slot; Nearest=Along; }
        }
        const bool Contact=Victim!=INDEX_NONE;
        if (Contact) StrikePilot(Victim,Shot.Power,Position(Victim)+FVector(0,0,100)-At(Shot.Axis,0)*100.);
        Shot.At=Shot.At+Shot.Axis*Length;
        Shot.Left-=Length;
        if (Wall || Contact || Shot.Left<=.1) Shot=Regent.Bolts[--Regent.ShotCount];
    }
    if (P.PilotGear->Life<=0 && Team<2) return;

    const float Previous=Regent.Transition;
    const float FullIntegrity=(Data.Armor+Data.HP)*FrontierCoopStages::Scale(Team);
    Regent.Tick(Dt,(G.HP.Armor+G.HP.Life)/FMath::Max(1.f,FullIntegrity));
    if (Regent.Transition>0)
    {
        if (Previous<=0) P.PlayCue(TEXT("SpinUp"));
        DodgeAge=0;
        return;
    }
    if (Regent.Attack!=R::Rest)
    {
        if (Regent.Delay>0) return;
        if (Regent.Attack==R::Ram)
        {
            if (Regent.Travel==0) P.PlayCue(TEXT("Roll"));
            const auto Axis=At(Regent.Axis,0);
            const double Step=FMath::Min(Regent.Distance-Regent.Travel,R::Get(R::Ram).Speed*Dt);
            const FVector Start=G.Location;
            const double Advanced=FMath::Max(0.,FVector::DotProduct(Axis,Slide(Axis*Step)));
            Regent.Travel+=Advanced;
            bool Hit=false;
            for (int32 Slot=0; Slot<Team; ++Slot)
            {
                if (Slot ? !P.CoopAllyAlive(Slot) : P.PilotGear->Life<=0) continue;
                const auto Body=Position(Slot);
                if (!Regent.HitsRam(XY(Start),Advanced,XY(Body),Body.Z) || !Clear(Start+FVector(0,0,100),Body)) continue;
                Hit=true;
                StrikePilot(Slot,Regent.Damage,Start+FVector(0,0,100));
            }
            if (Hit || Advanced<.32*Step || Regent.Travel>=Regent.Distance-2.5 || Regent.Delay< -1.5f)
                Regent.Finish();
            return;
        }
        G.Burst=.12f;
        P.PlayCue(Regent.Attack==R::Rivets?TEXT("Pulse"):TEXT("OrbCast"));
        for(int32 I=0;I<Regent.ZoneCount;++I)
            P.Shared->WorldFx.Explosion(P,At(Regent.Zones[I],92),float(R::Get(Regent.Attack).Width),true);
        for (int32 Slot=0; Slot<Team; ++Slot)
        {
            if (Slot ? !P.CoopAllyAlive(Slot) : P.PilotGear->Life<=0) continue;
            const auto Body=Position(Slot);
            if (Regent.Hits(XY(Body),Body.Z) && Clear(At(Regent.Source,100),Body))
                StrikePilot(Slot,Regent.Damage,At(Regent.Source,100));
        }
        Regent.Release();
        // A muzzle behind a pillar must never create a projectile on its other side.
        for (int32 I=Regent.ShotCount-1;I>=0;--I)
            if (P.GetWorld()->LineTraceTestByChannel(At(Regent.Source,100),At(Regent.Bolts[I].At,100),ECC_Visibility,Query))
                Regent.Bolts[I]=Regent.Bolts[--Regent.ShotCount];
        return;
    }

    const int32 Priority=Team>1?P.CoopTargetSlot(G.Location):0;
    if ((!Priority && (P.PilotGear->Life<=0 || (P.RoleIndex==0 && P.PilotGear->PowerLeft>0))) || Regent.Recoil>0) return;
    const auto Feet=Position(Priority);
    const auto Hero=XY(Feet);
    const FVector Gap=Feet-G.Location;
    const double Range=Gap.Size2D();
    if (Range>FrontierDisengage::BossCm) return;
    const auto Axis=Gap.GetSafeNormal2D();
    G.Yaw=FMath::FixedTurn(G.Yaw,float(Axis.Rotation().Yaw),220.f*Dt);
    DodgeWait-=Dt;
    if (Range<1600 && DodgeWait<=0 && DodgeAge<=0)
    {
        const FVector Side(-Axis.Y,Axis.X,0);
        const FVector Lift(0,0,159);
        DodgeWait=.42f;
        for (int32 Attempt=0; Attempt<2; ++Attempt)
        {
            DodgeLeft=!DodgeLeft;
            const FVector Step=Side*(DodgeLeft?182.:-182.);
            if (P.GetWorld()->SweepTestByChannel(G.Location+Lift,G.Location+Lift+Step,FQuat::Identity,
                ECC_Visibility,FCollisionShape::MakeSphere(155.f),Query)) continue;
            Sidestep=Step;
            DodgeAge=.478f;
            DodgeWait=7.85f;
            break;
        }
    }
    if (DodgeAge>0)
    {
        const float Old=DodgeAge;
        DodgeAge=FMath::Max(0.f,DodgeAge-Dt);
        Slide(Sidestep*(FMath::SmoothStep(0.f,.478f,Old)-FMath::SmoothStep(0.f,.478f,DodgeAge)));
        return;
    }

    const bool Seen=Clear(G.Location+FVector(0,0,100),Feet);
    const double Travel=FMath::Min(344.*Dt,FMath::Max(0.,Range-(Seen?Regent.Stop():205.)));
    if (Travel>0)
    {
        const double Turn=FMath::Fmod(Time,7.f)<3.5f?1.:-1.;
        for (double Angle:{0.,55.*Turn,-55.*Turn,91.*Turn,-91.*Turn})
            if (Slide(FRotator(0,Angle,0).RotateVector(Axis)*Travel).Size2D()>.32*Travel) break;
    }
    if (FVector::DotProduct(Axis,FRotator(0,G.Yaw,0).Vector())>=.55 &&
        Clear(G.Location+FVector(0,0,100),Feet) && Regent.Begin(XY(G.Location),Hero))
    {
        G.Yaw=At(Regent.Axis,0).Rotation().Yaw;
        if (Regent.Attack==R::Ram)
        {
            // Shorten the actual and advertised lane to the same swept length.
            const FVector Start=G.Location+FVector(0,0,159);
            FHitResult Block;
            if (P.GetWorld()->SweepSingleByChannel(Block,Start,Start+At(Regent.Axis,0)*Regent.Distance,
                FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(155.f),Query))
                Regent.Distance=FMath::Max(5.,Regent.Distance*Block.Time-5.);
        }
        P.PlayCue(Regent.Attack>=R::Crown?TEXT("SpinUp"):TEXT("Uplink"));
    }
}

void FFrontierPatrol::DrawRegent(const FGuard& G) const
{
    using namespace FrontierShip;
    const bool Visible=G.Alive() && Current==4;
    if (!Visible && !Drill->IsVisible()) return;
    Drill->SetVisibility(Visible);
    const FRotator Bearing(0,G.Yaw,0);
    if (Visible)
    {
        const bool Attack=Regent.Attack==FRegent::Drill || Regent.Attack==FRegent::Ram;
        const double Bob=FMath::Sin(24.+Time*3.)*4.5;
        Drill->SetWorldLocationAndRotation(G.Location+Bearing.RotateVector({Attack?143.:124.,0,205.+Bob}),
            FRotator(0,G.Yaw,FMath::Fmod(Time*(Attack?1120.f:92.f),360.f)));
    }
    for (int32 I=0;I<3;++I)
    {
        auto* Lamp=CrownLights[I].Get();
        Lamp->SetVisibility(Visible && I<Regent.Phase);
        if (Lamp->IsVisible())
            Lamp->SetWorldLocationAndRotation(G.Location+Bearing.RotateVector({143.,(I-1)*23.,199.+8.*FMath::Sin(Time*4.+I)}),
                FRotator(0,G.Yaw,45));
    }
    for (int32 I=0;I<5;++I)
    {
        auto* Part=Bolts[I].Get();
        Part->SetVisibility(Visible && I<Regent.ShotCount);
        if (Part->IsVisible())
            Part->SetWorldLocationAndRotation(At(Regent.Bolts[I].At,100),At(Regent.Bolts[I].Axis,0).Rotation());
    }
}
