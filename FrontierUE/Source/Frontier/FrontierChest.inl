    if (P->bCleared)
    {
        // Settlement already committed. Skipping and redrawing never roll or grant loot.
        const float Mid=Total*.5f, Top=H/Scale*.5f-260;
        const float T=P->OutcomeAge;
        const bool Saved=P->OutcomeFirst>=0;
        const auto& Loot=P->Career->GetItems();
        const int32 Count=Saved?Loot.Num()-P->OutcomeFirst:0;
        const FLinearColor Tints[]={Ice,{.24f,1,.47f},{.24f,.56f,1},{.77f,.35f,1},Gold,{1,.26f,.13f}};
        const auto Hue=Count>0?Tints[FMath::Clamp(Loot[P->OutcomeFirst].Grade,0,5)]:Gold;
        const FLinearColor Metal(.075f,.13f,.19f),Carbon(.011f,.027f,.052f);
        Block(0,0,Total,H/Scale,FLinearColor(.001f,.003f,.006f,.62f));
        Block(Mid-415,Top,830,520,HudPanelTint);
        Block(Mid-415,Top,830,3,HudSignalTint);
        Text(EN?TEXT("EXTRACTED"):TEXT("EWAKUACJA UDANA"),Mid-382,Top+44,504,24,HudPaperTint);
        Text(FString::Printf(TEXT("%02d   /   %s"),P->MapId,*(EN?Arena.NameEN:Arena.Name)),Mid+124,Top+44,260,14,HudSignalTint,1);
        Block(Mid-384,Top+82,768,1,Track);
        if (Saved)
        {
            Text(FString::Printf(TEXT("+%d XP      +%d %s      +%d %s      +%d premium"),
                P->SumXP,P->SumCredits,EN?TEXT("credits"):TEXT("kred."),P->SumMats,EN?TEXT("salvage"):TEXT("mat."),P->SumPremium),
                Mid-375,Top+114,750,17,HudPaperTint,.5f);
            const float Cx=Mid-240, Cy=Top+284;
            if (P->bChest)
            {
                const float Open=FrontierRewards::Lift(T);
                const float Shake=(1-Open)*FMath::Sin(55*T)*3.f;
                const float Lid=Cy-35-Open*73;
                for (int32 N=0;N<12;++N)
                {
                    FLinearColor Glow=Hue;
                    Glow.A=Open*.026f;
                    Block(Cx-91-N*3,Cy-8-(6+N*7)*Open,182+6*N,10+(6+N*7)*Open,Glow);
                }
                Block(Cx-106,Lid+Shake,212,29,Carbon);
                Block(Cx-101,Lid+Shake+4,202,18,Metal);
                Block(Cx-97,Lid+Shake+23,194,3,Hue);
                Block(Cx-101,Cy-7,202,79,Carbon);
                Block(Cx-95,Cy,190,65,Metal);
                for (int32 SideSign:{-1,1})
                {
                    Block(Cx+SideSign*72-9,Cy-4,18,72,Carbon);
                    Block(Cx+SideSign*72-5,Cy+10,10,26,Hue);
                    Block(Cx+SideSign*72-9,Lid+Shake+2,18,20,Track);
                }
                Block(Cx-36,Cy+10,72,38,Carbon);
                Block(Cx-16,Cy+26,32,5,Hue);
                Block(Cx-92,Cy-8,184,6,Hue);
                if (Open>0) for (int32 N=0;N<22;++N)
                {
                    const float Pct=FMath::Fmod(T*.48f+N*.381966f,1.f);
                    FLinearColor Dust=Hue;
                    Dust.A=Open*(1-Pct);
                    const float Dx=FMath::Sin(N*19.7f)*(70+Pct*58);
                    Block(Cx+Dx,Cy-9-Pct*Open*112,3,3+6*Pct,Dust);
                }
            }
            else Text(EN?TEXT("NO CHEST"):TEXT("BEZ SKRZYNKI"),Cx-133,Cy,266,16,Ice,.5f);
            Text(FString::Printf(TEXT("%s    %d / 5"),EN?TEXT("Fragments"):TEXT("Fragmenty"),P->Career->GetFragments()),Cx-137,Top+395,274,14,Ice,.5f);
            if (!Count && (!P->bChest || T>.82f))
            {
                Text(EN?TEXT("Credits and materials"):TEXT("Kredyty i materiały"),Mid-77,Top+252,456,19,Hue,.5f);
                Text(EN?TEXT("No new gear"):TEXT("Brak nowego wyposażenia"),Mid-77,Top+294,456,14,Ice,.5f);
            }
            for (int32 N=0;N<Count;++N)
            {
                const float Fade=FrontierRewards::Card(T,N);
                if (Fade<=0) continue;
                const auto& Gear=Loot[P->OutcomeFirst+N];
                const auto Tint=Tints[FMath::Clamp(Gear.Grade,0,5)];
                const float Y0=Top+156+(3-Count)*44+N*88+(1-Fade)*12;
                const float X0=Mid-78+22*(1-Fade);
                Block(X0,Y0,440,79,Carbon);
                Block(X0,Y0,5,79*Fade,Tint);
                Text(Gear.Label(EN),X0+20,Y0+24,397,17,HudPaperTint);
                Text(Gear.Rarity(EN),X0+20,Y0+54,213,14,Tint);
                Text(Gear.bPending?(EN?FString(TEXT("IN TRANSIT")):FString(TEXT("W DOSTAWIE"))):Gear.Mount(EN),X0+242,Y0+54,175,12,Ice,1);
            }
        }
        else Text(P->bPractice?TEXT("Trening / Practice"):TEXT("Błąd zapisu / Save error"),Mid-352,Top+255,704,19,Danger,.5f);
        const float ButtonY=Top+260+FrontierRewards::Center(true);
        Block(Mid-250,ButtonY-28,500,56,Gold);
        Text(FrontierRewards::Skip(P->bChest,T)?(EN?TEXT("R   /   Reveal all"):TEXT("R   /   Pokaż wszystkie nagrody")):
            (EN?TEXT("R   /   Return to menu"):TEXT("R   /   Wróć do menu")),Mid-242,ButtonY,484,16,FLinearColor::Black,.5f);
        return;
    }
