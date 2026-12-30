void FFrontierLink::EnemyTurn(AFrontierPilot& P,float Dt)
{
    using namespace FrontierEncounters;
    for(int32 J=0;J<Targets;++J)
    {
        auto& R=World.Rows[Max+J];
        if(!FrontierLinked::Live(R)) continue;
        auto& Brain=Brains[J];
        const bool Boss=World.FinalBoss!=0;
        const auto& Map=P.Campaign.Maps[World.Map-1];
        const FVector Origin=R.At();
        const double Alert=Boss?FrontierDisengage::BossCm:FrontierDisengage::AlertCm;
        // Only the authority advances combat clocks. Reuse the same scaled
        // pools as Wave() and send their real values through the normal rows.
        const auto Maxima=FrontierLinked::Health(Map,World.Count,R.Role,Boss,J==0,ShortFixture());
        bool Living=false,Engaged=false;
        for(int32 I=0;I<World.Count;++I)
        {
            const auto& T=World.Rows[I];
            if(Seats[I].Departed || !FrontierLinked::Live(T)) continue;
            Living=true;
            if(FVector::DistSquared2D(Origin,T.At())<=Alert*Alert && ClearPath(P,Origin,T.At()))
            { Engaged=true; break; }
        }
        if(Brain.Disengage.Restore(R.HP,R.Armor,float(Maxima.X),float(Maxima.Y),Dt,Living,Engaged))
        {
            Brain=FBrain{};
            Brain.Delay=.85f+.38f*J;
            R.PowerLeft=R.PowerCooldown=0.f;
            R.Ammo=R.Effects=0;
            R.Lock(Origin);
            if(Probe) UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK RECOVER map=%d stage=%d boss=%d row=%d hp=%.1f armor=%.1f"),
                World.Map,World.Stage,int32(Boss),J,R.HP,R.Armor);
        }
        if(!Living)
        {
            R.PowerLeft=R.PowerCooldown=0.f;
            R.Effects=0;
            continue;
        }
        // Keep the hull out of the landing party, even if a dash runs through
        // the locked attack point. Damage still uses the telegraphed lane.
        auto Advance=[&](FVector Goal)
        {
            const double Gap=Boss?108.+FrontierBalance::BossRadius(World.Map):103.;
            const int32 Count=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(Goal,Origin)/32.));
            const FVector Stride=(Goal-Origin)/Count;
            FVector From=Origin;
            for(int32 Step=0;Step<Count;++Step)
            {
                FVector To=From+Stride;
                bool Crowded=World.Fuel.HP>0 && FVector::Dist2D(To,World.Fuel.At())<Gap;
                for(int32 I=0;I<World.Count;++I)
                {
                    const auto& Ally=World.Rows[I];
                    if(!FrontierLinked::Live(Ally)) continue;
                    if(FVector::Dist2D(To,Ally.At())<FMath::Min(Gap,FVector::Dist2D(From,Ally.At())))
                        Crowded=true;
                }
                if(Crowded || !StepOnGround(P,From,To) ||
                    (Boss && FrontierMilestone::IsMap(World.Map) && !FFrontierField::BossLane(P,World.Map,From,To))) break;
                From=To;
            }
            R.Place(From);
            return !From.Equals(Origin,.01);
        };
        if(R.PowerLeft>0)
        {
            R.PowerLeft=FrontierAbility::Elapse(R.PowerLeft,Dt);
            if(R.PowerLeft>0) continue;
            const auto Attack=FrontierLinked::Move(World.Map,Boss,R.Role,R.Ammo);
            const auto Axis=FRotator(0,R.Yaw,0).Vector();
            const auto Lock=R.Anchor();
            const float Power=Boss?FrontierBalance::BossDamage(World.Map,Attack.Power):Attack.Power;
            const double Width=Attack.Width*100.;
            ++R.Fire;
            for(int32 I=0;I<World.Count;++I)
            {
                const auto& T=World.Rows[I];
                if(!FrontierLinked::Live(T)) continue;
                const auto Feet=T.At();
                const auto Delta=Feet-Origin;
                if(FMath::Abs(Delta.Z)>160. || !ClearPath(P,Origin,Feet)) continue;
                bool Connected=false;
                if(Attack.Kind==Blast)
                    FrontierLinked::Zones(R,World.Map,Boss,Attack,[&](FVector Point)
                    {
                        if(FVector::Dist2D(Feet,Point)<=Width+36 && ClearPath(P,Point,Feet)) Connected=true;
                    });
                else if(Attack.Kind==Dash)
                    Connected=FVector::Dist2D(Feet,FMath::ClosestPointOnSegment(Feet,Origin,Lock))<=Width+32.;
                else if(Attack.Kind==Shot)
                {
                    // One damage event per victim in a fan. The aim point is
                    // frozen on wind-up, so a moving pilot can dodge the salvo.
                    for(int32 N=0;N<Attack.Count;++N)
                    {
                        const auto Ray=FRotator(0,R.Yaw+(N-.5*(Attack.Count-1))*Attack.Width,0).Vector();
                        const double Along=FVector::DotProduct(Ray,Delta);
                        if(Along>=0 && Along<=Attack.Reach*100. && (Delta-Along*Ray).Size2D()<=57.) Connected=true;
                    }
                }
                else Connected=Delta.Size2D()<=Attack.Reach*100.+40 &&
                    (Attack.Kind!=Cut || FVector::DotProduct(Delta.GetSafeNormal2D(),Axis)>=FMath::Cos(FMath::DegreesToRadians(Attack.Width)));
                if(Connected) DamagePilot(P,I,Power);
            }
            if(Attack.Kind==Dash) Advance(Lock);
            if(Attack.Kind==Bomb && !Boss) { Hit(P,Max+J,R.HP+R.Armor+1.f); continue; }
            if(Attack.Kind!=Shot && Attack.Kind!=Dash && Attack.Interval>0 && --Brain.Remaining>0)
            {
                R.Effects=Attack.Echo?1:0;
                R.PowerLeft=FMath::Max(.16f,Attack.Interval);
            }
            else Brain.Delay=Boss?1.1f:1.55f;
            continue;
        }
        if((Brain.Delay-=Dt)>0) continue;
        int32 Index=INDEX_NONE;
        double RangeToPilot=DBL_MAX;
        for(int32 I=0;I<World.Count;++I)
        {
            const auto& T=World.Rows[I];
            const double D=FVector::Dist2D(T.At(),Origin);
            if(!FrontierLinked::Live(T) || Seats[I].Departed || FrontierLinked::Hidden(T) || D>Alert ||
                D>=RangeToPilot || !ClearPath(P,Origin,T.At())) continue;
            Index=I; RangeToPilot=D;
        }
        if(Index<0) continue;
        if(Boss)
        {
            const auto Cap=FrontierLinked::Health(Map,World.Count,R.Role,true,true,ShortFixture());
            const int32 Phase=PhaseFor((R.HP+R.Armor)/(Cap.X+Cap.Y));
            if(Phase!=Brain.Phase)
            {
                Brain.Phase=Phase; Brain.Step=0;
                if(Phase>1) { Brain.Delay=1.05f; continue; }
            }
        }
        int32 Slot=Boss?Technique(Brain.Phase,Brain.Step):Brain.Step%2;
        auto A=FrontierLinked::Move(World.Map,Boss,R.Role,Slot);
        const FVector Goal=World.Rows[Index].At(),Axis=(Goal-Origin).GetSafeNormal2D();
        R.Yaw=float(Axis.Rotation().Yaw);
        if(RangeToPilot>A.Reach*100.)
        {
            const auto& Stats=Levels[Boss?Map.BossId:R.Role][World.Map-1];
            if(!(Boss && FrontierMilestone::IsMap(World.Map) && Brain.Delay< -2.f && A.Kind!=Shot && A.Kind!=Blast)
                && Advance(Origin+Axis*(Dt*Stats.Speed*100.))) continue;
            // A blocked advance cannot pin the AI to an unreachable melee action.
            ++Brain.Step; Brain.Delay=.18f;
            continue;
        }
        R.Ammo=uint16(Slot);
        R.Effects=0;
        R.Lock(A.Kind==Dash?Origin+Axis*FMath::Min(A.Reach*100.,RangeToPilot+180.):Goal);
        R.PowerLeft=FMath::Max(.36f,Boss?FrontierBalance::BossWindup(World.Map,A.Delay,A.Reach):A.Delay);
        R.PowerCooldown=R.PowerLeft;
        Brain.Remaining=A.Count;
        ++Brain.Step;
    }
}

