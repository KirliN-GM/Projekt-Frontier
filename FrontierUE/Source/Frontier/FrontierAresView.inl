            if(!D.Ares) D.Ares=MakeShared<FrontierDeck::FAres>();
            auto& District=*D.Ares;
            auto* Texture=District.Render(Pilot,Colony,Site,D.BaseYaw,D.BaseZoom);
            BasePanel(35,179,900,440);
            Hit(A::BaseOrbit,0,35,179,900,440);
            if(Texture) DrawTexture(Texture,X+35*S,Y+179*S,900*S,440*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
            else Text(L(TEXT("Brak obrazu kolonii"),TEXT("Colony feed unavailable")),35,399,900,20,Signal,.5f);
            EdgeBox(35,179,900,440,Edge);
            constexpr float CameraLeft=872;
            const int32 Ops[]={1,-1,2,-2,0};
            const FString Symbols[]={TEXT("+"),TEXT("−"),TEXT("›"),TEXT("‹"),TEXT("1×")};
            for(int32 N=0;N<5;++N)
                Button(A::BaseCamera,Symbols[N],CameraLeft,192+N*57,50,51,false,false,Ops[N]);
            TArray<FVector2D,TInlineAllocator<6>> Pins;
            for(int32 Step=0;Texture && Step<6;++Step)
            {
                const int32 N=(Site+Step)%6;
                if(D.BaseZoom>=1.55f && N==Site) continue;
                FVector2D Place=District.Markers[N]+FVector2D(35,179);
                if(D.BaseZoom<=1.f) Place.Y=FMath::Clamp(Place.Y,209.,581.);
                const float PX=Place.X,PY=Place.Y;
                if(PX<64 || PY<209 || PX>906 || PY>581 || (PX>841 && PY<506)) continue;
                if(Pins.ContainsByPredicate([&](FVector2D Used)
                    {return FMath::Abs(PX-Used.X)<54 && FMath::Abs(PY-Used.Y)<61;})) continue;
                Pins.Add(Place);
                const bool Selected=Site==N;
                const auto Ink=Selected?Gold:Colony.Levels[N]?Aqua:White;
                const bool Hot=Hit(A::BaseSite,N,PX-24,PY-24,48,48);
                Box(PX-18,PY-18,36,36,Hot?Active:Panel);
                EdgeBox(PX-18,PY-18,36,36,Ink);
                Icon(SiteGlyphs[N],PX,PY,26,Ink);
                Box(PX-1,PY+18,2,12,Ink);
                Box(PX-3,PY+29,6,3,Ink);
            }
            const FString ShortNames[]={SiteNames[0],SiteNames[1],SiteNames[2],L(TEXT("Radar"),TEXT("Radar")),
                L(TEXT("Laboratorium"),TEXT("Laboratory")),L(TEXT("Mury"),TEXT("Walls"))};
            for(int32 N=0;N<6;++N)
            {
                const float Left=35+N*151;
                const bool Selected=Site==N;
                const int32 Level=Colony.Levels[N];
                const bool Hot=Button(A::BaseSite,TEXT(""),Left,627,145,67,false,Selected,N);
                const auto Ink=Hot || Selected?Aqua:Level?White:Ice;
                Text(ShortNames[N],Left+6,647,133,15,Ink,.5f);
                const bool Can=FrontierBase::Construction(Colony,N).Gate==EGate::Ready;
                Text(Level?FString::Printf(TEXT("%s %02d"),EN?TEXT("LV"):TEXT("POZ."),Level):
                    Can?L(TEXT("BUDUJ"),TEXT("BUILD")):L(TEXT("PLAC"),TEXT("PLOT")),Left+9,672,127,13,Can?Gold:Ice,.5f);
                BaseBar(Left+7,688,131,3,Level,20,Selected?Gold:Aqua);
            }
            BasePanel(949,179,456,515);
            const int32 After=FMath::Min(20,Before+1);
            Text(Site==4?ShortNames[4]:SiteNames[Site],969,209,291,22,White);
            Text(bCapped?TEXT("MAX"):FString::Printf(TEXT("%s %d → %d"),EN?TEXT("LV"):TEXT("POZ."),Before,After),
                1264,209,118,16,Gold,1);
            Box(969,233,413,1,Edge);
            auto Pair=[](int32 Now,int32 Future)
            {
                return Now==Future?FString::FromInt(Now):FString::Printf(TEXT("%d → %d"),Now,Future);
            };
            auto Info=[&](int32 LineNo,const FString& Title,const FString& Value)
            {
                Text(Title,970,254+LineNo*27,168,15,Ice,0,false);
                Text(Value,1143,254+LineNo*27,239,16,White,1);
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
            if(Scanning)
            {
                Button(A::BaseScan,TEXT("‹"),969,329,56,48,false,false,-1);
                Button(A::BaseScan,TEXT("›"),1326,329,56,48,false,false,1);
            }
            const bool Online=Before && (!Scanning || Before>=3);
            const FString Caption=Online?Services[Site]:Scanning?(Data.Maps[D.BaseScanMap-1].bIndoor?
                L(TEXT("OBIEKT ZAMKNIĘTY"),TEXT("INDOORS")):L(TEXT("TEREN OTWARTY"),TEXT("OUTDOORS"))):
                L(TEXT("DOSTĘP PO BUDOWIE"),TEXT("BUILD TO UNLOCK"));
            Button(Online?A::BaseService:A::None,Caption,Scanning?1032:969,329,Scanning?287:413,48,false,Online,Site);
            Text(L(TEXT("ROZBUDOWA"),TEXT("CONSTRUCTION")),969,400,198,13,Ice);
            Text(L(TEXT("KOSZT   /   ZAPAS"),TEXT("COST   /   STOCK")),1176,400,206,13,Ice,1);
            Box(969,415,413,1,Edge);
            int32 LineNo=0;
            for(int32 N=6;N>=0;--N)
            {
                const int32 Price=N==6?Bill.Credits:Bill.Units[N], Have=N==6?Colony.Credits:Colony.Stock[N];
                if(!Price) continue;
                const float YPos=430+LineNo++*20;
                Text(N==6?L(TEXT("Kredyty"),TEXT("Credits")):Supplies[N],969,YPos,185,15,White,0,false);
                Text(FString::Printf(TEXT("%d   /   %d"),Price,Have),1160,YPos,222,15,Price>Have?Signal:Gold,1);
            }
            if(bCapped) Text(L(TEXT("Osiągnięto maksymalny poziom"),TEXT("Maximum level reached")),969,482,413,16,Aqua,.5f);
            FString Reason;
            if(Bill.Gate==EGate::Missing) Reason=FString::Printf(TEXT("%s %s %d"),*L(TEXT("Wymaga"),TEXT("Requires")),*ShortNames[Bill.Needed],Bill.Minimum);
            else if(Bill.Gate==EGate::Funds) Reason=L(TEXT("Brakuje zasobów"),TEXT("Insufficient resources"));
            else if(!bCapped) Reason=L(TEXT("Wszystkie wymagania spełnione"),TEXT("All requirements met"));
            if(bDeployLock) Reason=L(TEXT("Zakończ obronę i odbierz nagrodę"),TEXT("Finish the raid and claim the reward"));
            if(!bBaseEditable) Reason=ReadOnly;
            if(D.BaseStatus<0) Reason=CommitError;
            if(District.IsBuilding()) Reason=L(TEXT("Montaż w toku"),TEXT("Assembly in progress"));
            else if(D.BaseStatus>0) Reason=L(TEXT("Zapisano.  "),TEXT("Saved.  "))+Reason;
            const bool Ready=bBaseEditable && !bDeployLock && !District.IsBuilding() && Bill.Gate==EGate::Ready;
            Text(Reason,965,582,421,15,D.BaseStatus<0?Signal:Ready?Aqua:Gold,.5f);
            const FString Label=District.IsBuilding()?L(TEXT("MONTAŻ"),TEXT("ASSEMBLING")):bCapped?TEXT("MAX"):
                Before?L(TEXT("ROZBUDUJ"),TEXT("UPGRADE")):L(TEXT("WYBUDUJ"),TEXT("BUILD"));
            Button(Ready?A::Develop:A::None,Label,969,606,413,65,Ready,false,Before);
            return;
