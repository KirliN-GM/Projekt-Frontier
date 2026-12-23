    if (D.Page==P::Bench)
    {
        if (!Career.GetItems().IsValidIndex(D.Item)) return;
        const auto& Pick=Career.GetItems()[D.Item];
        const auto Order=Career.Quote(D.Role,D.Item,D.Recipe,D.Variant);
        const auto Colony=Career.GetColony();
        const bool Confirm=D.BenchRevision>=0;
        const bool Armor=Pick.ArmorType>=0;
        const FLinearColor Red(1,.15f,.12f);
        const auto Ink=GradeColor(Pick.Grade);
        const FString Tasks[]={L(TEXT("Wzmocnienie"),TEXT("Upgrade")),L(TEXT("Osprzęt"),TEXT("Fitting")),
            L(TEXT("Malowanie"),TEXT("Paint")),L(TEXT("Łączenie"),TEXT("Fusion")),L(TEXT("Recykling"),TEXT("Recycle"))};
        Box(35,108,435,584,Panel); EdgeBox(35,108,435,584,Edge);
        Box(486,108,919,584,Panel); EdgeBox(486,108,919,584,Edge);
        Box(35,108,435,4,Ink);
        Icon(Armor?I::Shield:I::Weapon,97,176,56,Ink);
        Text(Pick.Label(EN),152,160,287,22,White);
        Text(Pick.Rarity(EN),152,197,287,15,Ink);
        Text((EN?FString::Printf(TEXT("Rank %d / 20     •     Stars %d / 5"),Pick.Rank,Pick.Stars):FString::Printf(TEXT("Ranga %d / 20     •     Gwiazdki %d / 5"),Pick.Rank,Pick.Stars)),60,247,382,16,Ice);
        Text((EN?FString::Printf(TEXT("Fitting %d     /     Paint %d"),Pick.Fitting,Pick.Livery):FString::Printf(TEXT("Osprzęt %d     /     Malowanie %d"),Pick.Fitting,Pick.Livery)),60,280,382,14,Ice);
        for (int32 N=0;N<5;++N) Button(A::Recipe,Tasks[N],55,322+69*N,395,59,false,D.Recipe==N,N);
        Text(L(TEXT("WARSZTAT"),TEXT("WORKSHOP")),516,153,376,25,White);
        Text((EN?FString::Printf(TEXT("Armory %d    /    %lld materials"),Colony.Levels[2],Colony.Total()):FString::Printf(TEXT("Zbrojownia %d    /    %lld materiałów"),Colony.Levels[2],Colony.Total())),904,153,468,16,Aqua,1);
        for (int32 N=0;N<6;N++)
        {
            const float X0=517+N*144.f;
            Box(X0,201,133,4,GradeColor(N));
            Text(FFrontierItem::GradeName(N,EN),X0,227,133,12,Ice,.5f);
            Text(FString::FromInt(Career.GetMaterials()[N]),X0,256,133,17,White,.5f);
        }
        Box(516,288,856,1,Edge);
        Text(Tasks[D.Recipe].ToUpper(),516,327,420,19,White);
        FString Hint;
        if (D.Recipe==FrontierForge::Improve)
        {
            Hint=Armor?L(TEXT("Redukcja przyjmowanych obrażeń +0,1 p.p. na rangę"),TEXT("Damage reduction +0.1 pp per rank")):
                L(TEXT("Obrażenia broni +1,5% wartości podstawowej na rangę"),TEXT("+1.5% of base weapon damage per rank"));
            for(int32 N=0;N<20;++N) Box(516+43*N,372,38,25,N<Pick.Rank?Aqua:N==Pick.Rank?Gold:Edge);
        }
        if (D.Recipe==FrontierForge::Fit)
        {
            const FString Parts[]={L(TEXT("Zdejmij"),TEXT("Remove")),Armor?L(TEXT("Pancerz +0,8"),TEXT("Armor +0.8")):L(TEXT("Siła +7,5%"),TEXT("Power +7.5%")),
                TEXT("+"),Armor?L(TEXT("Przeład. −1%"),TEXT("Reload −1%")):L(TEXT("Hybryda +4%"),TEXT("Hybrid +4%"))};
            for (int32 N=0;N<4;++N) Button(A::Variant,N==2?(Armor?FString(TEXT("HP +2%")):L(TEXT("Tempo +9%"),TEXT("Rate +9%"))):Parts[N],516+216*N,362,206,56,false,D.Variant==N,N);
            Hint=L(TEXT("Nowy osprzęt zastąpi obecny. Demontaż jest darmowy."),TEXT("A new fitting replaces the old one. Removal is free."));
        }
        if (D.Recipe==FrontierForge::Paint)
        {
            const FColor Paints[]={{174,184,199},{42,199,210},{250,110,38},{168,195,84},{161,110,224},{238,207,110}};
            for (int32 N=0;N<6;++N)
            {
                Button(A::Variant,TEXT(""),516+144*N,362,133,56,false,D.Variant==N,N);
                Box(528+144*N,373,109,34,FLinearColor::FromSRGBColor(Paints[N]));
            }
            Hint=L(TEXT("Zmiana koloru zachowuje wszystkie parametry."),TEXT("Changing color keeps all stats."));
        }
        if (D.Recipe==FrontierForge::Fuse)
        {
            if (Order.Donor>=0) Text((EN?FString::Printf(TEXT("Consumes copy #%d    •    %d → %d stars"),Order.Donor+1,Pick.Stars,Order.Desired):FString::Printf(TEXT("Zużyjesz egzemplarz nr %d    •    %d → %d gwiazdek"),Order.Donor+1,Pick.Stars,Order.Desired)),516,387,856,21,Gold);
            Hint=L(TEXT("Połączenie zużywa drugi, niezmodyfikowany egzemplarz. Wybrany przedmiot zostaje."),TEXT("Fusion consumes an unmodified duplicate. Your selected item stays."));
        }
        if (D.Recipe==FrontierForge::Recycle)
        {
            Text((EN?FString::Printf(TEXT("Return   +%d   /   %s"),Order.Units,*FFrontierItem::GradeName(Pick.Grade,EN)):FString::Printf(TEXT("Odzysk   +%d   /   %s"),Order.Units,*FFrontierItem::GradeName(Pick.Grade,EN))),516,386,856,21,Ink);
            Hint=L(TEXT("Rozłożenie trwale usuwa przedmiot razem ze wszystkimi ulepszeniami."),TEXT("Recycling permanently removes this item and its upgrades."));
        }
        Text(Hint,516,452,850,15,D.Recipe==FrontierForge::Recycle?Red:Ice);
        Text((EN?FString::Printf(TEXT("Required armory %d     •     Cost %d"),Order.Need,Order.Cost):FString::Printf(TEXT("Wymagana zbrojownia %d     •     Koszt %d mat."),Order.Need,Order.Cost)),516,506,840,16,White);
        FString Reason;
        switch (Order.Reason)
        {
        case FrontierForge::Ready: break;
        case FrontierForge::Facility: Reason=L(TEXT("Rozbuduj zbrojownię w bazie."),TEXT("Upgrade the armory at your base.")); break;
        case FrontierForge::Stock: Reason=L(TEXT("Za mało materiałów."),TEXT("Insufficient materials.")); break;
        case FrontierForge::Same: Reason=L(TEXT("Ten wariant jest już aktywny."),TEXT("This variant is already active.")); break;
        case FrontierForge::Maximum: Reason=L(TEXT("Osiągnięto maksimum."),TEXT("Already at maximum.")); break;
        case FrontierForge::Grade: Reason=L(TEXT("Wymagany przedmiot epicki lub lepszy z co najmniej 1 gwiazdką."),TEXT("Requires an epic or better item with a star.")); break;
        case FrontierForge::Spare: Reason=L(TEXT("Brak wolnej kopii poza buildami i ulubionymi."),TEXT("No matching spare outside builds and favorites.")); break;
        case FrontierForge::InPreset: Reason=L(TEXT("Przedmiot zapisany w buildzie. Zmień lub usuń ten build."),TEXT("Part of a saved build. Replace or clear that build first.")); break;
        case FrontierForge::Favorite: Reason=L(TEXT("Najpierw usuń z ulubionych."),TEXT("Remove from favorites first.")); break;
        case FrontierForge::Worn: Reason=L(TEXT("Najpierw zdejmij przedmiot ze wszystkich klas."),TEXT("Unequip this item from every class first.")); break;
        case FrontierForge::Starter: Reason=L(TEXT("Ostatnia kopia broni startowej jest chroniona."),TEXT("Your last starter weapon is protected.")); break;
        case FrontierForge::Level: Reason=L(TEXT("Poziom pilota jest za niski."),TEXT("Pilot level too low.")); break;
        case FrontierForge::Unsupported: Reason=L(TEXT("Ta operacja dotyczy broni i pancerzy."),TEXT("Available for weapons and armor.")); break;
        case FrontierForge::Full: Reason=L(TEXT("Osiągnięto limit materiałów."),TEXT("Material limit reached.")); break;
        default: Reason=L(TEXT("Operacja niedostępna."),TEXT("Unavailable.")); break;
        }
        if (D.BenchStatus<0) Reason=L(TEXT("Nie zapisano zmiany. Sprawdź stan kariery."),TEXT("Changes not saved. Check career status."));
        Text(Reason,516,551,847,15,Red);
        if (D.BenchStatus==1) Text(L(TEXT("ZAPISANO"),TEXT("SAVED")),1064,327,300,14,Aqua,1);
        Button(A::Home,Confirm?L(TEXT("ANULUJ"),TEXT("CANCEL")):L(TEXT("EKWIPUNEK"),TEXT("INVENTORY")),516,601,268,62);
        Button(Order.Available()?(Confirm?A::CommitWork:A::ConfirmWork):A::None,Confirm?L(TEXT("POTWIERDŹ OPERACJĘ"),TEXT("CONFIRM ACTION")):
            Order.Available()?L(TEXT("WYKONAJ"),TEXT("PROCEED")):L(TEXT("NIEDOSTĘPNE"),TEXT("UNAVAILABLE")),800,601,572,62,Order.Available());
        return;
    }
