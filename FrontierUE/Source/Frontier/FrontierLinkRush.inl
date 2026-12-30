// The authority owns heading, travel and victims. Resolve all contacts before
// committing impacts, so two charging Titans can hit each other in one tick.
void FFrontierLink::Rush(AFrontierPilot& P,float Dt)
{
    using namespace FrontierLinked;
    if(!Authority || !FMath::IsFinite(Dt) || Dt<=0.f) return;
    static_assert(Max+4*Targets<=32);
    FVector Ends[Max],Impulse[Max+Targets];
    float Strikes[Max+Targets]={};
    float Shares[Targets][3]={};
    for(auto& V:Impulse) V=FVector::ZeroVector;
    const bool Duel=PvP(),Boss=!Duel && World.FinalBoss!=0;
    const int32 First=Duel?0:Max,Limit=Duel?World.Count:Max+Targets;
    const auto Step=[&](FVector From,FVector& To)
    {
        if(!Arena) return StepOnGround(P,From,To);
        const auto Moved=Arena->Layout.Move(From,To-From);
        if(FVector::DistSquared2D(To,Moved)>1.) return false;
        To=Moved;
        return true;
    };
    const auto Obstructed=[&](FVector A,FVector B,double Width)
    {
        if(World.Fuel.HP<=0) return false;
        const auto Point=World.Fuel.At();
        const auto Near=FMath::ClosestPointOnSegment(Point,A,B);
        return FMath::Abs(Point.Z-Near.Z)<160. && FVector::DistSquared2D(Point,Near)<FMath::Square(55.+Width);
    };
    for(int32 I=0;I<World.Count;++I)
    {
        auto& S=Seats[I];
        auto& R=World.Rows[I];
        Ends[I]=R.At();
        if(S.RushLeft<=0.f) continue;
        if(!Live(R) || R.Role!=4 || R.PowerLeft<=0 || !S.RushAxis.IsNormalized())
        {
            S.RushLeft=0.f;
            continue;
        }
        R.Effects|=RushActive;
        const FVector Axis=S.RushAxis,Side(-Axis.Y,Axis.X,0);
        const auto Strike=[&](FVector A,FVector B,bool WaveHit)
        {
            for(int32 T=First;T<Limit;++T)
            {
                const auto& E=World.Rows[T];
                if(!Live(E) || E.Team==R.Team) continue;
                // PvE reuses the same physical rows for three stages and the boss.
                const int32 Group=Duel?0:Boss?3:FMath::Clamp(World.Stage-1,0,2);
                const uint32 Bit=1u<<(T+Group*Targets);
                if(S.Contacts&Bit) continue;
                const auto Point=E.At();
                const auto Near=WaveHit?B:FMath::ClosestPointOnSegment(Point,A,B);
                const double Reach=Radius(T,Boss,World.Map)+(WaveHit?525.:88.);
                if(FMath::Abs(Point.Z-Near.Z)>135. || FVector::DistSquared(Point,Near)>Reach*Reach ||
                    !ClearPath(P,Near,Point,96.)) continue;
                const int32 Rank=Duel?1:Boss?3:FrontierEncounters::Species[E.Role].Rank;
                const auto Offset=Point-B;
                double Sign=FVector::DotProduct(Offset,Side);
                if(FMath::Abs(Sign)<5.) Sign=(FMath::CountBits(S.Contacts)&1)?1.:-1.;
                const auto Away=WaveHit && Offset.SizeSquared2D()>100.?Offset:Side*FMath::Sign(Sign)+Axis*.36;
                const double Push=(WaveHit?900.:700.)*(Rank==3?.13:Rank==2?.60:1.);
                S.Contacts|=Bit;
                Impulse[T]+=Away.GetSafeNormal2D()*Push;
                const float Force=Boss?FrontierBalance::BossPenetration(World.Map,Loadout(P,I,R.Role).TalentMask):1.f;
                Strikes[T]+=Force;
                if(Expedition && T>=Max) Shares[T-Max][I]+=Force;
            }
        };
        const double Old=FrontierTitanRush::Travel(FrontierTitanRush::Seconds-S.RushLeft);
        S.RushLeft=FrontierAbility::Elapse(S.RushLeft,Dt);
        double Left=FrontierTitanRush::Travel(FrontierTitanRush::Seconds-S.RushLeft)-Old;
        while(Left>.001)
        {
            const double Stride=FMath::Min(40.,Left);
            const FVector From=Ends[I];
            FVector To=From+Axis*Stride;
            if(Obstructed(From,To,29.) || !Step(From,To))
            {
                Strike(From,From,true);
                S.RushLeft=0.f;
                break;
            }
            Strike(From,To,false);
            Ends[I]=To;
            Left-=Stride;
        }
    }
    for(int32 I=0;I<World.Count;++I)
        if(World.Rows[I].Effects&RushActive) World.Rows[I].Place(Ends[I]);
    for(int32 T=First;T<Limit;++T)
    {
        if(Strikes[T]<=0.f) continue;
        auto& E=World.Rows[T];
        const float Damage=FrontierTitanRush::Damage(0)*Strikes[T];
        if(Duel) DamagePilot(P,T,Damage);
        else
        {
            if(Expedition) CreditStrike(T,Shares[T-Max],Strikes[T],Damage);
            Hit(P,T,Damage);
        }
        if(!Live(E)) continue;
        if(!Duel)
        {
            auto& Brain=Brains[T-Max];
            E.PowerLeft=0.f; E.Effects=0; Brain.Remaining=0;
            const float Stun=Boss?.34f:FrontierEncounters::Species[E.Role].Rank==2?.78f:1.05f;
            Brain.Delay=FMath::Max(Brain.Delay,Stun);
        }
        // Instant knockback in the prototype, with every substep swept. Do
        // not let simultaneous impacts stack into a map-length displacement.
        const FVector Shift=Impulse[T].GetClampedToMaxSize(Boss?117.:900.);
        const int32 Steps=FMath::CeilToInt(Shift.Size()/32.);
        for(int32 N=0;N<Steps;++N)
        {
            const FVector From=E.At(),Delta=Shift/Steps;
            FVector To=From+Delta;
            if(Obstructed(From,To,Radius(T,Boss,World.Map)) || !Step(From,To)) break;
            if(!Duel)
            {
                To=From;
                if(!P.PushEnemy(To,Delta,Boss?FrontierBalance::BossRadius(World.Map):60.f+6.f*FrontierEncounters::Species[E.Role].Rank)) break;
                if(Boss && FrontierMilestone::IsMap(World.Map) && !FFrontierField::BossLane(P,World.Map,From,To)) break;
            }
            E.Place(To);
        }
    }
}
