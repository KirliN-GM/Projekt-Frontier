// Ticked exclusively by the Windows skirmish authority. Player commands carry
// intent only. Reuse the campaign stat tables, attack definitions and clocks.
namespace FrontierLinked
{
    constexpr uint16 Care=1,Drone=2,Paused=4,Concealed=8,RushActive=16;
    constexpr int Fuel=13;
    constexpr int Body=10;
    constexpr int BossPage(int Map) { return FrontierMissions::BossPage(Map); }
    inline FVector2D Health(const FFrontierMap& Map,int Players,int Id,bool Boss,bool Captain,bool Worn)
    {
        const float Scale=FrontierCoopStages::Scale(Players,Captain && !Boss);
        const auto& Stats=FrontierEncounters::Levels[Boss?Map.BossId:Id][Map.Id-1];
        const float Life=(Boss?Map.HP:Stats.Integrity-Stats.Armor)*Scale;
        const float Armor=(Boss?Map.Armor:Stats.Armor)*Scale;
        const float Fraction=Worn?FMath::Min(1.f,(Boss?1850.f:Captain?410.f:210.f)/(Life+Armor)):1.f;
        return FVector2D(Life*Fraction,Armor*Fraction);
    }
    inline double Radius(int Index,bool Boss,int Map)
    {
        return Index<Body?38.:Index==Fuel?55.:Boss?142.*FrontierBalance::BossScale(Map):62.;
    }
    inline bool Live(auto const& R) {return R.Online && R.Lives && R.HP>0;}
    inline bool Hidden(auto const& R) {return R.Role==0 && R.PowerLeft>0 && R.Team!=2;}
    inline bool Eligible(auto const& A,auto const& B)
    {
        return Live(A) && Live(B) && A.Team==B.Team && A.PowerLeft>0 && (&A!=&B);
    }
    inline auto Move(int Map,bool Boss,int Role,int Slot)
    {
        using namespace FrontierEncounters;
        return Boss?Finals[Map-1].Actions[Slot%6]:Unit(Role).Attacks[Slot%2];
    }
    template<class T> void Zones(const T& R,int Map,bool Boss,const FrontierEncounters::FAttack& A,auto Add)
    {
        const auto Axis=FRotator(0,R.Yaw,0).Vector();
        const int Cells=R.Effects?A.Echo:A.Cells;
        FrontierEncounters::Zones(Boss?Map:FrontierEncounters::Shape(R.Role),Cells,[&](double X,double Y)
        {
            Add(R.Anchor()+(Axis*X+FVector(-Axis.Y,Axis.X,0)*Y)*(100.*A.Width));
        });
    }
}
bool FFrontierLink::ClearPath(AFrontierPilot& P,FVector From,FVector To,double Height) const
{
    const FVector Up(0,0,Height);
    if(Arena) return Arena->Layout.Clear(From+Up,To+Up);
    return !P.GetWorld()->LineTraceTestByChannel(From+Up,To+Up,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontierSharedFire),false,&P));
}

