    if (P->Shared->bCleared)
    {
        // This is a read-only view of the transaction committed before liftoff.
        const auto& Run=P->Shared->Debrief;
        const auto& Loot=Run.Gear;
        const bool SquadRun=P->CoopSize()>0;
        const auto& OwnerStats=SquadRun?P->Career->ForRole(P->CoopOwnerRole()):Stats;
        const auto& OwnerKit=SquadRun && Data.Classes.IsValidIndex(P->CoopOwnerRole())?Data.Classes[P->CoopOwnerRole()]:Kit;
        const int32 OwnerNext=OwnerStats.Threshold();
        const bool Saved=P->bChest && P->OutcomeFirst>=0;
        const float T=P->OutcomeAge, X=Total*.5f-560, Y=H/Scale*.5f-320;
        const FLinearColor SurfaceDark(.012f,.031f,.055f), Ink(.003f,.012f,.026f);
        const FLinearColor Tints[]={Ice,{.24f,1,.47f},{.24f,.56f,1},{.77f,.35f,1},Gold,{1,.26f,.13f}};
        const auto L=[&](const TCHAR* PL,const TCHAR* English){return EN?English:PL;};
        Block(0,0,Total,H/Scale,FLinearColor(.001f,.004f,.01f,.84f));
        Block(X,Y,1120,640,Ink);
        Block(X,Y,1120,4,HudSignalTint);
        const auto* Receipt=Saved && Run.Claim==FrontierPersonalLoot::EClaim::Granted
            ?P->Career->MapReward(P->Shared->MapId,!SquadRun):nullptr;
        const int32 Grade=FMath::Clamp(Receipt?Receipt->Grade:Loot.IsEmpty()?0:Loot[0].Grade,0,5);
        const auto Signal=Tints[Grade];
        const float ButtonY=Y+320+FrontierRewards::Center(true);
        const bool Preview=FrontierRewards::Skip(Saved,T);
        Block(X+28,Y+545,1064,1,Track);
        if(Preview)
        {
            Block(X+310,ButtonY-28,500,56,Gold);
            Text(L(TEXT("POKAŻ NAGRODY"),TEXT("REVEAL REWARDS")),X+320,ButtonY,480,17,Ink,.5f);
            Text(FString::Printf(TEXT("%s  /  %02d"),L(TEXT("EWAKUACJA"),TEXT("EXTRACTION")),P->Shared->MapId),
                X+28,Y+39,218,16,Ice);
            Text(EN?Arena.NameEN:Arena.Name,X+865,Y+39,227,16,Ice,1);
            Text(FString(L(TEXT("SKRZYNIA  /  "),TEXT("CHEST  /  ")))+FFrontierItem::GradeName(Grade,EN).ToUpper(),
                X+263,Y+39,594,23,Signal,.5f);
            DrawLinkedChest(*P,T,Grade,(X+254)*Scale,(Y+68)*Scale,612*Scale);
            for(float S:{-1.f,1.f})
            {
                const float Bracket=X+560+S*310;
                for(float V:{0.f,1.f})
                {
                    Block(Bracket,Y+68+V*425,2,34,Signal);
                    Block(Bracket-24+24*S,Y+68+V*457,50,2,Signal);
                }
                for(int N=0;N<6;++N)
                    Block(Bracket+S*41-12,Y+246+N*17,26,8,N>=5-Grade?Signal:Track);
            }
            return;
        }
        const bool Award=P->MissionMVP().Id>0;
        const float HeadingY=Y+(Award?28.f:51.f),NumberSize=Award?32.f:44.f;
        Block(X+28,HeadingY-NumberSize*.5f,NumberSize,NumberSize,HudSignalTint);
        Text(FString::Printf(TEXT("%02d"),P->Shared->MapId),X+28,HeadingY,NumberSize,Award?15.f:18.f,Ink,.5f);
        Text(L(TEXT("EWAKUACJA UDANA"),TEXT("EXTRACTION COMPLETE")),X+47+NumberSize,HeadingY,560,Award?20.f:25.f,HudPaperTint);
        Text(EN?Arena.NameEN:Arena.Name,X+660,HeadingY,432,Award?17.f:20.f,HudSignalTint,1);
        if (Award) DrawMissionMVP(*this,*Canvas,*P,Data,EN,Scale,X+28,Y+51,1064);
        else Block(X+28,Y+98,1064,1,Track);
        Text(L(TEXT("RAPORT Z MISJI"),TEXT("MISSION REPORT")),X+28,Y+131,151,14,Ice);
        Text(EN?OwnerKit.NameEN:OwnerKit.Name,X+182,Y+131,155,15,HudSignalTint,1);
        auto Cell=[&](int32 Id,const TCHAR* Name,const FString& Value)
        {
            const float X0=X+28+(Id%2)*159, Y0=Y+157+(Id/2)*94;
            Block(X0,Y0,150,84,SurfaceDark);
            Text(Name,X0+11,Y0+20,128,12,Ice);
            Text(Value,X0+11,Y0+55,128,22,HudPaperTint);
        };
        Cell(0,L(TEXT("Czas w akcji"),TEXT("Active time")),Run.Clock());
        Cell(1,L(TEXT("Pokonani wrogowie"),TEXT("Enemies defeated")),FString::FromInt(Run.Enemies));
        Cell(2,L(TEXT("Oddane strzały"),TEXT("Shots fired")),FString::FromInt(Run.Shots));
        Cell(3,L(TEXT("Zgony"),TEXT("Deaths")),FString::FromInt(SquadRun?P->CoopOwnerDeaths():P->Shared->Deaths));
        Block(X+28,Y+356,309,1,Track);
        for(int32 N=0;N<2;++N)
        {
            const bool Done=!N || Run.bSide;
            const float LineY=Y+383+N*37;
            const auto Shade=Done?HudSignalTint:Ice;
            Block(X+28,LineY-6,11,11,Done?Shade:Track);
            Text(N?L(TEXT("Cel poboczny"),TEXT("Side objective")):L(TEXT("Cel główny"),TEXT("Main objective")),X+52,LineY,151,14,HudPaperTint);
            Text(Done?L(TEXT("Wykonano"),TEXT("Completed")):L(TEXT("Pominięto"),TEXT("Skipped")),X+204,LineY,133,14,Shade,1);
        }
        Block(X+28,Y+454,309,72,SurfaceDark);
        const FString Level=OwnerStats.Level>Run.LevelBefore
            ? FString::Printf(TEXT("%d  >  %d"),Run.LevelBefore,OwnerStats.Level) : FString::FromInt(OwnerStats.Level);
        Text(FString(L(TEXT("Poziom  "),TEXT("Level  ")))+Level,X+38,Y+478,136,15,HudPaperTint);
        Text(OwnerNext>0?FString::Printf(TEXT("%d / %d XP"),OwnerStats.Experience,OwnerNext):TEXT("MAX"),X+179,Y+478,148,14,Gold,1);
        Block(X+38,Y+502,289,7,Track);
        Block(X+38,Y+502,289*(OwnerNext>0?FMath::Clamp(float(OwnerStats.Experience)/OwnerNext,0.f,1.f):1.f),7,Gold);
        if(!Saved)
        {
            const auto* Reason=P->bPractice?L(TEXT("Trening bez nagród"),TEXT("Training · no rewards")):
                Run.Claim==FrontierPersonalLoot::EClaim::Ineligible?L(TEXT("Brak uprawnień do nagrody"),TEXT("Not eligible for rewards")):
                Run.Claim==FrontierPersonalLoot::EClaim::AlreadyClaimed?L(TEXT("Skrzynia już przyznana"),TEXT("Chest already granted")):
                L(TEXT("Nie udało się zapisać nagród"),TEXT("Could not save rewards"));
            Block(X+360,Y+157,732,369,SurfaceDark);
            Text(Reason,X+374,Y+338,704,18,P->bPractice?Ice:Danger,.5f);
            DrawResultActions(*P,Scale);
            return;
        }
        Text(FString(L(TEXT("SKRZYNIA  /  "),TEXT("CHEST  /  ")))+FFrontierItem::GradeName(Grade,EN).ToUpper(),
            X+357,Y+131,312,15,Signal,.5f);
        DrawLinkedChest(*P,T,Grade,(X+357)*Scale,(Y+157)*Scale,312*Scale);
        Block(X+357,Y+390,312,2,Signal);
        auto Gain=[&](int32 Id,const TCHAR* Name,int32 Value,FLinearColor Shade)
        {
            const float X0=X+357+(Id%2)*159, Y0=Y+400+(Id/2)*45;
            Block(X0,Y0,153,39,SurfaceDark);
            Text(Name,X0+8,Y0+19,73,13,Ice);
            Text(FString::Printf(TEXT("+%d"),Value),X0+82,Y0+19,63,15,Shade,1);
        };
        Gain(0,TEXT("XP"),P->SumXP,HudSignalTint);
        Gain(1,L(TEXT("Kredyty"),TEXT("Credits")),P->SumCredits,Gold);
        Gain(2,L(TEXT("Materiały"),TEXT("Salvage")),P->SumMats,HudPaperTint);
        Gain(3,TEXT("Premium"),P->SumPremium,Gold);
        if(P->SumSmall || P->SumLarge)
        {
            FString Kits=L(TEXT("Apteczki"),TEXT("Medkits"));
            if(P->SumSmall) Kits+=FString(L(TEXT("   małe +"),TEXT("   small +")))+FString::FromInt(P->SumSmall);
            if(P->SumLarge) Kits+=FString(L(TEXT("   duże +"),TEXT("   large +")))+FString::FromInt(P->SumLarge);
            Text(Kits,X+357,Y+510,312,15,HudSignalTint,.5f);
        }
        Text(L(TEXT("ZDOBYTY EKWIPUNEK"),TEXT("GEAR RECOVERED")),X+689,Y+131,211,14,Ice);
        Text(FString::Printf(TEXT("%s   %d / 5"),L(TEXT("Fragmenty"),TEXT("Fragments")),P->Career->GetFragments()),
            X+900,Y+131,192,14,Ice,1);
        if(Run.Recycled>0)
        {
            const float RecycleY=Y+157+Loot.Num()*126;
            Block(X+689,RecycleY,403,94,SurfaceDark);
            Block(X+689,RecycleY,4,94,Signal);
            Text(FString::Printf(TEXT("%s   × %d"),L(TEXT("Rozłożono automatycznie"),TEXT("Auto-recycled")),Run.Recycled),
                X+704,RecycleY+24,374,16,HudPaperTint);
            Text(FString::Printf(TEXT("+%d   %s"),Run.SalvageUnits,
                L(TEXT("mat. wliczone w sumę"),TEXT("materials included in total"))),X+704,RecycleY+61,374,15,Signal);
        }
        else if(Loot.IsEmpty())
            Text(L(TEXT("Brak nowego ekwipunku"),TEXT("No new gear")),X+689,Y+334,403,17,Ice,.5f);
        for(int32 N=0;N<Loot.Num();++N)
        {
            const auto& Gear=Loot[N];
            const auto Tint=Tints[FMath::Clamp(Gear.Grade,0,5)];
            const float Y0=Y+157+N*126, X0=X+689;
            Block(X0,Y0,403,117,SurfaceDark);
            Block(X0,Y0,4,117,Tint);
            Text(Gear.Label(EN),X0+15,Y0+20,247,16,HudPaperTint);
            Text(Gear.Rarity(EN),X0+265,Y0+20,126,14,Tint,1);
            Text(Gear.ScaleLabel(EN),X0+15,Y0+45,218,14,Gold);
            Text(Gear.bPending?FString(L(TEXT("W DOSTAWIE"),TEXT("IN TRANSIT"))):Gear.Mount(EN),X0+239,Y0+45,152,13,Ice,1);
            Block(X0+15,Y0+62,376,1,Track);
            if(!Gear.BonusCount())
                Text(L(TEXT("Bez dodatkowych bonusów"),TEXT("No bonus stats")),X0+15,Y0+87,376,13,Ice);
            for(int32 B=0;B<Gear.BonusCount();++B)
                Text(Gear.BonusLabel(B,EN),X0+15+(B%2)*191,Y0+78+(B/2)*23,185,13,HudSignalTint);
        }
        DrawResultActions(*P,Scale);
        return;
    }
