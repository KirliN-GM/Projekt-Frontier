// Both the on-device drill and the local UE authority use the same arena simulation.
bool FFrontierLink::Train(AFrontierPilot& P,int32 Size,int32 Role)
{
    if(!P.NetworkDesk || P.Deck.bTravel || !P.Career || P.bCheckRun || !P.Campaign.Classes.IsValidIndex(Role))
        return false;
    // OpenLevel reads the career again. Persist the very first identity before
    // building a team, even when the owner has never opened the equipment page.
    if(!FrontierDeferred::Bind(*P.Career)) return false;
    auto& Party=P.NetworkDesk->ArenaParty;
    if(!Party.Roll(P.Career->OwnerId(),Size,Role,P.BaseClasses.Num())) return false;
    P.Deck.bTravel=true;
    P.Pads.Clear();
    P.Lobby.Close();
    UGameplayStatics::OpenLevel(&P,TEXT("/Game/Maps/RedArsenal"),true,
        FString::Printf(TEXT("Mission=2?Link=Practice?Arena=%d?Pilot=%d?WaitForRelease"),Party.Last,Role));
    return true;
}

void FFrontierLink::BeginArena(AFrontierPilot& P,const FrontierArena::FBoard& B)
{
    if(Arena) Arena->Scene.Clear();
    Arena=MakeShared<FrontierArena::FMatch>();
    Arena->Layout.Build(B.Id);
    World.Cast=CatalogCode=FrontierCatalog::Arena(Arena->Layout);
    if(Probe || Audit) UE_LOG(LogTemp,Display,TEXT("FRONTIER_CATALOG arena=%d code=%08X"),int32(B.Id),CatalogCode);
    if(!Headless && P.HasMissionView()) Arena->Scene.Create(P,Arena->Layout);
    if(!Headless && P.NetworkDesk)
    {
        P.NetworkDesk->ArenaParty.Pick=B.Pick;
        P.NetworkDesk->ArenaParty.Last=B.Id;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA id=%d mode=%d pilots=%d practice=%d server=%d"),int32(B.Id),int32(B.Mode),World.Count,int32(Practice),int32(Authority));
}

void FFrontierLink::TrainBots(AFrontierPilot& P,float Dt)
{
    const auto& B=World.Board;
    const auto& Layout=Arena->Layout;
    for(int32 I=1;I<World.Count;++I)
    {
        auto& S=Seats[I];
        S.Last=Now;
        auto& R=World.Rows[I];
        if(R.HP<=0 || !R.Lives) continue;
        const int32 T=R.Team,Other=1-T;
        const auto Here=R.At();
        int32 Rival=-1,SeenRival=-1;
        double Nearest=UE_BIG_NUMBER,Visible=UE_BIG_NUMBER;
        for(int32 J=Other;J<World.Count;J+=2)
        {
            const auto& E=World.Rows[J];
            if(E.HP<=0 || !E.Lives || !E.Online || FrontierLinked::Hidden(E)) continue;
            const double Gap=FVector::DistSquared(Here,E.At());
            if(Gap<Nearest) { Rival=J; Nearest=Gap; }
            if(Gap<Visible && ClearPath(P,Here,E.At())) { Visible=Gap; SeenRival=J; }
        }
        FVector Goal=Layout.Point(1);
        if(B.Mode==FrontierArena::Flags)
        {
            if(B.Carrier[Other]==I) Goal=Layout.Flag(T);
            else if(B.Carrier[T]>=0 && (I/2==0 || B.Carrier[Other]>=0)) Goal=World.Rows[B.Carrier[T]].At();
            else if(B.Carrier[Other]>=0) Goal=World.Rows[B.Carrier[Other]].At();
            else Goal=Layout.Flag(Other);
        }
        else if(B.Mode==FrontierArena::Sites)
        {
            int32 Site=(I/2+T*2)%3;
            for(int32 K=0;K<3 && B.Owner[Site]==T && !(B.Contested&(1<<Site));++K) Site=(Site+1)%3;
            Goal=Layout.Point(Site);
        }
        else if(B.Mode==FrontierArena::Deathmatch && Rival>=0) Goal=World.Rows[Rival].At();
        if(Now>=Arena->Replan[I] || FVector::DistSquared2D(Here,Arena->Via[I])<26.*26.)
        {
            Arena->Via[I]=Layout.Waypoint(Here,Goal);
            Arena->Replan[I]=Now+.19;
        }
        S.Motion=(Arena->Via[I]-Here).GetSafeNormal2D()*.84;
        const auto& Gear=Loadout(P,I,R.Role);
        const bool EngageNow=SeenRival>=0 && Visible<=FMath::Square(Gear.Range*100.);
        if(FVector::DistSquared2D(Here,Goal)<70.*70. ||
           (B.Mode==FrontierArena::Deathmatch && EngageNow && Visible<450.*450.)) S.Motion=FVector::ZeroVector;
        const auto Aim=EngageNow?World.Rows[SeenRival].At()-Here:S.Motion;
        const float Drift=EngageNow?float(FMath::Sin((Now-Start)*5.1+I)*4.5):0.f;
        const float Desired=float(Aim.Rotation().Yaw)+Drift;
        if(!Aim.IsNearlyZero()) R.Yaw=FMath::FixedTurn(R.Yaw,Desired,Dt*168.f);
        R.Yaw=FRotator::NormalizeAxis(R.Yaw);
        S.Fire=EngageNow && FMath::Abs(FMath::FindDeltaAngleDegrees(R.Yaw,Desired))<6.f &&
            FMath::Fmod(Now-Start+.31*I,2.1)<1.48;
        S.PendingCast=R.Role==2?R.HP<Gear.HP*.72f:S.Fire && (R.Role!=4 || Visible<610.*610.);
    }
}

void FFrontierLink::MarkArena(AFrontierHUD& HUD,AFrontierPilot& P)
{
    const auto& B=View.Board;
    const auto& Layout=Arena->Layout;
    const auto& R=View.Rows[Self];
    auto& Canvas=*HUD.Canvas;
    const bool EN=P.Preferences->bEnglish;
    const float S=FMath::Max(.01f,FMath::Min(Canvas.SizeX/1280.f,Canvas.SizeY/720.f));
    const float C=Canvas.SizeX*.5f;
    const FLinearColor Ink(.008f,.019f,.035f,.9f),Mint(.09f,1,.72f),Gold(1.f,.63f,.19f),Paper(.9f,.95f,1.f),Red(1.f,.21f,.1f);
    const auto Pin=[&](FVector Point,double Radius,const FString& Name,FLinearColor Hue)
    {
        FVector2D At;
        if(!HUD.ProjectScene(Point+FVector(0,0,125),At)) return;
        if((At.X<392*S && At.Y<224*S) || At.Y<132*S || At.Y>655*S || FMath::Abs(At.X-C)>572*S) return;
        if(At.Y>176*S) HUD.Arc(Point+FVector(0,0,9),Radius,0.,2.*PI,Hue);
        HUD.DrawRect(Ink,At.X-61*S,At.Y-15*S,122*S,30*S);
        FrontierDeck::DrawCaption(Canvas,Name,At,116*S,16*S,Hue,.5f);
    };
    FString Hint=Layout.Name(EN)+TEXT("   /   ")+Layout.WeatherName(EN);
    if(B.Mode==FrontierArena::Flags)
    {
        for(int32 T=0;T<2;++T)
        {
            const int32 Holder=B.Carrier[T];
            const auto Hue=T==R.Team?Mint:Red;
            Pin(Layout.Flag(T),FrontierArena::FlagRadius,T==R.Team?(EN?TEXT("BASE"):TEXT("BAZA")):(EN?TEXT("FLAG"):TEXT("FLAGA")),Hue);
            if(Holder>=0)
                Pin(View.Rows[Holder].At()+FVector(0,0,140),55,EN?TEXT("CARRIER"):TEXT("Z FLAGĄ"),Gold);
        }
        Hint=B.Carrier[R.Team]>=0?(EN?TEXT("Recover your flag"):TEXT("Odzyskaj swoją flagę")):
            B.Carrier[1-R.Team]==Self?(EN?TEXT("Return to your base"):TEXT("Wróć do swojej bazy")):
            (EN?TEXT("Bring the enemy flag home   /   First to 3"):TEXT("Dostarcz wrogą flagę do bazy   /   Cel 3"));
    }
    else if(B.Mode==FrontierArena::Centre || B.Mode==FrontierArena::Sites)
    {
        Hint=B.Mode==FrontierArena::Sites?(EN?TEXT("Hold at finish"):TEXT("Utrzymaj na koniec")):(EN?TEXT("Hold for 90 s"):TEXT("Utrzymaj przez 90 s"));
        for(int32 J=0;J<3;++J)
        {
            if(B.Mode==FrontierArena::Centre && J!=1) continue;
            const auto Hue=B.Contested&(1<<J)?Gold:B.Owner[J]<0?Paper:B.Owner[J]==R.Team?Mint:Red;
            const FString Title=FString::Printf(TEXT("%c   %d%%"),'A'+J,FMath::Abs(int32(B.Progress[J])));
            Pin(Layout.Point(J),FrontierArena::CaptureRadius,Title,Hue);
            Hint+=FString::Printf(TEXT("    %c %s"),'A'+J,B.Contested&(1<<J)?TEXT("!"):B.Owner[J]<0?TEXT("–"):
                B.Owner[J]==R.Team?(EN?TEXT("OUR"):TEXT("NASZ")):(EN?TEXT("FOE"):TEXT("WRÓG")));
        }
    }
    FrontierDeck::DrawCaption(Canvas,Hint,FVector2D(26*S,132*S),292*S,12*S,Paper,0.f);
    // Tactical inset uses the same axes as the fixed top camera. Hide cloaked enemies.
    const float X=C+344*S,Y=124*S;
    const auto Dot=[&](FVector Point,float Size,FLinearColor Hue)
    {
        HUD.DrawRect(Hue,X+(.026f*Point.Y-Size/2)*S,Y-(.026f*Point.X+Size/2)*S,Size*S,Size*S);
    };
    HUD.DrawRect(Ink,X-41*S,Y-67*S,82*S,134*S);
    for(const auto& Block:Layout.Blocks)
        HUD.DrawRect(Block.Raised?FLinearColor(.16f,.23f,.27f):FLinearColor(.065f,.12f,.16f),X+.026f*Block.Min.Y*S,
            Y-.026f*Block.Max.X*S,.026f*(Block.Max.Y-Block.Min.Y)*S,.026f*(Block.Max.X-Block.Min.X)*S);
    for(int32 I=0;I<View.Count;++I)
    {
        const auto& E=View.Rows[I];
        if(!FrontierLinked::Live(E) || (R.Team!=E.Team && (FrontierLinked::Hidden(E) || !ClearPath(P,R.At(),E.At())))) continue;
        Dot(E.At(),I==Self?6:4,I==Self?Paper:E.Team==R.Team?Mint:Red);
    }
    if(B.Mode==FrontierArena::Flags)
        for(int32 T=0;T<2;++T) Dot(B.Carrier[T]<0?Layout.Flag(T):View.Rows[B.Carrier[T]].At(),6,Gold);
    if(B.Mode==FrontierArena::Centre || B.Mode==FrontierArena::Sites)
        for(int32 J=0;J<3;++J) if(B.Mode==FrontierArena::Sites || J==1)
            Dot(Layout.Point(J),6,B.Owner[J]<0?Gold:B.Owner[J]==R.Team?Mint:Red);
}

void FFrontierLink::Retain(AFrontierPilot& P)
{
    if(Practice || !Arena || !P.NetworkDesk || Self<0 || !View.Key.IsValid()) return;
    auto& Saved=P.NetworkDesk->ReturnSeat;
    Saved={P.Career->OwnerId(),View.Key,View.Run,Port,View.Count,View.Rows[Self].Role,
        int32(View.Board.Id),Self,int32(View.Board.Pick),true,Now+180.};
}

bool FFrontierLink::Requeue(AFrontierPilot& P)
{
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    if(!P.NetworkDesk || !P.Career || P.Deck.bTravel || P.NetworkDesk->Directory.Ban(1)) return false;
    const auto& Saved=P.NetworkDesk->ReturnSeat;
    if(!Saved.Valid(P.Career->OwnerId()) || !Saved.Versus || !P.BaseClasses.IsValidIndex(Saved.Role)) return false;
    P.Deck.bTravel=true;
    P.Pads.Clear(); P.Lobby.Close();
    UGameplayStatics::OpenLevel(&P,TEXT("/Game/Maps/RedArsenal"),true,
        FString::Printf(TEXT("Mission=2?Party=%d?Duel=%d?Port=%d?Pilot=%d?Arena=0?Rules=%d?Link=Join?Requeue"),
            Saved.Count,int32(Saved.Count==2),Saved.Port,Saved.Role,Saved.Pick));
    return true;
#else
    return false;
#endif
}

void FFrontierLink::ReopenArena(AFrontierPilot& P)
{
    const int32 Count=World.Count;
    const auto Old=World.Board;
    const auto Previous=World.Run;
    for(int32 I=0;I<Count;++I)
    {
        LastOwners[I]=Seats[I].Owner;
        LastKeys[I]=Seats[I].Key;
        LastRoles[I]=World.Rows[I].Role;
        if(Seats[I].Departed && World.Rows[I].Lives) LastKeys[I].Invalidate();
        Seats[I]=FSeat{};
    }
    World=FPacket{};
    World.Count=Count; World.Map=2; World.Duel=int32(Count==2);
    World.Run=FGuid::NewGuid();
    World.Board.Id=uint8(FrontierArena::DrawMap(Old.Id));
    World.Board.Pick=Old.Pick;
    World.Board.Mode=uint8(FrontierArena::DrawMode(Old.Pick));
    Frame=0; Start=Finish=AllConfirmedAt=0;
    Born=Now; LastSent=FPacket{};
    Reforming=true;
    BeginArena(P,World.Board);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_QUEUE server next=%d last=%d count=%d fresh=%d"),int32(World.Board.Id),int32(Old.Id),Count,int32(Previous!=World.Run));
}
