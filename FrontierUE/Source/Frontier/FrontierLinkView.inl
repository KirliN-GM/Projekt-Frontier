#include "FrontierServiceDroneView.h"

// The last rendered snapshot is independent of the last received one. Several
// datagrams can arrive in one UE tick, without replaying one-shot FX per packet.
void FFrontierLink::PresentCombat(AFrontierPilot& P,float Dt)
{
    if(!P.HasMissionView() || !View.Started) return;
    auto& Fx=P.Shared->WorldFx;
    Fx.LinkAdvance(Dt);
    if(Arena && View.Board.Bursts!=Presented.Board.Bursts)
    {
        for(int32 I=0;I<4;++I)
            if((View.Board.Bursts&~Presented.Board.Bursts)&(1u<<I))
                Fx.Explosion(P,Arena->Layout.Barrel(I),float(FrontierWeather::Specs[I/2].Radius),I>=2);
        P.PlayCue(TEXT("Wave"));
    }
    if(View.Broken()!=Presented.Broken()) Fx.LinkBroken(P,View.Broken()&~Presented.Broken());
    const auto& V=View;
    const float Clock=float(Now-Born);
    if(!PvP())
    {
        if(V.Fuel.HP>0 && !Tank.IsValid()) Tank=Fx.ShowFuel(P,V.Fuel.At());
        if(Tank.IsValid()) Tank->SetVisibility(V.Fuel.HP>0);
        if(V.Fuel.Bursts>LastBurst)
        {
            LastBurst=V.Fuel.Bursts;
            Fx.Explosion(P,V.Fuel.At()+FVector(0,0,92),float(FrontierWeather::Specs[0].Radius),false);
            P.PlayCue(TEXT("Wave"));
        }
        for(int32 J=0;J<Targets;++J)
        {
            const auto& R=V.Rows[Max+J];
            const auto& Old=Presented.Rows[Max+J];
            const bool Same=Presented.Started && V.Stage==Presented.Stage && V.FinalBoss==Presented.FinalBoss;
            const bool HitNow=Same && R.HP+R.Armor<Old.HP+Old.Armor;
            const bool Strike=Same && R.Fire>Old.Fire;
            if(HitNow)
            {
                const auto Direction=R.At()-V.Rows[Self].At();
                const bool Broken=R.Armor<=0 && Old.Armor>0;
                Foes[J].Recoil(Direction,(Old.HP+Old.Armor)-(R.HP+R.Armor),Old.Armor>0,Broken,Clock);
                Fx.Contact(P,R.At()+FVector(0,0,V.FinalBoss?110.*FrontierBalance::BossScale(V.Map):110.),Direction,R.Z,Old.Armor,R.Armor,!R.HP,V.FinalBoss!=0);
            }
            if(R.HP<=0) { Foes[J].Hide(Clock,true); continue; }
            if(Strike)
            {
                const auto A=FrontierLinked::Move(V.Map,V.FinalBoss!=0,R.Role,Old.Ammo);
                if(A.Kind==FrontierEncounters::Blast)
                    FrontierLinked::Zones(Old,V.Map,V.FinalBoss!=0,A,[&](FVector Point)
                    { Fx.Explosion(P,Point+FVector(0,0,92),A.Width*100.f,false); });
                else if(A.Kind==FrontierEncounters::Shot)
                    Fx.LinkTrace(R.At()+FVector(0,0,V.FinalBoss?122.*FrontierBalance::BossScale(V.Map):122.),Old.Anchor()+FVector(0,0,90),1);
            }
            const float Wind=R.PowerLeft>0?1.f-R.PowerLeft/FMath::Max(.01f,R.PowerCooldown):0.f;
            Foes[J].Draw(P,R.Role,R.At(),R.Yaw,Clock,V.FinalBoss?335.f*FrontierBalance::BossScale(V.Map):J==0?223.f:169.f,Wind,Strike?1.f:0.f,HitNow?.85f:0.f);
        }
    }
    for(int32 I=0;I<V.Joined;++I)
    {
        const auto& R=V.Rows[I];
        const auto& Old=Presented.Rows[I];
        if(R.Role==3 || Guardians[I][0].IsValid())
        {
            const bool Flying=R.Role==3 && FrontierLinked::Live(R) && R.PowerLeft>0;
            bool Ready=true;
            for(int32 Part=0;Part<FrontierServiceDrone::Parts;++Part)
                Ready &= Guardians[I][Part].IsValid() && Guardians[I][Part]->IsRegistered();
            if(Flying && !Ready)
            {
                for(auto& WeakPart:Guardians[I])
                {
                    if(auto* OldPart=WeakPart.Get())OldPart->DestroyComponent();
                    WeakPart.Reset();
                }
                UStaticMeshComponent* Built[FrontierServiceDrone::Parts]{};
                if(FrontierServiceDrone::Install(P,nullptr,Built))
                    for(int32 Part=0;Part<FrontierServiceDrone::Parts;++Part)Guardians[I][Part]=Built[Part];
            }
            const FVector Offset(-52,66,236+8*FMath::Sin(4*Clock+I));
            const FVector Anchor=Models[I].At+FRotator(0,R.Yaw,0).RotateVector(Offset);
            for(int32 Part=0;Part<FrontierServiceDrone::Parts;++Part)if(auto* Body=Guardians[I][Part].Get())
            {
                if(Flying)FrontierServiceDrone::Pose(*Body,Part,Anchor,R.Yaw,Clock);
                else Body->SetVisibility(false);
            }
        }
        if(!FrontierLinked::Live(R)) continue;
        if(R.PowerLeft>0 && Old.PowerLeft<=0 && R.Team==V.Rows[Self].Team)
            P.PlayCue(R.Role==4?TEXT("SpinUp"):TEXT("OrbCast"));
        if(R.Fire>Old.Fire && !(R.Team!=V.Rows[Self].Team && FrontierLinked::Hidden(R)))
        {
            const auto Axis=FRotator(0,R.Yaw,0).Vector();
            const auto& Model=Models[I];
            const auto* Avatar=Model.Avatar.Get();
            const FVector Muzzle=Avatar && Model.Rig.ClassId!=INDEX_NONE ?
                Avatar->GetActorTransform().TransformPosition(Model.Rig.Muzzle):
                Model.At+Axis*75.+FVector(0,0,119);
            FVector End=Models[I].At+Axis*R.TraceCm+FVector(0,0,110);
            FHitResult Contact;
            if(P.GetWorld()->LineTraceSingleByChannel(Contact,Muzzle,End,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(FrontierLinkTrace),false,&P))) End=Contact.ImpactPoint;
            Fx.LinkTrace(Muzzle,End,R.Role);
            P.QueueReport(R.Role,Loadout(P,I,R.Role),I==Self?0:R.Y<V.Rows[Self].Y?1:2);
        }
    }
    Fx.LinkFX(P,Dt);
    Presented=V;
}

