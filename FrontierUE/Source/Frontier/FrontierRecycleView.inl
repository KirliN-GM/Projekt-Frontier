    if (D.RecycleRevision>=0)
    {
        namespace R=FrontierRecycle;
        D.Targets.Reset();
        const int32 Flags=D.RecycleDraft;
        const bool On=(Flags & R::Enabled)!=0;
        const bool Ready=R::Valid(Flags) && !Career.IsReadOnly() && Career.CurrentRevision()==D.RecycleRevision;
        Box(128,49,1184,712,Panel);
        EdgeBox(128,49,1184,712,Edge);
        Box(128,49,1184,4,On?Aqua:Ice);
        Icon(I::GearBag,192,109,43,Aqua);
        Text(L(TEXT("AUTOMATYCZNE ROZKŁADANIE"),TEXT("AUTOMATIC RECYCLING")),234,97,665,25,White);
        Text(L(TEXT("Tylko duplikaty z kolejnych skrzyń  /  Wszystkie klasy"),
            TEXT("Only duplicate drops from future chests  /  All classes")),234,132,665,16,Ice);
        Button(A::RecycleFlag,On?L(TEXT("WŁĄCZONE"),TEXT("ENABLED")):L(TEXT("WYŁĄCZONE"),TEXT("DISABLED")),
            959,77,306,65,false,On,R::Enabled);
        Box(175,168,1090,1,Edge);

        const auto Option=[&](int32 Flag,const FString& Title,float Left,float Top,float Width)
        {
            const bool Selected=(Flags & Flag)!=0;
            const bool Hot=Button(A::RecycleFlag,TEXT(""),Left,Top,Width,64,false,Selected,Flag);
            EdgeBox(Left+21,Top+21,22,22,Selected?Aqua:Ice);
            if (Selected) Box(Left+26,Top+26,12,12,Aqua);
            Text(Title,Left+60,Top+32,Width-77,17,Selected||Hot?Aqua:White);
        };
        Text(L(TEXT("TYP SPRZĘTU"),TEXT("ITEM TYPE")),175,201,383,15,Ice);
        Text(L(TEXT("RZADKOŚĆ"),TEXT("RARITY")),633,201,632,15,Ice);
        Option(R::Weapons,L(TEXT("Broń"),TEXT("Weapons")),175,222,193);
        Option(R::Armor,L(TEXT("Pancerz"),TEXT("Armor")),380,222,193);
        for (int32 G=0;G<3;++G)
        {
            const float X0=633+G*214.f;
            Option(R::Common<<G,FFrontierItem::GradeName(G,EN),X0,222,204);
            Box(X0+4,282,200,4,GradeColor(G));
        }
        Text(L(TEXT("PORÓWNANIE Z POSIADANYM SPRZĘTEM"),TEXT("COMPARE WITH OWNED GEAR")),175,330,678,15,Ice);
        Text(L(TEXT("ZACHOWAJ CO NAJMNIEJ"),TEXT("MINIMUM COPIES TO KEEP")),877,330,388,15,Ice);
        const auto Pair=[&](int32 Flag,float Left,float Width,const FString& First,const FString& Second)
        {
            const bool Right=(Flags & Flag)!=0;
            Button(Right?A::RecycleFlag:A::None,First,Left,352,Width,64,false,!Right,Flag);
            Button(Right?A::None:A::RecycleFlag,Second,Left+Width+12,352,Width,64,false,Right,Flag);
        };
        Pair(R::IncludeEqual,175,309,L(TEXT("Tylko słabsze"),TEXT("Weaker only")),
            L(TEXT("Słabsze lub równe"),TEXT("Weaker or equal")));
        Pair(R::KeepTwo,877,188,L(TEXT("1 sztukę"),TEXT("1 copy")),L(TEXT("2 sztuki"),TEXT("2 copies")));

        Box(175,452,1090,137,Glass);
        Box(175,452,4,137,Gold);
        Text(L(TEXT("Każdy rozłożony przedmiot daje 2 materiały tej samej rzadkości."),
            TEXT("Each recycled item yields 2 materials of the same rarity.")),199,478,1041,17,Gold);
        Text(L(TEXT("Porównujemy moc tego samego modelu i rzadkości, także w dostawie. Nowy lub lepszy bonus zostaje."),
            TEXT("Compare power for matching models and rarities, including deliveries. New or better bonuses are kept.")),
            199,519,1041,16,White);
        Text(L(TEXT("Chronimy sprzęt z plecaka, przydziały klasowe, moduły, pancerze PvP oraz przedmioty epickie i lepsze."),
            TEXT("Inventory items, class gear, modules, PvP armor and epic or better drops are protected.")),
            199,559,1041,16,Ice);
        const FString Message=!R::Valid(Flags)?L(TEXT("Wybierz przynajmniej jeden typ sprzętu i jedną rzadkość."),TEXT("Select at least one type and rarity.")):
            (D.bRecycleError || !Ready)?L(TEXT("Nie zapisano. Wróć i otwórz ustawienia ponownie."),TEXT("Save failed. Go back and reopen these settings.")):
            On?L(TEXT("Po zapisaniu rozkładanie będzie automatyczne i nieodwracalne."),TEXT("After saving, recycling is automatic and permanent.")):
            L(TEXT("Rozkładanie jest wyłączone. Zachowasz wszystkie nowe przedmioty."),TEXT("Recycling is off. You will keep all new items."));
        Text(Message,175,625,1090,16,On||!Ready||D.bRecycleError?Gold:Ice,.5f);
        Button(A::Home,L(TEXT("ANULUJ"),TEXT("CANCEL")),175,665,537,66);
        Button(Ready?A::RecycleSave:A::None,L(TEXT("ZAPISZ"),TEXT("SAVE")),728,665,537,66,Ready);
        return;
    }
