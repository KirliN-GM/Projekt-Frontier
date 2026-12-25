    if (D.Page==P::Base)
    {
        using FrontierBase::EGate;
        const auto Colony=Career.GetColony();
        const auto& Assault=D.Raid;
        const bool bBaseEditable=!D.bPaused && !Career.IsReadOnly();
        const bool bStudy=D.BaseTab==1, bRaid=D.BaseTab==2;
        const FLinearColor Signal(1,.17f,.11f);
        const FString BaseTabs[]={L(TEXT("ROZBUDOWA"),TEXT("CONSTRUCTION")),L(TEXT("BADANIA"),TEXT("RESEARCH")),
            L(TEXT("OBRONA"),TEXT("DEFENSE"))};
        auto BasePanel=[&](float x,float y,float w,float h)
        {
            Box(x,y,w,h,Panel);
            EdgeBox(x,y,w,h,Edge);
            Box(x,y,58,3,Aqua);
        };
        auto BaseBar=[&](float x,float y,float w,float h,int Amount,int Limit,FLinearColor Color)
        {
            Box(x,y,w,h,Edge);
            if (Amount>0 && Limit>0) Box(x,y,w*FMath::Min(1.f,float(Amount)/Limit),h,Color);
        };
        auto BaseValue=[&](const FString& Key,const FString& Value,float y)
        {
            Text(Key,402,y,220,15,Ice,0,false);
            Text(Value,627,y,265,16,White,1);
        };
        Box(35,104,1370,60,Panel);
        Icon(I::Base,68,134,30,Aqua);
        Text(L(TEXT("BAZA ARES"),TEXT("ARES BASE")),97,134,209,22,White);
        for (int32 N=0;N<3;++N)
            Button(A::BaseTab,BaseTabs[N],321+N*191,104,183,60,false,D.BaseTab==N,N);
        Text(L(TEXT("KREDYTY"),TEXT("CREDITS")),927,121,207,12,Ice,1);
        Text(FString::FromInt(Colony.Credits),927,145,207,18,Gold,1);
        Box(1158,113,1,42,Edge);
        Text(L(TEXT("MATERIAŁY"),TEXT("MATERIALS")),1177,121,203,12,Ice,1);
        Text(FString::Printf(TEXT("%lld"),Colony.Total()),1177,145,203,18,Aqua,1);

        const FString ReadOnly=D.bPaused?L(TEXT("Dostępne po powrocie do menu"),TEXT("Available in the main menu")):
            L(TEXT("Kariera tylko do odczytu"),TEXT("Read-only career"));
        const FString CommitError=L(TEXT("Nie zapisano zmian. Sprawdź stan kariery."),TEXT("Changes not saved. Check your career."));
        if (bRaid)
        {
            const bool bRunning=!Assault.Done();
            const bool bClaim=Assault.Won() && !Assault.Paid;
            const bool bAccess=Colony.Levels[0]>=5 && Colony.Levels[5]>0;
            const bool bStarted=Assault.Number!=0;
            const auto WallStats=bStarted?Assault.Stats:FrontierBase::Fort(Colony.Levels[0],Colony.Levels[5]);
            const int32 Remaining=bStarted?Assault.Health:WallStats.Health;
            BasePanel(35,179,882,515);
            BasePanel(931,179,474,515);
            Text(L(TEXT("OBRONA PERYMETRU"),TEXT("PERIMETER DEFENSE")),58,214,476,21,White);
            Text(FString::Printf(TEXT("%s %d / 3"),*L(TEXT("FALA"),TEXT("WAVE")),Assault.Wave),565,214,324,16,Aqua,1);
            Text(L(TEXT("Wybierz cel dla dział. Zniszcz 9 jednostek, zanim przebiją się przez mur."),
                TEXT("Tap a lane to direct the guns. Destroy all 9 units before they breach the wall.")),58,249,835,15,Ice,0,false);
            const FString EnemyTypes[]={L(TEXT("SZTURMOWIEC"),TEXT("ASSAULT")),L(TEXT("CZOŁG"),TEXT("TANK")),
                L(TEXT("ZWIADOWCA"),TEXT("SCOUT"))};
            for (int32 N=0;N<3;++N)
            {
                const auto& Unit=Assault.Lane[N];
                const bool bAlive=Unit.HP>0 && bRunning;
                const bool bTargeted=bAlive && Assault.Target==N;
                const float Left=57+N*281;
                const bool Hot=Button(bAlive && bBaseEditable?A::RaidLane:A::None,TEXT(""),Left,279,270,205,false,bTargeted,N);
                Icon(I::Beast,Left+135,318,44,bTargeted?Gold:bAlive?White:Faded);
                Text(EnemyTypes[N],Left+12,364,246,16,Hot || bTargeted?Aqua:White,.5f);
                Text(FString::Printf(TEXT("%d / %d HP"),Unit.HP,Unit.Life),Left+12,394,246,14,Ice,.5f);
                BaseBar(Left+18,416,234,7,Unit.HP,Unit.Life,Signal);
                const FString Contact=bAlive?FString::Printf(TEXT("%s %.1f s"),*L(TEXT("Atak za"),TEXT("Attack in")),Unit.Timer*.05):
                    !bStarted?L(TEXT("Oczekiwanie"),TEXT("Standing by")):
                    Unit.HP>0?L(TEXT("Przełamanie"),TEXT("Breach")):L(TEXT("Zniszczono"),TEXT("Eliminated"));
                Text(Contact,Left+12,455,246,15,bTargeted?Gold:Ice,.5f);
            }
            Text(L(TEXT("WYTRZYMAŁOŚĆ MURU"),TEXT("WALL INTEGRITY")),58,518,408,15,Ice);
            Text(FString::Printf(TEXT("%d / %d HP"),Remaining,WallStats.Health),486,518,403,17,White,1);
            BaseBar(58,541,832,12,Remaining,WallStats.Health,Remaining*3<WallStats.Health?Signal:Aqua);
            const FString Abilities[]={L(TEXT("SZYBKI OGIEŃ"),TEXT("OVERDRIVE")),L(TEXT("TARCZA"),TEXT("SHIELD")),
                L(TEXT("NAPRAWA"),TEXT("REPAIR"))};
            const A Commands[]={A::RaidBoost,A::RaidShield,A::RaidRepair};
            const int32 Delays[]={Assault.Boost,Assault.Shield,0};
            const bool bAvailable[]={Assault.Fighting() && !Assault.Boost,Assault.Fighting() && !Assault.Shield,
                bRunning && !Assault.Repaired && Remaining<WallStats.Health};
            for (int32 N=0;N<3;++N)
            {
                const bool bLit=N==0?Assault.Boosted():N==1 && Assault.Guarded();
                const bool bCan=bAvailable[N] && bBaseEditable;
                const float Left=57+N*281;
                Button(bCan?Commands[N]:A::None,TEXT(""),Left,578,270,91,false,bLit && bRunning);
                Text(Abilities[N],Left+10,606,250,16,bCan?White:bLit && bRunning?Aqua:Faded,.5f);
                const FString Mode=!bRunning?TEXT(""):bLit?L(TEXT("AKTYWNE"),TEXT("ACTIVE")):
                    Delays[N]?FString::Printf(TEXT("%.1f s"),Delays[N]*.05):
                    (N==2 && Assault.Repaired)?L(TEXT("Wykorzystano"),TEXT("Used")):N==2?TEXT("+25% HP"):
                    N==0?TEXT("x2 / 4 s"):TEXT("2.5 s");
                Text(Mode,Left+10,642,250,14,Ice,.5f);
            }
            const FString Headline=Assault.Won()?L(TEXT("BAZA OCALONA"),TEXT("BASE SECURED")):
                bRunning?L(TEXT("TRWA ATAK"),TEXT("UNDER ATTACK")):
                bStarted?L(TEXT("MUR PRZEŁAMANY"),TEXT("WALL BREACHED")):L(TEXT("NAJAZD"),TEXT("RAID"));
            Text(Headline,958,220,420,22,White);
            Row(L(TEXT("Odparte najazdy"),TEXT("Raids repelled")),FString::FromInt(Colony.Wins),958,271,420);
            Row(L(TEXT("Działa / Atak"),TEXT("Guns / Attack")),FString::Printf(TEXT("%d / %d"),WallStats.Guns,WallStats.Attack),958,326,420);
            Row(L(TEXT("Pancerz / Obrona"),TEXT("Armor / Defense")),FString::Printf(TEXT("%d / %d%%"),WallStats.Armor,WallStats.Defense),958,381,420);
            Row(L(TEXT("Zniszczone cele"),TEXT("Targets down")),FString::Printf(TEXT("%d / 9"),Assault.Destroyed),958,436,420);
            Text(L(TEXT("NAGRODA"),TEXT("REWARD")),958,488,422,13,Gold);
            const int32 LockHQ=bStarted?Assault.HQ:Colony.Levels[0], LockedWall=bStarted?Assault.Walls:Colony.Levels[5];
            const FString Reward=FString::Printf(TEXT("%d CR   /   %d %s   /   %d %s   /   %d %s"),
                70+7*LockHQ+5*LockedWall,3+LockedWall/4,*L(TEXT("złomu"),TEXT("scrap")),1+LockedWall/6,
                *L(TEXT("stopów"),TEXT("alloys")),int32(LockedWall>=10),*L(TEXT("obwodów"),TEXT("circuits")));
            Text(bAccess?Reward:TEXT("—"),958,520,422,16,White);
            const FString Hint=!bBaseEditable?ReadOnly:D.BaseStatus<0?CommitError:!bAccess?
                L(TEXT("Wymaga centrali 5 i fortyfikacji 1"),TEXT("Requires command 5 and fortifications 1")):
                bClaim?L(TEXT("Odbierz przed wyjściem z menu"),TEXT("Claim before leaving the menu")):
                Assault.Paid?L(TEXT("Nagroda odebrana"),TEXT("Reward collected")):
                bRunning?L(TEXT("Zmiana zakładki wstrzyma walkę"),TEXT("Switching tabs pauses the raid")):
                L(TEXT("Naprawa raz na najazd"),TEXT("One repair per raid"));
            Text(Hint,956,569,424,15,D.BaseStatus<0?Signal:Ice,.5f,false);
            const bool bGo=bAccess && bBaseEditable && !bRunning;
            const FString Call=bClaim?L(TEXT("ODBIERZ"),TEXT("CLAIM")):Assault.Rest?
                L(TEXT("KOLEJNA FALA"),TEXT("NEXT WAVE")):bRunning?L(TEXT("WALKA"),TEXT("IN COMBAT")):
                L(TEXT("ROZPOCZNIJ OBRONĘ"),TEXT("START DEFENSE"));
            Button(bGo?(bClaim?A::RaidClaim:A::RaidStart):A::None,Call,955,602,425,66,bGo,false,Assault.Number);
            return;
        }

        const FString SiteNames[]={L(TEXT("Centrala"),TEXT("Command")),L(TEXT("Magazyn"),TEXT("Warehouse")),
            L(TEXT("Zbrojownia"),TEXT("Armory")),L(TEXT("Radar gildii"),TEXT("Guild radar")),
            L(TEXT("Technologia"),TEXT("Technology")),L(TEXT("Fortyfikacje"),TEXT("Fortifications"))};
        const I SiteGlyphs[]={I::Base,I::Crate,I::Weapon,I::Orbit,I::Settings,I::Shield};
        const FString Supplies[]={L(TEXT("Złom"),TEXT("Scrap")),L(TEXT("Stopy"),TEXT("Alloys")),
            L(TEXT("Obwody"),TEXT("Circuits")),L(TEXT("Rdzenie"),TEXT("Cores")),
            L(TEXT("Kryształy"),TEXT("Crystals")),L(TEXT("Antymateria"),TEXT("Antimatter"))};
        const int32 Site=D.BaseSite, ResearchRole=D.BaseRole, NodeId=D.BaseSlot;
        const int32 BuildMask=Career.ForRole(ResearchRole).Talents;
        const int32 Studied=Colony.Research[ResearchRole];
        const int32 Before=bStudy?FrontierBase::Rank(Studied,NodeId):Colony.Levels[Site];
        const auto Bill=bStudy?FrontierBase::Laboratory(Colony,ResearchRole,NodeId,BuildMask):FrontierBase::Construction(Colony,Site);
        const bool bCapped=Bill.Gate==EGate::Maximum;
        const bool bDeployLock=!bStudy && (Site==0 || Site==5) && (!Assault.Done() || (Assault.Won() && !Assault.Paid));
        FString InvoiceTitle, PreviousStudy;
        BasePanel(35,179,330,515);
        BasePanel(379,179,538,515);
        BasePanel(931,179,474,515);
        Text(bStudy?L(TEXT("KLASY"),TEXT("CLASSES")):L(TEXT("BUDYNKI"),TEXT("FACILITIES")),56,212,285,18,White);
        for (int32 N=0;N<(bStudy?Data.Classes.Num():6);++N)
        {
            const float Pos=244+N*73;
            const float Span=63;
            const bool bMarked=N==(bStudy?ResearchRole:Site);
            const bool Hot=Button(bStudy?A::BaseRole:A::BaseSite,TEXT(""),51,Pos,298,Span,false,bMarked,N);
            const FString Title=bStudy?(EN?Data.Classes[N].NameEN:Data.Classes[N].Name):SiteNames[N];
            const FLinearColor Ink=Hot || bMarked?Aqua:White;
            Icon(bStudy?I::Pilot:SiteGlyphs[N],83,Pos+Span*.5f,28,Ink);
            Text(Title,109,Pos+Span*.5f-7,167,16,Ink);
            int32 TotalRanks=0;
            if (bStudy)
                for (int32 K=0;K<6;++K) TotalRanks+=FrontierBase::Rank(Colony.Research[N],K);
            else TotalRanks=Colony.Levels[N];
            Text(FString::Printf(TEXT("%d/%d"),TotalRanks,bStudy?18:20),277,Pos+Span*.5f-7,58,14,Ice,1);
            BaseBar(109,Pos+Span*.5f+12,226,4,TotalRanks,bStudy?18:20,Aqua);
        }
        if (bStudy)
        {
            const FString Projects[]={
                L(TEXT("Lekki krok"),TEXT("Light feet")),
                L(TEXT("Kamizelka"),TEXT("Flak vest")),
                L(TEXT("Długi cień"),TEXT("Long shadow")),
                L(TEXT("Celny strzał"),TEXT("Deadeye")),
                L(TEXT("Krótka seria"),TEXT("Short burst")),
                L(TEXT("Zniknięcie"),TEXT("Vanish")),
                L(TEXT("Szybki zamek"),TEXT("Rapid bolt")),
                L(TEXT("Pełny płaszcz"),TEXT("Full jacket")),
                L(TEXT("Drugi oddech"),TEXT("Second wind")),
                L(TEXT("Kondycja"),TEXT("Conditioning")),
                L(TEXT("Twarda stal"),TEXT("Hardened steel")),
                L(TEXT("Zryw"),TEXT("Surge")),
                L(TEXT("Witalność"),TEXT("Vitality")),
                L(TEXT("Szybka pomoc"),TEXT("First response")),
                L(TEXT("Intensywna opieka"),TEXT("Intensive care")),
                L(TEXT("Ewakuacja"),TEXT("Evacuation")),
                L(TEXT("Osłona"),TEXT("Cover")),
                L(TEXT("Ogień osłonowy"),TEXT("Covering fire")),
                L(TEXT("Kompozyt"),TEXT("Composite")),
                L(TEXT("Egzoszkielet"),TEXT("Exoskeleton")),
                L(TEXT("Serwis drona"),TEXT("Drone service")),
                L(TEXT("Wzmacniacz"),TEXT("Amplifier")),
                L(TEXT("Chłodzenie"),TEXT("Cooling")),
                L(TEXT("Akumulator"),TEXT("Battery")),
                L(TEXT("Płyty czołowe"),TEXT("Front plating")),
                L(TEXT("Siłowniki"),TEXT("Actuators")),
                L(TEXT("Taran"),TEXT("Ram")),
                L(TEXT("Wytrzymałość"),TEXT("Endurance")),
                L(TEXT("Napęd luf"),TEXT("Barrel drive")),
                L(TEXT("Ciężki kaliber"),TEXT("Heavy caliber")),
                L(TEXT("Stalowy krok"),TEXT("Steel stride")),
                L(TEXT("Grodź"),TEXT("Bulkhead")),
                L(TEXT("Oblężenie"),TEXT("Siege")),
                L(TEXT("Kartacz"),TEXT("Buckshot")),
                L(TEXT("Podajnik"),TEXT("Shell feeder")),
                L(TEXT("Drugi wyłom"),TEXT("Second breach"))
            };
            static_assert(UE_ARRAY_COUNT(Projects)==6*UE_ARRAY_COUNT(FrontierBase::Plans));
            const FString Effects[]={L(TEXT("Zdrowie"),TEXT("Health")),L(TEXT("Pancerz"),TEXT("Armor")),
                L(TEXT("Prędkość"),TEXT("Speed")),L(TEXT("Obrażenia"),TEXT("Damage")),
                L(TEXT("Szybkostrzelność"),TEXT("Fire rate")),L(TEXT("Czas zdolności"),TEXT("Power duration")),
                L(TEXT("Odnowienie"),TEXT("Cooldown")),L(TEXT("Taran"),TEXT("Ram damage")),
                L(TEXT("Przeładowanie"),TEXT("Reload time"))};
            const auto Node=FrontierBase::Plans[ResearchRole][NodeId];
            const int32 StatCode=static_cast<int32>(Node.Stat);
            const int32 Trained=FrontierBase::Rank(BuildMask,NodeId);
            const int32 Effective=FMath::Min(Trained,Before);
            const int32 Amount=FrontierBase::Step(Node.Stat);
            const auto BoostText=[&](int32 Count)->FString
            {
                if (StatCode==2) return FString::Printf(TEXT("+%.2f m/s"),Count*.05);
                return FString::Printf(TEXT("%s%d%s"),(StatCode==6 || StatCode==8)?TEXT("-"):TEXT("+"),Count,
                    StatCode==0?TEXT(" HP"):(StatCode==5 || StatCode==6)?TEXT(" s"):TEXT("%"));
            };
            InvoiceTitle=Projects[6*ResearchRole+NodeId];
            if (NodeId%3) PreviousStudy=Projects[6*ResearchRole+NodeId-1];
            Text(L(TEXT("LABORATORIUM"),TEXT("LABORATORY")),401,212,277,18,White);
            Text(FString::Printf(TEXT("%s %d / 20"),*L(TEXT("POZ."),TEXT("LV")),Colony.Levels[4]),701,212,191,15,Aqua,1);
            for (int32 N=0;N<6;++N)
            {
                const int32 StudiedHere=FrontierBase::Rank(Studied,N);
                const int32 LearnedHere=FrontierBase::Rank(BuildMask,N);
                const int32 Applied=FMath::Min(StudiedHere,LearnedHere);
                const float Left=399+(N%3)*169, Top=256+(N/3)*129;
                const auto Tint=N<3?Aqua:Gold;
                if (N%3) Box(Left-13,Top+53,13,3,Tint);
                const bool Hot=Button(A::BaseSlot,TEXT(""),Left,Top,156,111,false,NodeId==N,N);
                Text(Projects[6*ResearchRole+N],Left+11,Top+26,134,15,Hot?Aqua:White,.5f);
                Text(FString::Printf(TEXT("%s %d"),*L(TEXT("Talent"),TEXT("Talent")),LearnedHere),
                    Left+10,Top+54,136,13,Ice,.5f,false);
                for (int32 K=0;K<3;++K)
                    Box(Left+18+42*K,Top+80,36,9,K<Applied?Tint:K<StudiedHere?Signal:Edge);
            }
            Box(402,515,490,1,Edge);
            BaseValue(L(TEXT("Dyscyplina"),TEXT("Field")),Effects[StatCode],547);
            BaseValue(L(TEXT("Premia z badań"),TEXT("Research bonus")),BoostText(Effective*Amount),584);
            BaseValue(L(TEXT("Za każdą rangę"),TEXT("Per rank")),BoostText(Amount),621);
            Text(Trained<Before?L(TEXT("Podnieś talent, aby przywrócić pełną premię."),TEXT("Train this talent to restore its full bonus.")):
                L(TEXT("Każdy rząd rozwijaj od lewej do prawej."),TEXT("Progress from left to right in either row.")),
                402,663,490,14,Trained<Before?Signal:Ice,0,false);
        }
        else
        {
            InvoiceTitle=SiteNames[Site];
            Text(L(TEXT("PLAN BAZY"),TEXT("BASE LAYOUT")),402,211,217,18,White);
            Text(FString::Printf(TEXT("%s %d"),*SiteNames[0],Colony.Levels[0]),620,211,270,16,Aqua,1);
            for (int32 K=0;K<=14;++K) Box(410+34*K,244,1,258,Glass);
            for (int32 K=0;K<=8;++K) Box(410,244+32*K,477,1,Glass);
            EdgeBox(425,253,447,230,Site==5?Aqua:Colony.Levels[5]?Ice:Edge);
            Box(648,287,2,163,Edge);
            Box(481,368,330,2,Edge);
            const float SlotX[]={648,648,497,799,648,799};
            const float SlotY[]={368,453,368,368,284,453};
            for (int32 N=0;N<6;++N)
            {
                const float cx=SlotX[N], cy=SlotY[N];
                const bool Hot=Button(A::BaseSite,TEXT(""),cx-55,cy-28,110,56,false,Site==N,N);
                const auto Ink=Hot || Site==N?Aqua:Colony.Levels[N]?White:Faded;
                Icon(SiteGlyphs[N],cx-20,cy,30,Ink);
                Text(FString::FromInt(Colony.Levels[N]),cx+1,cy,43,17,Ink,.5f);
            }
            Box(402,515,490,1,Edge);
            auto Pair=[](int32 Now,int32 Future)
            {
                return Now==Future?FString::FromInt(Now):FString::Printf(TEXT("%d  →  %d"),Now,Future);
            };
            const int32 After=FMath::Min(20,Before+1);
            if (Site==0)
            {
                int32 Count=0;
                for (int32 Level:Colony.Levels) Count+=int32(Level>0);
                BaseValue(L(TEXT("Limit budynków"),TEXT("Building level cap")),Pair(Before,After),551);
                BaseValue(L(TEXT("Kolejny budynek"),TEXT("Next facility")),Before<5?SiteNames[Before+1]:L(TEXT("Wszystkie odblokowane"),TEXT("All unlocked")),601);
                BaseValue(L(TEXT("Wybudowane"),TEXT("Facilities built")),FString::Printf(TEXT("%d / 6"),Count),651);
            }
            else if (Site==1)
            {
                const int64 Used=Career.StorageUsed();
                const int32 Limit=FrontierBase::Capacity(Before);
                BaseValue(L(TEXT("Pojemność"),TEXT("Capacity")),Pair(Limit,FrontierBase::Capacity(After)),551);
                BaseValue(L(TEXT("Zajęte miejsca"),TEXT("Used slots")),FString::Printf(TEXT("%lld / %d"),Used,Limit),601);
                Button(A::Storage,L(TEXT("DOSTAWY"),TEXT("DELIVERIES")),402,632,490,44);
            }
            else if (Site==2)
            {
                BaseValue(L(TEXT("Broń i pancerze"),TEXT("Weapons & armor")),L(TEXT("Ulepszanie"),TEXT("Upgrades")),551);
                BaseValue(L(TEXT("Dodatki"),TEXT("Attachments")),TEXT("1  /  3  /  6"),601);
                BaseValue(L(TEXT("Malowanie"),TEXT("Liveries")),TEXT("1  /  4  /  8  /  12  /  16"),651);
            }
            else if (Site==3)
            {
                BaseValue(L(TEXT("Zasięg radaru"),TEXT("Radar level")),Pair(Before,After),551);
                BaseValue(L(TEXT("Limit członków"),TEXT("Member limit")),Pair(Before?Before+3:0,After+3),601);
                BaseValue(L(TEXT("Sieć gildii"),TEXT("Guild network")),L(TEXT("Niedostępna"),TEXT("Offline")),651);
            }
            else if (Site==4)
            {
                BaseValue(L(TEXT("Projekty na klasę"),TEXT("Projects per class")),TEXT("6"),551);
                BaseValue(L(TEXT("Rangi badań"),TEXT("Research ranks")),TEXT("I   /   II   /   III"),601);
                Button(A::BaseTab,L(TEXT("URUCHOM LABORATORIUM"),TEXT("OPEN LABORATORY")),402,632,490,44,false,false,1);
            }
            else
            {
                const auto Now=FrontierBase::Fort(Colony.Levels[0],Before);
                const auto Future=FrontierBase::Fort(Colony.Levels[0],After);
                BaseValue(L(TEXT("Wytrzymałość"),TEXT("Wall HP")),Pair(Now.Health,Future.Health),541);
                BaseValue(L(TEXT("Pancerz / Obrona"),TEXT("Armor / Defense")),Pair(Now.Armor,Future.Armor)+TEXT("   /   ")+Pair(Now.Defense,Future.Defense)+TEXT("%"),583);
                BaseValue(L(TEXT("Działa / Atak"),TEXT("Guns / Attack")),Pair(Now.Guns,Future.Guns)+TEXT("   /   ")+Pair(Now.Attack,Future.Attack),625);
                Text(L(TEXT("Broń bazy w zakładce Obrona."),TEXT("Fight raids in the Defense tab.")),402,664,490,14,Ice,0,false);
            }
        }

        Text(InvoiceTitle,956,216,284,21,White);
        Text(bCapped?TEXT("MAX"):FString::Printf(TEXT("%s %d → %d"),*L(TEXT("POZ."),TEXT("LV")),Before,Before+1),1247,216,131,15,Gold,1);
        Box(956,248,424,1,Edge);
        Text(L(TEXT("ZASÓB"),TEXT("RESOURCE")),956,272,151,12,Ice);
        Text(L(TEXT("KOSZT"),TEXT("COST")),1111,272,92,12,Ice,1);
        Text(L(TEXT("POSIADASZ"),TEXT("AVAILABLE")),1217,272,161,12,Ice,1);
        for (int32 N=0;N<7;++N)
        {
            const bool bMoney=N==6;
            const int32 Price=bMoney?Bill.Credits:Bill.Units[N], Have=bMoney?Colony.Credits:Colony.Stock[N];
            const float Pos=306+N*32;
            Text(bMoney?L(TEXT("Kredyty"),TEXT("Credits")):Supplies[N],956,Pos,162,15,Price?White:Ice,0,false);
            Text(Price?FString::FromInt(Price):TEXT("—"),1128,Pos,75,15,Price>Have?Signal:Price?Gold:Faded,1);
            Text(FString::FromInt(Have),1217,Pos,161,15,Price>Have?Signal:Ice,1);
        }
        Box(956,516,424,1,Edge);
        const FString Summary=bStudy && !bCapped?
            FString::Printf(TEXT("%s %d    /    %s %d    /    %s %d"),*L(TEXT("Laboratorium"),TEXT("Lab")),Bill.Minimum,
                *L(TEXT("Talent"),TEXT("Talent")),Before+1,*L(TEXT("Materiały"),TEXT("Materials")),Bill.Total):
            bCapped?L(TEXT("Osiągnięto maksymalny poziom"),TEXT("Maximum level reached")):
            FString::Printf(TEXT("%s %d"),*L(TEXT("Łącznie materiałów"),TEXT("Total materials")),Bill.Total);
        Text(Summary,955,540,425,14,Ice,.5f,false);
        FString Reason;
        switch (Bill.Gate)
        {
        case EGate::Missing: Reason=FString::Printf(TEXT("%s %s %d"),*L(TEXT("Wymaga"),TEXT("Requires")),*SiteNames[Bill.Needed],Bill.Minimum); break;
        case EGate::Training: Reason=L(TEXT("Najpierw rozwiń talent w profilu"),TEXT("Train this talent in your profile first")); break;
        case EGate::Lab: Reason=L(TEXT("Rozbuduj budynek technologii"),TEXT("Upgrade your technology facility")); break;
        case EGate::Previous: Reason=FString::Printf(TEXT("%s %s %d"),*L(TEXT("Wymaga"),TEXT("Requires")),*PreviousStudy,FMath::Min(2,Before+1)); break;
        case EGate::Materials: Reason=L(TEXT("Brakuje materiałów"),TEXT("Insufficient materials")); break;
        case EGate::Funds: Reason=L(TEXT("Brakuje zasobów"),TEXT("Insufficient resources")); break;
        case EGate::Ready: Reason=bStudy?L(TEXT("Zużycie od najniższej rzadkości"),TEXT("Lowest rarity consumed first")):
            L(TEXT("Wszystkie wymagania spełnione"),TEXT("All requirements met")); break;
        default: break;
        }
        if (bDeployLock) Reason=L(TEXT("Najpierw zakończ obronę i odbierz nagrodę"),TEXT("Finish the raid and claim the reward first"));
        if (!bBaseEditable) Reason=ReadOnly;
        if (D.BaseStatus<0) Reason=CommitError;
        if (D.BaseStatus>0) Reason=L(TEXT("Zapisano.  "),TEXT("Saved.  "))+Reason;
        const bool bBuy=bBaseEditable && !bDeployLock && Bill.Gate==EGate::Ready;
        Text(Reason,955,574,425,15,D.BaseStatus<0?Signal:D.BaseStatus>0 || bBuy?Aqua:Gold,.5f);
        const FString Intent=bCapped?TEXT("MAX"):bStudy?L(TEXT("ZBADAJ"),TEXT("RESEARCH")):
            Before?L(TEXT("ROZBUDUJ"),TEXT("UPGRADE")):L(TEXT("WYBUDUJ"),TEXT("BUILD"));
        Button(bBuy?(bStudy?A::Research:A::Develop):A::None,Intent,955,602,425,66,bBuy,false,Before);
        return;
    }