void FFrontierLink::Wave(AFrontierPilot& P,bool Boss)
{
    if(!Boss) ++World.Stage;
    World.FinalBoss=Boss;
    if(Trial && Boss) for(int32 I=0;I<World.Count;++I) Seats[I].Fire=false;
    const auto Centre=Expedition?SectorCentre:P.Campaign.Spawn;
    const double Heading=FMath::DegreesToRadians(double(FrontierMissions::LandingYaw(World.Map,false)));
    // A compact encounter at the drop site. Prefer walkable positions visible
    // from every seat. Never move a target through a bulkhead to solve occlusion.
    auto Post=[&](double Base,double Range,int Exclude,bool Fuel)
    {
        double Best=-DBL_MAX;
        FVector Found=Centre;
        for(int32 K=0;K<64;++K)
        {
            const double Angle=Base+2.4*(Fuel?K:K%16);
            // The landing tank used to sit just 6.3 m from the centre.
            // Keep every spawn beyond its blast, even on a narrow deck.
            const double Dist=Fuel?Range-40.*(K/16):Range*(1.-.18*(K/16));
            FVector Candidate=Centre+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Dist;
            if(!StepOnGround(P,Centre,Candidate)) continue;
            if(Boss && FrontierMilestone::IsMap(World.Map) &&
                !FFrontierField::BossLane(P,World.Map,Candidate,Candidate)) continue;
            bool Good=true;
            for(int32 N=0;N<World.Count;++N)
            {
                Good&=ClearPath(P,Seats[N].Origin,Candidate);
                if(Fuel) Good&=FVector::Dist2D(Candidate,Seats[N].Origin)>FrontierWeather::Specs[0].Radius+20.;
            }
            if(Fuel && !Good) continue;
            double Separation=Range;
            for(int32 J=0;J<Exclude;++J)
                Separation=FMath::Min(Separation,FVector::Dist2D(Candidate,World.Rows[Max+J].At()));
            if(!Fuel && World.Fuel.HP>0)
            {
                Separation=FMath::Min(Separation,FVector::Dist2D(Candidate,World.Fuel.At()));
                // Prefer a clear opening line of fire to the canister.
                for(int32 N=0;N<World.Count;++N)
                    if(FVector::Dist2D(Candidate,FMath::ClosestPointOnSegment(Candidate,Seats[N].Origin,World.Fuel.At()))<110.)
                        Separation=0.;
            }
            const double Score=(Good?2000.:0.)+FMath::Min(Separation,200.)+Dist*.4;
            if(Score>Best) { Best=Score; Found=Candidate; }
            if(Good && Separation>=180.) break;
        }
        return Found;
    };
    if(!Expedition && World.Stage==1 && !Boss)
    {
        const auto& TankSpec=FrontierWeather::Specs[0];
        const FVector Site=Post(Heading+.86,TankSpec.Radius+160.,0,true);
        if(!Site.Equals(Centre))
            World.Fuel={float(Site.X),float(Site.Y),float(Site.Z),float(TankSpec.Health),0};
        else if(Trial)
            Fail(TEXT("No safe tank placement at landing"));
    }
    for(int32 J=0;J<Targets;++J)
    {
        auto& R=World.Rows[Max+J];
        R=FRow{}; R.Team=2; R.Lives=0;
        Brains[J]=FBrain{};
        if(Expedition) Ledger.Remaining[J]=0;
        if(Boss && J>0) continue;
        R.Lives=1;
        R.Role=Boss?FrontierLinked::BossPage(World.Map):FrontierCoopStages::SpeciesFor(World.Map,World.Stage,J);
        const auto& Data=P.Campaign.Maps[World.Map-1];
        const float Scale=FrontierCoopStages::Scale(World.Count,!Boss && J==0);
        // Only accelerated isolated QA starts with worn armour/health.
        const auto Maxima=FrontierLinked::Health(Data,World.Count,R.Role,Boss,J==0,ShortFixture());
        R.HP=float(Maxima.X); R.Armor=float(Maxima.Y);
        if(Expedition) Ledger.Remaining[J]=R.HP+R.Armor;
        Brains[J].Delay=.85f+.38f*J;
        R.Place(Post(Heading+(J==0?0.:J==1?-.61:.49),Boss?830.:J==0?760.:610.,J,false));
        R.Yaw=float((Centre-R.At()).Rotation().Yaw);
        if(Probe) UE_LOG(LogTemp,Display,TEXT("FRONTIER_ENCOUNTER stage=%d boss=%d id=%d life=%.1f armor=%.1f scale=%.2f short=%d"),
            World.Stage,int32(Boss),R.Role,R.HP,R.Armor,Scale,int32(ShortFixture()));
    }
}

