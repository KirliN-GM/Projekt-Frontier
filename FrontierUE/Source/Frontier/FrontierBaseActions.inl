    case A::Base:
        Deck.BaseTab=0;
        Deck.BaseRole=Deck.Role;
        Deck.BaseStatus=0;
        Deck.Go(P::Base);
        break;
    case A::BaseTab:
    case A::BaseRole:
    case A::BaseSite:
    case A::BaseSlot:
        if (Deck.Page!=P::Base || Choice<0) break;
        if (Action==A::BaseTab && Choice<3) Deck.BaseTab=Choice;
        if (Action==A::BaseRole && Campaign.Classes.IsValidIndex(Choice)) Deck.BaseRole=Choice;
        if (Action==A::BaseSite && Choice<6) Deck.BaseSite=Choice;
        if (Action==A::BaseSlot && Choice<6) Deck.BaseSlot=Choice;
        Deck.BaseStatus=0;
        Deck.Go(P::Base);
        break;
    case A::Develop:
    case A::Research:
        if (Deck.Page!=P::Base || Deck.bPaused || Career->IsReadOnly()) break;
        if (Action==A::Develop && Deck.BaseTab==0)
        {
            if ((Deck.BaseSite==0 || Deck.BaseSite==5) &&
                (!Deck.Raid.Done() || (Deck.Raid.Won() && !Deck.Raid.Paid))) break;
            Deck.BaseStatus=Career->DevelopBase(Deck.BaseSite,Choice)?1:-1;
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
