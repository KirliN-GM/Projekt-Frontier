    if (D.Page==P::Storage)
    {
        const auto Colony=Career.GetColony();
        const int32 Capacity=FrontierBase::Capacity(Colony.Levels[1]);
        Box(35,108,1370,584,Panel); EdgeBox(35,108,1370,584,Edge);
        Icon(I::Crate,82,158,40,Aqua);
        Text(L(TEXT("MAGAZYN"),TEXT("WAREHOUSE")),124,156,287,23,White);
        Text(FString::Printf(TEXT("%s    %d / %d"),*L(TEXT("Zajęte miejsca"),TEXT("Slots used")),Career.StorageUsed(),Capacity),464,156,369,17,Aqua);
        Button(A::Stash,L(TEXT("PLECAK"),TEXT("INVENTORY")),1083,125,295,58);
        Text(L(TEXT("MATERIAŁY"),TEXT("MATERIALS")),64,228,254,15,Ice);
        Text(L(TEXT("Na półce"),TEXT("On shelf")),64,269,254,14,White);
        Text(L(TEXT("W dostawie"),TEXT("In transit")),64,302,254,14,Gold);
        for (int32 N=0;N<6;++N)
        {
            const float X0=298+N*182.f;
            Box(X0,203,166,3,GradeColor(N));
            Text(FFrontierItem::GradeName(N,EN),X0,228,166,14,GradeColor(N),.5f);
            Text(FString::FromInt(Career.OnShelf(N)),X0,269,166,16,White,.5f);
            Text(FString::FromInt(Colony.Stock[N]-Career.OnShelf(N)),X0,302,166,14,Gold,.5f);
        }
        Text(L(TEXT("Miejsce mieści 50 materiałów lub 1 przedmiot. Broń startowa i przydział klasy nie zajmują miejsc. Dostawy materiałów są dostępne w bazie."),
            TEXT("Slots hold 50 materials or 1 item. Starter and class gear use no slots. Materials in transit are spendable.")),65,346,1300,15,Ice);
        const auto Selector=[&](const TArray<int32>& Entries,int32 Pos,float X0,A Action,const FString& Title)
        {
            Box(X0,380,644,143,Glass); EdgeBox(X0,380,644,143,Edge);
            Text(Title,X0+23,410,460,15,Aqua);
            Text(FString::Printf(TEXT("%d / %d"),Entries.Num()?Pos+1:0,Entries.Num()),X0+489,410,137,14,Ice,1);
            if (Entries.Num()>1)
            {
                Button(Action,TEXT("‹"),X0+15,441,64,62,false,false,(Pos+Entries.Num()-1)%Entries.Num());
                Button(Action,TEXT("›"),X0+565,441,64,62,false,false,(Pos+1)%Entries.Num());
            }
            if (!Entries.IsValidIndex(Pos))
            {
                Text(L(TEXT("Brak"),TEXT("None")),X0+95,471,454,16,Faded,.5f);
                return;
            }
            const int32 Index=Entries[Pos];
            if (Index<0)
            {
                const int32 G=-1-Index;
                Text(FString::Printf(TEXT("%s   × %d"),*FFrontierItem::GradeName(G,EN),1+(Career.OnShelf(G)-1)%50),X0+86,471,472,18,GradeColor(G),.5f);
            }
            else if (Career.GetItems().IsValidIndex(Index))
            {
                const auto& Pick=Career.GetItems()[Index];
                Text(Pick.Label(EN),X0+86,456,472,17,White,.5f);
                Text(FString::Printf(TEXT("#%04d    /    %s    /    %d ★    +%d"),Index+1,*Pick.Rarity(EN),Pick.Stars,Pick.Rank),X0+86,489,472,14,GradeColor(Pick.Grade),.5f);
            }
        };
        Selector(D.Shipments,D.Inbound,64,A::Inbound,L(TEXT("ODBIERASZ Z DOSTAWY"),TEXT("RECEIVE FROM DELIVERY")));
        Selector(D.SpareSlots,D.Outbound,732,A::Outbound,L(TEXT("ODKŁADASZ DO DOSTAWY"),TEXT("RETURN TO QUEUE")));
        const bool CanSwap=!D.bPaused && !D.Shipments.IsEmpty() && !D.SpareSlots.IsEmpty() && !Career.IsReadOnly();
        const FString Message=D.StorageStatus<0?L(TEXT("Nie udało się zapisać zamiany."),TEXT("Exchange failed.")):
            D.StorageStatus>0?L(TEXT("Zapisano zamianę."),TEXT("Exchange saved.")):
            D.Shipments.IsEmpty()?L(TEXT("Wszystkie przedmioty są w plecaku."),TEXT("All items are in the inventory.")):
            L(TEXT("Po zwolnieniu miejsca dostawa trafia do plecaka automatycznie."),TEXT("Deliveries arrive automatically as slots open."));
        Text(Message,66,566,1308,16,D.StorageStatus<0?Gold:White,.5f);
        Button(D.bPaused?A::None:A::Base,L(TEXT("ROZBUDOWA BAZY"),TEXT("CONSTRUCTION")),64,608,644,59);
        Button(CanSwap?A::Exchange:A::None,L(TEXT("ZAMIEŃ MIEJSCAMI"),TEXT("EXCHANGE")),732,608,644,59,CanSwap);
        return;
    }
