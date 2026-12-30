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
        if (PilotGear->Life<=0 && Shared->bCheckpoint && bCheckRun && !CanRecordCareer() && !Shared->bCleared &&
            FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT fallen map=%d count=%d"),Shared->MapId,Shared->Deaths);
            return;
        }
        if (CanRecordCareer() || PilotGear->Life<=0 || !bReady || Deck.bOpen || !bCheckRun)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE invalid state on %d"),Shared->MapId);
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
        if (Shared->bCheckpoint && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
        {
            if (Shared->bCleared && !bChest && OutcomeFirst==INDEX_NONE && (Shared->bShip?Shared->Patrol.Mission.Paid:Shared->Duel.HP<=0))
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMBAT PASS map=%d role=%d frame=%d deaths=%d"),Shared->MapId,RoleIndex,FrameIndex,Shared->Deaths);
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSE PASS map=%d role=%d frame=%d"),Shared->MapId,RoleIndex,FrameIndex);
            }
            return;
        }
        if (Shared->bShip)
        {
            using namespace FrontierShip;
            auto& Flight=Shared->Patrol.Mission;
            for (int32 Sector=0;Sector<5;++Sector)
            {
                if (Flight.Cleared(Sector)) continue;
                if (Sector==4 && !Flight.Sealed) { Warp(FVector(800,19200,0)); return; }
                if (Sector==1 && !Flight.Side) { Warp(FVector(SideNorth,SideEast,0)); Shared->Patrol.FinishObjective(*this,true); return; }
                if (Sector==2 && !Flight.Main) { Warp(FVector(MainNorth,MainEast,0)); Shared->Patrol.FinishObjective(*this,false); return; }
                for (auto& Guard:Shared->Patrol.Guards) if (Guard.Post.Sector==Sector && Guard.Alive())
                {
                    if (Sector<4) Warp(Guard.Location+FVector(160,0,0));
                    const float Current=Guard.HP.Life+Guard.HP.Armor;
                    const float Max=Campaign.Maps[0].HP+Campaign.Maps[0].Armor;
                    const float Target=Sector!=4?0.f:Shared->Patrol.Regent.Phase==1?.55f*Max:Shared->Patrol.Regent.Phase==2?.21f*Max:0.f;
                    if (Current>Target+.01f) Shared->Patrol.HitGuard(*this,&Guard,Current-Target);
                    return;
                }
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE no target in sector %d"),Sector);
                return;
            }
            Warp(FVector(EvacNorth,EvacEast,0));
            Shared->Patrol.AdvanceShip(*this,.03333f);
        }
        else if (Campaign.Jobs.IsValidIndex(Shared->JobIndex))
        {
            const int32 Prior=Shared->JobIndex;
            const auto& Job=Campaign.Jobs[Prior];
            Warp(Job.Point);
            if (Shared->Field.Breakable>0) Shared->Field.Breakable=0;
            if (FrontierEncounters::Circuits[Shared->MapId-1][Prior]) Shared->Patrol.Finished.Add(Prior);
            Advance(Job.Hold+.01f);
            if (Prior==Shared->JobIndex) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE stalled at %d"),Prior); }
            return;
        }
        else if (!Shared->bCheckpoint)
        {
            if (Shared->Gate->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE gate locked")); }
            Warp(Campaign.Gate+FVector(460,0,0));
            Advance(.03333f);
            return;
        }
        else if (Shared->Duel.HP>0)
        {
            if (Shared->Duel.Phase==2 && !bTestRetried)
            {
                bTestRetried=true;
                const float FullHP=Shared->Duel.MaxHP, FullPlate=Shared->Duel.MaxArmor;
                PilotGear->Life=0;
                Retry();
                if (PilotGear->Life<=0 || Shared->Duel.HP!=FullHP || Shared->Duel.Armor!=FullPlate || Shared->Duel.Phase!=1 || !Shared->bCheckpoint || !Shared->Duel.bActive)
                { UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSE checkpoint reset map=%d"),Shared->MapId); }
                else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_RETRY PASS map=%d"),Shared->MapId); }
                return;
            }
            const float Max=Shared->Duel.MaxHP+Shared->Duel.MaxArmor;
            const float Target=Shared->Duel.Phase==1?.55f*Max:Shared->Duel.Phase==2?.21f*Max:0.f;
            const float Current=Shared->Duel.HP+Shared->Duel.Armor;
            if (Current>Target+.01f) Shared->Duel.Hit(Current-Target);
            return;
        }
        else
        {
            Warp(Campaign.Exit);
            UpdateDuel(.03333f);
        }
        if (Shared->bCleared && !bChest && OutcomeFirst==INDEX_NONE && Shared->bCheckpoint &&
            (Shared->bShip?(Shared->Patrol.Mission.Paid && Shared->Patrol.Mission.Main && Shared->Patrol.Mission.Side):
                (Shared->Duel.Phase==3 && !Shared->Duel.bActive && Shared->JobIndex==Campaign.Jobs.Num() && Shared->JobIndex>0)))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSE PASS map=%d role=%d frame=%d"),Shared->MapId,RoleIndex,FrameIndex);
        }
