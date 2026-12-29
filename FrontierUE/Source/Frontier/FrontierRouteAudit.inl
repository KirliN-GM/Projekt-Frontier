        auto& Run=*TestRoute;
        const auto Here=Feet();
        const int32 Sector=SectorIndex();
        // Exact per-frame regression trace for rendered vs bare runs on
        // the same build. Exclude cosmetics, receipt GUIDs and wall time.
        auto AddState=[&](auto Value)
        {
            Run.GameplayTrace=HashCombineFast(Run.GameplayTrace,GetTypeHash(Value));
        };
        auto AddPosition=[&](const FVector& Point)
        {
            AddState(Point.X); AddState(Point.Y); AddState(Point.Z);
        };
        AddPosition(Here); AddState(GetActorRotation().Yaw); AddState(AimPitch);
        AddState(PilotGear->Life); AddState(Shared->Deaths); AddState(PilotGear->Ammo); AddState(Shared->Debrief.Shots);
        AddState(PilotGear->GunDelay); AddState(PilotGear->Reload); AddState(PilotGear->PowerLeft); AddState(PilotGear->PowerCooldown);
        AddState(CoopStage()); AddState(Shared->JobIndex); AddState(Shared->Defeated.Num()); AddState(Shared->WorldFx.Supplies());
        AddState(Shared->Duel.HP); AddState(Shared->Duel.Armor);
        for (const auto& Unit:Shared->Field.Agents) { AddState(Unit.HP); AddPosition(Unit.Feet); }
        for (const auto& Unit:Shared->Patrol.Guards)
        {
            AddState(Unit.HP.Life); AddState(Unit.HP.Armor); AddPosition(Unit.Location);
        }
        for (int32 I=1;I<CoopSize();++I)
        {
            AddState(Shared->Crew.Seat[I].HP); AddState(Shared->Crew.Seat[I].Ammo); AddPosition(Shared->Crew.Seat[I].At);
        }
        if (FrameIndex==1 && CoopSize()>0)
        {
            // Verify live starting pools separately, before the first hit or checkpoint.
            const auto& Arena=Campaign.Maps[Shared->MapId-1];
            const float StartHP=Shared->bShip?Shared->Patrol.Guards.Last().HP.Life:Shared->Duel.HP;
            const float StartArmor=Shared->bShip?Shared->Patrol.Guards.Last().HP.Armor:Shared->Duel.Armor;
            const int32 Percent=CoopSize()==3?170:CoopSize()==2?140:100;
            auto Matches=[Percent](float Actual,float Base)
            {
                return FMath::IsNearlyEqual(Actual,Base*Percent/100.f,FMath::Max(.001f,Base*.000001f));
            };
            bool Valid=Matches(StartHP,Arena.HP) && Matches(StartArmor,Arena.Armor);
            if (!Shared->bShip)
            {
                for (const auto& Unit:Shared->Field.Agents)
                    if (!Unit.Boss && !Matches(Unit.HP,FrontierEncounters::Levels[Unit.Id][Shared->MapId-1].Integrity*(Unit.Captain?1.25f:1.f)))
                        Valid=false;
            }
            if (!Valid)
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_DURABILITY FAIL map=%d size=%d hp=%.2f armor=%.2f"),Shared->MapId,CoopSize(),StartHP,StartArmor);
                FPlatformMisc::RequestExit(false);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_DURABILITY PASS map=%d size=%d percent=%d hp=%.2f armor=%.2f"),Shared->MapId,CoopSize(),Percent,StartHP,StartArmor);
        }
        if (CanRecordCareer() || Here.ContainsNaN() || bPractice || Sector<0 || Sector>=31 ||
            FParse::Param(FCommandLine::Get(),TEXT("FrontierTraverse")))
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE invalid test context map=%d"),Shared->MapId);
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (Run.HavePrevious)
        {
            const double Step=FVector::Dist2D(Here,Run.Previous);
            Run.LongestStep=FMath::Max(Run.LongestStep,Step);
            Run.Distance+=Step;
            // At 30 Hz a rush moves at most 101.63 cm per simulation tick.
            // The preceding normal motor step is separately bounded to 50 cm.
            bool Continuous=Step<=50.;
            if(Run.RushStep && RoleIndex==4 && Run.AidTrial>=0)
            {
                const double Delta=FVector::Dist2D(Here,Run.RushStart);
                const double Before=FVector::Dist2D(Run.RushStart,Run.Previous);
                Continuous=Before<=50. && Delta<=102. &&
                    (Delta<=.01 || (FVector::Dist2D(Run.RushStart+Run.SurveyHeading*Delta,Here)<.5 &&
                    Run.ClearRush(*this,Run.RushStart,Run.SurveyHeading,Delta)));
            }
            if (!Continuous || FMath::Abs(Here.Z-Run.Previous.Z)>80.)
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE discontinuity map=%d from=%s to=%s"),
                    Shared->MapId,*Run.Previous.ToCompactString(),*Here.ToCompactString());
                FPlatformMisc::RequestExit(false);
                return;
            }
        }
        Run.HavePrevious=true;
        Run.Previous=Here;
        Run.Sectors|=1u<<Sector;
        if (Sector!=Run.LastSector || FrameIndex%600==0)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE progress map=%d sector=%d frame=%d pos=%s target=%d job=%d life=%.1f deaths=%d boss=%.2f"),
                Shared->MapId,Sector,FrameIndex,*Here.ToCompactString(),Run.Goal,Shared->JobIndex,PilotGear->Life,Shared->Deaths,
                Shared->bShip?Shared->Patrol.Guards.Last().HP.Life+Shared->Patrol.Guards.Last().HP.Armor:Shared->Duel.HP+Shared->Duel.Armor);
            Run.LastSector=Sector;
        }
        if (!Shared->bShip && Shared->JobIndex!=Run.LastJob)
        {
            if (Shared->JobIndex!=Run.LastJob+1 || !Campaign.Jobs.IsValidIndex(Run.LastJob))
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE objective sequence map=%d"),Shared->MapId);
                return;
            }
            const auto Place=Campaign.Jobs[Run.LastJob].Point;
            const bool Device=Run.LastJob==0 && Shared->MapId<=3;
            const bool Upper=Shared->MapId>=16 && Place.Z>400.;
            if ((Device && Shared->Field.Breakable>0) ||
                (!Device && (FVector::Dist2D(Here,Place)>250.01 || FMath::Abs(Here.Z-Place.Z)>115.01)) ||
                (FrontierEncounters::Circuits[Shared->MapId-1][Run.LastJob] && !Shared->Patrol.Solved(Run.LastJob)))
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE invalid objective map=%d id=%d"),Shared->MapId,Run.LastJob);
                return;
            }
            Run.DeckJobs+=int32(Upper);
            ++Run.DetectedJobs;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE job map=%d id=%d pos=%s dist=%.1f deck=%d"),
                Shared->MapId,Shared->JobIndex,*Here.ToCompactString(),FVector::Dist2D(Here,Place),int32(Upper));
            Run.LastJob=Shared->JobIndex;
        }
        if (Shared->bCheckpoint && !Run.Crossed)
        {
            Run.Crossed=true;
            Run.ArenaStart=Shared->Debrief.ActiveSeconds;
            Run.BossPool=Shared->bShip ? Shared->Patrol.Guards.Last().HP.Life+Shared->Patrol.Guards.Last().HP.Armor :
                Shared->Duel.HP+Shared->Duel.Armor;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE arena map=%d frame=%d pos=%s"),Shared->MapId,FrameIndex,*Here.ToCompactString());
        }
        const bool FightingBoss=Shared->bCheckpoint && Run.BossSeconds<0.;
        if(FightingBoss) Run.BossDeaths+=Shared->Deaths-Run.LastDeaths;
        Run.LastDeaths=Shared->Deaths;
        // Count casts committed by the authority rather than buttons pressed.
        if(PilotGear->PowerCooldown>Run.LastCooldown)
        {
            ++Run.Powers;
            if(FightingBoss) ++Run.BossPowers;
            if(RoleIndex==4 && Run.RushStep && FVector::Dist2D(Run.RushStart,Here)>.01)
            {
                ++Run.Rushes;
                if(FightingBoss) ++Run.BossRushes;
            }
        }
        Run.LastCooldown=PilotGear->PowerCooldown;
        if(FightingBoss && (Shared->bShip ? Shared->Patrol.Guards.Last().HP.Life<=0 : Shared->Duel.HP<=0))
            Run.BossSeconds=Shared->Debrief.ActiveSeconds-Run.ArenaStart;
        if (Shared->bCleared && !Run.Done)
        {
            Run.Done=true;
            const int32 Required=Shared->bShip?5:Campaign.Maps[Shared->MapId-1].Sectors.Num();
            const bool Ready=Shared->bShip ? Shared->Patrol.Mission.Paid && Shared->Patrol.Mission.Main && Shared->Patrol.Mission.Side &&
                Shared->Patrol.Mission.Cleared(4) && FVector::Dist2D(Here,FVector(FrontierShip::EvacNorth,FrontierShip::EvacEast,0))<=212.01 :
                Shared->Duel.HP<=0 && Shared->JobIndex==Campaign.Jobs.Num() && Run.DetectedJobs==Shared->JobIndex && Shared->JobIndex>0 &&
                FVector::Dist2D(Here,Campaign.Exit)<=250.01 && (Shared->MapId!=16 || Run.DeckJobs==2) && (!FrontierMissions::Voyage(Shared->MapId) || Run.DeckJobs==4);
            if (!Ready || Run.Respawns!=Shared->Deaths || !Run.Crossed || Run.Sectors!=((1u<<Required)-1u) ||
                bChest || OutcomeFirst!=INDEX_NONE || PilotGear->Life<=0 || Run.Distance<10000.)
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE incomplete map=%d ready=%d mask=%u required=%d deaths=%d respawns=%d"),
                    Shared->MapId,int32(Ready),Run.Sectors,Required,Shared->Deaths,Run.Respawns);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRACE map=%d frames=%d shots=%d state=%08x"),
                Shared->MapId,FrameIndex,Shared->Debrief.Shots,Run.GameplayTrace);
            if (bNoLocalPlayer)
            {
                if (bReplayCommands && ReplayChecks<FrameIndex)
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_COMMAND FAIL replay coverage"));
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_HEADLESS PASS map=%d frames=%d shots=%d duplicateChecks=%d panels=%d"),
                    Shared->MapId,FrameIndex,Shared->Debrief.Shots,ReplayChecks,ReplayPanels);
            }
            if(Run.AidTrial>=0)
            {
                const auto* PilotEntry=Shared->Member(ActiveAccount());
                if(!PilotEntry || Run.BossSeconds<=0 || Run.BossPool<=0)
                {
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_B7_ROUTE incomplete metrics"));
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_B7_ROUTE map=%d role=%d deaths=%d boss_deaths=%d powers=%d boss_powers=%d rushes=%d boss_rushes=%d small=%d large=%d boss_kits=%d kit_hp=%.2f damage=%.2f boss_damage=%.2f boss_s=%.3f boss_dps=%.2f active_s=%.3f"),
                    Shared->MapId,RoleIndex,Shared->Deaths,Run.BossDeaths,Run.Powers,Run.BossPowers,Run.Rushes,Run.BossRushes,
                    Run.SmallUsed,Run.LargeUsed,Run.BossKits,Run.KitHP,PilotEntry->Contribution.Damage,Run.BossPool,Run.BossSeconds,
                    Run.BossPool/Run.BossSeconds,Shared->Debrief.ActiveSeconds);
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT_TRIAL mode=%d role=%d deaths=%d small=%d large=%d"),
                    Run.AidTrial,RoleIndex,Shared->Deaths,Run.SmallUsed,Run.LargeUsed);
            }
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE PASS map=%d role=%d frame=%d deaths=%d sectors=%d jobs=%d deck=%d distance_m=%.2f max_step_cm=%.2f plans=%d"),
                Shared->MapId,RoleIndex,FrameIndex,Shared->Deaths,Required,Shared->bShip?2:Shared->JobIndex,Run.DeckJobs,Run.Distance*.01,Run.LongestStep,Run.Plans);
        }
