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
        const bool Award=P->MissionMVP().Id>0;
        const float HeadingY=Y+(Award?28.f:51.f),NumberSize=Award?32.f:44.f;
        Block(X+28,HeadingY-NumberSize*.5f,NumberSize,NumberSize,HudSignalTint);
        Text(FString::Printf(TEXT("%02d"),P->Shared->MapId),X+28,HeadingY,NumberSize,Award?15.f:18.f,Ink,.5f);
        Text(L(TEXT("EWAKUACJA UDANA"),TEXT("EXTRACTION COMPLETE")),X+47+NumberSize,HeadingY,560,Award?20.f:25.f,HudPaperTint);
        Text(EN?Arena.NameEN:Arena.Name,X+660,HeadingY,432,Award?17.f:20.f,HudSignalTint,1);
        if (Award) DrawMissionMVP(*this,*Canvas,*P,Data,EN,Scale,X+28,Y+51,1064);
        else Block(X+28,Y+98,1064,1,Track);
        Text(L(TEXT("RAPORT Z MISJI"),TEXT("MISSION REPORT")),X+28,Y+131,248,14,Ice);
        Text(EN?OwnerKit.NameEN:OwnerKit.Name,X+270,Y+131,220,16,HudSignalTint,1);
        auto Cell=[&](int32 Id,const TCHAR* Name,const FString& Value)
        {
            const float X0=X+28+(Id%2)*236, Y0=Y+157+(Id/2)*94;
            Block(X0,Y0,226,84,SurfaceDark);
            Text(Name,X0+16,Y0+20,194,12,Ice);
            Text(Value,X0+16,Y0+55,194,23,HudPaperTint);
        };
        Cell(0,L(TEXT("Czas w akcji"),TEXT("Active time")),Run.Clock());
        Cell(1,L(TEXT("Pokonani wrogowie"),TEXT("Enemies defeated")),FString::FromInt(Run.Enemies));
        Cell(2,L(TEXT("Oddane strzały"),TEXT("Shots fired")),FString::FromInt(Run.Shots));
        Cell(3,L(TEXT("Zgony"),TEXT("Deaths")),FString::FromInt(SquadRun?P->CoopOwnerDeaths():P->Shared->Deaths));
        Block(X+28,Y+356,462,1,Track);
        for(int32 N=0;N<2;++N)
        {
            const bool Done=!N || Run.bSide;
            const float LineY=Y+383+N*37;
            const auto Shade=Done?HudSignalTint:Ice;
            Block(X+28,LineY-6,11,11,Done?Shade:Track);
            Text(N?L(TEXT("Cel poboczny"),TEXT("Side objective")):L(TEXT("Cel główny"),TEXT("Main objective")),X+52,LineY,230,14,HudPaperTint);
            Text(Done?L(TEXT("Wykonano"),TEXT("Completed")):L(TEXT("Pominięto"),TEXT("Skipped")),X+282,LineY,208,14,Shade,1);
        }
        Block(X+28,Y+454,462,72,SurfaceDark);
        const FString Level=OwnerStats.Level>Run.LevelBefore
            ? FString::Printf(TEXT("%d  >  %d"),Run.LevelBefore,OwnerStats.Level) : FString::FromInt(OwnerStats.Level);
        Text(FString(L(TEXT("Poziom  "),TEXT("Level  ")))+Level,X+46,Y+478,204,15,HudPaperTint);
        Text(OwnerNext>0?FString::Printf(TEXT("%d / %d XP"),OwnerStats.Experience,OwnerNext):TEXT("MAX"),X+256,Y+478,216,14,Gold,1);
        Block(X+46,Y+502,426,7,Track);
        Block(X+46,Y+502,426*(OwnerNext>0?FMath::Clamp(float(OwnerStats.Experience)/OwnerNext,0.f,1.f):1.f),7,Gold);
        Block(X+516,Y+124,1,402,Track);
        Text(Saved?L(TEXT("TWOJA SKRZYNIA"),TEXT("YOUR CHEST")):L(TEXT("NAGRODY"),TEXT("REWARDS")),X+544,Y+131,218,14,Ice);
        if(Saved)
        {
            Text(FString::Printf(TEXT("%s   %d / 5"),L(TEXT("Fragmenty"),TEXT("Fragments")),P->Career->GetFragments()),
                X+788,Y+131,304,14,Ice,1);
            const float Open=FrontierRewards::Lift(T);
            const float Cx=X+611,Cy=Y+229;
            const float Lid=Cy-24-Open*35;
            Block(X+544,Y+157,134,122,SurfaceDark);
            for (int32 N=0;N<8;++N)
                Block(Cx-43-N*2,Cy-12-Open*(10+5*N),86+N*4,24+Open*(12+5*N),FLinearColor(1,.52f,.05f,Open*.055f));
            Block(Cx-48,Lid,96,19,Ink);
            Block(Cx-45,Lid+3,90,8,Track);
            Block(Cx-45,Lid+13,90,3,Gold);
            Block(Cx-47,Cy-5,94,42,Ink);
            Block(Cx-43,Cy,86,32,Track);
            Block(Cx-43,Cy+10,86,4,Gold);
            Block(Cx-11,Cy+4,22,17,Ink);
            Block(Cx-6,Cy+10,12,5,Gold);
            for(int32 N=0;N<9 && Open>0;++N)
            {
                const float Step=FMath::Fmod(T*.48f+N*.381966f,1.f);
                Block(Cx+FMath::Sin(N*19.7f)*(25+Step*24),Cy-7-Step*Open*55,3,4,FLinearColor(1,.67f,.12f,Open*(1-Step)));
            }
            auto Gain=[&](int32 Id,const TCHAR* Name,int32 Value,FLinearColor Shade)
            {
                const float X0=X+690+(Id%2)*205, Y0=Y+157+(Id/2)*65;
                Block(X0,Y0,197,57,SurfaceDark);
                Text(Name,X0+12,Y0+28,95,13,Ice);
                Text(FString::Printf(TEXT("+%d"),Value),X0+108,Y0+28,77,16,Shade,1);
            };
            Gain(0,TEXT("XP"),P->SumXP,HudSignalTint);
            Gain(1,L(TEXT("Kredyty"),TEXT("Credits")),P->SumCredits,Gold);
            Gain(2,L(TEXT("Materiały"),TEXT("Salvage")),P->SumMats,HudPaperTint);
            Gain(3,TEXT("Premium"),P->SumPremium,Gold);
            Text(L(TEXT("ZDOBYTY EKWIPUNEK"),TEXT("GEAR RECOVERED")),X+544,Y+309,195,13,Ice);
            if(T>.54f && (P->SumSmall || P->SumLarge))
            {
                FString Kits=L(TEXT("Apteczki"),TEXT("Medkits"));
                if(P->SumSmall) Kits+=FString(L(TEXT("   małe +"),TEXT("   small +")))+FString::FromInt(P->SumSmall);
                if(P->SumLarge) Kits+=FString(L(TEXT("   duże +"),TEXT("   large +")))+FString::FromInt(P->SumLarge);
                Text(Kits,X+746,Y+309,346,15,HudSignalTint,1);
            }
            if (Loot.IsEmpty() && T>.82f)
                Text(L(TEXT("Brak nowego ekwipunku"),TEXT("No new gear")),X+544,Y+431,548,17,Ice,.5f);
            for(int32 N=0;N<Loot.Num();++N)
            {
                const float Fade=FrontierRewards::Card(T,N);
                if (Fade<=0) continue;
                const auto& Gear=Loot[N];
                const auto Tint=Tints[FMath::Clamp(Gear.Grade,0,5)];
                const float Y0=Y+333+N*66, X0=X+544+16*(1-Fade);
                Block(X0,Y0,548,60,SurfaceDark);
                Block(X0,Y0,5,60*Fade,Tint);
                Text(Gear.Label(EN),X0+18,Y0+19,314,15,HudPaperTint);
                Text(Gear.Rarity(EN),X0+18,Y0+42,292,12,Tint);
                Text(Gear.bPending?FString(L(TEXT("W DOSTAWIE"),TEXT("IN TRANSIT"))):Gear.Mount(EN),
                    X0+336,Y0+30,194,12,Ice,1);
            }
        }
        else
        {
            const auto* Reason=P->bPractice?L(TEXT("Trening bez nagród"),TEXT("Training · no rewards")):
                Run.Claim==FrontierPersonalLoot::EClaim::Ineligible?L(TEXT("Brak uprawnień do nagrody"),TEXT("Not eligible for rewards")):
                Run.Claim==FrontierPersonalLoot::EClaim::AlreadyClaimed?L(TEXT("Skrzynia już przyznana"),TEXT("Chest already granted")):
                L(TEXT("Nie udało się zapisać nagród"),TEXT("Could not save rewards"));
            Text(Reason,X+544,Y+321,548,18,P->bPractice?Ice:Danger,.5f);
        }
        Block(X+28,Y+545,1064,1,Track);
        const float ButtonY=Y+320+FrontierRewards::Center(true);
        Block(X+310,ButtonY-28,500,56,Gold);
        Text(FrontierRewards::Skip(Saved,T)?L(TEXT("POKAŻ NAGRODY"),TEXT("REVEAL REWARDS")):
            L(TEXT("WRÓĆ DO MENU"),TEXT("RETURN TO MENU")),X+320,ButtonY,480,17,Ink,.5f);
        return;
    }
