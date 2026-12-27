    case A::Bench:
        if (!Deck.bPaused && !Deck.bCollection && Career->GetItems().IsValidIndex(Deck.Item))
        {
            Deck.BenchStatus=0;
            Deck.BenchRevision=-1;
            Deck.Recipe=0;
            Deck.Variant=0;
            Deck.Go(P::Bench);
        }
        break;
    case A::Recipe:
    case A::Variant:
        if (Deck.Page==P::Bench && !Deck.bPaused && !Deck.bCollection)
        {
            Deck.BenchRevision=-1;
            Deck.BenchStatus=0;
            if (Action==A::Recipe)
            {
                Deck.Recipe=FMath::Clamp(Choice,0,4);
                Deck.Variant=1;
            }
            else Deck.Variant=FMath::Clamp(Choice,0,5);
            Deck.Go(P::Bench);
        }
        break;
    case A::ConfirmWork:
    case A::CommitWork:
        if (Deck.Page!=P::Bench || Deck.bPaused || Deck.bCollection || bCheckRun || !Career->GetItems().IsValidIndex(Deck.Item)) break;
#if WITH_DEV_AUTOMATION_TESTS
        if (bStickProbe || (bMenuProbe && (!TouchAudit || !Career->IsTransientCareer()))) break;
#endif
        if (Action==A::ConfirmWork)
        {
            if (!Career->Quote(Deck.Role,Deck.Item,Deck.Recipe,Deck.Variant).Available()) break;
            Deck.BenchRevision=Career->CurrentRevision();
            Deck.BenchSerial=Career->GetItems()[Deck.Item].InstanceId;
            Deck.BenchStatus=0;
            Deck.Go(P::Bench);
        }
        else
        {
            const bool Done=Career->Work(Deck.Role,Deck.Item,Deck.Recipe,Deck.Variant,Deck.BenchSerial,Deck.BenchRevision);
            Deck.BenchRevision=-1;
            Deck.BenchStatus=Done?1:-1;
            if (Done)
            {
                PlayCue(TEXT("open_box"));
                RefreshLoadouts();
                Deck.Item=Career->GetItems().IndexOfByPredicate([&](const FFrontierItem& Pick){return Pick.InstanceId==Deck.BenchSerial;});
                RebuildInventory();
            }
            Deck.Go(Done && (Deck.Recipe==FrontierForge::Recycle || Deck.Item<0)?P::Stash:P::Bench);
        }
        break;
