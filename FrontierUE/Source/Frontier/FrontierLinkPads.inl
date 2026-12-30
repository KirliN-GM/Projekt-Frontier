bool FFrontierLink::UsesTouch() const
{
    return Practice || FrontierMobile::Enabled() || FParse::Param(FCommandLine::Get(),TEXT("FrontierLinkTouch"));
}

// Reuse the mission HUD's saved positions, stick curves and per-finger capture.
// Input contains intent for our own seat only. Hits and cooldowns belong to the host.
void FFrontierLink::ReadPads(AFrontierPilot& P,APlayerController& PC,FPacket& D,float Dt)
{
    if(!UsesTouch()) return;
    int32 W=0,H=0;
    const FFrontierSurface Surface(PC,W,H);
    if(W<=0 || H<=0) return;
    const FrontierTouch::FLayout Layout(W,H,P.Preferences.Get());
    FrontierTouch::FSample Sample;
    bool Touched=false;
    for(int32 I=0;I<FrontierTouch::FSample::Fingers;++I)
    {
        auto& Finger=Sample.Contacts[I];
        float X=0,Y=0;
        Finger.New=Surface.Contact(I,X,Y,Finger.Down);
        Finger.Point={X,Y};
        Touched|=Finger.New || Finger.Down;
    }
    float MX=0,MY=0;
    if(!Touched && Surface.Pointer(MX,MY))
    {
        auto& Finger=Sample.Contacts[0];
        Finger.Point={MX,MY};
        Finger.Down=PC.IsInputKeyDown(EKeys::LeftMouseButton);
        Finger.New=PC.WasInputKeyJustPressed(EKeys::LeftMouseButton);
    }
    bool CheckMagazine=false;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    CheckMagazine=Audit && AuditTicks<=26 && FParse::Param(FCommandLine::Get(),TEXT("FrontierReloadQA"));
    if(CheckMagazine)
    {
        Sample={};
        if(AuditTicks==3 || AuditTicks==18) Sample.Contacts[0]={Layout.ReloadButton().Center,true,true};
        if(AuditTicks==10) Sample.Contacts[0]={Layout.Trigger,true,true};
    }
#endif
    FFrontierMotion::FInput Motion{};
    bool Fire=false,Power=false,Menu=false,Camera=false,Settings=false;
    P.Pads.Read(Layout,Sample,P.bSwap,Motion,Fire,Power,Menu,Camera,Settings);
    if(Motion.bMoveHeld) { D.Forward=Motion.StickForward; D.Right=Motion.StickRight; }
    if(Motion.bLookHeld)
        CurrentYaw=FRotator::NormalizeAxis(CurrentYaw+FMath::Min(.05f,Dt)*120.f*Motion.StickTurn);
    SkillTap|=Power;
    DodgeTap|=Motion.bDodge;
    JumpTap|=Motion.bJump;
    if(Expedition && View.Route.Gear)
    {
        const int32 Slot=P.Pads.AidPressed;
        if(Slot>=0 && Slot<3 && !ActionFirst[1] && View.Route.Stock[Self][Slot])
        {
            ChosenPocket=uint8(Slot);
            ExpectedStock=View.Route.Kits[Self];
            KitTap=true;
        }
    }
    else KitTap|=Expedition && P.Pads.AidPressed==1;
    const auto& R=View.Rows[Self];
    ReloadTap|=P.Pads.ReloadPressed && FrontierWeaponClock::CanReload(Loadout(P,Self,R.Role).Capacity,R.Ammo,R.Reload);
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
    if(CheckMagazine)
    {
        const int32 Size=Loadout(P,Self,R.Role).Capacity;
        if((AuditTicks==5 && (R.Fire || R.Reload>0 || R.Ammo!=Size)) ||
           (AuditTicks==16 && (R.Fire!=1 || R.Ammo!=Size-1 || R.Reload>0)) ||
           (AuditTicks==22 && (R.Fire!=1 || R.Ammo!=Size-1 || R.Reload<=0)))
        { Fail(TEXT("FRONTIER_RELOAD ARENA FAIL")); return; }
        if(AuditTicks==22)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_RELOAD ARENA PASS ammo=%d/%d reload=%.2f"),int32(R.Ammo),Size,R.Reload);
        }
    }
