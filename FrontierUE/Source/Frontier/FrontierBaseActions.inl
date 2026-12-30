    case A::Base:
        Deck.BaseTab=0;
        {
            const auto State=Career->GetColony();
            Deck.BaseSite=State.Site>=0?State.Site:(State.Levels[0] && !State.Levels[1]?1:0);
        }
        Deck.BaseScanMap=Deck.Destination;
        Deck.BaseYaw=24.f;
        Deck.BaseZoom=1.f;
        Deck.BaseRole=Deck.Role;
        Deck.BaseStatus=0;
        Deck.Go(P::Base);
        break;
    case A::BaseClose:
        if (Deck.bSiteOpen) { Deck.bSiteOpen=false; Deck.Go(P::Base); }
        break;
    case A::BaseCamera:
        if (Deck.Page!=P::Base || Deck.BaseTab!=0) break;
        if (!Choice) { Deck.BaseYaw=24.f; Deck.BaseZoom=1.f; }
        else if (Choice==1 || Choice==-1) Deck.BaseZoom=FMath::Clamp(Deck.BaseZoom+Choice*.35f,.83f,3.10f);
        else if (Choice==2 || Choice==-2) Deck.BaseYaw=FRotator::NormalizeAxis(Deck.BaseYaw+Choice*15.f);
        break;
    case A::BaseScan:
        if (Deck.Page==P::Base && Deck.BaseTab==0 && Deck.BaseSite==3 && Career->GetColony().Levels[3] &&
            (Choice==1 || Choice==-1))
            Deck.BaseScanMap=Choice>0?FrontierMissions::Next(Deck.BaseScanMap):FrontierMissions::Prev(Deck.BaseScanMap);
        break;
    case A::BaseService:
        if (Deck.Page!=P::Base || Deck.BaseTab!=0 || Choice<0 || Choice>=6 || Deck.BaseSite!=Choice ||
            !Career->GetColony().Levels[Choice]) break;
        if (Choice==3 && Career->GetColony().Levels[3]<3) break;
        Deck.bSiteOpen=false;
        if (Choice==0)
        {
            const auto State=Career->GetColony();
            int32 Next=1;
            for(int32 N=1;N<6;++N) if(State.Levels[N]<State.Levels[Next]) Next=N;
            Deck.BaseSite=Next;
            Deck.BaseStatus=0;
            Deck.Go(P::Base);
        }
        if (Choice==1) DeckAction(A::Storage,0);
        if (Choice==2) DeckAction(A::Stash,0);
        if (Choice==3 && Career->GetColony().Levels[3]>=3)
        {
            Deck.GuideMap=Deck.BaseScanMap;
            DeckAction(A::Entry,Deck.BossCard(Deck.GuideMap));
        }
        if (Choice==4 || Choice==5) DeckAction(A::BaseTab,Choice-3);
        break;
    case A::BaseTab:
    case A::BaseRole:
    case A::BaseSite:
    case A::BaseSlot:
        if (Deck.Page!=P::Base || Choice<0) break;
        if (Action==A::BaseTab && Choice<3) Deck.BaseTab=Choice;
        if (Action==A::BaseRole && Campaign.Classes.IsValidIndex(Choice)) Deck.BaseRole=Choice;
        if (Action==A::BaseSite && Choice<6 && Deck.BaseTab==0) { Deck.BaseSite=Choice; Deck.bSiteOpen=true; }
        if (Action==A::BaseSlot && Choice<6) Deck.BaseSlot=Choice;
        Deck.BaseStatus=0;
        Deck.Go(P::Base);
        break;
    case A::Develop:
    case A::Research:
        if (Deck.Page!=P::Base || Deck.bPaused || Career->IsReadOnly()) break;
        if (Action==A::Develop && Deck.BaseTab==0)
        {
            if (Career->GetColony().Site>=0) break;
            if ((Deck.BaseSite==0 || Deck.BaseSite==5) &&
                (!Deck.Raid.Done() || (Deck.Raid.Won() && !Deck.Raid.Paid))) break;
            Deck.BaseStatus=Career->DevelopBase(Deck.BaseSite,Choice)?1:-1;
            if (Deck.BaseStatus>0) Deck.bSiteOpen=false;
        }
        else if (Action==A::Research && Deck.BaseTab==1)
        {
            Deck.BaseStatus=Career->ResearchBase(Deck.BaseRole,Deck.BaseSlot,Choice)?1:-1;
            if (Deck.BaseStatus>0) RefreshLoadouts();
        }
        Deck.Go(P::Base);
        break;
    case A::RaidStart:
    case A::RaidLane:
    case A::RaidBoost:
    case A::RaidShield:
    case A::RaidRepair:
    case A::RaidClaim:
        if (Deck.Page!=P::Base || Deck.BaseTab!=2 || Deck.bPaused || Career->IsReadOnly()) break;
        Deck.BaseStatus=0;
        if (Action==A::RaidStart)
        {
            if (!Deck.Raid.Start(Career->GetColony())) Deck.BaseStatus=-1;
        }
        else if (Action==A::RaidLane) Deck.Raid.Focus(Choice);
        else if (Action==A::RaidBoost) Deck.Raid.Overdrive();
        else if (Action==A::RaidShield) Deck.Raid.Protect();
        else if (Action==A::RaidRepair) Deck.Raid.Repair();
        else if (Choice==Deck.Raid.Number)
        {
            if (Career->FinishRaid(Deck.Raid))
            {
                Deck.Raid.Paid=true;
                Deck.BaseStatus=1;
            }
            else Deck.BaseStatus=-1;
        }
        Deck.Go(P::Base);
        break;
