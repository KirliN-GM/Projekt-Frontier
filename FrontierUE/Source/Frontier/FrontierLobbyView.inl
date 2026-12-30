// The local directory is explicit. Never display simulated accounts as online players.
if(D.Page==P::Coop && Pilot.NetworkDesk)
{
    using V=ECrewUI;
    auto& Desk=Pilot.Lobby;
    auto& Rules=Pilot.NetworkDesk->Directory;
    constexpr int32 Who=1;
    const auto Current=Rules.Room(Rules.RoomOf(Who));
    const auto Rooms=Rules.List();
    auto SectorName=[&](int32 Id)
    {
        const auto& Sector=Data.Maps[Id-1];
        return FString::Printf(TEXT("%02d   /   %s"),Id,*(EN?Sector.NameEN:Sector.Name).ToUpper());
    };
    auto Callsign=[&](int32 Id){ return Rules.Member(Id).Name; };
    auto RoleLabel=[&](int32 Id){ return (EN?Data.Classes[Id].NameEN:Data.Classes[Id].Name).ToUpper(); };
    Box(0,0,1440,83,Night);
    Box(0,80,1440,2,Edge);
    Box(0,80,286,2,Aqua);
    const bool Prototype=Desk.Mode==V::Network;
    Text(Desk.FromPvP?FString::Printf(TEXT("PvP    /    %dv%d"),D.RivalSize,D.RivalSize):Prototype?L(TEXT("GRA LOKALNA"),TEXT("LOCAL MATCH")):
        L(TEXT("KOOPERACJA"),TEXT("CO-OP")),38,29,270,24,White);
    Text(Desk.FromPvP && !Prototype?L(TEXT("PODGLĄD NAGRÓD"),TEXT("REWARD PREVIEW")):
        Prototype?L(TEXT("PROTOTYP   /   UE"),TEXT("PROTOTYPE   /   UE")):
        L(TEXT("PvE    /    LOKALNIE  +  SI"),TEXT("PvE    /    LOCAL  +  AI")),40,59,260,14,Aqua);
    Text(L(TEXT("TWÓJ PILOT"),TEXT("YOUR PILOT")),326,39,140,14,Ice);
    Text(Callsign(Who),479,39,350,20,White);
    if(Current.Id) Text(RoleLabel(Rules.Member(Who).Role),855,39,303,18,Aqua,1);
    else if(Prototype && Data.Classes.IsValidIndex(D.Role)) Text(RoleLabel(D.Role),855,39,303,18,Aqua,1);
    Button(A::CrewBack,L(TEXT("WRÓĆ"),TEXT("BACK")),1210,14,192,52);
    const auto Page=Desk.Mode;
    const bool Host=Current.Host==Who;
    if(Page==V::Board)
    {
        Box(36,111,806,570,Panel); EdgeBox(36,111,806,570,Edge);
        Text(L(TEXT("LISTA LOBBY"),TEXT("LOBBIES")),66,155,520,26,White);
        Text(FString::Printf(TEXT("%02d"),Rooms.Num()),707,155,100,26,Aqua,1);
        Box(65,195,745,1,Edge);
        if(Rooms.IsEmpty())
        {
            Icon(I::Orbit,438,340,104,Ice);
            Text(L(TEXT("Brak otwartych lobby"),TEXT("No open lobbies")),60,439,758,24,White,.5f);
            Text(L(TEXT("Utwórz lobby na wybranej mapie."),TEXT("Create a lobby on the selected map.")),65,483,748,17,Ice,.5f,false);
        }
        int32 Index=0;
        for(const auto& R:Rooms)
        {
            const float y=213+Index++*111;
            const bool Mine=R.Id==Current.Id, Inv=Rules.Invited(R.Id,Who);
            const bool Enabled=Mine || (!Current.Id && !Rules.Ban(Who) && R.Members.Num()<3);
            Box(59,y,758,96,Glass); Box(59,y,4,96,Inv?Gold:Mine?Aqua:Edge);
            Icon(R.bPrivate?I::Lock:I::Globe,104,y+48,36,R.bPrivate?Gold:Ice);
            Text(Callsign(R.Host),150,y+31,309,20,White);
            Text(SectorName(R.Map),150,y+65,345,15,Ice);
            Text(FString::Printf(TEXT("%d / 3"),R.Members.Num()),498,y+48,84,17,Aqua,.5f);
            Button(Enabled?A::CrewJoin:A::None,Mine?L(TEXT("MOJE LOBBY"),TEXT("MY LOBBY")):
                Inv?L(TEXT("PRZYJMIJ"),TEXT("ACCEPT")):R.Members.Num()>=3?L(TEXT("PEŁNE"),TEXT("FULL")):
                L(TEXT("DOŁĄCZ"),TEXT("JOIN")),598,y+19,198,58,Inv && Enabled,Mine,R.Id);
        }
        Box(873,111,530,570,Panel); EdgeBox(873,111,530,570,Edge);
        Text(L(TEXT("TY   +   DWÓCH PILOTÓW SI"),TEXT("YOU   +   TWO AI PILOTS")),905,157,460,20,Gold);
        Text(L(TEXT("Zaproś pilotów SI z lobby."),TEXT("Invite AI pilots from the lobby.")),905,218,460,18,White,0,false);
        Text(L(TEXT("Dołączą automatycznie."),TEXT("They join automatically.")),905,253,460,18,White,0,false);
        Text(L(TEXT("Sterujesz tylko swoim pilotem."),TEXT("You control only your pilot.")),905,314,460,18,White,0,false);
        Text(L(TEXT("Po utracie żyć obserwujesz drużynę."),TEXT("Watch your squad when you run out of lives.")),905,349,460,18,White,0,false);
        Box(905,392,456,1,Edge);
        const TCHAR* LinesPL[]={TEXT("3 życia na pilota"),TEXT("3 etapy i punkty odrodzenia"),TEXT("Osobna skrzynia dla każdego"),TEXT("Status nie zatrzymuje walki")};
        const TCHAR* LinesEN[]={TEXT("3 lives per pilot"),TEXT("3 stages and checkpoints"),TEXT("A personal chest for each pilot"),TEXT("Status keeps combat running")};
        for(int32 IRow=0;IRow<4;++IRow)
        {
            Box(907,439+IRow*56,8,8,Aqua);
            Text(EN?LinesEN[IRow]:LinesPL[IRow],939,443+IRow*56,425,17,Ice);
        }
        Button(A::CrewLoot,L(TEXT("NAGRODY  /  PVP"),TEXT("REWARDS  /  PVP")),36,728,284,60);
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
        if(!Current.Id && !Rules.Ban(Who) && (!FrontierMobile::Enabled() || FParse::Param(FCommandLine::Get(),TEXT("FrontierLinkTouch"))))
            Button(A::CrewNet,L(TEXT("PvE  /  PvP     ·     TEST LOKALNY UE"),
                TEXT("PvE  /  PvP     ·     LOCAL UE TEST")),340,728,502,60);
#endif
        if (!Current.Id && !Rules.Ban(Who)) Text(SectorName(Desk.Map),851,755,199,15,Aqua,.5f);
        if(Rules.Ban(Who)) Text(L(TEXT("Blokada dołączenia   "),TEXT("Rejoin in "))+FString::FromInt(Rules.Ban(Who))+TEXT(" s"),930,758,465,22,Gold,1);
        else if(!Current.Id) Button(A::CrewNew,L(TEXT("UTWÓRZ LOBBY"),TEXT("CREATE LOBBY")),1062,723,340,64,true);
    }
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    else if(Page==V::Network)
    {
        Box(36,111,806,570,Panel); EdgeBox(36,111,806,570,Edge);
        Box(873,111,530,570,Panel); EdgeBox(873,111,530,570,Edge);
        Text(L(TEXT("TRYB WALKI"),TEXT("MATCH TYPE")),68,158,710,23,White);
        const int32 Formats[]={2,3,FrontierLocal::Duel,6,10};
        const TCHAR* Labels[]={TEXT("PvE  /  2"),TEXT("PvE  /  3"),TEXT("PvP  /  1v1"),TEXT("PvP  /  3v3"),TEXT("PvP  /  5v5")};
        const int32 FirstFormat=Desk.FromPvP?2:0;
        const float Pitch=753.f/(5-FirstFormat);
        for(int32 N=FirstFormat;N<5;++N)
            Button(A::CrewSize,Labels[N],68+(N-FirstFormat)*Pitch,197,Pitch-12,64,false,Pilot.LinkFormat==Formats[N],Formats[N]);
        Text(L(TEXT("MAPA"),TEXT("MAP")),68,313,694,17,Ice);
        Box(68,344,741,67,Glass);
        if(FrontierLocal::Versus(Pilot.LinkFormat))
            Text(FString::Printf(TEXT("%s   /   %s"),FrontierArena::Title(Pilot.NetworkDesk->ArenaParty.Pick,EN),
                EN?TEXT("Random arena"):TEXT("Losowa arena")),78,377,721,20,Aqua,.5f);
        else
        {
        Button(A::CrewMap,TEXT("<"),68,344,76,67,false,false,-1);
        Text(SectorName(Desk.Map),158,377,560,20,Aqua,.5f);
        Button(A::CrewMap,TEXT(">"),733,344,76,67,false,false,1);
        }
        Text(L(TEXT("KANAŁ"),TEXT("CHANNEL")),68,466,694,17,Ice);
        for(int32 N=1;N<=8;++N)
            Button(A::CrewChannel,FString::FromInt(N),68+(N-1)*94,500,83,60,false,Pilot.Channel==N,N);
        Text(L(TEXT("Każdy gracz wybiera ten sam tryb, mapę i kanał."),
            TEXT("All players must select the same match type, map and channel.")),68,618,741,18,White,0,false);
        Text(L(TEXT("TEST LOKALNY UE"),TEXT("LOCAL UE TEST")),905,158,460,22,Gold);
        const bool SoloDuel=Pilot.LinkFormat==FrontierLocal::Duel;
        Text(SoloDuel?L(TEXT("Pojedynek 1v1. Po trzy życia."),TEXT("1v1 duel. Three lives each.")):
            !FrontierLocal::Versus(Pilot.LinkFormat)?L(TEXT("3 etapy, terminale i boss mapy."),TEXT("3 stages, terminals and the sector boss.")):
            L(TEXT("Potyczka drużynowa. Trzy życia."),TEXT("Team battle. Three lives.")),905,210,460,18,White,0,false);
        Text(L(TEXT("Każdy gracz uruchamia własną sesję UE."),TEXT("Run one UE session per player.")),905,250,460,17,White,0,false);
        Text(L(TEXT("Każdy potrzebuje własnego profilu."),TEXT("Each player needs a separate profile.")),905,284,460,17,White,0,false);
        Text(L(TEXT("Założyciel uruchamia serwer w tle."),TEXT("The host starts a background server.")),905,318,460,17,White,0,false);
        Box(905,360,464,1,Edge);
        Text(L(TEXT("STEROWANIE"),TEXT("CONTROLS")),905,406,460,17,Ice);
        const bool Touch=FParse::Param(FCommandLine::Get(),TEXT("FrontierLinkTouch"));
        const TCHAR* TouchKeys[]={TEXT("01"),TEXT("02"),EN?TEXT("FIRE / SKILL"):TEXT("OGIEŃ / MOC"),TEXT("II")};
        const TCHAR* Keys[]={TEXT("WASD"),TEXT("Q  /  E"),EN?TEXT("SPACE / C"):TEXT("SPACJA / C"),TEXT("ESC")};
        const TCHAR* PLControls[]={TEXT("Ruch"),TEXT("Obrót / zmiana obserwowanego"),TEXT("Strzał / zdolność klasowa"),TEXT("Status i wyjście  ·  gra trwa")};
        const TCHAR* ENControls[]={TEXT("Move"),TEXT("Turn / switch teammate"),TEXT("Fire / class ability"),TEXT("Status and exit  ·  game stays live")};
        for(int32 N=0;N<4;++N)
        {
            Text(Touch?TouchKeys[N]:Keys[N],905,458+N*53,108,16,Aqua);
            Text(Touch && N<2?((N==0)!=Pilot.bSwap?L(TEXT("Lewy drążek"),TEXT("Left stick")):L(TEXT("Prawy drążek"),TEXT("Right stick")))+FString(TEXT("  /  "))+(N==0?L(TEXT("Ruch"),TEXT("Move")):L(TEXT("Obrót"),TEXT("Turn"))):
                SoloDuel && N==1?L(TEXT("Obrót"),TEXT("Turn")):EN?ENControls[N]:PLControls[N],1022,458+N*53,347,16,White,0,false);
        }
        const bool Ready=!Current.Id && !Rules.Ban(Who) && Data.Classes.IsValidIndex(D.Role);
        Button(Ready?A::CrewConnect:A::None,L(TEXT("UTWÓRZ MECZ"),TEXT("CREATE MATCH")),36,728,385,60,Ready,false,1);
        Button(Ready?A::CrewConnect:A::None,L(TEXT("DOŁĄCZ / WRÓĆ"),TEXT("JOIN / RECONNECT")),441,728,401,60,false,false,0);
    }
#endif
    else if(Page==V::Create || Page==V::Pin)
    {
        const bool Join=Page==V::Pin;
        const bool Keypad=Join || Desk.Locked;
        Box(169,148,1102,515,Panel); EdgeBox(169,148,1102,515,Edge);
        Text(Join?L(TEXT("DOŁĄCZ DO LOBBY"),TEXT("JOIN LOBBY")):L(TEXT("NOWE LOBBY"),TEXT("NEW LOBBY")),213,221,532,29,White);
        if(Join)
        {
            const auto LockedRoom=Rules.Room(Desk.Target);
            Text(Callsign(LockedRoom.Host),213,326,528,24,Aqua);
            if(LockedRoom.Map) Text(SectorName(LockedRoom.Map),213,392,528,20,White);
        }
        else
        {
            Button(A::CrewMap,TEXT("<"),213,288,68,64,false,false,-1);
            Text(SectorName(Desk.Map),289,320,365,19,Aqua,.5f);
            Button(A::CrewMap,TEXT(">"),662,288,68,64,false,false,1);
            Button(A::CrewLock,L(TEXT("PUBLICZNE"),TEXT("PUBLIC")),213,398,248,62,false,!Desk.Locked,0);
            Button(A::CrewLock,L(TEXT("PRYWATNE"),TEXT("PRIVATE")),482,398,248,62,false,Desk.Locked,1);
        }
        Text(L(TEXT("Wszystkie lobby są widoczne na liście."),TEXT("All lobbies are listed.")),213,517,530,16,Ice);
        const bool Ready=!Keypad || Desk.Pin.Len()==3;
        Button(Ready?(Join?A::CrewPin:A::CrewCreate):A::None,Join?L(TEXT("DOŁĄCZ"),TEXT("JOIN")):L(TEXT("UTWÓRZ"),TEXT("CREATE")),213,559,517,65,Ready);
        if(Keypad)
        {
            Text(Join?L(TEXT("WPISZ PIN"),TEXT("ENTER PIN")):L(TEXT("USTAW PIN"),TEXT("SET PIN")),815,211,372,19,Gold,.5f);
            for(int32 N=0;N<3;++N) Box(875+N*90,262,70,6,N<Desk.Pin.Len()?Gold:Edge);
            for(int32 N=1;N<=10;++N)
                Button(A::CrewDigit,FString::FromInt(N%10),822+((N-1)%3)*123,303+((N-1)/3)*81,112,69,false,false,N%10);
            Button(A::CrewDigit,L(TEXT("USUŃ"),TEXT("DELETE")),945,546,235,69,false,false,-1);
        }
        else
        {
            Icon(I::Globe,1002,334,116,Aqua);
            Text(L(TEXT("Wejście bez kodu PIN"),TEXT("No PIN required")),800,476,410,19,Ice,.5f);
        }
    }
    else if(Page==V::Lobby)
    {
        Text(SectorName(Current.Map),62,116,660,22,White);
        Text(Current.bPrivate?L(TEXT("PRYWATNE"),TEXT("PRIVATE")):L(TEXT("PUBLICZNE"),TEXT("PUBLIC")),812,116,476,15,Ice,1);
        Icon(Current.bPrivate?I::Lock:I::Globe,1327,116,26,Gold);
        for(int32 Slot=0;Slot<3;++Slot)
        {
            const float x=Slot==0?538:Slot==1?148:928;
            const float y=Slot==0?146:161;
            const float h=Slot==0?445:430;
            const auto Tint=Slot==0?Gold:Aqua;
            Box(x,y,364,h,Panel);
            if(Current.Members.IsValidIndex(Slot))
            {
                const auto& Member=Current.Members[Slot];
                auto& Stand=Desk.Stand[Slot];
                Stand.StudioOffset=1400.*(Slot+1);
                if(UTexture* Body=Stand.Preview(Pilot,Member.Role,Slot==1?53.f:Slot==0?13.f:0.f))
                    DrawTexture(Body,X+x*S,Y+y*S,364*S,(h-68)*S,0,0,1,(h-68)*.75f/364,FLinearColor::White,BLEND_Opaque);
                Box(x,y,364,4,Tint);
                Box(x,y+4,364,36,Glass);
                Text(Slot==0?L(TEXT("ZAŁOŻYCIEL"),TEXT("HOST")):L(TEXT("PILOT SI"),TEXT("AI PILOT")),x+13,y+22,158,14,Tint);
                if(Host && Slot>0) Button(A::CrewKick,L(TEXT("USUŃ"),TEXT("KICK")),x+244,y+4,120,43,false,false,Member.Id);
                if(Member.Id==Who) Text(L(TEXT("TY"),TEXT("YOU")),x+174,y+22,175,14,White,1);
                Text(Member.Name,x+12,y+h-45,340,19,White,.5f);
                Text(RoleLabel(Member.Role),x+12,y+h-17,340,15,Tint,.5f);
            }
            else
            {
                Desk.Stand[Slot].ClosePreview();
                Icon(I::Classes,x+182,y+148,66,Ice);
                Text(L(TEXT("WOLNE MIEJSCE"),TEXT("OPEN SEAT")),x+13,y+235,338,19,Ice,.5f);
                if(Host) Button(A::CrewInvite,L(TEXT("ZAPROŚ"),TEXT("INVITE")),x+70,y+289,224,59);
            }
            EdgeBox(x,y,364,h,Slot==0?Gold:Edge);
        }
        Text(L(TEXT("TWOJA KLASA"),TEXT("YOUR CLASS")),37,649,174,16,Ice);
        for(int32 N=0;N<Data.Classes.Num();++N)
            Button(A::CrewChoose,RoleLabel(N),222+N*199,619,189,60,false,Rules.Member(Who).Role==N,N);
        Button(A::CrewLeave,L(TEXT("OPUŚĆ LOBBY"),TEXT("LEAVE LOBBY")),36,729,237,58);
        Button(A::CrewBoard,L(TEXT("LISTA"),TEXT("LIST")),288,729,164,58);
        if(Host && Rules.RoomOf(1)==Current.Id) Button(A::CrewStart,L(TEXT("START MISJI"),TEXT("DEPLOY")),1093,722,310,65,true);
        else Text(L(TEXT("Czekasz na założyciela"),TEXT("Waiting for host")),985,758,410,17,Gold,1);
    }
    else if(Page==V::Invite)
    {
        Box(290,162,860,485,Panel); EdgeBox(290,162,860,485,Edge);
        Text(L(TEXT("ZAPROŚ PILOTA SI"),TEXT("INVITE AN AI PILOT")),337,230,769,28,White);
        for(int32 Row=0;Row<2;++Row)
        {
            const int32 Id=Row==0?2:3;
            const float y=303+Row*101;
            Text(Row==0?L(TEXT("ZNAJOMI"),TEXT("FRIENDS")):L(TEXT("GILDIA"),TEXT("GUILD")),337,y+28,190,17,Ice);
            Text(Callsign(Id),531,y+28,257,19,White);
            const bool Joined=Rules.RoomOf(Id)==Current.Id;
            Button(Joined || Current.Members.Num()>=3?A::None:A::CrewOffer,Joined?L(TEXT("W DRUŻYNIE"),TEXT("IN SQUAD")):L(TEXT("ZAPROŚ"),TEXT("INVITE")),817,y,281,57,false,Joined,Row==0?Id:-Id);
        }
        if(Current.Members.Num()>=3) Button(A::CrewBack,L(TEXT("WRÓĆ DO LOBBY"),TEXT("BACK TO LOBBY")),337,539,761,62,true);
        else Button(A::CrewNick,L(TEXT("ZAPROŚ PO NICKU"),TEXT("INVITE BY NAME"))+FString(TEXT("   /   "))+Callsign(4),337,539,761,62,true);
    }
    else if(Page==V::Loot)
    {
        Text(L(TEXT("SKRZYNIE PVP   /   TYLKO PRZECIW GRACZOM"),TEXT("PVP CHESTS   /   HUMAN OPPONENTS ONLY")),82,146,750,25,White);
        if(Desk.FromPvP)
            Text(FString::Printf(TEXT("%d %s   ·   %s"),D.RivalSize*2,EN?TEXT("players"):TEXT("graczy"),
                EN?TEXT("3 lives each"):TEXT("po 3 życia")),858,146,481,19,Aqua,1);
        for(int32 N=0;N<FrontierPersonalLoot::PvPCount;++N)
        {
            const float x=82+432*(N%3),y=202+207*(N/3);
            Box(x,y,409,182,Panel); EdgeBox(x,y,409,182,Edge);
            Box(x,y,5,182,Gold);
            Icon(I::Crate,x+69,y+91,78,Gold);
            Text(FrontierPersonalLoot::PvPChest(N,EN),x+131,y+67,261,21,White);
            Text(FrontierPersonalLoot::PvPItem(N,EN),x+131,y+112,261,16,Aqua);
        }
        if(Desk.FromPvP)
        {
            Button(A::Train,L(TEXT("GRAJ Z BOTAMI SI"),TEXT("PLAY VS AI")),932,614,422,68,true);
            Text(FString::Printf(TEXT("%s   /   %s"),FrontierArena::Title(Pilot.NetworkDesk->ArenaParty.Pick,EN),
                EN?TEXT("Random arena"):TEXT("Losowa arena")),82,631,820,18,Gold);
            Text(FString::Printf(TEXT("%s · %d %s, %d XP (50%%), %d %s · %s"),EN?TEXT("AI"):TEXT("SI"),
                FrontierPersonalLoot::TrainingCredits,EN?TEXT("credits"):TEXT("kredytów"),FrontierPersonalLoot::TrainingXP,
                FrontierPersonalLoot::TrainingScrap,EN?TEXT("scrap"):TEXT("złomu"),
                EN?TEXT("no chest or rank points"):TEXT("bez skrzyń i rankingu")),
                82,665,830,17,Ice);
        }
        else Text(L(TEXT("Te przedmioty wypadają wyłącznie ze skrzyń PvP."),TEXT("These items drop exclusively from PvP chests.")),81,667,1281,17,Ice,.5f);
    }
    if(!Desk.Notice.IsEmpty())
    {
        Box(372,684,696,39,Night);
        Text(Desk.Notice,380,704,680,16,Gold,.5f);
    }
    return;
}