#endif
    if(P.Preferences->bAutoAim && !Fire && !CheckMagazine)
    {
        const FVector Facing=FRotator(0,CurrentYaw,0).Vector();
        for(int32 J=0;J<(PvP()?View.Count:Targets);++J)
        {
            const auto& T=View.Rows[PvP()?J:Max+J];
            if(T.HP<=0 || (PvP() && (T.Team==R.Team || FrontierLinked::Hidden(T)))) continue;
            const auto Delta=T.At()-R.At();
            if(FMath::Abs(Delta.Z)<250 && Delta.Size2D()<1800 &&
               FVector::DotProduct(Facing,Delta.GetSafeNormal2D())>.995 && ClearPath(P,R.At(),T.At()))
            { Fire=true; break; }
        }
    }
    FireTap|=Fire;
    D.Firing=FireTap;
}

void FFrontierLink::DrawPads(AFrontierHUD& HUD,AFrontierPilot& P)
{
    if(!UsesTouch() || Status ||
       !View.Started || Self<0 || Self>=View.Count || View.Rows[Self].HP<=0) return;
    auto& Canvas=*HUD.Canvas;
    const FrontierTouch::FLayout Layout(Canvas.SizeX,Canvas.SizeY,P.Preferences.Get());
    const float S=Layout.Scale;
    const bool EN=P.Preferences->bEnglish;
    const FLinearColor Aqua(.14f,.87f,.95f,.84f), Light(.88f,.95f,1,.85f), Amber(1,.57f,.16f,.92f);
    const auto Ring=[&](FVector2D Center,double Radius,const FLinearColor& Color,float Thickness)
    {
        FVector2D Prev=Center+FVector2D(Radius,0);
        for(int32 J=1;J<=36;++J)
        {
            const double Angle=2.*UE_PI*J/36.;
            const FVector2D Next=Center+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
            HUD.DrawLine(Prev.X,Prev.Y,Next.X,Next.Y,Color,Thickness*S);
            Prev=Next;
        }
    };
    for(int32 I=0;I<2;++I)
    {
        const float Radius=Layout.StickRadius[I];
        const auto Center=Layout.Hat[I];
        Ring(Center,Radius,Light,2);
        Ring(Center+P.Pads.Stick[I]*Radius*.69,Radius*.29,Aqua,6);
    }
    using KeyType=FrontierTouch::EControl;
    const auto Key=[&](KeyType Type,FVector2D Center,const FString& Line,const FLinearColor& Ink)
    {
        const double Radius=Layout.Bounds(FrontierTouch::IndexOf(Type),Center).Radius;
        Ring(Center,Radius,Ink,P.Pads.Held(Type)?6.f:2.f);
        FrontierDeck::DrawCaption(Canvas,Line,Center,Radius*1.72,Radius*.34,Ink,.5f);
    };
    if(!Arena) Key(KeyType::Jump,Layout.Jump,EN?TEXT("JUMP"):TEXT("SKOK"),Light);
    if(!Arena) Key(KeyType::Dodge,Layout.Dodge,EN?TEXT("DODGE"):TEXT("UNIK"),Light);
    Key(KeyType::Fire,Layout.Trigger,EN?TEXT("FIRE"):TEXT("OGIEŃ"),Amber);
    const auto& R=View.Rows[Self];
    Key(KeyType::Power,Layout.Power,R.PowerCooldown>0?FString::Printf(TEXT("%.1f"),R.PowerCooldown):
        FString(EN?TEXT("SKILL"):TEXT("MOC")),Aqua);
    if(Expedition && View.Route.Gear)
    {
        for(int32 J=0;J<3;++J)
        {
            const auto At=Layout.Pocket(J);
            HUD.DrawRect(FLinearColor(.01f,.04f,.06f,.78f),At.X-60*S,At.Y-48*S,120*S,96*S);
            FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("+%d%%  ×%d"),J==2?80:50,
                int32(View.Route.Stock[Self][J])),At,104*S,26*S,Aqua,.5f);
        }
    }
    else if(Expedition)
    {
        const auto At=Layout.Pocket(1);
        HUD.DrawRect(FLinearColor(.01f,.04f,.06f,.78f),At.X-60*S,At.Y-48*S,120*S,96*S);
        FrontierDeck::DrawCaption(Canvas,FString::Printf(TEXT("+  ×%d"),int32(View.Route.Kits[Self])),At,104*S,26*S,Aqua,.5f);
    }
    FVector2D Aim;
    if(HUD.ProjectScene(R.At()+FRotator(0,CurrentYaw,0).Vector()*310.+FVector(0,0,90),Aim))
        Ring(Aim,8*S,Light,2);
}