void FFrontierLink::ProjectFields(AFrontierPilot& P,float Dt)
{
    for(int32 I=0;I<World.Count;++I)
    {
        auto& R=World.Rows[I];
        R.Effects=Seats[I].Menu?FrontierLinked::Paused:0;
        if(!FrontierLinked::Live(R)) continue;
        if(FrontierLinked::Hidden(R)) R.Effects|=FrontierLinked::Concealed;
        const float Limit=Loadout(P,I,R.Role).HP;
        const float Pump=R.Role==2?FMath::Min(R.PowerLeft,Dt):0;
        float Covered=Pump;
        uint8 Medics=0;
        if(Expedition) Ledger.Drones[I]=0;
        for(int32 J=0;J<World.Count;++J)
        {
            const auto& E=World.Rows[J];
            if(!FrontierLinked::Eligible(E,R) || (E.Role!=2 && E.Role!=3)) continue;
            const auto Centre=E.Role==2?E.Anchor():E.At();
            const auto Delta=R.At()-Centre;
            if(!FrontierBalance::InsideField(E.Role,Delta.SizeSquared(),Delta.Z) || !ClearPath(P,Centre,R.At(),85.)) continue;
            if(E.Role==2)
            {
                Covered=FMath::Max(Covered,FMath::Min(Dt,E.PowerLeft));
                R.Effects|=FrontierLinked::Care;
                if(J!=I) Medics|=uint8(1u<<J);
            }
            else
            {
                R.Effects|=FrontierLinked::Drone;
                if(Expedition && J!=I) Ledger.Drones[I]|=uint8(1u<<J);
            }
        }
        const float AfterPump=FrontierBalance::HealSelf(R.HP,Limit,Pump);
        R.HP=FrontierBalance::Heal(AfterPump,Limit,Covered-Pump);
        if(R.HP>AfterPump) ++Heals;
        if(Expedition && Medics && R.HP>AfterPump)
        {
            const double Aid=(R.HP-AfterPump)/(Limit*FMath::CountBits(uint32(Medics)));
            for(int32 J=0;J<World.Count;++J) if(Medics&(1u<<J)) Ledger.Players[J].Support+=Aid;
        }
    }
}

void FFrontierLink::DamagePilot(AFrontierPilot& P,int32 Target,float Power)
{
    auto& R=World.Rows[Target];
    if(!FrontierLinked::Live(R)) return;
    const float Raw=Power*FMath::Clamp(1.f-Loadout(P,Target,R.Role).Armor*.01f,.1f,1.f);
    const bool Active=R.PowerLeft>0;
    const float Taken=Raw*FrontierBalance::Defence(R.Role,Active,(R.Effects&FrontierLinked::Drone)!=0);
    if(FMath::Min(Taken,R.HP)<FMath::Min(R.HP,Raw*FrontierBalance::Defence(R.Role,Active,false))) ++Shields;
    if(Expedition && Ledger.Drones[Target])
    {
        const float Prevented=FMath::Max(0.f,FMath::Min(R.HP,Raw*FrontierBalance::Defence(R.Role,Active,false))-FMath::Min(R.HP,Taken));
        const uint8 Sources=Ledger.Drones[Target];
        const double Aid=Prevented/(Loadout(P,Target,R.Role).HP*FMath::CountBits(uint32(Sources)));
        for(int32 J=0;J<World.Count;++J) if(Sources&(1u<<J)) Ledger.Players[J].Support+=Aid;
    }
    Hit(P,Target,Taken);
}