void FFrontierLink::CastInput(AFrontierPilot& P,FPacket& D)
{
    // Test clients use the same validated intent packets as the HUD.
    const auto& R=View.Rows[Self];
    if(Trial && (!CastSerial || (FullTrial && R.PowerCooldown<=0 && R.PowerLeft<=0 && Now-LastCast>1.)))
        SkillTap=true;
    // The duel QA waits for a real first shot by both players before opening
    // either menu. The other player must still be able to land hits.
    if(Trial && PvP() && Self==1 && (IsDuel()?R.Fire>0:Now-Start>.22) && Now-Start<1.6) D.Menu=1;
    if(Trial && !PvP() && View.Fuel.Bursts && !SawBurst) SawBurst=Now;
    if(Trial && SawBurst && Self==0 && Now-SawBurst<.8) D.Menu=1;
    if(Trial && PvP() && Now-Start<.33) return;
    if(!PvP() && View.Fuel.HP>0)
    {
        // Two independent short bursts must arrive before the first volley.
        // Leave the third seat off the fuel so that it cannot steal the test.
        CurrentYaw=float((View.Fuel.At()-R.At()).Rotation().Yaw);
        D.Firing=(!Trial || R.Role==2 || R.Role==3)?1:0;
        return;
    }
    double Best=DBL_MAX;
    for(int32 J=PvP()?0:Max;J<(PvP()?View.Joined:Max+Targets);++J)
    {
        const auto& T=View.Rows[J];
        if(!FrontierLinked::Live(T) || R.Team==T.Team || FrontierLinked::Hidden(T) || !ClearPath(P,R.At(),T.At())) continue;
        const FVector Delta=T.At()-R.At();
        if(Delta.SizeSquared()>=Best) continue;
        Best=Delta.SizeSquared();
        CurrentYaw=float(Delta.Rotation().Yaw);
        D.Firing=IsDuel() || R.Team==0;
    }
}

