    if (D.Page==P::Guide)
    {
        const auto& Records=FrontierCodex::Records;
        const bool SignalCard=D.Entry>=48;
        const int32 Id=SignalCard?FrontierMissions::BossPage(17+D.Entry-48):D.Entry;
        const bool Final=FrontierEncounters::IsBossPage(Id);
        const int32 Slot=SignalCard?41+D.Entry-48:Id>=42?Id-16:Id;
        auto Record=[Final](int32 N){return Final?(N>=41?N+7:N):FrontierEncounters::PageKey(N);};
        const int32 First=Final?26:0, Last=Final?26+FrontierMissions::Count:32, PageStart=First+(Slot-First)/6*6;
        const int32 Area=SignalCard?16+D.Entry-48:Final?Id-26:D.GuideMap-1;
        auto Journal=[](int32 Key){return Key>=48?FrontierMissions::BossPage(17+Key-48):Key;};
        const auto& Card=Records[Id];
        const int32 Seen=Career.Sighting(Id);
        int32 Found=0;
        for (int32 N=First;N<Last;++N) if (Career.Sighting(Journal(Record(N)))) ++Found;
        Box(35,108,446,584,Panel); EdgeBox(35,108,446,584,Edge);
        Box(493,108,912,584,Panel); EdgeBox(493,108,912,584,Edge);
        Text(L(TEXT("BESTIARIUSZ"),TEXT("BESTIARY")),55,144,260,20,White);
        Text(FString::Printf(TEXT("%02d / %02d"),Found,Last-First),313,144,142,14,Aqua,1);
        Button(A::Entry,L(TEXT("GATUNKI"),TEXT("SPECIES")),51,178,202,48,false,!Final,0);
        Button(A::Entry,L(TEXT("BOSSOWIE"),TEXT("BOSSES")),261,178,204,48,false,Final,26);
        for (int32 N=PageStart;N<FMath::Min(PageStart+6,Last);++N)
        {
            const float Y0=238+62.f*(N-PageStart);
            const auto& R=Records[Journal(Record(N))];
            const bool Known=Career.Sighting(Journal(Record(N)))>0;
            const bool Hot=Button(A::Entry,TEXT(""),51,Y0,414,55,false,Record(N)==D.Entry,Record(N));
            Text(FString::Printf(TEXT("%02d"),Final?FrontierMissions::Id(N-First+1):N-First+1),64,Y0+27,36,13,Known?Aqua:Faded);
            const auto& Entry=Data.Maps[Final?FrontierMissions::Id(N-First+1)-1:Area];
            Text(Final?(EN?Entry.BossEN:Entry.Boss):L(R.PL,R.English),108,Y0+27,300,15,Hot||Record(N)==D.Entry?Aqua:White);
            Icon(Known?I::Beast:I::Arrow,435,Y0+27,20,Known?Gold:Ice);
        }
        if (PageStart>First) Button(A::Entry,TEXT("‹"),51,624,113,51,false,false,Record(PageStart-1));
        if (PageStart+6<Last) Button(A::Entry,TEXT("›"),352,624,113,51,false,false,Record(PageStart+6));
        Text(FString::Printf(TEXT("%d / %d"),1+(Slot-First)/6,(Last-First+5)/6),171,649,174,16,Ice,.5f);
        Text((Final?(EN?Data.Maps[Area].BossEN:Data.Maps[Area].Boss):L(Card.PL,Card.English)).ToUpper(),516,153,599,24,White);
        if (Final && FrontierMilestone::IsMap(Area+1))
        {
            const int32 Current=FMath::RoundToInt(100.f*FrontierBalance::BossPenetration(Area+1,Career.ForRole(D.Role).Talents));
            Text(EN?FString::Printf(TEXT("COLOSSUS   /   ×2 HP, armor and base attack   ·   Penetration %d%%   (+5 per talent point)"),Current):FString::Printf(
                TEXT("KOLOS   /   ×2 HP, pancerz i siła bazowa   ·   Przebicie %d%%   (+5 za punkt talentu)"),Current),516,193,858,16,Gold);
        }
        else Text(L(Card.ToolPL,Card.ToolEN),516,193,599,16,Ice);
        Text(Seen?(EN?FString::Printf(TEXT("Kills   %d"),Seen-1):FString::Printf(TEXT("Pokonano   %d"),Seen-1)):L(TEXT("Nie napotkano"),TEXT("Unseen")),1090,152,282,15,Seen?Gold:Ice,1);
        Box(514,224,867,1,Edge);
        Box(516,245,295,295,Glass);
        for(int32 N=0;N<10;++N)
        {
            Box(516+32*N,245,1,295,FLinearColor(.025f,.14f,.16f,.23f));
            Box(516,245+32*N,295,1,FLinearColor(.025f,.14f,.16f,.23f));
        }
        LoadGuide(Id);
        const float RowsOnTexture=FrontierMobile::Enabled()?1.f:float(FrontierMobile::Guide::Rows);
        if (GuideAtlas) DrawTexture(GuideAtlas,X+517*S,Y+246*S,293*S,293*S,(Id%6+.005f)/6,
            (Id/6-GuideRow+.005f)/RowsOnTexture,.99f/6,.99f/RowsOnTexture);
        else Icon(I::Beast,663,388,96,Aqua);
        EdgeBox(516,245,295,295,Edge);
        if (!Final && Area>0) Button(A::GuideMap,TEXT("‹"),516,553,58,49,false,false,FrontierMissions::Prev(Area+1));
        if (!Final && Area+1<FrontierMissions::Last) Button(A::GuideMap,TEXT("›"),753,553,58,49,false,false,FrontierMissions::Next(Area+1));
        Text((EN?FString::Printf(TEXT("Map  %02d"),Area+1):FString::Printf(TEXT("Mapa  %02d"),Area+1)),578,578,171,17,Aqua,.5f);
        const bool BossCard=Final || FrontierEncounters::Unit(Id).Rank==3;
        const auto& StatsRow=FrontierEncounters::Levels[Final?FrontierEncounters::Finals[Area].Boss:FrontierEncounters::BaseId(Id)][Area];
        const int32 CardLife=BossCard?FMath::RoundToInt(Data.Maps[Area].HP):FMath::RoundToInt(StatsRow.Integrity-StatsRow.Armor);
        const int32 CardArmor=BossCard?FMath::RoundToInt(Data.Maps[Area].Armor):FMath::RoundToInt(StatsRow.Armor);
        Text((EN?FString::Printf(TEXT("%d HP   /   %d armor"),CardLife,CardArmor):FString::Printf(TEXT("%d HP   /   %d pancerza"),CardLife,CardArmor)),512,640,304,15,White,.5f);
        const auto MissionPressure=FrontierCampaignPressure::Resolve(Area+1,Career,D.Role,0,false);
        Text(L(TEXT("ATAK · SOLO"),TEXT("ATTACK · SOLO")),838,262,243,13,Aqua);
        Text(L(TEXT("ZASIĘG    /    ZAMACH    /    SIŁA"),TEXT("REACH    /    WINDUP    /    POWER")),1066,262,302,12,Ice,1);
        const bool Family=!Final && FrontierEncounters::Unit(Id).Rank==3;
        if (Family)
        {
            Text(L(TEXT("Ataki zależą od misji. Otwórz kartę bossa."),TEXT("Attacks vary by mission. Choose a boss.")),839,299,534,15,Ice);
            int32 SlotNo=0;
            for (int32 N=0;N<FrontierMissions::Last;++N) if (FrontierMissions::Playable(N+1) && FrontierEncounters::Finals[N].Boss==Id)
            {
                Button(A::Entry,FString::FromInt(N+1),837+(SlotNo%6)*90,323+(SlotNo/6)*55,80,48,false,false,D.BossCard(N+1));
                ++SlotNo;
            }
        }
        for (int32 N=0;N<(Final?6:Family?0:2);++N)
        {
            const auto& M=Card.Moves[N];
            auto Move=Final?FrontierEncounters::Finals[Area].Actions[N]:FrontierEncounters::Unit(Id).Attacks[N];
            if (Final)
            {
                // Show phase-one figures, before player mitigation. The
                // Commandant's shield is a single strike in FrontierDuel.
                if (Area==15)
                {
                    constexpr int Order[]={FFrontierDuel::Suppression,FFrontierDuel::Battery,FFrontierDuel::Breach,
                        FFrontierDuel::Shield,FFrontierDuel::Lockdown,FFrontierDuel::Barrage};
                    const auto Detail=FFrontierDuel::Technique(Order[N]);
                    Move.Power=Detail.Power; Move.Delay=Detail.Delay; Move.Reach=Detail.Range;
                    if (Order[N]==FFrontierDuel::Shield) Move.Count=1;
                }
                Move.Delay=FrontierBalance::BossWindup(Area+1,Move.Delay,Move.Reach);
                Move.Power=FrontierBalance::BossDamage(Area+1,Move.Power);
            }
            Move.Power=MissionPressure.Impact(Move.Power);
            const float Y0=282+N*63.f;
            Box(832,Y0,550,56,N>=4?Active:Glass);
            Text(SignalCard?(EN?Data.Maps[Area].MoveNamesEN[N]:Data.Maps[Area].MoveNames[N]):L(M.PL,M.English),845,Y0+28,241,15,N>=4?Gold:White);
            Text(FString::Printf(TEXT("%.1f m   /   %.2f s   /   %d × %.1f"),Move.Reach,Move.Delay,Move.Count,Move.Power),1096,Y0+28,271,14,Ice,1);
        }
        if (!Final)
        {
            const auto& Type=FrontierEncounters::Unit(Id);
            const FString Ranks[]={L(TEXT("Zwykły"),TEXT("Regular")),L(TEXT("Elitarny"),TEXT("Elite")),L(TEXT("Czempion"),TEXT("Champion")),TEXT("Boss")};
            Text(Ranks[Type.Rank],840,467,522,20,Gold);
            Text((EN?FString::Printf(TEXT("Movement speed   %.2f m/s"),FrontierEncounters::Levels[FrontierEncounters::BaseId(Id)][Area].Speed):FString::Printf(TEXT("Prędkość ruchu   %.2f m/s"),FrontierEncounters::Levels[FrontierEncounters::BaseId(Id)][Area].Speed)),840,513,522,16,White);
            Text(L(TEXT("Zmieniaj numer mapy, aby porównać statystyki."),TEXT("Change the map number to compare stats.")),840,623,522,14,Ice);
        }
        return;
    }