// Isolated authority fixture. Use a clear plane high above the map for exact
// centimetre boundaries. The live match separately exercises the real terrain.
bool FFrontierLink::VerifyFields(AFrontierPilot& P)
{
    FFrontierLink Test;
    Test.World.Count=6;
    auto* Units=Test.World.Rows;
    const FVector Origin(0,0,50000);
    auto Reset=[&]()
    {
        for(int I=0;I<6;++I)
        {
            Units[I]=FRow{};
            Units[I].HP=30;
            Units[I].Place(Origin);
            Units[I].Lock(Origin);
        }
        Units[0].Role=2;
        Units[1].Role=3;
        Units[2].Place(Origin+FVector(1000,0,0));
        Units[3].Place(Origin+FVector(1001,0,0));
        Units[4].Team=1;
        Units[5].Place(Origin+FVector(0,0,146));
        Units[0].PowerLeft=Units[1].PowerLeft=5;
    };
    using namespace FrontierLinked;
    Reset();
    Test.ProjectFields(P,.125f);
    bool OK=Units[2].Effects==(Care|Drone) && Units[2].HP>30;
    for(int I:{3,4,5}) OK&=Units[I].HP==30 && !Units[I].Effects;
    const float Once=Units[2].HP;
    Reset();
    Units[3].Role=2; Units[3].PowerLeft=3;
    Units[4].HP=0; Units[4].Team=0;
    Units[5].Online=0; Units[5].Place(Origin);
    Test.ProjectFields(P,.125f);
    OK&=Units[2].HP==Once && !Units[4].Effects && !Units[4].HP && !Units[5].Effects && Units[5].HP==30;
    Reset();
    Units[0].Place(Origin+FVector(1500,0,0));
    Units[1].Place(Origin+FVector(2500,0,0));
    Units[3].Place(Origin+FVector(1750,0,0));
    Test.ProjectFields(P,.125f);
    OK&=Units[2].Effects==Care && Units[3].Effects==Drone && Units[3].HP==30;
    Reset();
    Units[0].HP=0; Units[1].PowerLeft=0;
    Test.ProjectFields(P,.125f);
    OK&=!Units[2].Effects && Units[2].HP==30;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_FIELDS %s boundary=1000 outside=1001 enemy=1 inactive=1 floors=1 duplicate=1 anchors=1"),OK?TEXT("PASS"):TEXT("FAIL"));
    // Detonate the shared landing tank with a real server shot above the map.
    // Use large HP pools to distinguish the complete pulse from a fatal hit.
    Test.World.Count=2;
    Test.World.Fuel={0,0,float(Origin.Z),1.f,0};
    for(int I:{0,1,int(Max),Max+1})
    {
        Units[I]=FRow{};
        Units[I].HP=1000.f;
        Units[I].Team=I<Max?0:2;
    }
    Units[0].Place(Origin-FVector(1100,0,0));
    Units[1].Place(Origin+FVector(0,769,0));
    Units[Max].Place(Origin+FVector(0,-769,0));
    Units[Max].Armor=100.f;
    Units[Max+1].Place(Origin+FVector(771,0,0));
    Units[0].Ammo=uint16(P.BaseClasses[0].Capacity);
    Test.Seats[0].Fire=true;
    Test.ShootVolley(P,.01f);
    Test.Seats[0].Fire=false;
    Test.ShootVolley(P,.01f);
    const float Loss=500.f*(1.f-.01f*P.BaseClasses[0].Armor);
    const bool Correct=Test.World.Fuel.Bursts==1 && Units[0].HP==1000.f &&
        FMath::IsNearlyEqual(Units[1].HP,1000.f-Loss,.01f) && Units[Max].HP==600.f &&
        Units[Max].Armor==0.f && Units[Max+1].HP==1000.f;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK_BLAST %s pilot=%.1f target=%.1f outer=%.1f bursts=%u"),
        Correct?TEXT("PASS"):TEXT("FAIL"),Units[1].HP,Units[Max].HP,Units[Max+1].HP,Test.World.Fuel.Bursts);
    return OK && Correct;
}

FVector FFrontierLink::Walk(AFrontierPilot& P,const FPacket& V,int32 Index,FVector From,FVector Motion,float Dt) const
{
    const auto& R=V.Rows[Index];
    if(Motion.IsNearlyZero() || (R.Effects&FrontierLinked::RushActive)) return From;
    const float Pace=Loadout(P,Index,R.Role).Speed*(R.Role==1 && R.PowerLeft>0?135.f:100.f);
    FVector Next=From+Motion*(Pace*Dt);
    if(Arena) return Arena->Layout.Move(From,Next-From);
    if(V.Fuel.HP>0 && FVector::Dist2D(Next,V.Fuel.At())<84.) return From;
    return StepOnGround(P,From,Next)?Next:From;
}