void FFrontierLink::CombatAudit()
{
    const FPacket& V=Authority?World:View;
    // Hash only public final data. No addresses, account keys, sequences or
    // locally predicted state. The final snapshot always sends every row.
    uint32 Digest=FCrc::MemCrc32(&V.Fuel,sizeof(V.Fuel));
    Digest=FCrc::MemCrc32(&V.BrokenLo,sizeof(V.BrokenLo),Digest);
    Digest=FCrc::MemCrc32(&V.BrokenHi,sizeof(V.BrokenHi),Digest);
    Digest=FCrc::MemCrc32(&V.Map,sizeof(V.Map),Digest);
    if(IsDuel()) Digest=FCrc::MemCrc32(&V.Duel,sizeof(V.Duel),Digest);
    Digest=FCrc::MemCrc32(&V.Winner,sizeof(V.Winner),Digest);
    Digest=FCrc::MemCrc32(&V.Stage,sizeof(V.Stage),Digest);
    Digest=FCrc::MemCrc32(&V.BossKills,sizeof(V.BossKills),Digest);
    for(int32 I=0;I<Max+Targets;++I)
    {
        if(I>=V.Joined && (I<Max || PvP())) continue;
        Digest=FCrc::MemCrc32(&V.Rows[I],sizeof(FRow),Digest);
    }
    if(Authority)
    {
        if(IsDuel())
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_DUEL END map=%d hits=%d,%d lives=%d,%d winner=%d"),
                V.Map,DuelHits[0],DuelHits[1],V.Rows[0].Lives,V.Rows[1].Lives,V.Winner);
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C10 PROOF casts=%d paused=%d barrel=%d shared=%d heals=%d shields=%d simultaneous=%d"),
            int32(FMath::CountBits(Casters)),PausedShots,int32(FMath::CountBits(BarrelShooters)),
            int32(FMath::CountBits(BossShooters)),Heals,Shields,BestVolley);
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_C10 PASS map=%d seat=%d blasts=%d boss=%d digest=%08X role=%d"),
        V.Map,Self,int32(V.Fuel.Bursts),int32(V.BossKills),Digest,Self<0?-1:V.Rows[Self].Role);
}
