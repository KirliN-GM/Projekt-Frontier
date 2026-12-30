    // Resolve only one hostile. A sealed boss fight wins over stale target locks.
    FFrontierVitals Hostile;
    if(!CrewOverlay && !P->Shared->bCleared && P->PilotGear->Life>0)
    {
        float Best=0;
        const FVector Origin=P->Feet()+FVector(0,0,108);
        auto VisibleThreat=[&](int32 Index,const FVector& At,bool Alert,float Age)
        {
            const bool Direct=Index==P->AimBody;
            const float Score=FFrontierVitals::Priority(Direct,Alert,Age,float(FVector::Dist2D(At,Origin)));
            if(Score<=Best || (!Direct && P->GetWorld()->LineTraceTestByChannel(Origin,At+FVector(0,0,95),ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(ThreatCard),false,P)))) return false;
            Best=Score;
            return true;
        };
        if(P->Shared->bShip)
        {
            const auto& Patrol=P->Shared->Patrol;
            for(int32 N=0;N<Patrol.Guards.Num();++N)
            {
                const auto& G=Patrol.Guards[N];
                if(!G.Alive() || G.Post.Sector!=Sector) continue;
                const bool Regent=Sector==4;
                if(Regent?!Patrol.Mission.Sealed:Patrol.Mission.Sealed || (Sector>0 && !Patrol.Mission.Open(Sector-1))) continue;
                if(Regent || VisibleThreat(N,G.Location,G.Memory>0 || G.Tell>0,Patrol.Time-G.HitAt))
                    Hostile={Regent?26:int32(G.Post.Id),G.HP.Life,G.MaxHP,G.HP.Armor,G.MaxArmor};
            }
        }
        else if(P->Shared->bCheckpoint)
        {
            if(Duel.bActive && Duel.HP>0) Hostile={FrontierMissions::BossPage(P->Shared->MapId),Duel.HP,Duel.MaxHP,Duel.Armor,Duel.MaxArmor};
        }
        else
        {
            const auto& Field=P->Shared->Field;
            for(int32 N=0;N<Field.Agents.Num();++N)
            {
                const auto& A=Field.Agents[N];
                if(A.Visible && !A.Boss && A.HP>0 && VisibleThreat(N,A.Feet,A.Memory>0 || A.Action,Field.Timer-A.HitAt))
                    Hostile=FFrontierVitals::Field(A.RecordId(),P->Shared->MapId,
                        A.SurvivalScale>0?A.SurvivalScale:FrontierCoopStages::Scale(P->CoopSize(),A.Captain),A.HP);
            }
        }
    }
    const bool Fighting=Hostile.Active();
#if WITH_DEV_AUTOMATION_TESTS
    if(P->bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierVitalsQA")) &&
        (P->FrameIndex==21 || P->FrameIndex==41 || P->FrameIndex==81))
    {
        if(!Fighting) {UE_LOG(LogTemp,Error,TEXT("FRONTIER_THREAT no target frame=%d"),P->FrameIndex);}
        else {UE_LOG(LogTemp,Display,TEXT("FRONTIER_THREAT frame=%d id=%d hp=%.1f armor=%.1f"),P->FrameIndex,Hostile.Id,Hostile.Life,Hostile.Armor);}
    }
#endif
    if(Fighting)
    {
        const auto& Entry=FrontierCodex::Records[Hostile.Id];
        const bool BossTarget=FrontierEncounters::IsBossPage(Hostile.Id);
        const bool Plated=Hostile.Armor>.0001f && Hostile.MaxArmor>0;
        const float Span=FMath::Min(550.f,FMath::Max(210.f,Total-2.f*FMath::Max(Margin,336.f)));
        const float Left=(Total-Span)*.5f;
        const FLinearColor Red(1.f,.105f,.068f),Blue(.10f,.63f,1.f);
        Block(Left,16,Span,54,HudPanelTint);
        Block(Left,16,3,54,BossTarget?Gold:Red);
        const auto& Battle=P->Campaign.Maps[P->Shared->MapId-1];
        const bool Colossus=BossTarget && !P->Shared->Survival.Active && FrontierMilestone::IsMap(Battle.Id);
        const TCHAR* Prefix=Colossus?(EN?TEXT("COLOSSUS  /  "):TEXT("KOLOS  /  ")):TEXT("BOSS   /   ");
        Text(BossTarget?FString(Prefix)+(EN?Battle.BossEN:Battle.Boss):FString(EN?Entry.English:Entry.PL),Left+13,30,Span*.55f,14,BossTarget?Gold:HudPaperTint);
        Text(FString::Printf(TEXT("HP  %d / %d"),FMath::CeilToInt(Hostile.Life),FMath::CeilToInt(Hostile.MaxLife)),
             Left+Span*.59f,30,Span*.41f-13,12,HudPaperTint,1);
        auto Meter=[&](float Y0,float Thick,float Ratio,FLinearColor Ink)
        {
            Block(Left+13,Y0,Span-26,Thick,Track);
            Block(Left+13,Y0,(Span-26)*FMath::Clamp(Ratio,0.f,1.f),Thick,Ink);
        };
        Meter(43,Plated?8:13,Hostile.Life/Hostile.MaxLife,Red);
        if(Plated) Meter(56,6,Hostile.Armor/Hostile.MaxArmor,Blue);
    }
