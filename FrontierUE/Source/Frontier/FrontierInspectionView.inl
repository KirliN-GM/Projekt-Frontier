    if (D.Page==P::Inspection && D.Inspector)
    {
        auto& View=*D.Inspector;
        const auto& Entry=View.Entries[View.Index];
        const auto Ink=GradeColor(View.Grade);
        // Dedicated page. Standard tabs, class photos and the operator's capture
        // are intentionally absent, including their invisible hit rectangles.
        const bool BackHot=Button(A::Home,TEXT(""),35,18,65,58);
        Icon(I::Back,67,47,26,BackHot?Aqua:White);
        Text(View.bCatalog?L(TEXT("KATALOG 3D"),TEXT("3D CATALOG")):L(TEXT("PLECAK"),TEXT("INVENTORY")),120,34,205,14,Aqua);
        Text(FString::Printf(TEXT("%02d   /   %02d"),View.Index+1,View.Entries.Num()),120,59,205,15,Ice);
        Box(313,19,1,55,Edge);
        Box(340,22,5,49,Ink);
        Text(Entry.Id.ToUpper(),363,46,360,29,White);
        if (Entry.bNew)
        {
            Box(739,29,86,35,Active);
            Text(L(TEXT("NOWOŚĆ"),TEXT("NEW")),743,46,78,12,Aqua,.5f);
        }
        FFrontierItem Identity;
        Identity.Id=Entry.Id;
        Identity.Grade=View.Grade;
        FString ClassTitle;
        for (const auto& Eligible:Data.Classes)
            if (Identity.FitsClass(Eligible.Id)) ClassTitle=EN?Eligible.NameEN:Eligible.Name;
        const bool Reserve=ClassTitle.IsEmpty();
        Text(Reserve?L(TEXT("MODEL REZERWOWY"),TEXT("RESERVE MODEL")):ClassTitle.ToUpper(),855,46,274,16,Reserve?Faded:Aqua,1);
        Box(1152,19,1,55,Edge);
        Text(Identity.Rarity(EN).ToUpper(),1170,46,235,17,Ink,1);
        const TCHAR* KindPL[]={TEXT("PM"),TEXT("Karabin"),TEXT("Snajperski"),TEXT("Strzelba"),TEXT("Pistolet"),
            TEXT("Broń ciężka"),TEXT("Wyrzutnia"),TEXT("Laser"),TEXT("Plazma")};
        const TCHAR* KindEN[]={TEXT("SMG"),TEXT("Rifle"),TEXT("Sniper"),TEXT("Shotgun"),TEXT("Pistol"),
            TEXT("Heavy"),TEXT("Launcher"),TEXT("Laser"),TEXT("Plasma")};
        for (int32 K=0;K<9;++K)
        {
            const bool Present=View.FirstOfKind(K)!=INDEX_NONE;
            const float X0=35+153.f*K;
            if (Present)
                Button(A::InspectKind,EN?KindEN[K]:KindPL[K],X0,93,146,49,false,K==Entry.Kind,K);
            else
                Text(EN?KindEN[K]:KindPL[K],X0,117,146,14,Faded,.5f);
        }
        if (auto* Preview=View.Render(Pilot))
            DrawTexture(Preview,X+95*S,Y+157*S,1250*S,500*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        else Text(L(TEXT("Model niedostępny"),TEXT("Model not available")),95,407,1250,23,Gold,.5f);
        const bool Hover=Hit(A::InspectOrbit,0,95,157,1250,500);
        EdgeBox(95,157,1250,500,Hover||D.Drag==A::InspectOrbit?Aqua:Edge);
        for (int32 N=0;N<2;++N)
        {
            for (int32 Tick=0;Tick<41;++Tick)
            {
                const int32 Size=Tick%5?4:9;
                Box(120+30*Tick,N?657-Size:157,1,Size,Tick%5?Edge:Faded);
            }
            Box(95+N*1222,157,28,2,Ink);
            Box(95+N*1222,655,28,2,Ink);
            Box(95+N*1248,157,2,24,Ink);
            Box(95+N*1248,633,2,24,Ink);
        }
        if (View.Entries.Num()>1)
        {
            Button(A::InspectStep,TEXT("‹"),20,361,61,92,false,false,-1);
            Button(A::InspectStep,TEXT("›"),1359,361,61,92,false,false,1);
        }
        if (View.bCatalog)
        {
            for (int32 G=0;G<6;++G)
            {
                const float X0=35+229.5f*G;
                const bool Selected=G==View.Grade;
                const bool Hot=Button(A::InspectGrade,TEXT(""),X0,674,222,51,false,Selected,G);
                const auto Tint=GradeColor(G);
                Box(X0,674,Selected?222:44,3,Tint);
                Text(FFrontierItem::GradeName(G,EN),X0+8,700,206,16,Hot||Selected?White:Tint,.5f);
            }
        }
        else
        {
            Text(FString::Printf(TEXT("#%04d     /     %s     /     %d ★"),Entry.Source+1,*Identity.Rarity(EN),Entry.Stars),35,700,496,16,Ink);
            Text(L(TEXT("Widok posiadanego egzemplarza"),TEXT("Showing your owned weapon")),640,700,765,15,Ice,1,false);
        }
        Button(A::InspectPan,View.bPan?L(TEXT("PRZESUWANIE"),TEXT("PAN")):L(TEXT("OBRÓT  360°"),TEXT("ORBIT  360°")),35,741,185,54,false,true);
        Text(View.bPan?L(TEXT("Przeciągnij, aby przesunąć model"),TEXT("Drag to pan the model")):
            L(TEXT("Przeciągnij, aby obrócić model"),TEXT("Drag to rotate the model")),238,768,355,15,Ice,0,false);
        Button(A::InspectOrbit,TEXT("−30°"),620,741,99,54,false,false,-30);
        Button(A::InspectOrbit,TEXT("+30°"),726,741,99,54,false,false,30);
        Button(A::InspectReset,L(TEXT("WYCENTRUJ"),TEXT("RESET VIEW")),847,741,222,54);
        Button(A::InspectZoom,TEXT("−"),1095,741,79,54,false,false,-1);
        Text(FString::Printf(TEXT("%.0f%%"),100.f*View.Zoom),1177,768,146,19,White,.5f);
        Button(A::InspectZoom,TEXT("+"),1326,741,79,54,false,false,1);
        return;
    }