void FFrontierLink::DrawCombat(AFrontierHUD& HUD,AFrontierPilot& P)
{
    if(Self<0 || !View.Started) return;
    const auto& V=View;
    const auto& R=V.Rows[Self];
    auto& Canvas=*HUD.Canvas;
    const bool EN=P.Preferences->bEnglish;
    const float S=FMath::Max(.01f,FMath::Min(Canvas.SizeX/1280.f,Canvas.SizeY/720.f)),C=Canvas.SizeX*.5f;
    const FLinearColor Ink(.009f,.018f,.035f,.94f),Mint(.09f,1,.72f),Gold(1.f,.63f,.19f),Paper(.9f,.95f,1.f),Red(1.f,.21f,.1f),Sky(.09f,.64f,1.f);
    auto* PC=Cast<APlayerController>(P.GetController());
    if(!PC) return;
    const auto Ring=[&](FVector At,float Radius,FLinearColor Hue)
    {
        FVector2D From=FVector2D::ZeroVector,To=FVector2D::ZeroVector;
        bool Prior=false;
        for(int32 N=0;N<=40;++N)
        {
            const FVector Offset=FRotator(0,9.*N,0).Vector()*Radius;
            const bool Good=HUD.ProjectScene(At+Offset+FVector(0,0,8),To);
            if(Good && Prior) HUD.DrawLine(From.X,From.Y,To.X,To.Y,Hue,2*S);
            Prior=Good;
            if(Good) From=To;
        }
    };
    for(int32 I=0;I<V.Joined;++I)
    {
        const auto& T=V.Rows[I];
        if(!FrontierLinked::Live(T) || T.Team!=R.Team || T.PowerLeft<=0) continue;
        if(T.Role==2 || T.Role==3)
            Ring(T.Role==2?T.Anchor():T.At(),FrontierBalance::SupportRadius,T.Role==2?Mint:Sky);
        else Ring(T.At(),65,Gold);
    }
    if(IsDuel() && V.Joined==2 && R.Lives)
    {
        const auto& Rival=V.Rows[1-Self];
        const auto& Suit=P.BaseClasses[Rival.Role];
        const bool Cloaked=FrontierLinked::Hidden(Rival);
        const auto StatusLine=Cloaked?(EN?TEXT("CLOAKED"):TEXT("KAMUFLAŻ")):
            Rival.HP<=0?(EN?TEXT("RESPAWNING"):TEXT("ODRODZENIE")):TEXT("");
        HUD.DrawRect(Ink,C-222*S,74*S,444*S,47*S);
        FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("%s   /   %s   × %d   %s"),
            EN?TEXT("RIVAL"):TEXT("RYWAL"),*(EN?Suit.NameEN:Suit.Name),Rival.Lives,StatusLine),
            FVector2D(C,91*S),430*S,16*S,Paper,.5f);
        if(!Cloaked && Suit.HP>0) HUD.DrawRect(Red,C-208*S,106*S,416*S*FMath::Clamp(Rival.HP/Suit.HP,0.f,1.f),7*S);
        if(Probe && Trial && !Screen && R.Fire>0 && Rival.Fire>0 && Rival.HP>0 && R.HP>0)
        {
            Screen=true;
            FScreenshotRequest::RequestScreenshot(false);
        }
    }
    if(!PvP())
    {
        int32 Focus=INDEX_NONE;
        double Best=DBL_MAX;
        const FVector Aim=FRotator(0,R.Yaw,0).Vector();
        for(int32 J=0;J<Targets;++J)
        {
            const auto& T=V.Rows[Max+J];
            if(T.HP<=0) continue;
            const FVector Delta=T.At()-R.At();
            const double Score=Delta.Size2D()+(FVector::DotProduct(Aim,Delta.GetSafeNormal2D())<.96?1.e8:0.);
            if(Score<Best && (V.FinalBoss || ClearPath(P,R.At(),T.At()))) { Focus=J; Best=Score; }
            if(T.PowerLeft<=0) continue;
            const auto A=FrontierLinked::Move(V.Map,V.FinalBoss!=0,T.Role,T.Ammo);
            const bool Giant=V.FinalBoss && FrontierMilestone::IsMap(V.Map);
            if(Giant && A.Kind==FrontierEncounters::Shot)
            {
                // The server freezes yaw at wind-up. Show every lane, including
                // the central safe gap of an even-numbered fan on map 20.
                const FVector StartAt=T.At()+FVector(0,0,8);
                for(int32 N=0;N<A.Count;++N)
                {
                    const auto Ray=FRotator(0,T.Yaw+(N-.5*(A.Count-1))*A.Width,0).Vector();
                    HUD.GroundLine(StartAt,StartAt+Ray*(A.Reach*100.),Red,1.5f*S);
                }
            }
            else if(Giant && A.Kind==FrontierEncounters::Dash)
            {
                const FVector Axis=(T.Anchor()-T.At()).GetSafeNormal2D();
                const FVector Side=FVector(-Axis.Y,Axis.X,0)*(A.Width*100.);
                for(int32 Sign : {-1,1})
                {
                    const FVector Edge=Side*Sign+FVector(0,0,8);
                    HUD.GroundLine(T.At()+Edge,T.Anchor()+Edge,Red,2.f*S);
                }
                Ring(T.Anchor(),A.Width*100.f,Red);
            }
            else if(A.Kind==FrontierEncounters::Blast)
                FrontierLinked::Zones(T,V.Map,V.FinalBoss!=0,A,[&](FVector Point){ Ring(Point,A.Width*100.f,Red); });
            else if(A.Kind==FrontierEncounters::Shot || A.Kind==FrontierEncounters::Dash)
                Ring(T.Anchor(),A.Kind==FrontierEncounters::Shot?60.f:A.Width*100.f,Red);
            else Ring(T.At(),A.Reach*100.f,Red);
        }
        if(Focus!=INDEX_NONE && R.Lives)
        {
            const auto& T=V.Rows[Max+Focus];
            const auto& Card=FrontierCodex::Records[T.Role];
            const auto& Site=P.Campaign.Maps[V.Map-1];
            const auto Cap=FrontierLinked::Health(Site,V.Count,T.Role,V.FinalBoss!=0,Focus==0,ShortFixture());
            const TCHAR* Prefix=V.FinalBoss && FrontierMilestone::IsMap(V.Map)?(EN?TEXT("COLOSSUS  /  "):TEXT("KOLOS  /  ")):TEXT("");
            const FString EnemyTitle=V.FinalBoss?FString(Prefix)+(EN?Site.BossEN:Site.Boss):FString(EN?Card.English:Card.PL);
            HUD.DrawRect(Ink,C-251*S,73*S,502*S,54*S);
            FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("%s    HP %d / %d    %s %d"),
                *EnemyTitle,FMath::CeilToInt(T.HP),FMath::CeilToInt32(Cap.X),
                EN?TEXT("ARMOR"):TEXT("PANCERZ"),FMath::CeilToInt(T.Armor)),FVector2D(C,87*S),485*S,17*S,Paper,.5f);
            HUD.DrawRect(Red,C-240*S,101*S,480*S*float(T.HP/Cap.X),9*S);
            if(Cap.Y>0) HUD.DrawRect(Sky,C-240*S,113*S,480*S*float(T.Armor/Cap.Y),6*S);
            if(Probe && CombatProbe && !Screen && (!Trial || (V.FinalBoss && T.HP+T.Armor<.8*(Cap.X+Cap.Y))))
            {
                Screen=true;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK THREAT wave=%d target=%d hp=%.1f limit=%.1f guard=%.0f"),V.Stage,Focus,T.HP,Cap.X,T.Armor);
                FScreenshotRequest::RequestScreenshot(false);
            }
        }
        if(V.Fuel.HP>0)
        {
            FVector2D At;
            if(HUD.ProjectScene(V.Fuel.At()+FVector(0,0,249),At))
            {
                const auto& Spec=FrontierWeather::Specs[0];
                const bool Danger=Spec.Reaches(FVector::DistSquared(V.Fuel.At()+FVector(0,0,Spec.Height*.5),R.At()+FVector(0,0,100)));
                const FString Info=FString::Printf(TEXT("%s%s  %.1f m"),Danger?TEXT("!  "):TEXT(""),
                    EN?TEXT("FUEL"):TEXT("PALIWO"),Spec.Radius*.01);
                FrontierDeck::DrawCaption(Canvas,Info,At,140*S,14*S,Danger?Red:Gold,.5f);
            }
        }
    }
    if(!R.Lives || R.HP<=0) return;
    const auto& Kit=Loadout(P,Self,R.Role);
    const auto Text=[&](float X,float Y,float Width,const FString& Line,FLinearColor Color)
    {
        FrontierDeck::DrawCaption(Canvas,Line,FVector2D(C+X*S,Y*S),Width*S,17*S,Color,.5f);
    };
    const FLinearColor Accent=R.PowerLeft>0?Mint:R.PowerCooldown>0?Gold:Sky;
    const bool Touch=UsesTouch();
    if(Touch)
    {
        HUD.DrawRect(Ink,C-136*S,510*S,272*S,38*S);
        Text(0,529,249,FString::Printf(TEXT("%s   %.1f s"),*(EN?Kit.AbilityEN:Kit.Ability),
            R.PowerLeft>0?R.PowerLeft:R.PowerCooldown),Accent);
    }
    else
    {
    HUD.DrawRect(Ink,C+380*S,620*S,234*S,68*S);
    HUD.DrawRect(Accent,C+380*S,620*S,234*S*FMath::Clamp(R.PowerLeft>0?R.PowerLeft/Kit.Duration:1-R.PowerCooldown/Kit.Cooldown,0.f,1.f),4*S);
    Text(497,642,218,FString::Printf(TEXT("C   /   %s"),*(EN?Kit.AbilityEN:Kit.Ability)),Accent);
    Text(497,669,212,R.PowerCooldown>0?FString::Printf(TEXT("%s  %.1f s"),
        R.PowerLeft>0?(EN?TEXT("ACTIVE"):TEXT("AKTYWNA")):(EN?TEXT("COOLDOWN"):TEXT("ODNOWA")),
        R.PowerLeft>0?R.PowerLeft:R.PowerCooldown):(EN?TEXT("READY"):TEXT("GOTOWA")),Paper);
    HUD.DrawRect(Ink,C-136*S,650*S,272*S,38*S);
    }
    if(!Touch) Text(0,669,249,R.Reload>0?FString::Printf(TEXT("%s   %.1f s"),EN?TEXT("RELOAD"):TEXT("PRZEŁADOWANIE"),R.Reload):
        FString::Printf(TEXT("%s    %d / %d"),*Kit.Weapon,int32(R.Ammo),Kit.Capacity),Paper);
    if(R.Effects&FrontierLinked::Care) Text(-503,614,240,EN?TEXT("+  HEALING"):TEXT("+  LECZENIE"),Mint);
    if(R.Effects&FrontierLinked::Drone) Text(-503,640,240,EN?TEXT("DRONE   /   -25%"):TEXT("DRON   /   -25%"),Sky);
}