void FFrontierLink::Engage(AFrontierPilot& P,float Dt)
{
    for(int32 I=0;I<World.Count;++I)
    {
        auto& S=Seats[I]; auto& R=World.Rows[I];
        if(S.Departed) continue;
        if(!Expedition && Now-S.Last>=30.)
        {
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
            if(LocalRoster && !LocalRoster->Depart(I,R.Lives)) { Fail(TEXT("C13 timeout not recorded")); return; }
#endif
            R.Online=0; S.Departed=true; continue;
        }
        // A silent pilot stops receiving input but remains vulnerable during the grace period.
        const auto& K=Loadout(P,I,R.Role);
        if(R.HP<=0 && R.Lives && R.Online && Now>=S.Respawn)
        {
            R.HP=K.HP; R.Place(S.Origin);
            if(Expedition)
            {
                ++Respawns;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_C11 RESPAWN seat=%d stage=%d lives=%d"),I,World.Stage,R.Lives);
            }
            R.Ammo=uint16(K.Capacity); R.Reload=0; S.Delay=.15f;
        }
        if(Expedition && S.HopUntil>0)
        {
            const double T=FMath::Clamp(1.-(S.HopUntil-Now)/FFrontierMotion::JumpSeconds,0.,1.);
            World.Route.Hop[I]=uint8(T*255.);
            R.Place(FMath::Lerp(S.Launch,S.LandingSpot,T));
            S.PendingCast=false;
            if(T<1.) continue;
            S.HopUntil=0; World.Route.Hop[I]=0;
        }
        if(!FrontierLinked::Live(R) || Now-S.Last>.30 || S.Menu)
        {
            S.Motion=FVector::ZeroVector; S.Fire=S.PendingCast=false;
            continue;
        }
        if(S.PendingCast && !R.PowerLeft && !R.PowerCooldown && FrontierAbility::Living(R.HP,K.HP))
        {
            R.Lock(R.At()); R.PowerLeft=K.Duration; R.PowerCooldown=K.Cooldown;
            if(R.Role==5) { R.Ammo=uint16(K.Capacity); R.Reload=0; }
            if(R.Role==4)
            {
                S.RushLeft=FrontierTitanRush::Seconds;
                S.RushAxis=FRotator(0,R.Yaw,0).Vector();
                S.Contacts=0;
            }
            Casters|=1u<<I;
        }
        S.PendingCast=false;
        if(S.RushLeft<=0)
        {
            const float Boost=Expedition && S.DodgeUntil>Now+1.45 ? 2.4f : 1.f;
            R.Place(Walk(P,World,I,R.At(),S.Motion,Dt*Boost));
        }
    }
    ProjectFields(P,Dt);
    Rush(P,Dt);
    if(!Probe || CombatProbe)
    {
        // A reproducible incoming pulse probes EFFECTIVE healing and shielding
        // independently of which pilot the first AI attack randomly selects.
        if(Trial && !TrialHit && !PvP() && FMath::CountBits(Casters)==World.Count)
        {
            TrialHit=true;
            for(int32 I=0;I<World.Count;++I) DamagePilot(P,I,28.f);
        }
        // QA synchronizes the opening trigger without fabricating a shot. Real
        // sessions never wait for an idle player to participate.
        if(Trial && !FirstVolley)
        {
            int32 Ready=0;
            for(int32 I=0;I<World.Count;++I) Ready+=int32(Seats[I].Fire);
            FirstVolley=FMath::CountBits(Casters)==World.Count && Ready>=2;
        }
        if(Trial && World.FinalBoss && !BossGate)
        {
            int32 Ready=0;
            for(int32 I=0;I<World.Count;++I)
            {
                const auto& R=World.Rows[I];
                const auto Axis=(World.Rows[Max].At()-R.At()).GetSafeNormal2D();
                const auto& Seat=Seats[I];
                if(Seat.Fire && Seat.Delay<=0 && !R.Reload && Seat.RushLeft<=0 &&
                    FVector::DotProduct(Axis,FRotator(0,R.Yaw,0).Vector())>.99) ++Ready;
            }
            BossGate=Ready>=2;
        }
        if(!Trial || FirstVolley) ShootVolley(P,Dt);
    }
    for(int32 I=0;I<World.Count;++I)
    {
        auto& R=World.Rows[I];
        R.PowerLeft=FrontierAbility::Elapse(R.PowerLeft,Dt);
        R.PowerCooldown=FrontierAbility::Elapse(R.PowerCooldown,Dt);
    }
}

