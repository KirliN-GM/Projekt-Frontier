            using FAresView=FrontierDeck::FAres;
            if(!D.Ares) D.Ares=MakeShared<FAresView>();
            auto& District=*D.Ares;
            const float Margin=FMath::Clamp(X/S,0.f,340.f);
            D.BaseLeft=-Margin;
            auto* Texture=District.Render(Pilot,Colony,Site,D.BaseYaw,D.BaseZoom,Margin,S);
            constexpr float High=FAresView::Height,Roof=FAresView::Top;
            const float Span=FAresView::Width+Margin*2, RailX=Span-Margin;
            const FLinearColor Slate(.008f,.018f,.033f),Brass(1.f,.63f,.25f),Fog(.48f,.61f,.68f);
            Box(-X/S,-Y/S,W/S,715+Y/S,Night);
            Box(-X/S,0,W/S,Roof,Slate);
            const bool BackHot=Button(A::Home,TEXT(""),14-Margin,19,58,56);
            Icon(I::Back,43-Margin,47,23,BackHot?Aqua:White);
            Icon(I::Base,106-Margin,47,36,Brass);
            Text(TEXT("A R E S"),138-Margin,47,135,24,White);
            for (int32 N=0;N<3;++N)
            {
                const float Left=286+N*191;
                const bool Hot=Hit(A::BaseTab,N,Left,16,186,62);
                if(Hot) Box(Left,16,186,62,Active);
                Text(BaseTabs[N],Left,47,186,16,N==0?Brass:Hot?White:Ice,.5f);
                if(!N) Box(Left,92,186,4,Brass);
            }
            Text(L(TEXT("KREDYTY"),TEXT("CREDITS")),953+Margin,33,196,13,Fog,1);
            Text(FString::FromInt(Colony.Credits),953+Margin,57,196,18,Brass,1);
            Box(1180+Margin,27,1,39,Edge);
            Text(L(TEXT("MATERIAŁY"),TEXT("MATERIALS")),1200+Margin,33,217,13,Fog,1);
            Text(FString::Printf(TEXT("%lld"),Colony.Total()),1200+Margin,57,217,18,Aqua,1);
            Box(-Margin,Roof,Span,High,Night);
            Hit(A::BaseOrbit,0,-Margin,Roof,Span,High);
            if(Texture) DrawTexture(Texture,X-Margin*S,Y+Roof*S,Span*S,High*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
            else if(District.BuildPhase)
            {
                const float Center=FAresView::Width*.5f;
                Text(L(TEXT("ŁĄCZENIE Z KOLONIĄ"),TEXT("LINKING TO COLONY")),Center-180,343,360,16,Aqua,.5f,true);
                for(int32 I=0;I<3;++I) Box(Center-101+68*I,378,64,3,I<District.BuildPhase?Aqua:Edge);
            }
            else Text(L(TEXT("Brak obrazu kolonii"),TEXT("Colony feed unavailable")),0,399,Span,20,Signal,.5f);
            const int32 Ops[]={1,-1,2,-2,0};
            const FString Symbols[]={TEXT("+"),TEXT("−"),TEXT("›"),TEXT("‹"),TEXT("1×")};
            for(int32 N=0;N<5;++N)
                Button(A::BaseCamera,Symbols[N],14-Margin,240+N*56,48,49,false,false,Ops[N]);
            TArray<FVector2D,TInlineAllocator<6>> Pins;
            for(int32 Step=0;Texture && Step<6;++Step)
            {
                const int32 N=(Site+Step)%6;
                if(D.BaseZoom>=1.55f && N==Site) continue;
                FVector2D Place=District.Markers[N]+FVector2D(-Margin,Roof-21);
                if(D.BaseZoom<=1.f) Place.Y=FMath::Clamp(Place.Y,Roof+29.,Roof+High-36.);
                const float PX=Place.X,PY=Place.Y;
                if(PX<27-Margin || PY<Roof+27 || PX>RailX-27 || PY>Roof+High-35 || (PX<89-Margin && PY>211 && PY<540)) continue;
                if(Pins.ContainsByPredicate([&](FVector2D Used)
                    {return FMath::Abs(PX-Used.X)<54 && FMath::Abs(PY-Used.Y)<61;})) continue;
                Pins.Add(Place);
                const bool Selected=Site==N;
                const bool Hot=Hit(A::BaseSite,N,PX-24,PY-24,48,48);
                const auto Ink=Selected?Brass:Hot?Aqua:Colony.Levels[N]?White:Ice;
                Box(PX-15,PY-15,30,30,Hot?Active:Panel);
                EdgeBox(PX-15,PY-15,30,30,Ink);
                Icon(SiteGlyphs[N],PX,PY,20,Ink);
                Box(PX-1,PY+15,2,10,Ink);
                Box(PX-2,PY+24,4,3,Ink);
            }
            const FString ShortNames[]={SiteNames[0],SiteNames[1],SiteNames[2],L(TEXT("Radar"),TEXT("Radar")),
                L(TEXT("Laboratorium"),TEXT("Laboratory")),L(TEXT("Mury"),TEXT("Walls"))};
            const bool HasJob=Colony.Site>=0;
            const bool Here=Colony.Site==Site;
            const auto Timer=[](int32 Seconds)
            {
                return FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60);
            };
            const FString Countdown=Timer(Colony.Remaining);
            for(int32 N=0;N<6;++N)
            {
                const float Left=135+N*148;
                const bool Selected=Site==N;
                const int32 Level=Colony.Levels[N];
                const bool Hot=Hit(A::BaseSite,N,Left,668,142,44);
                const auto Ink=Selected?Brass:Hot?Aqua:Level?White:Ice;
                Box(Left,668,142,44,Hot?Active:Selected?FLinearColor(.085f,.052f,.025f):Slate);
                EdgeBox(Left,668,142,44,Selected?Brass:Edge);
                Icon(SiteGlyphs[N],Left+16,690,19,Ink);
                Text(ShortNames[N],Left+30,690,Colony.Site==N?60:80,14,Ink);
                const bool Can=FrontierBase::Construction(Colony,N).Gate==EGate::Ready;
                if(Colony.Site==N)
                {
                    Text(Countdown,Left+93,690,46,13,Brass,1);
                    BaseBar(Left,708,142,4,Colony.Duration-Colony.Remaining,Colony.Duration,Brass);
                }
                else if(!Level && !Can) Icon(I::Lock,Left+126,690,15,Fog);
                else Text(Level?FString::Printf(TEXT("%02d"),Level):TEXT("+"),Left+115,690,21,14,Can?Gold:Ice,1);
            }
            const int32 After=FMath::Min(20,Before+1);
            const FString Name=Site==4?ShortNames[4]:SiteNames[Site];
            const FString LevelTag=bCapped?TEXT("20   /   MAX"):FString::Printf(TEXT("%02d   →   %02d"),Before,After);
            FString Keys[3],Values[3];
            auto Pair=[](int32 Now,int32 Future)
            {
                return Now==Future?FString::FromInt(Now):FString::Printf(TEXT("%d → %d"),Now,Future);
            };
            auto Info=[&](int32 LineNo,const FString& Title,const FString& Value)
            {
                Keys[LineNo]=Title;
                Values[LineNo]=Value;
            };
            const FString Services[]={L(TEXT("WSKAŻ NAJNIŻSZY POZIOM"),TEXT("FIND LOWEST LEVEL")),
                L(TEXT("DOSTAWY"),TEXT("DELIVERIES")),L(TEXT("EKWIPUNEK I WARSZTAT"),TEXT("GEAR & WORKSHOP")),
                L(TEXT("BESTIARIUSZ"),TEXT("BESTIARY")),L(TEXT("BADANIA"),TEXT("RESEARCH")),L(TEXT("OBRONA"),TEXT("DEFENSE"))};
            if(Site==0)
            {
                int32 Count=0;
                for(int32 Level:Colony.Levels) Count+=int32(Level>0);
                Info(0,L(TEXT("Limit poziomu"),TEXT("Level cap")),Pair(Before,After));
                Info(1,L(TEXT("Po rozbudowie"),TEXT("Next unlock")),Before<5?ShortNames[Before+1]:L(TEXT("Pełny dostęp"),TEXT("All unlocked")));
                Info(2,L(TEXT("Zabudowa"),TEXT("Sites developed")),FString::Printf(TEXT("%d / 6"),Count));
            }
            else if(Site==1)
            {
                Info(0,L(TEXT("Pojemność"),TEXT("Capacity")),Pair(FrontierBase::Capacity(Before),FrontierBase::Capacity(After)));
                Info(1,L(TEXT("Zajęte miejsca"),TEXT("Slots used")),FString::Printf(TEXT("%lld / %d"),int64(Career.StorageUsed()),FrontierBase::Capacity(Before)));
                Info(2,L(TEXT("Maks. pojemność"),TEXT("Max capacity")),TEXT("600"));
            }
            else if(Site==2)
            {
                Info(0,L(TEXT("Warsztat"),TEXT("Workshop")),L(TEXT("Broń i pancerze"),TEXT("Weapons & armor")));
                Info(1,L(TEXT("Dodatki"),TEXT("Attachments")),TEXT("1  /  3  /  6"));
                Info(2,L(TEXT("Malowanie"),TEXT("Liveries")),TEXT("1  /  4  /  8  /  12  /  16"));
            }
            else if(Site==3)
            {
                const auto& Scan=Data.Maps[D.BaseScanMap-1];
                Info(0,L(TEXT("Sektor"),TEXT("Sector")),Before?(EN?Scan.NameEN:Scan.Name):L(TEXT("Skan od poz. 1"),TEXT("Scan at lv 1")));
                Info(1,L(TEXT("Dowódca"),TEXT("Commander")),Before>=3?(EN?Scan.BossEN:Scan.Boss):L(TEXT("Identyfikacja od poz. 3"),TEXT("Identify at lv 3")));
                Info(2,L(TEXT("HP / Pancerz solo"),TEXT("Solo HP / Armor")),Before>=6?FString::Printf(TEXT("%.0f / %.0f"),Scan.HP,Scan.Armor):
                    L(TEXT("Analiza od poz. 6"),TEXT("Analysis at lv 6")));
            }
            else if(Site==4)
            {
                Info(0,L(TEXT("Projekty na klasę"),TEXT("Projects per class")),TEXT("6"));
                Info(1,L(TEXT("Pierwsze badania"),TEXT("Research unlocks")),TEXT("1  /  4  /  8"));
                Info(2,L(TEXT("Rangi badań"),TEXT("Research ranks")),TEXT("I   /   II   /   III"));
            }
            else
            {
                const auto Now=FrontierBase::Fort(Colony.Levels[0],Before);
                const auto Future=FrontierBase::Fort(Colony.Levels[0],After);
                Info(0,L(TEXT("Wytrzymałość"),TEXT("Wall HP")),Pair(Now.Health,Future.Health));
                Info(1,L(TEXT("Pancerz / Obrona"),TEXT("Armor / Defense")),Pair(Now.Armor,Future.Armor)+TEXT("   /   ")+Pair(Now.Defense,Future.Defense)+TEXT("%"));
                Info(2,L(TEXT("Działa / Atak"),TEXT("Guns / Attack")),Pair(Now.Guns,Future.Guns)+TEXT("   /   ")+Pair(Now.Attack,Future.Attack));
            }
            const bool Scanning=Site==3 && Before;
            const bool Online=Before && (!Scanning || Before>=3);
            const FString Caption=Online?Services[Site]:Scanning?(Data.Maps[D.BaseScanMap-1].bIndoor?
                L(TEXT("OBIEKT ZAMKNIĘTY"),TEXT("INDOORS")):L(TEXT("TEREN OTWARTY"),TEXT("OUTDOORS"))):
                L(TEXT("DOSTĘP PO BUDOWIE"),TEXT("BUILD TO UNLOCK"));
            FString Reason;
            if(Bill.Gate==EGate::Missing) Reason=FString::Printf(TEXT("%s  ·  %s %d"),*ShortNames[Bill.Needed],EN?TEXT("Required lv"):TEXT("Wymagany poz."),Bill.Minimum);
            else if(Bill.Gate==EGate::Funds) Reason=L(TEXT("Brakuje zasobów"),TEXT("Insufficient resources"));
            else if(!bCapped) Reason=L(TEXT("Wszystkie wymagania spełnione"),TEXT("All requirements met"));
            if(bDeployLock) Reason=L(TEXT("Zakończ obronę i odbierz nagrodę"),TEXT("Finish the raid and claim the reward"));
            if(!bBaseEditable) Reason=ReadOnly;
            if(D.BaseStatus<0) Reason=CommitError;
            if(HasJob && bBaseEditable)
                Reason=Colony.Remaining?ShortNames[Colony.Site]+TEXT("   ·   ")+Countdown:
                    L(TEXT("Oczekiwanie na zapis"),TEXT("Waiting for save"));
            else if(D.BaseStatus>0 && Reason.IsEmpty()) Reason=L(TEXT("Zapisano"),TEXT("Saved"));
            const bool Ready=bBaseEditable && !bDeployLock && !HasJob && Bill.Gate==EGate::Ready;
            const FString Label=Here?L(TEXT("W BUDOWIE"),TEXT("IN PROGRESS")):bCapped?TEXT("MAX"):
                HasJob?L(TEXT("EKIPA ZAJĘTA"),TEXT("CREW BUSY")):
                (Before>=2?L(TEXT("ROZBUDUJ"),TEXT("UPGRADE")):L(TEXT("ODBUDUJ"),TEXT("RESTORE")))+TEXT("   ·   ")+Timer(Bill.Seconds);
            const FString CostHeader=Here?L(TEXT("OPŁACONO"),TEXT("PAID")):L(TEXT("KOSZT   /   ZAPAS"),TEXT("COST   /   STOCK"));
            const FString LimitText=L(TEXT("Maksymalny poziom"),TEXT("Maximum level reached"));
            auto Costs=[&](float Left,float Y0,float Wide,float Row)
            {
                if(bCapped) Text(LimitText,Left,Y0+Row*2,Wide,16,Aqua,.5f);
                if(Here)
                {
                    Text(L(TEXT("Pozostały czas"),TEXT("Remaining time")),Left,Y0+Row,Wide,15,Ice,.5f);
                    Text(Countdown,Left,Y0+Row*2.35f,Wide,24,Brass,.5f);
                    BaseBar(Left,Y0+Row*3.4f,Wide,5,Colony.Duration-Colony.Remaining,Colony.Duration,Brass);
                    Text(L(TEXT("Prace trwają również poza grą."),TEXT("Work continues while offline.")),Left,Y0+Row*4.6f,Wide,14,Ice,.5f);
                    return;
                }
                if(!bCapped && !Bill.Credits && !Bill.Total)
                    Text(L(TEXT("Pomoc kolonii   ·   Bez opłat"),TEXT("Colony relief   ·   Free")),Left,Y0+Row*2,Wide,15,Aqua,.5f);
                for(int32 N=6,LineNo=0;N>=0;--N)
                {
                    const int32 Price=N==6?Bill.Credits:Bill.Units[N], Have=N==6?Colony.Credits:Colony.Stock[N];
                    if(!Price) continue;
                    const float YPos=Y0+LineNo++*Row;
                    Text(N==6?L(TEXT("Kredyty"),TEXT("Credits")):Supplies[N],Left,YPos,Wide*.41f,15,White,0,false);
                    Text(FString::Printf(TEXT("%d  /  %d"),Price,Have),Left+Wide*.42f,YPos,Wide*.58f,15,Price>Have?Signal:Brass,1);
                }
            };
            auto Status=[&](float Left,float Y0,float Wide)
            {
                Text(Reason,Left,Y0,Wide,14,D.BaseStatus<0?Signal:Ready?Aqua:Brass,.5f);
            };
            auto Service=[&](float Left,float Y0,float Wide)
            {
                const float Step=Scanning?54.f:0.f;
                if(Scanning)
                {
                    Button(A::BaseScan,TEXT("‹"),Left,Y0,48,50,false,false,-1);
                    Button(A::BaseScan,TEXT("›"),Left+Wide-48,Y0,48,50,false,false,1);
                }
                Button(Online?A::BaseService:A::None,Caption,Left+Step,Y0,Wide-2*Step,50,false,Online,Site);
            };
            const float Rail=RailX+15,Wide=258;
            Box(RailX,Roof,288,619,Slate);
            Box(RailX,Roof,1,619,Edge);
            Icon(SiteGlyphs[Site],Rail+16,124,27,Brass);
            Text(Name,Rail+42,124,Wide-43,21,White);
            Text(L(TEXT("POZIOM"),TEXT("LEVEL")),Rail,159,115,14,Fog);
            Text(LevelTag,Rail+115,159,Wide-115,18,Brass,1);
            BaseBar(Rail,179,Wide,3,Before,20,Brass);
            for(int32 N=0;N<3;++N)
            {
                Text(Keys[N],Rail,200+N*42,Wide,13,Ice,0,false);
                Text(Values[N],Rail,219+N*42,Wide,16,White);
            }
            Service(Rail,320,Wide);
            if(!bCapped)
            {
                Text(Here?L(TEXT("BUDOWA"),TEXT("BUILDING")):Timer(Bill.Seconds),Rail,392,103,13,Ice);
                Text(CostHeader,Rail+110,392,Wide-110,13,Ice,1);
            }
            else Text(L(TEXT("STAN KOLONII"),TEXT("COLONY STATUS")),Rail,392,Wide,13,Ice);
            Box(Rail,407,Wide,1,Edge);
            if(!bCapped) Costs(Rail,425,Wide,21);
            else for(int32 N=0;N<6;++N)
            {
                const float StatY=427+24*N;
                Text(ShortNames[N],Rail,StatY,113,14,Site==N?Brass:White);
                BaseBar(Rail+126,StatY-2,96,4,Colony.Levels[N],20,Site==N?Brass:Aqua);
                Text(FString::FromInt(Colony.Levels[N]),Rail+228,StatY,32,14,Ice,1);
            }
            Status(Rail,574,Wide);
            if(!bCapped) Button(Ready?A::Develop:A::None,Label,Rail,597,Wide,52,Ready,false,Before);
            else Text(LimitText,Rail,621,Wide,16,Brass,.5f);
            Button(A::BaseSite,L(TEXT("SZCZEGÓŁY"),TEXT("DETAILS")),Rail,658,Wide,48,false,false,Site);
            if(D.bSiteOpen)
            {
                // Rebuild input from the modal alone. The visible backdrop never receives taps.
                D.Targets.Reset();
                const FString Purpose[]={
                    L(TEXT("Rozbuduj centralę, aby odblokować obiekty i podnieść limit ich poziomu."),TEXT("Expand command to unlock facilities and raise their level cap.")),
                    L(TEXT("Zwiększ pojemność magazynu i odbieraj oczekujące dostawy."),TEXT("Expand storage and collect pending deliveries.")),
                    L(TEXT("Zmieniaj uzbrojenie, montuj dodatki i personalizuj pancerz."),TEXT("Equip weapons, fit attachments and customize your armor.")),
                    L(TEXT("Skanuj sektory, aby poznać siłę i opancerzenie dowódców."),TEXT("Scan sectors to reveal enemy commanders and their defenses.")),
                    L(TEXT("Prowadź badania i rozwijaj technologie dla każdej klasy."),TEXT("Research and develop technologies for each class.")),
                    L(TEXT("Wzmocnij linię obrony i dowódź załogą podczas kolejnych fal ataku."),TEXT("Fortify the perimeter and lead your crew through waves of attacks."))};
                constexpr float Left=372,Right=1068;
                Box(-X/S,-Y/S,W/S,H/S,FLinearColor(.001f,.002f,.004f,.39f));
                Box(Left,164,Right-Left,482,FLinearColor(.003f,.011f,.023f,.90f));
                EdgeBox(Left,164,Right-Left,482,Edge);
                Box(Left,164,114,3,Brass);
                Icon(SiteGlyphs[Site],425,214,44,Brass);
                Text(Name,469,214,315,27,White);
                Text(LevelTag,798,214,157,20,Brass,1);
                Button(A::BaseClose,TEXT("×"),990,186,54,52);
                Text(Purpose[Site],405,267,630,17,White,0,false);
                Box(405,294,630,1,Edge);
                Box(719,316,1,184,Edge);
                for(int32 N=0;N<3;++N)
                {
                    Text(Keys[N],405,323+N*64,292,15,Ice,0,false);
                    Text(Values[N],405,349+N*64,292,19,White);
                }
                Text(bCapped?L(TEXT("ROZBUDOWA"),TEXT("CONSTRUCTION")):CostHeader,743,323,292,15,Ice,1);
                if(!bCapped && !Here) Text(Timer(Bill.Seconds),743,323,96,15,Brass);
                Costs(743,354,292,23);
                Box(405,517,630,1,Edge);
                Status(405,543,630);
                Service(405,566,302);
                Button(Ready?A::Develop:A::None,Label,733,566,302,50,Ready,false,Before);
                Hit(A::BaseClose,1,-Margin,0,1440+2*Margin,163);
                Hit(A::BaseClose,2,-Margin,647,1440+2*Margin,163);
                Hit(A::BaseClose,3,-Margin,164,371+Margin,482);
                Hit(A::BaseClose,4,1069,164,371+Margin,482);
            }
            return;
