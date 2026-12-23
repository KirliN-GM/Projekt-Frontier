    if (D.Page==P::Builds)
    {
        using C=UFrontierCareer;
        const FLinearColor Red(1,.17f,.12f);
        const bool Locked=D.bPaused || Career.IsReadOnly();
        const int32 Pick=D.BuildSlot;
        const auto& Items=Career.GetItems();
        const auto Letter=[](int32 Slot){ return FString::Chr(TCHAR('A'+Slot)); };
        const auto BuildName=[&](int32 Slot){ return FString(TEXT("BUILD  "))+Letter(Slot); };
        const auto Points=[&](int32 Bits)
        {
            return FrontierTraining::Free(Stats.Level,0)-FrontierTraining::Free(Stats.Level,Bits);
        };
        FFrontierClass Selected=Pilot.BaseClasses[D.Role];
        const auto Kit=Career.InspectBuild(D.Role,Pick,&Selected);
        const bool Valid=Kit.Ready();
        const bool New=!Kit.bSaved;
        const bool PreviewOK=Valid || New;
        const bool Confirm=D.BuildOp!=0;
        if (New) Selected=PilotClass;
        const int32 Skills=New?Stats.Talents:Kit.Talents;
        Box(35,108,1370,82,Panel); EdgeBox(35,108,1370,82,Edge);
        Box(35,108,110,4,Aqua);
        Icon(I::Classes,78,149,42,Aqua);
        Text(L(TEXT("BUILDY"),TEXT("BUILDS"))+FString(TEXT("   /   "))+RoleName,115,148,355,21,White);
        Roles(490,124,899);
        Box(35,204,409,488,Panel); EdgeBox(35,204,409,488,Edge);
        Box(458,204,947,488,Panel); EdgeBox(458,204,947,488,Edge);
        Text(L(TEXT("ZAPISANE ZESTAWY"),TEXT("SAVED BUILDS")),55,235,283,15,Ice);
        Text(FString::Printf(TEXT("%s %d"),EN?TEXT("LV"):TEXT("POZ."),Stats.Level),336,235,88,14,Aqua,1);
        for (int32 N=0;N<C::BuildsPerRole;++N)
        {
            const auto Card=N==Pick?Kit:Career.InspectBuild(D.Role,N);
            const float Pos=260+N*117;
            const bool Hot=Button(A::BuildSlot,TEXT(""),52,Pos,375,107,false,N==Pick,N);
            const auto Mark=N==Pick || Hot?Aqua:White;
            Text(BuildName(N),69,Pos+23,145,17,Mark);
            const FString State=!Card.bSaved?L(TEXT("WOLNE"),TEXT("EMPTY")):
                !Card.Ready()?L(TEXT("NIEDOSTĘPNY"),TEXT("UNAVAILABLE")):
                Card.bActive?L(TEXT("ZAŁOŻONO"),TEXT("EQUIPPED")):L(TEXT("ZAPISANO"),TEXT("SAVED"));
            Text(State,209,Pos+23,199,12,Card.bActive?Aqua:Card.bSaved && !Card.Ready()?Red:Ice,1);
            if (!Card.bSaved)
            {
                Text(L(TEXT("Zapisz tu sprzęt i talenty tej klasy."),TEXT("Save this class's gear and talents here.")),69,Pos+66,339,14,Ice,0,false);
                continue;
            }
            const auto* Gun=Items.IsValidIndex(Card.MainIndex)?&Items[Card.MainIndex]:nullptr;
            Text(Gun?Gun->Label(EN):L(TEXT("Broń domyślna"),TEXT("Default weapon")),69,Pos+53,185,15,Gun?GradeColor(Gun->Grade):Ice);
            Text(Card.SideIndex>=0?Items[Card.SideIndex].Label(EN):TEXT("—"),259,Pos+53,149,14,
                Card.SideIndex>=0?GradeColor(Items[Card.SideIndex].Grade):Ice,1);
            Text(EN?FString::Printf(TEXT("Armor %d/6    •    Mods %d    •    Talents %d"),Card.Armor,Card.Modules,Points(Card.Talents)):
                FString::Printf(TEXT("Pancerz %d/6    •    Moduły %d    •    Talenty %d"),Card.Armor,Card.Modules,Points(Card.Talents)),69,Pos+83,339,13,Ice,0,false);
        }
        Button(A::Stash,L(TEXT("EKWIPUNEK"),TEXT("INVENTORY")),52,616,182,57);
        Button(A::Details,L(TEXT("TALENTY"),TEXT("TALENTS")),242,616,185,57,false,false,2);
        Text(BuildName(Pick),482,239,193,23,White);
        Text(New?L(TEXT("PODGLĄD BIEŻĄCEGO ZESTAWU"),TEXT("CURRENT GEAR PREVIEW")):
            Valid?L(TEXT("PORÓWNANIE Z AKTUALNYM ZESTAWEM"),TEXT("COMPARE WITH CURRENT GEAR")):
            L(TEXT("NIE MOŻNA ZAŁOŻYĆ"),TEXT("CANNOT EQUIP")),672,239,427,13,PreviewOK?Aqua:Red);
        Text(L(TEXT("Wolne punkty   "),TEXT("Free points   "))+FString::FromInt(FrontierTraining::Free(Stats.Level,Stats.Talents)),1110,239,270,14,Gold,1);
        Box(481,269,899,1,Edge);
        Text(L(TEXT("PARAMETR"),TEXT("STAT")),482,294,183,12,Ice);
        Text(L(TEXT("TERAZ"),TEXT("NOW")),664,294,91,12,Ice,1);
        Text(New?L(TEXT("PODGLĄD"),TEXT("PREVIEW")):BuildName(Pick),766,294,104,12,Aqua,1);
        Text(L(TEXT("TALENTY"),TEXT("TALENTS")),922,294,249,12,Ice);
        Text(L(TEXT("TERAZ"),TEXT("NOW")),1190,294,87,12,Ice,1);
        Text(New?L(TEXT("PODGLĄD"),TEXT("PREVIEW")):BuildName(Pick),1281,294,99,12,Aqua,1);
        Box(896,287,1,223,Edge);
        const FString Names[]={L(TEXT("Zdrowie"),TEXT("Health")),L(TEXT("Pancerz (%)"),TEXT("Armor (%)")),
            L(TEXT("Obrażenia"),TEXT("Damage")),L(TEXT("Strzały / s"),TEXT("Shots / s")),
            L(TEXT("Przeładowanie (s)"),TEXT("Reload (s)")),L(TEXT("Szybkość (m/s)"),TEXT("Speed (m/s)"))};
        const float Current[]={PilotClass.HP,PilotClass.Armor,PilotClass.Hit,PilotClass.Rate,PilotClass.Reload,PilotClass.Speed};
        const float Proposed[]={Selected.HP,Selected.Armor,Selected.Hit,Selected.Rate,Selected.Reload,Selected.Speed};
        for (int32 N=0;N<6;++N)
        {
            const float Pos=322+34*N;
            const float Diff=(Proposed[N]-Current[N])*(N==4?-1.f:1.f);
            const auto Value=[N](float V){return N==0?FString::Printf(TEXT("%.0f"),V):FString::Printf(TEXT("%.2f"),V);};
            Text(Names[N],482,Pos,178,14,Ice,0,false);
            Text(Value(Current[N]),664,Pos,91,15,White,1);
            Text(PreviewOK?Value(Proposed[N]):TEXT("—"),766,Pos,104,15,
                !PreviewOK || Value(Current[N])==Value(Proposed[N])?White:Diff>0?Aqua:Red,1);
            const auto& Lesson=Lessons[6*D.Role+N];
            Text(EN?Lesson.EN:Lesson.PL,922,Pos,297,13,Ice,0,false);
            const int32 Now=FrontierTraining::Rank(Stats.Talents,N), Next=FrontierTraining::Rank(Skills,N);
            Text(FString::FromInt(Now),1223,Pos,54,15,White,1);
            for (int32 Rank=0;Rank<3;++Rank)
                Box(1302+27*Rank,Pos-6,23,12,PreviewOK && Rank<Next?(Next<Now?Gold:Aqua):Edge);
            Box(482,Pos+18,388,1,Edge); Box(922,Pos+18,458,1,Edge);
        }
        if (PreviewOK) Text(Career.DescribeArmorSet(D.Role,Kit,EN),482,537,898,13,Aqua,0,false);
        FString Hint=New?L(TEXT("Zapis obejmuje obie bronie, moduły, pancerz i talenty."),TEXT("Saves both weapons, modules, armor and talents.")):
            L(TEXT("Każdy build używa posiadanych przedmiotów. Ulepszenia dotyczą wszystkich zestawów."),TEXT("Builds share owned items. Upgrades affect every build using that copy."));
        if (Kit.bSaved && !Valid) Hint=EN?FString::Printf(TEXT("Missing items %d    •    Blocked slots or talents %d. Replace or clear this build."),Kit.Missing,Kit.Locked):
            FString::Printf(TEXT("Brakujące przedmioty %d    •    Blokady sprzętu lub talentów %d. Nadpisz lub usuń build."),Kit.Missing,Kit.Locked);
        if (D.BuildStatus==C::SaveBuild) Hint=L(TEXT("Zapisano sprzęt i talenty. Zmiany w wyposażeniu wymagają ponownego zapisu buildu."),TEXT("Gear and talents saved. Save again after editing the loadout."));
        if (D.BuildStatus==C::EquipBuild) Hint=L(TEXT("Założono wyposażenie i przywrócono talenty."),TEXT("Gear equipped and talents restored."));
        if (D.BuildStatus==C::ClearBuild) Hint=L(TEXT("Usunięto zapis buildu. Twój sprzęt pozostał w ekwipunku."),TEXT("Build cleared. You still own every item."));
        if (D.BuildStatus==C::ResetTalents) Hint=L(TEXT("Punkty zwrócone. Otwórz Talenty i rozdziel je ponownie."),TEXT("Points refunded. Open Talents to reassign them."));
        if (D.BuildStatus<0) Hint=L(TEXT("Operacja odrzucona. Sprawdź stan kariery i dostępność sprzętu."),TEXT("Action rejected. Check career and gear availability."));
        if (Locked) Hint=L(TEXT("Tylko podgląd. Zmiany są dostępne w hangarze przy aktywnym zapisie kariery."),TEXT("Preview only. Editing requires a writable career in the hangar."));
        if (Confirm)
        {
            if (D.BuildOp==C::SaveBuild) Hint=New?L(TEXT("Zapisać aktualny sprzęt i talenty?"),TEXT("Save current gear and talents?")):
                L(TEXT("Nadpisać ten build aktualnym sprzętem i talentami?"),TEXT("Replace this build with current gear and talents?"));
            if (D.BuildOp==C::SaveBuild && Career.CanImportUnity())
                Hint=L(TEXT("To pierwszy zapis kariery. Po nim import z Unity będzie niedostępny. Zapisać build?"),
                    TEXT("This first career save will disable Unity import. Save the build?"));
            if (D.BuildOp==C::EquipBuild) Hint=L(TEXT("Wczytać sprzęt i talenty? Niezapisane zmiany w obecnym zestawie zostaną zastąpione."),TEXT("Load gear and talents? Unsaved loadout changes will be replaced."));
            if (D.BuildOp==C::ClearBuild) Hint=L(TEXT("Usunąć ten build? Ekwipunek i aktywne talenty pozostaną bez zmian."),TEXT("Clear this build? Equipment and active talents are kept."));
            if (D.BuildOp==C::ResetTalents) Hint=L(TEXT("Zwrócić punkty tej klasy? Zapisane buildy i badania pozostaną bez zmian."),TEXT("Refund this class's talent points? Saved builds and research are kept."));
        }
        Text(Hint,482,572,898,14,Confirm?Gold:D.BuildStatus<0 || (Kit.bSaved && !Valid)?Red:D.BuildStatus?Aqua:Ice,0,false);
        if (Confirm)
        {
            Button(A::Home,L(TEXT("ANULUJ"),TEXT("CANCEL")),482,616,340,57);
            Button(A::BuildConfirm,L(TEXT("POTWIERDŹ"),TEXT("CONFIRM")),832,616,548,57,true);
        }
        else
        {
            Button(!Locked?A::BuildRequest:A::None,New?L(TEXT("ZAPISZ"),TEXT("SAVE")):L(TEXT("NADPISZ"),TEXT("OVERWRITE")),
                482,616,191,57,New && !Locked,false,C::SaveBuild);
            const bool CanLoad=Valid && !Kit.bActive && !Locked;
            Button(CanLoad?A::BuildRequest:A::None,Kit.bActive?L(TEXT("ZAŁOŻONO"),TEXT("EQUIPPED")):L(TEXT("WCZYTAJ"),TEXT("LOAD")),
                682,616,201,57,CanLoad,Kit.bActive,C::EquipBuild);
            Button(!New && !Locked?A::BuildRequest:A::None,L(TEXT("USUŃ BUILD"),TEXT("CLEAR BUILD")),892,616,195,57,false,false,C::ClearBuild);
            Button(Stats.Talents && !Locked?A::BuildRequest:A::None,L(TEXT("ZWRÓĆ PUNKTY"),TEXT("REFUND POINTS")),1096,616,284,57,false,false,C::ResetTalents);
        }
        return;
    }