// Everyone fires against the same pre-volley occupancy. Combine pellet hits
// before committing a death or consuming a barrel, independent of join order.
void FFrontierLink::ShootVolley(AFrontierPilot& P,float Dt)
{
    using namespace FrontierLinked;
    static_assert(Max+Targets==Fuel);
    float Damage[Fuel+1]={};
    float Shares[Targets][3]={};
    float Objects[64]={};
    uint32 Salvo=0,FuelSalvo=0;
    const bool Gate=Trial && World.FinalBoss && !BossGate;
    bool Pausing=false;
    for(int32 I=0;I<World.Count;++I) Pausing|=Seats[I].Menu;
    for(int32 I=0;I<World.Count;++I)
    {
        auto& S=Seats[I]; auto& R=World.Rows[I];
        if(!Live(R)) continue;
        const auto& K=Loadout(P,I,R.Role);
        const bool Active=R.PowerLeft>0;
        const float Rate=K.Rate*FrontierBalance::WeaponSpeed(R.Role,Active);
        const auto Shoot=[&]()
        {
            ++R.Fire;
            const FFrontierScatter Scatter(FRotator(0,R.Yaw,0).Vector(),R.Fire,R.Role==5);
            for(int32 N=0;N<(R.Role==5?FrontierBalance::Pellets:1);++N)
            {
                const auto Ray=Scatter.Ray(N);
                int32 Target=-1;
                double Best=K.Range*100.;
                const FVector Eye=R.At()+FVector(0,0,110);
                int32 Object=-1;
                if(Arena)
                {
                    for(int32 J=0;J<4;++J)
                    {
                        if(World.Board.Bursts&(1<<J)) continue;
                        const FVector Drum=Arena->Layout.Barrel(J), Offset=Drum-Eye;
                        const double Axis=FVector::DotProduct(Ray,Offset);
                        if(Axis<0 || Axis>=Best || Offset.SizeSquared2D()-Axis*Axis>39.*39. ||
                           !Arena->Layout.Clear(Eye,Drum)) continue;
                        Object=J; Best=Axis;
                    }
                }
                else Object=P.Shared->WorldFx.LinkBlock(P,Eye,Eye+Ray*Best,Best);
                for(int32 T=PvP()?0:Max;T<(PvP()?World.Count:Fuel+1);++T)
                {
                    if(T==Fuel ? World.Fuel.HP<=0 : (!Live(World.Rows[T]) || World.Rows[T].Team==R.Team ||
                        (PvP() && Hidden(World.Rows[T])))) continue;
                    const FVector Point=T==Fuel?World.Fuel.At():World.Rows[T].At();
                    const auto Delta=Point-R.At();
                    const double D=Delta.Size2D();
                    const auto Along=FVector::DotProduct(Ray,Delta.GetSafeNormal2D());
                    const double Width=Radius(T,World.FinalBoss!=0,World.Map);
                    if(D>=Best || (!Arena && FMath::Abs(Delta.Z)>160.) ||
                       (D>Width && (Along<=0 || D*D*(1.-Along*Along)>FMath::Square(Width+FMath::Min(25.,D*.03)))) ||
                       !ClearPath(P,R.At(),Point)) continue;
                    Best=D; Target=T;
                }
                if(N==0) R.TraceCm=float(Best);
                const float Power=K.Hit*FrontierBalance::WeaponDamage(R.Role,Active)*
                    FrontierBalance::Breach(R.Role,Active,Best)*(R.Role==5?FrontierBalance::Payload(N):1.f);
                if(Target<0)
                {
                    if(Object>=0 && Object<64) Objects[Object]+=Power;
                    continue;
                }
                ++HitCount;
                if(IsDuel() && Target<World.Count) ++DuelHits[I];
                if(Pausing) ++PausedShots;
                if(Target==Fuel) FuelSalvo|=1u<<I;
                else if(World.FinalBoss) { BossShooters|=1u<<I; Salvo|=1u<<I; }
                const float Effective=Power*(World.FinalBoss && Target==Max?
                    FrontierBalance::BossPenetration(World.Map,K.TalentMask):1.f);
                Damage[Target]+=Effective;
                if(Expedition && Target>=Max && Target<Fuel) Shares[Target-Max][I]+=Effective;
            }
            return true;
        };
        int32 Ammo=R.Ammo;
        FrontierWeaponClock::Advance(Dt,K.Capacity,Rate,K.Reload,S.Fire && !S.Menu && !Gate && S.RushLeft<=0,Ammo,S.Delay,R.Reload,[](){return true;},Shoot);
        R.Ammo=uint16(Ammo);
    }
    BestVolley=FMath::Max(BestVolley,int32(FMath::CountBits(Salvo)));
    if(FMath::CountBits(FuelSalvo)>FMath::CountBits(BarrelShooters)) BarrelShooters=FuelSalvo;
    const auto Blast=[&](FVector Centre,const FrontierWeather::FSpec& Spec)
    {
        for(int32 T=0;T<Fuel;++T)
        {
            if((T>=World.Count && (T<Max || PvP())) || !Live(World.Rows[T])) continue;
            const FVector Aim=World.Rows[T].At()+FVector(0,0,100);
            if(Spec.Reaches(FVector::DistSquared(Centre,Aim)) && ClearPath(P,Centre,Aim,0.))
                Damage[T]+=Spec.BlastPower;
        }
    };
    if(Arena)
    {
        for(int32 J=0;J<4;++J)
        {
            if(Objects[J]<=0 || (World.Board.Bursts&(1<<J))) continue;
            Arena->Barrels[J]-=Objects[J];
            if(Arena->Barrels[J]>0) continue;
            World.Board.Bursts|=uint8(1u<<J);
            Blast(Arena->Layout.Barrel(J),FrontierWeather::Specs[J/2]);
        }
    }
    const uint64 Lost=Arena?0:P.Shared->WorldFx.LinkDamage(Objects,Blast);
    World.BrokenLo|=uint32(Lost);
    World.BrokenHi|=uint32(Lost>>32);
    if(World.Fuel.HP>0 && Damage[Fuel]>0)
    {
        auto& TankState=World.Fuel;
        TankState.HP=FMath::Max(0.f,TankState.HP-Damage[Fuel]);
        if(TankState.HP==0)
        {
            ++TankState.Bursts;
            const auto& Spec=FrontierWeather::Specs[0];
            Blast(TankState.At()+FVector(0,0,Spec.Height*.5),Spec);
        }
    }
    for(int32 I=0;I<World.Count;++I) if(Damage[I]>0) DamagePilot(P,I,Damage[I]);
    for(int32 T=Max;T<Fuel;++T) if(Damage[T]>0)
    {
        if(Expedition) CreditStrike(T,Shares[T-Max],Damage[T],Damage[T]);
        Hit(P,T,Damage[T]);
    }
}
