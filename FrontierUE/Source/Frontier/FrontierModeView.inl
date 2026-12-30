// Mobile mode navigation. Artwork is cached in the HUD and uses the same cover
// crop and letterbox transform at every aspect ratio, including hit regions.
if (D.Page==P::PvE || D.Page==P::Versus)
{
    const bool PvP=D.Page==P::Versus;
    const auto Red=FLinearColor(1.f,.23f,.10f);
    Text(PvP?TEXT("PvP"):TEXT("PvE"),45,146,209,40,White);
    Box(152,121,2,49,PvP?Red:Aqua);
    Text(PvP?L(TEXT("WYBIERZ FORMAT"),TEXT("CHOOSE FORMAT")):L(TEXT("WYBIERZ TRYB"),TEXT("CHOOSE MODE")),181,146,670,21,Ice);
    struct FModeTile
    {
        A Route;
        int32 Size;
        const TCHAR* Art;
        FString Title, Detail;
        FLinearColor Color;
    };
    const FModeTile Tasks[]={
        {A::Maps,0,TEXT("Campaign"),L(TEXT("KAMPANIA"),TEXT("CAMPAIGN")),L(TEXT("Solo   /   Misje fabularne"),TEXT("Solo   /   Story missions")),Aqua},
        {A::TeamMaps,0,TEXT("Squad"),L(TEXT("KOOPERACJA"),TEXT("CO-OP")),L(TEXT("Drużyna   /   Wybierz mapę"),TEXT("Squad   /   Select a map")),FLinearColor(.29f,.62f,1.f)},
        {A::Survival,0,TEXT("Survival"),TEXT("SURVIVAL"),L(TEXT("Solo   /   Przetrwaj kolejne fale"),TEXT("Solo   /   Survive the waves")),Gold}
    };
    const FModeTile Matches[]={
        {A::Format,1,TEXT("Duel"),TEXT("1v1"),L(TEXT("Pojedynek"),TEXT("Duel")),Red},
        {A::Format,3,TEXT("Pvp2"),TEXT("3v3"),L(TEXT("Starcie drużyn"),TEXT("Squad skirmish")),Red},
        {A::Format,5,TEXT("Battle"),TEXT("5v5"),L(TEXT("Bitwa drużyn"),TEXT("Team battle")),Red}
    };
    const TConstArrayView<FModeTile> Tiles=PvP?MakeConstArrayView(Matches):MakeConstArrayView(Tasks);
    const float TileW=(1370.f-(Tiles.Num()-1)*16.f)/Tiles.Num();
    for (int32 N=0;N<Tiles.Num();++N)
    {
        const auto& Tile=Tiles[N];
        const float Left=35+N*(TileW+16);
        const bool Hot=Hit(Tile.Route,Tile.Size,Left,204,TileW,406);
        PictureCard(Tile.Art,Left,204,TileW,298);
        Box(Left,502,TileW,108,Hot?Active:Panel);
        Box(Left,502,TileW,3,Tile.Color);
        Text(Tile.Title,Left+23,541,TileW-98,29,White);
        Text(Tile.Detail,Left+23,582,TileW-68,16,Ice,0,false);
        Icon(I::Arrow,Left+TileW-39,554,26,Tile.Color);
        EdgeBox(Left,204,TileW,406,Hot?White:Edge);
    }
    if(PvP && Pilot.NetworkDesk)
    {
        const auto& Party=Pilot.NetworkDesk->ArenaParty;
        for(int32 N=0;N<=FrontierArena::Deathmatch;++N)
            Button(A::ArenaMode,FrontierArena::Title(N,EN),35+276*N,625,266,61,false,Party.Pick==N,N);
        if(Pilot.NetworkDesk->ReturnSeat.Valid(Career.OwnerId()))
            Button(A::Requeue,L(TEXT("KONTYNUUJ ZE SKŁADEM"),TEXT("CONTINUE WITH SQUAD")),891,115,514,65,true);
        else Text(Party.Size?FString::Printf(TEXT("%s   /   %dv%d   ·   %s"),EN?TEXT("Squad ready"):TEXT("Skład gotowy"),Party.Size,Party.Size,EN?TEXT("AI · unranked"):TEXT("SI · bez rankingu")):
            L(TEXT("30 aren   /   3 życia"),TEXT("30 arenas   /   3 lives")),860,146,534,18,Gold,1);
    }
    return;
}
if (D.Page==P::Endless)
{
    PictureCard(TEXT("Survival"),35,113,732,572);
    EdgeBox(35,113,732,572,Edge);
    Box(767,113,638,572,Panel);
    Box(767,113,6,572,Gold);
    Text(TEXT("SURVIVAL"),817,181,530,38,White);
    Text(L(TEXT("SOLO   /   KOMORA REAKTORA"),TEXT("SOLO   /   REACTOR CHAMBER")),818,234,520,17,Gold);
    Text(L(TEXT("3 fale na etap"),TEXT("3 waves per stage")),818,303,520,23,White);
    Text(L(TEXT("Każda fala jest silniejsza i liczniejsza."),TEXT("Each new wave is larger and stronger.")),818,344,520,18,Ice,0,false);
    Text(L(TEXT("Wrogowie będą stale nacierać. Ruszaj się."),TEXT("Enemies keep chasing you. Stay mobile.")),818,379,520,18,Ice,0,false);
    Box(818,417,537,1,Edge);
    Icon(I::Crate,842,477,43,Aqua);
    Text(L(TEXT("Za każdy ukończony etap"),TEXT("For each cleared stage")),887,459,469,18,Aqua);
    Text(L(TEXT("Sprzęt, materiały, XP i kredyty"),TEXT("Gear, materials, XP and credits")),887,497,469,18,White);
    Text(L(TEXT("Nagrody rosną wraz z etapem."),TEXT("Rewards grow with every stage.")),887,530,469,16,Ice,0,false);
    Button(A::Deploy,L(TEXT("ROZPOCZNIJ"),TEXT("DEPLOY")),818,582,537,70,true);
    return;
}
if (D.Page==P::Maps)
{
    const bool Team=D.bTeamMaps;
    const auto RareBlue=FLinearColor(.24f,.65f,1.f);
    auto ColossusTag=[&](float Left,float Bottom)
    {
        Box(Left,Bottom-41,357,39,Night);
        Box(Left,Bottom-41,4,39,Gold);
        Text(L(TEXT("KOLOS"),TEXT("COLOSSUS")),Left+15,Bottom-22,109,16,Gold);
        Icon(I::Crate,Left+141,Bottom-22,23,RareBlue);
        Text(L(TEXT("RZADKA LUB LEPSZA"),TEXT("RARE OR BETTER")),Left+164,Bottom-22,181,15,RareBlue);
    };
    const bool Available=Team || (!D.PreviewLocked && Career.SoloUnlocked(D.Destination));
    const int32 Group=D.MapPage();
    const auto Clock=[](float Value)
    {
        const int32 T=FMath::Max(1,FMath::RoundToInt(Value));
        return FString::Printf(TEXT("%02d:%02d"),T/60,T%60);
    };
    const FString Heading=Team?L(TEXT("KOOPERACJA"),TEXT("CO-OP")):L(TEXT("KAMPANIA"),TEXT("CAMPAIGN"));
    Text(Heading,43,123,459,26,White);
    if(!Team && !D.PreviewLocked && FrontierMissions::Ordinal(D.Destination)>2)
    {
        const auto Worn=FrontierCampaignPressure::Resolve(D.Destination,Career,D.Role,0,false);
        const int32 Extra=FMath::RoundToInt(100.f*(Worn.Force-1.f));
        Text(FString::Printf(TEXT("%02d  ·  %s  +%d%%"),D.Destination,
            *L(TEXT("Atak wroga z tym pancerzem"),TEXT("Enemy DMG with your armor")),Extra),
            225,123,368,15,Extra>70?Gold:Ice,0,false);
    }
    if (!D.bBriefing)
    {
        for(int32 N=0;N<D.MapPages;++N) Box(612+N*32,120,25,5,N==Group?Aqua:Edge);
        Text(L(TEXT("Przesuń, aby zmienić stronę"),TEXT("Swipe to turn the page")),913,123,475,16,Ice,1,false);
        const int32 Visible=FMath::Min(D.PageSize,FrontierMissions::Count-Group*D.PageSize);
        for (int32 N=0;N<Visible;++N)
        {
            const int32 Id=FrontierMissions::Id(Group*D.PageSize+N+1);
            const auto& Entry=Data.Maps[Id-1];
            const bool Sel=!D.PreviewLocked && D.Destination==Id, Open=Team || Career.SoloUnlocked(Id);
            const auto* Result=Team?nullptr:Career.SoloStats(Id);
            const bool Known=Result && Result->Seconds>0;
            const float Left=42+(3-Visible)*229+N*458+D.Swipe*.28f;
            constexpr float Width=440;
            const bool Hot=Hit(A::Map,Id,Left,160,Width,430);
            const auto Tint=Open?Aqua:Gold;
            Box(Left,160,Width,430,Sel?FLinearColor(.007f,.035f,.055f,.99f):Panel);
            MapArt(Id,Left,160,Width,185);
            if(!Open) Box(Left,160,Width,185,FLinearColor(.001f,.004f,.01f,.43f));
            Box(Left+14,175,63,41,Night);
            Text(FString::Printf(TEXT("%02d"),Id),Left+14,195,63,21,Tint,.5f);
            if(!Open || Sel)
            {
                Box(Left+Width-57,175,42,41,Night);
                Icon(Open?I::Launch:I::Lock,Left+Width-36,195,23,Tint);
            }
            if(FrontierMilestone::IsMap(Id)) ColossusTag(Left+14,332);
            Box(Left,344,Width,Sel?4:1,Sel?Tint:Edge);
            Text((EN?Entry.NameEN:Entry.Name).ToUpper(),Left+21,376,398,21,Sel?Tint:White);
            if (Team)
            {
                Text(EN?Entry.DescriptionEN:Entry.Description,Left+21,413,398,16,Ice,0,false);
                Box(Left+21,443,398,1,Edge);
                Text(L(TEXT("CEL GŁÓWNY"),TEXT("MAIN OBJECTIVE")),Left+21,473,398,14,Aqua);
                Text(EN?Entry.MissionEN:Entry.Mission,Left+21,510,398,18,White);
                Text(FString(TEXT("Boss   /   "))+(EN?Entry.BossEN:Entry.Boss),Left+21,559,398,17,Ice);
            }
            else
            {
                const FString Label=!Open?L(TEXT("ZABLOKOWANA"),TEXT("LOCKED")):
                    Result?L(TEXT("OSTATNIE UKOŃCZENIE"),TEXT("LAST COMPLETION")):L(TEXT("NIEUKOŃCZONA"),TEXT("NOT CLEARED"));
                Text(Label,Left+21,411,264,14,Open?Ice:Gold);
                if(Result) Text(FString::Printf(TEXT("× %d%s"),Result->Completions,Result->bEarlierCompletionsUnknown?TEXT("+"):TEXT("")),Left+291,411,126,15,Aqua,1);
                Box(Left+21,433,398,1,Edge);
                auto Metric=[&](int32 Row,const FString& Name,const FString& Value)
                {
                    const float x=Left+21+(Row%2)*207,y=460+(Row/2)*50;
                    Text(Name,x,y,110,14,Ice,0,false);
                    Text(Known?Value:FString(TEXT("—")),x+96,y,94,18,White,1);
                };
                Metric(0,L(TEXT("Zabici"),TEXT("Kills")),Known?FString::FromInt(Result->Kills):FString());
                Metric(1,L(TEXT("Obrażenia"),TEXT("Damage")),Known?LexToString(Result->Damage):FString());
                Metric(2,L(TEXT("Czas"),TEXT("Time")),Known?Clock(Result->Seconds):FString());
                Metric(3,L(TEXT("Odrodzenia"),TEXT("Respawns")),Known?FString::FromInt(Result->Respawns):FString());
                Box(Left+21,537,398,1,Edge);
                Text(L(TEXT("Najlepszy czas"),TEXT("Best time")),Left+21,563,221,15,Ice);
                Text(Known?Clock(Result->BestSeconds):FString(TEXT("—")),Left+251,563,167,18,Tint,1);
            }
            EdgeBox(Left,160,Width,430,Sel?Tint:Hot?White:Edge);
            if(Sel) EdgeBox(Left+1,161,Width-2,428,Tint);
        }
        for(int32 Dir:{-1,1})
        {
            const bool CanMove=Group+Dir>=0 && Group+Dir<D.MapPages;
            const float Pos=Dir<0?42:246;
            Button(CanMove?A::Browse:A::None,TEXT(""),Pos,616,86,71,false,false,Dir);
            Icon(Dir<0?I::Back:I::Arrow,Pos+43,652,26,CanMove?White:Faded);
        }
        Text(FString::Printf(TEXT("%d / %d"),Group+1,D.MapPages),128,652,118,20,Ice,.5f);
    }
    else
    {
        Box(42,160,1356,430,Panel);
        MapArt(Map.Id,42,160,430,192);
        if(FrontierMilestone::IsMap(Map.Id)) ColossusTag(56,338);
        Text(Planet,64,391,388,23,White);
        Text(Description,64,430,388,16,Ice,0,false);
        Text(FString(TEXT("Boss   /   "))+Boss,64,485,388,17,Gold);
        if(FrontierMilestone::IsMap(Map.Id))
        {
            const int32 Resist=FMath::RoundToInt(100.f*(1.f-FrontierBalance::BossPenetration(Map.Id,Stats.Talents)));
            Text(L(TEXT("×2 HP, pancerz i siła ataku"),TEXT("×2 HP, armor and attack power")),64,515,388,16,Ice);
            Text(L(TEXT("Odporność na Twój atak   "),TEXT("Resistance to your attacks   "))+FString::FromInt(Resist)+TEXT("%"),
                64,544,388,16,Resist?Gold:Aqua);
            Text(L(TEXT("Każdy wydany punkt talentu obniża ją o 5 p.p."),TEXT("Each talent point spent removes 5 percentage points.")),64,569,388,14,Ice,0,false);
        }
        else Text(FString::Printf(TEXT("%s  %d"),*L(TEXT("SEKTORY"),TEXT("SECTORS")),Map.Sectors.Num()),64,552,388,15,Aqua);
        for(int32 N=0;N<2;++N)
        {
            const float Pos=510+N*438;
            Text(N?L(TEXT("ZADANIE POBOCZNE"),TEXT("SIDE MISSION")):L(TEXT("ZADANIE GŁÓWNE"),TEXT("MAIN MISSION")),Pos,206,406,15,Aqua);
            Text(N?(EN?Map.SideEN:Map.Side):(EN?Map.MissionEN:Map.Mission),Pos,254,406,18,White);
            Text(FString::Printf(TEXT("%d XP   /   %d %s"),N?Map.SideXP:Map.MainXP,N?Map.SideCredits:Map.MainCredits,
                *L(TEXT("kredytów"),TEXT("credits"))),Pos,300,406,16,Ice,0,false);
        }
        Box(510,341,852,1,Edge);
        const auto& Radio=FrontierStory::Chapters[Map.Id-1];
        auto Dispatch=[&](const TCHAR* Who,const FString& Speech,float Row,FLinearColor Tint)
        {
            FString First,Second;
            FrontierStory::Split(Speech,First,Second,65);
            Text(FString(Who).ToUpper(),510,Row,145,14,Tint);
            Text(First,668,Row,690,16,White,0,false);
            if (!Second.IsEmpty()) Text(Second,668,Row+24,690,16,White,0,false);
        };
        Dispatch(Radio.Sender.Name,FrontierStory::Say(Radio.Sender,EN),382,Aqua);
        Dispatch(Radio.Pilot.Name,FrontierStory::Say(Radio.Pilot,EN),451,Ice);
        Dispatch(Radio.Rescue.Name,Map.Request.IsEmpty()?(EN?Map.SideEN:Map.Side):(EN?Map.RequestEN:Map.Request),520,Gold);
    }
    Button(A::Briefing,D.bBriefing?L(TEXT("WRÓĆ DO MAP"),TEXT("BACK TO MAPS")):L(TEXT("ODPRAWA"),TEXT("BRIEFING")),364,616,330,71);
    if(Available)
    {
        FString Name=Team?L(TEXT("OTWÓRZ LOBBY"),TEXT("OPEN LOBBY")):Career.SoloStats(D.Destination)?
            L(TEXT("ZAGRAJ PONOWNIE"),TEXT("REPLAY")):L(TEXT("ROZPOCZNIJ"),TEXT("START"));
        Button(A::Start,FString::Printf(TEXT("%s   /   %02d"),*Name,D.Destination),720,616,678,71,true);
    }
    else
    {
        Box(720,616,678,71,Panel);
        Icon(I::Lock,759,652,25,Gold);
        Text(EN?FString::Printf(TEXT("Clear mission %02d to advance"),Career.LastUnlockedMap()):FString::Printf(TEXT("Aby przejść dalej, ukończ misję %02d"),Career.LastUnlockedMap()),795,652,576,18,Gold,.5f);
    }
    return;
}
