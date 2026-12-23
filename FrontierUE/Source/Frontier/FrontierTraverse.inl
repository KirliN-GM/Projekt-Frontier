        // Development-only assisted integration test. Warp between objectives and
        // supply the terminal result directly. Movement, puzzle-solving, navigation
        // and natural player DPS have separate tests. Never grant a real reward.
        const auto Warp=[&](FVector Point)
        {
            GetCharacterMovement()->StopMovementImmediately();
            SetActorLocation(Point+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
        };
        // A lethal strike is delivered near the end of Tick. In the combat run
        // the next input tick retries. Keep treating a death elsewhere as a failure.
        if (Life<=0 && bCheckpoint && bCheckRun && !CanRecordCareer() && !bCleared &&
            FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT fallen map=%d count=%d"),MapId,Deaths);
            return;
        }
        if (CanRecordCareer() || Life<=0 || !bReady || Deck.bOpen || !bCheckRun)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE invalid state on %d"),MapId);
            return;
        }
        // Verify pause and return without touching preferences.
        if (FrameIndex==(Visual?70:30))
        {
            ClearPower();
            OpenPause();
            const bool Halted=Deck.bOpen && !GetCharacterMovement()->IsComponentTickEnabled();
            DeckAction(FrontierDeck::EAction::Resume);
            if (!Halted || Deck.bOpen || !GetCharacterMovement()->IsComponentTickEnabled())
            { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE pause failure")); }
            return;
        }
        if (bCheckpoint && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
        {
            if (bCleared && !bChest && OutcomeFirst==INDEX_NONE && (bShip?Patrol.Mission.Paid:Duel.HP<=0))
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT PASS map=%d role=%d frame=%d deaths=%d"),MapId,RoleIndex,FrameIndex,Deaths);
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSE PASS map=%d role=%d frame=%d"),MapId,RoleIndex,FrameIndex);
            }
            return;
        }
        if (bShip)
        {
            using namespace FrontierShip;
            auto& Flight=Patrol.Mission;
            for (int32 Sector=0;Sector<5;++Sector)
            {
                if (Flight.Cleared(Sector)) continue;
                if (Sector==4 && !Flight.Sealed) { Warp(FVector(800,19200,0)); return; }
                if (Sector==1 && !Flight.Side) { Warp(FVector(SideNorth,SideEast,0)); Patrol.FinishObjective(*this,true); return; }
                if (Sector==2 && !Flight.Main) { Warp(FVector(MainNorth,MainEast,0)); Patrol.FinishObjective(*this,false); return; }
                for (auto& Guard:Patrol.Guards) if (Guard.Post.Sector==Sector && Guard.Alive())
                {
                    if (Sector<4) Warp(Guard.Location+FVector(160,0,0));
                    const float Current=Guard.HP.Life+Guard.HP.Armor;
                    const float Max=Campaign.Maps[0].HP+Campaign.Maps[0].Armor;
                    const float Target=Sector!=4?0.f:Patrol.Regent.Phase==1?.55f*Max:Patrol.Regent.Phase==2?.21f*Max:0.f;
                    if (Current>Target+.01f) Patrol.HitGuard(*this,&Guard,Current-Target);
                    return;
                }
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE no target in sector %d"),Sector);
                return;
            }
            Warp(FVector(EvacNorth,EvacEast,0));
            Patrol.AdvanceShip(*this,.03333f);
        }
        else if (Campaign.Jobs.IsValidIndex(JobIndex))
        {
            const int32 Prior=JobIndex;
            const auto& Job=Campaign.Jobs[Prior];
            Warp(Job.Point);
            if (Field.Breakable>0) Field.Breakable=0;
            if (FrontierEncounters::Circuits[MapId-1][Prior]) Patrol.Finished.Add(Prior);
            Advance(Job.Hold+.01f);
            if (Prior==JobIndex) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE stalled at %d"),Prior); }
            return;
        }
        else if (!bCheckpoint)
        {
            if (Gate->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE gate locked")); }
            Warp(Campaign.Gate+FVector(460,0,0));
            Advance(.03333f);
            return;
        }
        else if (Duel.HP>0)
        {
            if (Duel.Phase==2 && !bTestRetried)
            {
                bTestRetried=true;
                const float SavedHP=Duel.HP, SavedPlate=Duel.Armor;
                Life=0;
                Retry();
                if (Life<=0 || Duel.HP!=SavedHP || Duel.Armor!=SavedPlate || !bCheckpoint || !Duel.bActive)
                { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE checkpoint reset map=%d"),MapId); }
                else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_RETRY PASS map=%d"),MapId); }
                return;
            }
            const float Max=Duel.MaxHP+Duel.MaxArmor;
            const float Target=Duel.Phase==1?.55f*Max:Duel.Phase==2?.21f*Max:0.f;
            const float Current=Duel.HP+Duel.Armor;
            if (Current>Target+.01f) Duel.Hit(Current-Target);
            return;
        }
        else
        {
            Warp(Campaign.Exit);
            UpdateDuel(.03333f);
        }
        if (bCleared && !bChest && OutcomeFirst==INDEX_NONE && bCheckpoint &&
            (bShip?(Patrol.Mission.Paid && Patrol.Mission.Main && Patrol.Mission.Side):
                (Duel.Phase==3 && !Duel.bActive && JobIndex==Campaign.Jobs.Num() && JobIndex>0)))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSE PASS map=%d role=%d frame=%d"),MapId,RoleIndex,FrameIndex);
        }
