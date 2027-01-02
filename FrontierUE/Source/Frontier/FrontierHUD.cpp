#include "FrontierGame.h"
#include "FrontierDischarge.h"
#include "FrontierPlayerController.h"
#include "CanvasTypes.h"
#include "SceneView.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Math/TranslationMatrix.h"
#include "Misc/ScopeExit.h"
#endif
#include "FrontierLink.h"
#include "FrontierWatch.h"
#include "FrontierBalance.h"
#include "FrontierStory.h"
#include "FrontierReactions.h"
#include "FrontierRewards.h"
#include "FrontierMVP.h"
#include "FrontierCodex.h"
#include "FrontierVitals.h"
#include "Engine/World.h"
#include "FrontierMobile.h"
#include "FrontierMenuSave.h"
#include "FrontierCareer.h"
#include "FrontierGlyphs.h"
#include "FrontierReloadHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const FLinearColor HudSignalTint(.16f,.96f,.87f);
    const FLinearColor HudDangerTint(1.f,.21f,.06f);
    const FLinearColor HudPaperTint(.90f,.93f,.99f);
    const FLinearColor HudPanelTint(.006f,.014f,.021f,.905f);
    FVector Yard(float X, float Z) { return FVector(100.f*Z,100.f*X,14); }

    // The award is frozen by the mission rules. Resolve the name and role
    // of the winner, never the active pawn (it can change after a death).
    void DrawMissionMVP(AHUD& HUD,UCanvas& Board,const AFrontierPilot& Pilot,const FFrontierData& Data,
                        bool EN,float Scale,float Left,float Top,float Width)
    {
        const auto& Winner=Pilot.MissionMVP();
        const int32 Role=Pilot.MVPRole();
        if (Winner.Id<=0 || !Data.Classes.IsValidIndex(Role)) return;
        const auto& ClassInfo=Data.Classes[Role];
        const FLinearColor Ink(.009f,.019f,.035f),Gold(1.f,.65f,.16f),Muted(.60f,.76f,.85f);
        const auto Box=[&](float X,float Y,float W,float H,FLinearColor Color)
        {
            if (W>0) HUD.DrawRect(Color,(Left+X)*Scale,(Top+Y)*Scale,W*Scale,H*Scale);
        };
        const auto Caption=[&](const FString& Value,float X,float Y,float W,float Size,FLinearColor Color,float Anchor=0.f)
        {
            FrontierDeck::DrawCaption(Board,Value,{(Left+X+W*Anchor)*Scale,(Top+Y)*Scale},W*Scale,Size*Scale,Color,Anchor);
        };
        const auto Decimal=[EN](double Value)
        {
            FString Result=FString::Printf(TEXT("%.1f"),Value);
            if (!EN) Result.ReplaceInline(TEXT("."),TEXT(","));
            return Result;
        };

        // Gold rank insignia, identity and four fixed metric columns.
        // The narrow variant must also fit the 616-unit defeat panel.
        const bool Narrow=Width<800.f;
        const float Badge=Narrow?62.f:76.f;
        const float Stats=Narrow?248.f:410.f;
        const float Cell=(Width-Stats)*.25f;
        Box(0,0,Width,64,FLinearColor(.019f,.047f,.075f));
        Box(0,0,Badge,64,Gold);
        FrontierDeck::Glyph(HUD,FrontierDeck::EIcon::Classes,(Left+Badge*.5f)*Scale,(Top+19)*Scale,27*Scale,Ink);
        Caption(TEXT("MVP"),0,46,Badge,16,Ink,.5f);
        Caption(Pilot.MVPName(),Badge+14,21,Stats-Badge-28,Narrow?16.f:19.f,HudPaperTint);
        Caption(EN?ClassInfo.NameEN:ClassInfo.Name,Badge+14,45,Stats-Badge-28,13,Gold);

        const auto Stat=[&](int32 Index,const TCHAR* Label,const FString& Value)
        {
            const float X=Stats+Cell*Index;
            Box(X,12,1,40,FLinearColor(.075f,.15f,.21f));
            Caption(Label,X+5,18,Cell-10,Narrow?10.f:12.f,Muted,.5f);
            Caption(Value,X+5,42,Cell-10,Narrow?14.f:17.f,Index==3?Gold:HudPaperTint,.5f);
        };
        Stat(0,EN?TEXT("DAMAGE"):TEXT("OBRAŻENIA"),FString::Printf(TEXT("%.0f"),Winner.Damage));
        Stat(1,EN?TEXT("OBJECTIVES"):TEXT("CELE"),FString::Printf(TEXT("%.0f"),Winner.Objectives));
        Stat(2,EN?TEXT("TEAMWORK"):TEXT("WSPÓŁPRACA"),Decimal(Winner.Team));
        Stat(3,EN?TEXT("SCORE"):TEXT("WYNIK"),Decimal(Winner.Score)+TEXT(" / 100"));
    }

    struct FCrewListPlacement
    {
        float X=16,Y=152,Step=50;
    };

    FCrewListPlacement PlaceCrewList(float W,float H,float Scale,int32 Count,bool Weapon,
        const UFrontierMenuSave* Preferences)
    {
        // On the default layout the second weapon, when equipped, occupies
        // the first row. Keep the saved controls and their hit areas intact.
        if (Preferences->HudCenters.IsEmpty() && Preferences->HudSizes.IsEmpty() &&
            Preferences->StickLY<0 && Preferences->StickLSize<=1.5f)
            // The desktop keyboard strip raises the left stick's outer
            // edge to y=338.7 at 16:9. Compact three rows above it.
            return {16,Weapon?202.f:152.f,Weapon && Count==3?46.f:50.f};
        const FrontierTouch::FLayout Layout(W,H,Preferences);
        const auto Free=[&](float X,float Y,float Step)
        {
            const FVector2D Half(156,(Step*Count-4)*.5);
            const FrontierTouch::FLayout::FFootprint Region{(FVector2D(X,Y)+Half)*Scale,Half*Scale,0};
            for (int32 I=0;I<2;++I)
                if (Region.Overlaps({Layout.Hat[I],FVector2D::ZeroVector,Layout.StickReach[I]},3*Scale)) return false;
            for (int32 I=0;I<FrontierTouch::ButtonCount;++I)
            {
                if (!Weapon && FrontierTouch::Buttons[I]==FrontierTouch::EControl::Weapon) continue;
                if (Region.Overlaps(Layout.Bounds(I,Layout.Position(I)),3*Scale)) return false;
            }
            return true;
        };
        for (const float X:{16.f,148.f,224.f})
            for (const float Step:{50.f,42.f,36.f})
                for (float Y=152;Y+Step*Count<=388;Y+=10)
                    if (Free(X,Y,Step)) return {X,Y,Step};
        // A highly customized profile can occupy the entire left column.
        // Leave the aim reticle and action cluster clear in this case.
        return {16,Weapon?226.f:152.f,36};
    }

    struct FFrontierCommsCard
    {
        float X,Y,Width,Height;
        bool Inline=false;
    };

    FFrontierCommsCard PlaceFrontierComms(float W,float H,float Scale,const UFrontierMenuSave* Preferences,
        bool Weapon,bool CrewOverlay,bool TwoLines,const FVector2D& Sight)
    {
        const float Mid=W*.5f/Scale,Height=TwoLines?56.f:44.f;
        // The expanded squad ends at CY+201. Controls and the key strip are hidden.
        if(CrewOverlay) return {Mid-232,H*.5f/Scale+217,464,Height};

        const FrontierTouch::FLayout Layout(W,H,Preferences);
        using FFootprint=FrontierTouch::FLayout::FFootprint;
        const auto Free=[&](const FFrontierCommsCard& Card)
        {
            const FVector2D Half(Card.Width*.5,Card.Height*.5);
            const FFootprint Region{(FVector2D(Card.X,Card.Y)+Half)*Scale,Half*Scale,0};
            const double Gap=6*Scale;
            if(Region.Overlaps({Sight,FVector2D::ZeroVector,18*Scale},Gap)) return false;
            for(int32 I=0;I<2;++I)
            {
                if(Region.Overlaps({Layout.Hat[I],FVector2D::ZeroVector,Layout.StickReach[I]},Gap)) return false;
                const auto Label=Layout.Hat[I]+FVector2D(0,Layout.StickRadius[I]+20*Layout.Scale);
                if(Region.Overlaps({Label,FVector2D(66,24)*Layout.Scale,0},Gap)) return false;
            }
            for(int32 I=0;I<FrontierTouch::ButtonCount;++I)
            {
                if(!Weapon && FrontierTouch::Buttons[I]==FrontierTouch::EControl::Weapon) continue;
                if(Region.Overlaps(Layout.Bounds(I,Layout.Position(I)),Gap)) return false;
            }
            return true;
        };
        // Use the top of the hit area, not the smaller kit artwork. This keeps
        // the card below the world notice at 70% height and above the keyboard.
        const float Bottom=(Layout.AidCenter.Y-48*Layout.Scale)/Scale-8.f;
        for(float Width:{464.f,420.f,388.f,348.f})
            for(float Offset:{0.f,-44.f,44.f,-88.f,88.f,-136.f,136.f})
            {
                const FFrontierCommsCard Card{Mid+Offset-Width*.5f,Bottom-Height,Width,Height};
                if(Free(Card)) return Card;
            }
        // A custom pad can fill the whole lower lane. Use the clear strip
        // between the target gauge (ends at 70) and squad notice (starts at 126).
        for(float Width:{536.f,464.f,400.f,352.f})
            for(float Offset:{0.f,-48.f,48.f,-112.f,112.f})
            {
                if(Width*.5f+FMath::Abs(Offset)>290.f) continue;
                const FFrontierCommsCard Card{Mid+Offset-Width*.5f,77,Width,42,true};
                if(Free(Card)) return Card;
            }
        // Even a relocated trigger leaves this part of the header clear.
        // If a projected shot crosses it, keep the wider side of the sight.
        const float Left=Mid-288,Right=Mid+64,AimX=float(Sight.X/Scale);
        const bool UseLeft=AimX>(Left+Right)*.5f;
        const float Room=FMath::Min(Right-Left,(UseLeft?AimX-Left:Right-AimX)-24.f);
        for(float Width:{320.f,280.f,244.f,192.f})
        {
            if(Width<=Room) break;
            for(float Offset:{0.f,-44.f,44.f,-88.f,88.f,-136.f,136.f})
            {
                const FFrontierCommsCard Card{Mid+Offset-Width*.5f,Bottom-Height,Width,Height};
                if(Free(Card)) return Card;
            }
        }
        return {UseLeft?Left:Right-Room,77,Room,42,true};
    }
}

void AFrontierHUD::GroundLine(const FVector& A, const FVector& B, FLinearColor Color, float Thickness)
{
    const FVector From = ProjectScene(A), To = ProjectScene(B);
    if (From.Z > 0 && To.Z > 0)
        DrawLine(From.X,From.Y,To.X,To.Y,Color,Thickness);
}

void AFrontierHUD::Arc(FVector Center, double Radius, double Start, double Sweep, FLinearColor Color)
{
    FVector Last = Center + Radius * FVector(FMath::Cos(Start),FMath::Sin(Start),0);
    for (int32 I=1; I<=36; ++I)
    {
        const double Angle = Start + Sweep*I/36;
        FVector Next = Center + Radius * FVector(FMath::Cos(Angle),FMath::Sin(Angle),0);
        GroundLine(Last,Next,Color);
        Last = Next;
    }
}

void AFrontierHUD::DrawLootCard(AFrontierPilot& Pilot,int32 PilotRole,int32 Card,float Left,float Top,float Scale)
{
    const auto& Result=Pilot.Shared->Debrief;
    if (!Result.Gear.IsValidIndex(Card)) return;
    const bool EN=Pilot.Preferences->bEnglish;
    const auto& Item=Result.Gear[Card];
    const auto& Career=*Pilot.Career;
    const auto Offer=Result.Offer(Career,PilotRole,Card);
    using EFit=FFrontierDebrief::EFit;
    const FLinearColor Background(.012f,.031f,.055f), Track(.065f,.115f,.16f), Ice(.64f,.78f,.87f), Gold(1,.64f,.15f);
    const FLinearColor Colors[]={Ice,{.24f,1,.47f},{.24f,.56f,1},{.77f,.35f,1},Gold,{1,.26f,.13f}};
    const auto Tint=Colors[FMath::Clamp(Item.Grade,0,5)];
    const auto Box=[&](float X,float Y,float W,float H,FLinearColor Color)
    { DrawRect(Color,(Left+X)*Scale,(Top+Y)*Scale,W*Scale,H*Scale); };
    const auto Caption=[&](const FString& Value,float X,float Y,float Width,float Size,FLinearColor Color,float Anchor=0.f)
    {
        FrontierDeck::DrawCaption(*Canvas,Value,{(Left+X+Width*Anchor)*Scale,(Top+Y)*Scale},Width*Scale,Size*Scale,Color,Anchor);
    };
    const auto L=[EN](const TCHAR* PL,const TCHAR* English){return EN?English:PL;};
    Box(0,0,403,117,Background);
    Box(0,0,4,117,Tint);
    Caption(Item.Label(EN),14,16,248,16,HudPaperTint);
    Caption(Item.Rarity(EN)+TEXT("   /   ")+Item.Mount(EN),14,36,248,13,Tint);
    FString Hint=Item.ScaleLabel(EN);
    if (Result.FailedCard==Card) Hint=L(TEXT("Nie udało się zapisać zmiany"),TEXT("Equipment change not saved"));
    else if (Offer.Transfer!=MIN_int32)
    {
        const auto Name=Offer.Transfer>=0?Career.GetItems()[Offer.Transfer].Label(EN):
            FString(L(TEXT("stos materiałów"),TEXT("material stack")));
        Hint=FString(L(TEXT("Do dostawy trafi "),TEXT("Moved to transit on equip · ")))+Name;
    }
    Caption(Hint,14,54,248,12,Result.FailedCard==Card?HudDangerTint:Gold);
    FString Action;
    switch(Offer.State)
    {
    case EFit::Ready: Action=L(TEXT("ZAŁÓŻ"),TEXT("EQUIP")); break;
    case EFit::Worn: Action=L(TEXT("ZAŁOŻONO"),TEXT("EQUIPPED")); break;
    case EFit::WrongClass: Action=L(TEXT("INNA KLASA"),TEXT("CLASS LOCK")); break;
    case EFit::TooEarly: Action=FString::Printf(TEXT("%s %d"),L(TEXT("OD POZ."),TEXT("LEVEL")),Item.RequiredLevel); break;
    case EFit::Full: Action=L(TEXT("PEŁNY MAGAZYN"),TEXT("STORAGE FULL")); break;
    default: Action=L(TEXT("NIEDOSTĘPNE"),TEXT("UNAVAILABLE")); break;
    }
    const auto Button=FrontierRewards::FCard{0,0}.Equip(Card);
    const float X0=Button.X-Button.W*.5f,Y0=Button.Y-Button.H*.5f;
    const bool Ready=Offer.State==EFit::Ready,Worn=Offer.State==EFit::Worn;
    Box(X0,Y0,Button.W,Button.H,Ready?HudSignalTint:Track);
    Caption(Action,X0+5,Button.Y,Button.W-10,Ready?16.f:13.f,Ready?Background:Worn?HudSignalTint:Gold,.5f);
    Box(14,66,379,1,Track);
    if (!Item.BonusCount())
    {
        const int32 Current=Career.EquippedAt(PilotRole,Item.Slot());
        if (Ready && Career.GetItems().IsValidIndex(Current))
        {
            const auto& Old=Career.GetItems()[Current];
            Caption(FString(L(TEXT("Zastąpi  "),TEXT("Replaces  ")))+Old.Label(EN)+TEXT("  /  ")+Old.Rarity(EN),
                14,91,379,13,Ice);
        }
        else Caption(L(TEXT("Bez dodatkowych bonusów"),TEXT("No bonus stats")),14,91,379,13,Ice);
    }
    for(int32 I=0;I<Item.BonusCount();++I)
        Caption(Item.BonusLabel(I,EN),14+(I%2)*192,80+(I/2)*22,186,13,HudSignalTint);
}

void AFrontierHUD::DrawResultActions(AFrontierPilot& Pilot,float Scale)
{
    const bool EN=Pilot.Preferences->bEnglish,Team=Pilot.CoopSize()>0,Lost=Pilot.Shared->Crew.Lost;
    const int32 Current=Pilot.Shared->MapId,Destination=Pilot.NextDestination();
    const bool Picker=Pilot.bShowCrewMaps && Team && Destination;
    const FLinearColor Ink(.003f,.012f,.026f),Tile(.024f,.064f,.098f),Gold(1.f,.64f,.15f),Ice(.64f,.78f,.87f);
    const auto L=[EN](const TCHAR* PL,const TCHAR* English){return EN?English:PL;};
    const auto Box=[&](float X,float Y,float W,float H,FLinearColor C)
    {
        DrawRect(C,Canvas->SizeX*.5f+X*Scale,Canvas->SizeY*.5f+Y*Scale,W*Scale,H*Scale);
    };
    const auto Line=[&](const FString& S,float X,float Y,float W,float Size,FLinearColor C)
    {
        FrontierDeck::DrawCaption(*Canvas,S,{Canvas->SizeX*.5f+X*Scale,Canvas->SizeY*.5f+Y*Scale},W*Scale,Size*Scale,C,.5f);
    };
    if(Picker)
    {
        DrawRect({.001f,.004f,.01f,.82f},0,0,Canvas->SizeX,Canvas->SizeY);
        Box(-560,-308,1120,616,Ink);
        Box(-560,-308,1120,4,HudSignalTint);
        Line(L(TEXT("WYBIERZ MAPĘ I ROZPOCZNIJ MISJĘ"),TEXT("CHOOSE A MAP AND DEPLOY")),-115,-262,828,22,HudPaperTint);
        Line(FString::Printf(TEXT("%s   %d/3"),L(TEXT("TEN SAM SKŁAD"),TEXT("SAME SQUAD")),Pilot.CoopSize()),
            -115,-232,828,14,HudSignalTint);
    }
    FrontierRewards::Buttons(Team,Lost,Destination>0,Picker,[&](FrontierRewards::FButton B)
    {
        const float Left=B.X-B.W*.5f,Top=B.Y-B.H*.5f;
        if(B.Action>0)
        {
            const auto& Sector=Pilot.Campaign.Maps[B.Action-1];
            const bool Repeat=B.Action==Current;
            const auto Tint=Repeat?Gold:HudSignalTint;
            Box(Left,Top,B.W,B.H,Tile);
            Box(Left,Top,3,B.H,Tint);
            Line(FString::Printf(TEXT("%s   %02d"),Repeat?L(TEXT("POWTÓRZ"),TEXT("REPLAY")):L(TEXT("MAPA"),TEXT("MAP")),B.Action),
                B.X,B.Y-15,B.W-24,13,Tint);
            Line(EN?Sector.NameEN:Sector.Name,B.X,B.Y+13,B.W-20,17,HudPaperTint);
            return;
        }
        const bool Primary=B.Action==FrontierRewards::Proceed || (Lost && B.Action==FrontierRewards::Again);
        Box(Left,Top,B.W,B.H,Primary?Gold:Tile);
        if(!Primary) Box(Left,Top+B.H-3,B.W,3,B.Action==FrontierRewards::Menu?Ice:HudSignalTint);
        FString Caption=TEXT("MENU");
        if(B.Action==FrontierRewards::Again)
            Caption=Lost?FString(L(TEXT("KONTYNUUJ · POWTÓRZ"),TEXT("CONTINUE · RETRY"))):
                FString::Printf(TEXT("%s   %02d"),L(TEXT("POWTÓRZ"),TEXT("REPLAY")),Current);
        if(B.Action==FrontierRewards::Change) Caption=L(TEXT("ZMIEŃ MAPĘ"),TEXT("CHANGE MAP"));
        if(B.Action==FrontierRewards::Close) Caption=L(TEXT("WRÓĆ"),TEXT("BACK"));
        if(B.Action==FrontierRewards::Proceed)
            Caption=Destination==Current?FString(L(TEXT("KONTYNUUJ · POWTÓRZ FINAŁ"),TEXT("CONTINUE · REPLAY FINALE"))):
                FString::Printf(TEXT("%s   %02d"),L(TEXT("KONTYNUUJ  /  MAPA"),TEXT("CONTINUE  /  MAP")),Destination);
        Line(Caption,B.X,B.Y,B.W-18,Lost?14:17,Primary?Ink:HudPaperTint);
    });
}

void AFrontierHUD::DrawCrew(AFrontierPilot& Pilot,float Scale)
{
    const auto& Crew=Pilot.Shared->Crew;
    if (!Crew.Count || !Pilot.NetworkDesk || Pilot.Shared->bCleared) return;
    const auto& Directory=Pilot.NetworkDesk->Directory;
    const auto Room=Directory.Room(Crew.Room);
    const bool EN=Pilot.Preferences->bEnglish;
    const bool Expanded=Crew.Status || Crew.Lost;
    const int32 Grace=Directory.Grace(1);
    const int32 Elapsed=FMath::Max(0,FMath::FloorToInt(Crew.Age));
    const float W=Canvas->SizeX/Scale,H=Canvas->SizeY/Scale,Mid=W*.5f,CY=H*.5f;
    const FLinearColor Ink(.003f,.012f,.026f),Row(.014f,.039f,.063f,.97f);
    const FLinearColor Track(.065f,.115f,.16f),Ice(.59f,.75f,.84f),Gold(1.f,.63f,.15f);
    const auto L=[EN](const TCHAR* PL,const TCHAR* English){return EN?English:PL;};
    const auto Block=[&](float X,float Y,float Width,float Height,FLinearColor Color)
    {
        if (Width>0) DrawRect(Color,X*Scale,Y*Scale,Width*Scale,Height*Scale);
    };
    const auto Text=[&](const FString& Str,float X,float Y,float Width,float Points,FLinearColor Color,float Align=0.f)
    {
        FrontierDeck::DrawCaption(*Canvas,Str,{(X+Width*Align)*Scale,Y*Scale},Width*Scale,Points*Scale,Color,Align);
    };
    const auto Accent=Crew.Lost || Crew.Confirm?HudDangerTint:Grace?Gold:HudSignalTint;
    if (Expanded)
    {
        Block(0,0,W,H,FLinearColor(.001f,.004f,.01f,.55f));
        const bool Award=Crew.Lost && Pilot.MissionMVP().Id>0;
        // Grow upwards only. The return button stays on its touch target.
        const float Lift=Award?80.f:0.f;
        const float Header=CY-Lift;
        Block(Mid-332,Header-201,664,402+Lift,FLinearColor(.003f,.012f,.026f,.97f));
        Block(Mid-332,Header-201,664,4,Accent);
        FrontierDeck::Glyph(*this,FrontierDeck::EIcon::Shield,(Mid-289)*Scale,(Header-161)*Scale,32*Scale,Accent);
        Text(Crew.Lost?L(TEXT("KONIEC MISJI"),TEXT("MISSION ENDED")):
            Crew.Confirm?L(TEXT("OPUŚCIĆ MISJĘ?"),TEXT("LEAVE THE MISSION?")):
            L(TEXT("STATUS DRUŻYNY"),TEXT("SQUAD STATUS")),Mid-260,Header-161,418,21,HudPaperTint);
        Text(FString::Printf(TEXT("%02d:%02d"),Elapsed/60,Elapsed%60),Mid+163,Header-161,145,20,Accent,1);
        const auto& Arena=Pilot.Campaign.Maps[Pilot.Shared->MapId-1];
        Text(FString::Printf(TEXT("PvE   /   %02d   %s"),Pilot.Shared->MapId,*(EN?Arena.NameEN:Arena.Name)),
            Mid-308,Header-126,315,13,Ice);
        Text(FString::Printf(TEXT("%s   %d/3"),L(TEXT("ETAP"),TEXT("STAGE")),FMath::Min(Crew.Stage+1,3)),
            Mid+28,Header-126,107,13,Ice,1);
        for (int32 I=0;I<3;++I)
        {
            const float X=Mid+148+I*55;
            Block(X,Header-129,50,6,I<Crew.Stage?HudSignalTint:Track);
            if (I==Crew.Stage) Block(X,Header-129,14,6,Gold);
        }
        if (Award) DrawMissionMVP(*this,*Canvas,Pilot,Pilot.Campaign,EN,Scale,Mid-308,CY-181,616);
    }
    static const FName Faces(TEXT("FrontierFaces"));
    if (!DeckArt.Contains(Faces))
        DeckArt.Add(Faces,LoadObject<UTexture2D>(nullptr,TEXT("/Game/Frontier/Textures/FrontierFaces.FrontierFaces")));
    auto* Atlas=DeckArt.FindChecked(Faces).Get();
    const auto Placement=Expanded?FCrewListPlacement{Mid-308,CY-104,54}:
        PlaceCrewList(Canvas->SizeX,Canvas->SizeY,Scale,Crew.Count,Pilot.PilotGear->SecondaryIndex!=INDEX_NONE,Pilot.Preferences.Get());
    const float X=Placement.X,Width=Expanded?616:312,Height=Placement.Step-4;
    for (int32 I=0;I<Crew.Count;++I)
    {
        const auto& Seat=Crew.Seat[I];
        if (!Pilot.Campaign.Classes.IsValidIndex(Seat.Role)) continue;
        const auto& Kit=Pilot.Campaign.Classes[Seat.Role];
        const auto* Found=Room.Members.FindByPredicate([&](const FFrontierMember& M){return M.Id==Seat.Id;});
        const auto Member=Found?*Found:Directory.Member(Seat.Id);
        const bool Away=Member.bLeft || !Found;
        const float Current=Away || !Member.Lives?0.f:FMath::Max(0.f,I?Seat.HP:Pilot.PilotGear->Life);
        const float HP=FMath::Clamp(Current/FMath::Max(1.f,Kit.HP),0.f,1.f);
        const float Respawn=I?Seat.Respawn:Crew.Down;
        const FLinearColor Color=Away || HP<=.25f?HudDangerTint:Member.bIdle?Gold:HudSignalTint;
        const float Top=Placement.Y+Placement.Step*I;
        const float Size=Height-8,Start=X+Size+15;
        Block(X,Top,Width,Height,Expanded?Row:HudPanelTint);
        Block(X,Top,3,Height,I?Track:Color);
        const int32 Face=Seat.Id==1?FMath::Clamp(Pilot.Preferences->Portrait,0,23):Seat.Id==2?8:Seat.Id==3?14:18;
        if (Atlas && Atlas->GetSizeY()>0)
            DrawTexture(Atlas,(X+7)*Scale,(Top+4)*Scale,Size*Scale,Size*Scale,(Face%6+.005f)/6,
                (Face/6+.005f)/6,.99f/6,.99f/6,FLinearColor::White,BLEND_Opaque);
        else FrontierDeck::Glyph(*this,FrontierDeck::EIcon::Pilot,(X+7+Size*.5f)*Scale,(Top+Height*.5f)*Scale,Size*Scale,Ice);
        const FString State=Away?L(TEXT("WYSZEDŁ"),TEXT("LEFT")):
            Member.bIdle?FString::Printf(TEXT("%s %d s"),L(TEXT("POWRÓT"),TEXT("REJOIN")),Directory.Grace(Seat.Id)):
            !Member.Lives?L(TEXT("POLEGŁ"),TEXT("OUT")):
            Respawn>0?FString::Printf(TEXT("%s %.1f s"),L(TEXT("ODRODZENIE"),TEXT("RESPAWN")),Respawn):
            (EN?Kit.NameEN:Kit.Name);
        const FString Life=FString::Printf(TEXT("%s %d/3"),L(TEXT("ŻYCIA"),TEXT("LIVES")),Away?0:Member.Lives);
        const float Center=Top+Height*.5f;
        const FString& Name=Member.Name;
        if (Expanded)
        {
            Text(Name,Start,Center,163,14,HudPaperTint);
            Text(State,X+225,Center,134,12,Away || Member.bIdle || Current<=0?Color:Ice);
            Text(FString::Printf(TEXT("%d / %d HP"),FMath::CeilToInt(Current),FMath::CeilToInt(Kit.HP)),
                X+371,Center-7,124,11,HudPaperTint,.5f);
            Block(X+371,Center+5,124,6,Track);
            Block(X+371,Center+5,124*HP,6,Color);
            Text(Life,X+507,Center,95,12,Member.Lives && !Away?Ice:HudDangerTint,1);
        }
        else
        {
            const float Bar=X+Width-90-Start;
            Text(Name,Start,Top+Height*.30f,Bar-20,12,HudPaperTint);
            Text(State,X+Width-102,Top+Height*.30f,92,10,Member.bIdle || Current<=0?Color:Ice,1);
            Block(Start,Top+Height*.67f,Bar,5,Track);
            Block(Start,Top+Height*.67f,Bar*HP,5,Color);
            Text(Life,X+Width-85,Top+Height*.72f,75,10,Member.Lives && !Away?Ice:HudDangerTint,1);
        }
    }
    if (!Expanded)
    {
        if (Crew.Spectating)
        {
            const FString Focus=Crew.Watching>0 && Crew.Watching<Crew.Count?
                Directory.Member(Crew.Seat[Crew.Watching].Id).Name:L(TEXT("Oczekiwanie na odrodzenie"),TEXT("Waiting for respawn"));
            Block(Mid-221,18,442,54,HudPanelTint);
            Block(Mid-221,18,4,54,HudSignalTint);
            Text(FString::Printf(TEXT("%s   /   %s"),L(TEXT("OBSERWACJA"),TEXT("SPECTATING")),*Focus),
                Mid-210,45,420,17,HudPaperTint,.5f);
            if (Crew.CanCycle)
            {
                for (int32 Step:{-1,1})
                {
                    const float Left=Mid+Step*FrontierWatch::ButtonOffset-FrontierWatch::HalfWidth;
                    Block(Left,FrontierWatch::ButtonY-FrontierWatch::HalfHeight,FrontierWatch::HalfWidth*2,
                        FrontierWatch::HalfHeight*2,HudSignalTint);
                    Text(Step<0?TEXT("<  Q"):TEXT("E  >"),Left,FrontierWatch::ButtonY,FrontierWatch::HalfWidth*2,17,Ink,.5f);
                }
            }
            Block(W-214,18,196,54,HudSignalTint);
            Text(L(TEXT("STATUS  /  WYJŚCIE"),TEXT("STATUS  /  EXIT")),W-205,45,178,14,Ink,.5f);
        }
        else if (Crew.Down>0)
        {
            Block(Mid-218,CY+82,436,58,HudPanelTint);
            Block(Mid-218,CY+82,436*FMath::Clamp(1.f-Crew.Down*.5f,0.f,1.f),4,Gold);
            const bool Out=Directory.Member(Crew.Seat[0].Id).Lives<=0;
            Text(FString::Printf(TEXT("%s    %.1f s"),Out?L(TEXT("Obserwacja za"),TEXT("Spectating in")):
                L(TEXT("Odrodzenie za"),TEXT("Respawning in")),Crew.Down),Mid-205,CY+112,410,17,Gold,.5f);
        }
        else if (Crew.Message>0 && Crew.Stage>0)
        {
            Block(Mid-184,126,368,38,HudPanelTint);
            Block(Mid-184,126,3,38,HudSignalTint);
            Text(FString::Printf(TEXT("%s   %d/3"),L(TEXT("ODBLOKOWANO PUNKT KONTROLNY"),
                TEXT("CHECKPOINT UNLOCKED")),Crew.Stage),Mid-172,145,344,13,HudSignalTint,.5f);
        }
        return;
    }
    const auto Button=[&](int32 Column,const TCHAR* Title,FLinearColor Fill,FLinearColor Caption)
    {
        const float Left=Mid+Column*210-98;
        Block(Left,CY+123,196,54,Fill);
        Text(Title,Left+9,CY+150,178,14,Caption,.5f);
    };
    if (Crew.Lost)
    {
        const int32 Penalty=Directory.Ban(1);
        const FString Notice=Penalty?FString::Printf(TEXT("%s   %d:%02d"),L(TEXT("Blokada dołączania"),
            TEXT("Join penalty")),Penalty/60,Penalty%60):L(TEXT("Drużyna straciła wszystkie życia."),TEXT("The squad has no lives left."));
        Text(Notice,Mid-308,CY+85,616,16,HudDangerTint,.5f);
        DrawResultActions(Pilot,Scale);
        return;
    }
    const bool EndLocal=Pilot.CanEndObservation() || (Grace && !Directory.Member(1).Lives);
    const FString Notice=Crew.WatchSaveFailed && EndLocal?
        L(TEXT("Nie udało się zapisać misji. Spróbuj ponownie."),TEXT("Could not save your mission. Please retry.")):
        Crew.Confirm && EndLocal?
        L(TEXT("SI dokończy misję. Nagroda po zwycięstwie, bez kary za wyjście."),TEXT("AI will finish the mission. Reward on victory, no exit penalty.")):
        Crew.Confirm?
        L(TEXT("Stracisz nagrody i przez 3 minuty nie dołączysz do innej misji."),TEXT("You lose all rewards and cannot join another mission for 3 minutes.")):
        Grace?FString::Printf(TEXT("%s   %d s"),L(TEXT("Rozłączono. Czas na powrót"),TEXT("Disconnected. Time to rejoin")),Grace):
        Crew.Spectating?L(TEXT("Obserwuj walkę lub wróć do menu, aby SI przejęła cele."),TEXT("Watch the fight or return to the menu to let AI handle objectives.")):
        L(TEXT("Misja trwa. Twoja postać nadal może otrzymać obrażenia."),TEXT("Mission in progress. Your character can still take damage."));
    Text(Notice,Mid-308,CY+85,616,14,Accent,.5f);
    const FLinearColor Disabled(.26f,.34f,.39f);
    const bool CanResume=!Grace || Crew.Confirm;
    Button(-1,Crew.Confirm?L(TEXT("ANULUJ"),TEXT("CANCEL")):Crew.Spectating?L(TEXT("OBSERWUJ"),TEXT("SPECTATE")):L(TEXT("WRÓĆ DO GRY"),TEXT("RESUME")),
        CanResume?HudSignalTint:Row,CanResume?Ink:Disabled);
    Button(0,Grace?L(TEXT("POŁĄCZ PONOWNIE"),TEXT("RECONNECT")):L(TEXT("ROZŁĄCZ (TEST)"),TEXT("TEST DISCONNECT")),
        Crew.Confirm?Row:Grace?Gold:Track,Crew.Confirm?Disabled:Grace?Ink:HudPaperTint);
    Button(1,Crew.Confirm?L(TEXT("POTWIERDŹ WYJŚCIE"),TEXT("CONFIRM LEAVE")):
        EndLocal?L(TEXT("WRÓĆ DO MENU"),TEXT("BACK TO MENU")):L(TEXT("OPUŚĆ MISJĘ"),TEXT("LEAVE MISSION")),
        Crew.Confirm?HudDangerTint:FLinearColor(.13f,.032f,.024f),Crew.Confirm?Ink:HudDangerTint);
}

FVector AFrontierHUD::ProjectScene(const FVector& Point) const
{
    const FVector Raw=Project(Point);
    return FVector(SceneProjection.X(Raw.X),SceneProjection.Y(Raw.Y),Raw.Z);
}

bool AFrontierHUD::ProjectScene(const FVector& Point,FVector2D& Out) const
{
    const FVector At=ProjectScene(Point);
    if (At.Z<=0 || At.ContainsNaN()) return false;
    Out=FVector2D(At.X,At.Y);
    return true;
}

void AFrontierHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P = Cast<AFrontierPilot>(GetOwningPawn());
    if (!P || !Canvas || !GEngine) return;
#if WITH_DEV_AUTOMATION_TESTS
    // Exercise a real translated and reduced HUD on a desktop mobile preview.
    static const bool InsetTest = FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchInset")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchAudit")) && FrontierMobile::Enabled();
    static const bool ProbeSight=FParse::Param(FCommandLine::Get(),TEXT("FrontierSightQA"));
    const bool SightQA=ProbeSight && P->bCheckRun && Canvas->SceneView && Canvas->Canvas &&
        P->FrameIndex>=1 && P->FrameIndex<=60;
    const int32 InsetCase=SightQA && !InsetTest ? ((P->FrameIndex-1)%20)/5 : 0;
    const int32 CutWidth=InsetTest || InsetCase==3 ? 80 : InsetCase ? 78 : 0;
    const int32 CutHeight=InsetTest || InsetCase==3 ? 32 : 0;
    if (CutWidth)
    {
        const FVector Inset=CutHeight ? FVector(64,21,0) : FVector(InsetCase==1?78:0,0,0);
        Canvas->Canvas->PushRelativeTransform(FTranslationMatrix(Inset));
        Canvas->SizeX-=CutWidth; Canvas->SizeY-=CutHeight;
        Canvas->ClipX-=CutWidth; Canvas->ClipY-=CutHeight;
    }
    ON_SCOPE_EXIT
    {
        if (CutWidth)
        {
            Canvas->Canvas->PopTransform();
            Canvas->SizeX+=CutWidth; Canvas->SizeY+=CutHeight;
            Canvas->ClipX+=CutWidth; Canvas->ClipY+=CutHeight;
        }
    };
#endif
    if (auto* Local = Cast<AFrontierPlayerController>(GetOwningPlayerController())) Local->CaptureSurface(*Canvas);
    SceneProjection={};
    if (Canvas->SceneView && Canvas->Canvas)
    {
        const FIntRect& Rect=Canvas->SceneView->UnscaledViewRect;
        const FVector Offset=Canvas->Canvas->GetTransform().GetOrigin();
        SceneProjection=FrontierAim::FProjection::From(Canvas->ClipX,Canvas->ClipY,
            Rect.Width(),Rect.Height(),Rect.Min.X,Rect.Min.Y,Offset.X,Offset.Y);
#if WITH_DEV_AUTOMATION_TESTS
        if (SightQA && P->FrameIndex%5==0)
        {
            // Independent full-viewport projection, including the actual shot
            // if visible. Test the edges as well as a centred target because
            // simply subtracting half the safe inset fails off axis.
            const auto& Scene=*Canvas->SceneView;
            const FVector Centre=Scene.ViewMatrices.GetViewOrigin()+Scene.GetViewDirection()*1000.;
            int32 Samples=0;
            double Worst=0.,Old=0.;
            auto CheckPixel=[&](const FVector& WorldPoint)
            {
                FVector2D Expected,Projected;
                if (!Scene.WorldToPixel(WorldPoint,Expected) || !ProjectScene(WorldPoint,Projected)) return;
                const FVector Raw=Project(WorldPoint);
                const FVector2D Local=Expected-FVector2D(Offset.X,Offset.Y);
                Worst=FMath::Max(Worst,(Local-Projected).Size());
                Old=FMath::Max(Old,(Local-FVector2D(Raw.X,Raw.Y)).Size());
                ++Samples;
            };
            for (double DX:{-320.,0.,320.})
                for (double DY:{-125.,0.,125.})
                    CheckPixel(Centre+Scene.GetViewRight()*DX+Scene.GetViewUp()*DY);
            CheckPixel(P->SightPoint());
            if (Samples<9 || Worst>.1 || (InsetCase && Old<1.))
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_SIGHT FAIL frame=%d case=%d n=%d delta=%.4f old=%.2f"),
                    P->FrameIndex,InsetCase,Samples,Worst,Old);
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_SIGHT PASS frame=%d case=%d n=%d delta=%.4f old=%.2f"),
                    P->FrameIndex,InsetCase,Samples,Worst,Old);
            }
        }
#endif
    }
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float Scale = FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f));
    auto Label = [&](const FString& Text, float X, float Y, FLinearColor Color, float Zoom = 1.f)
    {
        UFont* Font=FrontierDeck::CaptionFont();
        DrawText(Text, Color, X, Y, Font, FrontierDeck::CaptionScale(Font,Scale*Zoom), false);
    };
    if (!P->bReady)
    {
        Label(P->LoadError,20,20,HudDangerTint);
        return;
    }
    if (RewardCase && !P->Link && (!P->Shared->bCleared || P->Deck.bOpen || !P->bChest)) RewardCase.Reset();
    if (FFrontierLink::Draw(*this,*P)) return;
    TrimMobileDeck(*P);
    if (P->Shared->Shuttle) { TouchAtlas(); DrawFlight(*P); return; }
    if (P->Range.Active()) { P->Range.Draw(*P,*this,*Canvas); return; }
    const bool InCrew=P->CoopSize()>0;
    const bool CrewOverlay=InCrew && (P->Shared->Crew.Lost || P->Shared->Crew.Status || P->PilotGear->Life<=0);
    if (!CrewOverlay && P->Shared->bShip && P->Shared->Patrol.DrawConsole(*P,*this,*Canvas)) return;
    if (!CrewOverlay && !P->Shared->bShip && P->Shared->Patrol.DrawGround(*P,*this,*Canvas,P->Preferences->bEnglish)) return;
    if (P->Deck.bOpen)
    {
        if (P->Deck.Page==FrontierDeck::EPage::Sticks) DrawControls(*P);
        else DrawDeck(*P);
        return;
    }
    const auto& Data = P->Campaign;
    const auto& Duel = P->Shared->Duel;
    const auto& Kit = Data.Classes[P->RoleIndex];
    const auto& Arena = Data.Maps[P->Shared->MapId-1];
    const int32 Sector = P->SectorIndex();
    const bool bJobs = Data.Jobs.IsValidIndex(P->Shared->JobIndex);
    const FVector ShipTarget(800, Sector==0 ? 2400 : Sector==1 ? 6600 : Sector==2 ? 11200 : Sector==3 ? 16200 : 19900,0);
    FVector Target = P->Shared->bShip ? P->Shared->Patrol.Target(Sector,P->Feet(),ShipTarget) : bJobs ? Data.Jobs[P->Shared->JobIndex].Point : Duel.HP <= 0 ? Data.Exit :
        (P->Shared->bCheckpoint ? P->BossPosition() : Data.Gate + FVector(350,0,0));
    // Both the arrow and the range must point to a living member of the
    // checkpoint group once the preceding objectives have been completed.
    const bool GateFight=InCrew && !P->Shared->bShip && P->Shared->Field.Breakable<=0 && P->Shared->Field.CoopTarget(*P,Target);
    const float Distance = FVector::Dist(Target,P->Feet())*.01;
    const bool EN=P->Preferences->bEnglish;
    const auto& Objectives=EN?Arena.ObjectivesEN:Arena.ObjectivesPL;
    FString Order;
    if(P->Shared->bShip) Order=P->Shared->Patrol.Order(Sector,EN);
    else if(GateFight) Order=EN?TEXT("Eliminate the checkpoint squad"):TEXT("Pokonaj oddział przy punkcie kontrolnym");
    else if(bJobs) Order=Objectives.IsValidIndex(P->Shared->JobIndex)?Objectives[P->Shared->JobIndex]:Data.Jobs[P->Shared->JobIndex].Label;
    else if(Duel.HP<=0) Order=EN?TEXT("Reach extraction"):TEXT("Dotrzyj do ewakuacji");
    else if(P->Shared->bCheckpoint) Order=FString::Printf(TEXT("%s    /    %s %d"),*(EN?Arena.BossEN:Arena.Boss),EN?TEXT("phase"):TEXT("faza"),Duel.Phase);
    else Order=EN?TEXT("Go through the gate"):TEXT("Przejdź przez bramę");
    if (!P->Shared->bShip && P->Shared->Field.Breakable>0)
        Order=FString::Printf(TEXT("%s   /   %.0f HP"),*(P->Preferences->bEnglish?Arena.MissionEN:Arena.Mission),P->Shared->Field.Breakable);
    if (!GateFight && bJobs && P->Hold > 0) Order += FString::Printf(TEXT("    %.1f s"),Data.Jobs[P->Shared->JobIndex].Hold-P->Hold);
    if (P->Hurt > 0) DrawRect(FLinearColor(1,0,0,.42f*P->Hurt),0,0,W,H);
    if (P->PilotGear->PowerLeft>0)
    {
        const FLinearColor Tints[] = {{.12f,.85f,1},{1,.34f,.09f},{.18f,1,.48f},{.26f,.58f,1},{1,.14f,.02f},{1,.56f,.085f}};
        const float Radius=(P->RoleIndex==2 || P->RoleIndex==3) ? FrontierBalance::SupportRadius : 78.f;
        Arc((P->RoleIndex==2 ? P->FieldAnchor : P->Feet())+FVector(0,0,9),Radius,0,2*PI,Tints[P->RoleIndex]);
        if (P->RoleIndex==5 && P->Preferences->ViewMode==0)
        {
            const double Look=FMath::DegreesToRadians(double(P->GetActorRotation().Yaw));
            const auto Ground=P->Feet()+FVector(0,0,9);
            Arc(Ground,500.,Look-.36,.72,Tints[5]);
        }
    }
    if (!P->Shared->WorldFx.Traces3D())
    {
        if (P->Flash>0 && FrontierDischarge::Gear(P->RoleIndex).Ammo==FrontierDischarge::EPayload::Laser)
        {
            const FVector Muzzle=P->VisualMuzzle();
            GroundLine(Muzzle,P->ShotEnd,FLinearColor(.07f,.47f,1.f,.4f),5*Scale);
            GroundLine(Muzzle,P->ShotEnd,FLinearColor(.75f,.98f,1.f),1.5f*Scale);
        }
        for (int32 I=1;I<P->CoopSize();++I)
        {
            const auto& Ally=P->Shared->Crew.Seat[I];
            if (Ally.Flash>0 && Ally.HP>0 && FrontierDischarge::Gear(Ally.Role).Ammo==FrontierDischarge::EPayload::Laser)
                GroundLine(Ally.At+FVector(0,0,120),Ally.End,FLinearColor(.24f,.75f,1.f,.9f),2.f*Scale);
        }
    }
    if (P->Shared->bShip) P->Shared->Patrol.DrawWarnings(*P,*this);
    else P->Shared->Field.Draw(*P,*this);
    const FLinearColor Alert = Duel.Transition > 0 ? (Duel.Phase == 2 ? HudSignalTint : FLinearColor(1,.1f,.85f)) : HudDangerTint;
    for (int32 I = 0; I < Duel.TellCount; ++I)
    {
        const auto& T = Duel.Tells[I];
        const FVector A = Yard(T.X,T.Z), B = Yard(T.EndX,T.EndZ);
        const double Radius = T.Radius * 100;
        if (T.Kind == FFrontierDuel::Circle) Arc(A,Radius,0,2*PI,Alert);
        else if (T.Kind == FFrontierDuel::Lane)
        {
            const FVector Side = FVector::CrossProduct((B-A).GetSafeNormal(),FVector::UpVector)*Radius;
            GroundLine(A+Side,B+Side,Alert);
            GroundLine(A-Side,B-Side,Alert);
            GroundLine(B-Side,B+Side,Alert);
        }
        else
        {
            const double Axis = FMath::Atan2(B.Y-A.Y,B.X-A.X);
            const double Half = FMath::DegreesToRadians(T.HalfAngle);
            Arc(A,Radius,Axis-Half,2*Half,Alert);
            for (double Angle : {Axis-Half,Axis+Half})
                GroundLine(A,A+Radius*FVector(FMath::Cos(Angle),FMath::Sin(Angle),0),Alert);
        }
    }
    for (int32 I=0; I<Duel.ShotCount; ++I)
    {
        const auto& S = Duel.Shots[I];
        Arc(Yard(S.X,S.Z)+FVector(0,0,80),S.Radius*100,0,2*PI,HudDangerTint);
    }
    if (InCrew && P->Shared->Crew.Spectating) { DrawCrew(*P,Scale); return; }
    const FVector Relative = P->GetActorTransform().InverseTransformPosition(Target);
    const FVector2D Dir = FVector2D(Relative.Y,-Relative.X).GetSafeNormal();
    const bool CloseView=P->Preferences->ViewMode!=0;
    const FVector2D Tip(W*.5 + 100*Scale*Dir.X,(CloseView?240*Scale:H*.5) + 100*Scale*Dir.Y);
    FVector2D SightPixel(-W,-H);
    if (P->PilotGear->Life>0 && !P->PilotGear->PilotMotion.Dodging() && !P->IsRushing() && !P->Shared->bCleared)
    {
        const auto& Point=P->SightPoint();
        FVector Aim=ProjectScene(Point);
        auto OnScreen=[&](float Margin)
        {
            return !Aim.ContainsNaN() && Aim.Z>0 && Aim.X>Margin && Aim.X<W-Margin &&
                Aim.Y>Margin && Aim.Y<H-Margin;
        };
        // A shot can travel well beyond the overhead viewport. Place its
        // guide along the actual tracer, not on the camera's forward axis.
        const bool Offscreen=!OnScreen(14.f*Scale);
        if (!CloseView && Offscreen)
        {
            const FVector Muzzle=P->VisualMuzzle();
            Aim=ProjectScene(Muzzle+(Point-Muzzle).GetClampedToMaxSize(310.));
        }
        const bool Blocked=FVector::DistSquared(Point,P->Feet())<FMath::Square(165.) && P->AimBody==INDEX_NONE;
        if (Blocked && OnScreen(9.f*Scale))
        {
            SightPixel=FVector2D(Aim.X,Aim.Y);
            for (float Sign:{-1.f,1.f})
                DrawLine(Aim.X-7*Scale,Aim.Y-Sign*7*Scale,Aim.X+7*Scale,Aim.Y+Sign*7*Scale,HudDangerTint,3*Scale);
        }
        else if (OnScreen(14.f*Scale))
        {
            SightPixel=FVector2D(Aim.X,Aim.Y);
            for (const FVector2D Axis : {FVector2D(1,0),FVector2D(-1,0),FVector2D(0,1),FVector2D(0,-1)})
            {
                const FVector2D Start=FVector2D(Aim.X,Aim.Y)+Axis*5*Scale;
                const FVector2D End=Start+Axis*8*Scale;
                DrawLine(Start.X,Start.Y,End.X,End.Y,FLinearColor::Black,4*Scale);
                DrawLine(Start.X,Start.Y,End.X,End.Y,HudPaperTint,2*Scale);
            }
            DrawRect(HudSignalTint,Aim.X-1.5*Scale,Aim.Y-1.5*Scale,3*Scale,3*Scale);
            if (!Offscreen) DrawAutoTarget(*P,Scale);
        }
    }
    if (!P->Shared->Survival.Active) for (int32 Sign : {-1,1})
        DrawLine(Tip.X,Tip.Y,Tip.X+Scale*(-12*Dir.X+Sign*7*Dir.Y),Tip.Y+Scale*(-12*Dir.Y-Sign*7*Dir.X),HudSignalTint,3);

    P->Shared->WorldFx.Feedback(*P,*this,Scale);
    // Keep the player and objectives above the team, independent of the centre target gauge.
    const auto& Stats=P->Career->ForRole(P->RoleIndex);
    const int32 Next=Stats.Threshold();
    const float Total=W/Scale;
    const FLinearColor Ice(.64f,.78f,.87f), Gold(1,.64f,.15f), Track(.065f,.115f,.16f);
    const float HP=FMath::Clamp(P->PilotGear->Life/FMath::Max(1.f,Kit.HP),0.f,1.f);
    const FLinearColor Health=HP<=.25f?HudDangerTint:HudSignalTint;
    auto Block=[&](float x,float y,float w,float h,FLinearColor Color)
    {
        if(w>0) DrawRect(Color,x*Scale,y*Scale,w*Scale,h*Scale);
    };
    auto Text=[&](const FString& Str,float x,float y,float w,float pt,FLinearColor Col,float Align=0.f)
    {
        FrontierDeck::DrawCaption(*Canvas,Str,{(x+Align*w)*Scale,y*Scale},w*Scale,pt*Scale,Col,Align);
    };
#include "FrontierChest.inl"
    Block(16,16,198,68,HudPanelTint);
    Block(16,16,3,68,Health);
    Text(FString::Printf(TEXT("%s %d   ·   %s / %s"),EN?TEXT("LVL"):TEXT("POZ."),Stats.Level,
        *(EN?Kit.NameEN:Kit.Name),*Kit.Weapon),26,27,178,11,Ice);
    auto Gauge=[&](float y,const TCHAR* Name,const FString& Values,float Fraction,FLinearColor Color)
    {
        Text(Name,26,y,36,10,Color);
        Text(Values,62,y,142,11,HudPaperTint,1);
        Block(26,y+8,178,5,Track);
        const float Progress=178*FMath::Clamp(Fraction,0.f,1.f);
        Block(26,y+8,Progress,5,Color);
        if(Progress>0.f)
        {
            Block(26,y+8,Progress,1,FLinearColor(1,1,1,.35f));
            if(Progress>=3.f) Block(26+Progress-2,y+8,2,5,HudPaperTint);
        }
        for(int32 TickMark=1; TickMark<10; ++TickMark)
            Block(26+17.8f*TickMark,y+8,1,5,FLinearColor(.002f,.006f,.01f,.64f));
    };
    Gauge(44,TEXT("HP"),FString::Printf(TEXT("%d / %d"),FMath::Max(0,FMath::CeilToInt(P->PilotGear->Life)),FMath::CeilToInt(Kit.HP)),HP,Health);
    Gauge(66,TEXT("EXP"),Next>0?FString::Printf(TEXT("%d / %d"),Stats.Experience,Next):TEXT("MAX"),
          Next>0?float(Stats.Experience)/Next:1.f,Gold);
    FrontierTouch::DrawMagazine(*this,*Canvas,Scale,EN,!CrewOverlay && HP>0,
        P->PilotGear->Ammo,Kit.Capacity,P->PilotGear->Reload,Kit.Reload);
    const float Margin=FMath::Max(334.f,FrontierTouch::FLayout::ToolbarReserve(P->Preferences.Get())*(2.f/3.f));
#include "FrontierThreat.inl"
    const auto& Survival=P->Shared->Survival;
    const float Clock=P->PilotGear->PowerLeft>0?P->PilotGear->PowerLeft:P->PilotGear->PowerCooldown;
    FString Ability=EN?Kit.AbilityEN:Kit.Ability;
    if (P->PilotGear->PowerLeft>0 && (P->RoleIndex==2 || P->RoleIndex==3))
        Ability+=FString::Printf(TEXT("  ·  %d m"),FrontierBalance::SupportMetres);
    if(Clock>0) Ability+=FString::Printf(TEXT("  %.1f s"),Clock);
    Block(16,86,312,17,HudPanelTint);
    Text(Ability,26,94,186,10,P->PilotGear->PowerLeft>0?Gold:Ice);
    if(Survival.Active)
    {
        const int32 Age=FMath::FloorToInt(Survival.Age);
        Text(FString::Printf(TEXT("%s  %02d:%02d"),EN?TEXT("Reactor"):TEXT("Reaktor"),Age/60,Age%60),216,94,102,10,Ice,1);
    }
    else Text(FString::Printf(TEXT("%s  %d"),EN?TEXT("Deaths"):TEXT("Zgony"),InCrew?P->CoopOwnerDeaths():P->Shared->Deaths),216,94,102,10,Ice,1);

    // Stay within the reserved area even when a second weapon is equipped.
    Block(16,105,312,44,HudPanelTint);
    Block(16,105,3,44,HudSignalTint);
    if (Survival.Active)
    {
        Text(FString::Printf(TEXT("%s %02d   ·   %s %d/3   ·   %s %d"),EN?TEXT("STAGE"):TEXT("ETAP"),Survival.Stage(),
            EN?TEXT("WAVE"):TEXT("FALA"),Survival.Wave(),EN?TEXT("KILLS"):TEXT("ZABICI"),Survival.Kills),26,115,292,11,HudSignalTint);
        FString Status;
        if(Survival.SavePending) Status=EN?TEXT("Reward save failed. Retrying…"):TEXT("Błąd zapisu nagrody. Ponawiam…");
        else if(Survival.Countdown>0)
        {
            Status=FString::Printf(TEXT("%s  %d s"),EN?TEXT("Incoming wave in"):TEXT("Atak za"),FMath::CeilToInt(Survival.Countdown));
            if(Survival.Wave()==1 && Survival.Paid>0)
            {
                const auto Gift=UFrontierCareer::SurvivalReward(Survival.Paid);
                Status+=FString::Printf(TEXT("  ·  +%d XP  +%d CR  +%d %s"),Gift.XP,Gift.Credits,
                    Gift.Materials,EN?TEXT("supplies"):TEXT("mat."));
                if(!Survival.GrantedItem.IsEmpty())
                {
                    Block(16,153,312,30,HudPanelTint);
                    Text(Survival.GrantedItem,26,168,292,12,Gold,.5f);
                }
            }
        }
        else Status=FString::Printf(TEXT("%s  %d / %d    ·    %s  %d"),EN?TEXT("Remaining"):TEXT("Pozostało"),
            Survival.Left(),Survival.Total(),EN?TEXT("Attacking"):TEXT("Atakuje"),Survival.Alive());
        Text(Status,26,134,292,12,Survival.SavePending?HudDangerTint:Survival.Countdown>0?Gold:HudPaperTint);
        for(int32 N=1;N<=3;++N)
        {
            const float Start=26+(N-1)*99;
            Block(Start,145,94,3,Track);
            if(N<=Survival.Wave()) Block(Start,145,94*(N<Survival.Wave()?1.f:float(Survival.WaveKills)/Survival.Total()),3,HudSignalTint);
        }
    }
    else
    {
        FString Progress;
        if(InCrew)
        {
            const int32 Remaining=P->Shared->bShip?P->Shared->Patrol.CoopRemaining(*P):P->Shared->Field.CoopRemaining(*P);
            Progress=P->CoopStage()>=FrontierCoopStages::Count?
                (EN?TEXT("CHECKPOINTS 3/3"):TEXT("PUNKTY KONTROLNE 3/3")):
                FString::Printf(TEXT("%s %d/3  ·  %s %d/3"),EN?TEXT("STAGE"):TEXT("ETAP"),P->CoopStage()+1,
                    EN?TEXT("GUARDS LEFT"):TEXT("STRAŻ"),Remaining);
        }
        else if(P->Shared->bShip)
            Progress=FString::Printf(TEXT("%s %d/%d"),EN?TEXT("SECTOR"):TEXT("SEKTOR"),Sector+1,Arena.Sectors.Num());
        else
            Progress=FString::Printf(TEXT("%s %d/%d"),EN?TEXT("GOALS"):TEXT("CELE"),
                FMath::Clamp(P->Shared->JobIndex,0,Data.Jobs.Num()),Data.Jobs.Num());
        const auto& Sectors=EN?Arena.SectorsEN:Arena.Sectors;
        FString Heading=FString::Printf(TEXT("%02d   %s"),Arena.Id,*(EN?Arena.NameEN:Arena.Name));
        if(!InCrew && Sectors.IsValidIndex(Sector)) Heading+=TEXT(" / ")+Sectors[Sector];
        const float Right=InCrew?148.f:100.f;
        const auto& F=P->Shared->Field;
        const bool ShipSide=P->Shared->bShip && (!P->Shared->Patrol.Mission.Sealed || P->Shared->Patrol.Mission.Side);
        const bool Optional=ShipSide || (!P->Shared->bShip && !P->Shared->bCheckpoint && F.Optional.Num()>0);
        const float Row=Optional?113.f:116.f;
        Text(Heading,26,Row,286-Right,10,Ice);
        Text(Progress,318-Right,Row,Right,10,GateFight?Gold:HudSignalTint,1);
        Text(Order,26,Optional?127.f:136.f,234,12,HudPaperTint);
        Text(FString::Printf(TEXT("%.0f m"),Distance),264,Optional?127.f:136.f,54,11,HudPaperTint,1);
        if(Optional)
        {
            const bool Done=ShipSide?P->Shared->Patrol.Mission.Side:F.SideDone();
            const FString Side=ShipSide?(EN?TEXT("Optional · Sorting bay"):TEXT("Poboczne · Sortownia")):
                P->Shared->MapId==2?F.SideLabel(EN):EN?Arena.SideEN:Arena.Side;
            FString Counter=EN?TEXT("DONE"):TEXT("GOTOWE");
            if(ShipSide && !Done)
                Counter=FString::Printf(TEXT("0/1   %.0f m"),FVector::Dist(P->Feet(),FVector(FrontierShip::SideNorth,FrontierShip::SideEast,0))*.01);
            else if(!Done && F.Optional.IsValidIndex(F.Progress))
                Counter=FString::Printf(TEXT("%d/%d   %.0f m"),F.Progress,F.Optional.Num(),FVector::Dist(P->Feet(),F.Optional[F.Progress])*.01);
            Text(Side,26,142,199,10,Gold);
            Text(Counter,230,142,88,10,Done?HudSignalTint:Gold,1);
        }
    }
    if (P->Preferences->bMeter)
    {
        FString Reading=FString::Printf(TEXT("%.0f FPS"),P->SmoothedFPS);
        if(FrontierMobile::Enabled() && P->Preferences->bAdaptiveResolution)
            Reading+=FString::Printf(TEXT("  /  3D %d%%"),P->SceneScale.Current);
        Text(Reading,Total-209,130,185,12,HudSignalTint,1);
    }
    if (InCrew && P->bCareerWriteError)
        Text(EN?TEXT("Career save failed"):TEXT("Błąd zapisu kariery"),Total-237,156,213,12,HudDangerTint,1);
    else if (P->bCareerWriteError || P->bPractice)
        Label(P->bPractice ? TEXT("Trening • bez zapisu kariery") : TEXT("Błąd zapisu kariery"),20*Scale,
            (P->PilotGear->SecondaryIndex!=INDEX_NONE?205:157)*Scale,HudDangerTint);
    if (!InCrew && P->PilotGear->Life<=0)
    {
        if(Survival.Active)
        {
            const float Mid=Total*.5f,Y=H/Scale*.5f;
            Block(0,0,Total,H/Scale,{.015f,.026f,.047f,.62f});
            Block(Mid-293,Y-177,586,364,HudPanelTint);
            Block(Mid-293,Y-177,586,4,HudDangerTint);
            Text(EN?TEXT("SURVIVAL  /  PILOT DOWN"):TEXT("SURVIVAL  /  POLEGŁEŚ"),Mid-264,Y-133,528,23,Gold,.5f);
            Text(FString::Printf(TEXT("%s %d    ·    %s %d/3"),EN?TEXT("Stage"):TEXT("Etap"),Survival.Stage(),
                EN?TEXT("Wave"):TEXT("Fala"),Survival.Wave()),Mid-264,Y-82,528,19,HudPaperTint,.5f);
            const int32 Time=FMath::FloorToInt(Survival.Age);
            Text(FString::Printf(TEXT("%02d:%02d    ·    %s   %d"),Time/60,Time%60,EN?TEXT("Kills"):TEXT("Zabici"),
                Survival.Kills),Mid-264,Y-40,528,15,Ice,.5f);
            const auto& Summary=P->Shared->Debrief;
            Text(FString::Printf(TEXT("%s   %d"),EN?TEXT("Stage rewards saved"):TEXT("Zapisane nagrody za etapy"),
                Survival.Paid),Mid-264,Y+(Summary.Gear.IsEmpty()?26:0),528,17,HudSignalTint,.5f);
            if (!Summary.Gear.IsEmpty())
            {
                const int32 First=Summary.Page*FrontierRewards::CardsPerPage;
                const int32 Count=Summary.Gear.Num()-First;
                Text(FString::Printf(TEXT("%s   %d / %d"),EN?TEXT("GEAR"):TEXT("SPRZĘT"),
                    Summary.Page+1,1+(Summary.Gear.Num()-1)/FrontierRewards::CardsPerPage),
                    Mid-170,Y+59,340,15,Ice,.5f);
                for(int32 Step:{-1,1})
                {
                    if(Step<0?First==0:Count<=FrontierRewards::CardsPerPage) continue;
                    const auto B=FrontierRewards::Turn(Step);
                    Block(Mid+B.X-B.W*.5f,Y+B.Y-B.H*.5f,B.W,B.H,Track);
                    Text(Step<0?TEXT("‹"):TEXT("›"),Mid+B.X-B.W*.5f,Y+B.Y,B.W,25,HudSignalTint,.5f);
                }
                for(int32 Row=0;Row<FMath::Min(Count,FrontierRewards::CardsPerPage);++Row)
                {
                    const auto Card=FrontierRewards::CardAt(FrontierRewards::ELayout::Survival,Row,Count);
                    DrawLootCard(*P,P->RoleIndex,First+Row,Mid+Card.Left,Y+Card.Top,Scale);
                }
            }
            for (int32 Sign:{-1,1})
            {
                const float X=Mid+Sign*Survival.ButtonX-Survival.ButtonHalf;
                Block(X,Y+Survival.ButtonY-Survival.ButtonHeight,2*Survival.ButtonHalf,2*Survival.ButtonHeight,Sign>0?Gold:Track);
                Text(Sign>0?(EN?TEXT("CONTINUE · NEW RUN"):TEXT("KONTYNUUJ · OD NOWA")):TEXT("MENU"),
                    X+7,Y+Survival.ButtonY,2*Survival.ButtonHalf-14,15,Sign>0?FLinearColor::Black:Ice,.5f);
            }
            return;
        }
        // The fall is framed in the middle. Put the retry strip below the body.
        const float Mid=Total*.5f,Y=H/Scale*.5f;
        const float Recover=FrontierRewards::Ease(P->Shared->WorldFx.DownAge/.62f);
        Block(0,0,Total,H/Scale,{.015f,.006f,.01f,.15f+.19f*Recover});
        Block(Mid-257,Y+192,514,58,HudPanelTint);
        const float Bar=64.f+193.f*Recover;
        Block(Mid-Bar,Y+192,Bar*2.f,4,HudDangerTint);
        Text(EN?TEXT("PILOT DOWN"):TEXT("POLEGŁEŚ"),Mid-239,Y+223,188,19,HudDangerTint);
        Text(EN?TEXT("Return to the checkpoint"):TEXT("Powrót do punktu kontrolnego"),Mid-58,Y+223,294,15,Ice,1);
        const float RetryY=Y+FrontierRewards::Center(false);
        Block(Mid-257,RetryY-35,514,70,HudPanelTint);
        Block(Mid-250,RetryY-28,500,56,Gold);
        Text(EN?TEXT("R   /   Tap to retry"):TEXT("R   /   Dotknij, aby ponowić"),Mid-240,RetryY,480,15,FLinearColor::Black,.5f);
        return;
    }
    P->Shared->WorldFx.Draw(*P,*this);
    const auto Comms=[&](const FString& Speaker,const FString& Channel,const FString& Message,FLinearColor Accent)
    {
        FString First,Second;
        FrontierStory::Split(Message,First,Second);
        const bool TwoLines=!Second.IsEmpty();
        const auto Card=PlaceFrontierComms(W,H,Scale,P->Preferences.Get(),P->PilotGear->SecondaryIndex!=INDEX_NONE,
            CrewOverlay,TwoLines,SightPixel);
        const float X=Card.X,Y=Card.Y,Width=Card.Width;
        Block(X,Y,Width,Card.Height,FLinearColor(.003f,.012f,.026f,CloseView?.78f:.91f));
        Block(X,Y,3,Card.Height,Accent);
        if(Card.Inline && Width>=352)
        {
            Text(Speaker.ToUpper(),X+12,Y+(Channel.IsEmpty()?21:12),92,10,Accent);
            Text(Channel,X+12,Y+30,92,10,Ice);
            Text(First,X+114,Y+(TwoLines?12:21),Width-124,12,HudPaperTint);
            if(TwoLines) Text(Second,X+114,Y+30,Width-124,12,HudPaperTint);
            return;
        }
        const float ChannelWidth=Channel.IsEmpty()?0.f:FMath::Min(120.f,Width*.4f);
        Text(Speaker.ToUpper(),X+12,Y+(Card.Inline?7:10),Width-ChannelWidth-30,Card.Inline?9:11,Accent);
        Text(Channel,X+Width-12-ChannelWidth,Y+(Card.Inline?7:10),ChannelWidth,Card.Inline?9:10,Ice,1);
        Text(First,X+12,Y+(Card.Inline?21:TwoLines?27:30),Width-24,Card.Inline?9:TwoLines?12:14,HudPaperTint);
        if(TwoLines) Text(Second,X+12,Y+(Card.Inline?35:46),Width-24,Card.Inline?9:12,HudPaperTint);
    };
    if (P->RadioTime>0 && P->RadioEvent && !P->Shared->bCleared && !P->Shared->Crew.Lost)
    {
        const auto& Radio=FrontierStory::Chapters[Arena.Id-1];
        const FrontierStory::FVoice* Voice=&Radio.Sender;
        if (P->RadioEvent==FrontierStory::Answer) Voice=&Radio.Pilot;
        if (P->RadioEvent==FrontierStory::Receipt) Voice=&Radio.Rescue;
        if (P->RadioEvent==FrontierStory::Clear) Voice=&Radio.Exit;
        FString Message=FrontierStory::Say(*Voice,EN),Speaker=Voice->Name;
        const bool StoryReply=FrontierStory::Reply(P->RadioEvent);
        if(FrontierStory::Extra(P->RadioEvent))
        {
            const auto& Event=FrontierStory::ExchangeFor(P->Shared->MapId,P->RoleIndex,P->RadioEvent);
            const auto& Agent=Data.Classes[StoryReply?Event.Reply.Role:P->RoleIndex];
            Speaker=StoryReply || P->RadioEvent==FrontierStory::PhaseReport ?
                (EN?Agent.NameEN:Agent.Name):FString(Event.Call.Name);
            Message=StoryReply?(EN?Event.Reply.EN:Event.Reply.PL):FrontierStory::Say(Event.Call,EN);
        }
        if (P->RadioEvent==FrontierStory::Request) Message=EN?Arena.RequestEN:Arena.Request;
        if (P->RadioEvent==FrontierStory::Boss)
        {
            Speaker=TEXT("Kestrel 07");
            Message=(EN?Arena.BossEN:Arena.Boss)+(EN?TEXT(" on my scope. Keep the pad clear."):TEXT(" na radarze. Zostawcie wolne lądowisko."));
        }
        const auto Accent=StoryReply || P->RadioEvent==FrontierStory::Request || P->RadioEvent==FrontierStory::Receipt?Gold:HudSignalTint;
        Comms(Speaker,FString::Printf(TEXT("%s   /   %02d"),StoryReply?(EN?TEXT("SQUAD"):TEXT("DRUŻYNA")):TEXT("COM"),Arena.Id),Message,Accent);
    }
    if (!P->Shared->bCleared && !P->Shared->Crew.Lost && P->RadioTime<=0 && !P->PilotSubtitle.IsEmpty())
    {
        const bool Reply=Data.Classes.IsValidIndex(P->ReplySpeaker);
        const auto& Speaker=Reply?Data.Classes[P->ReplySpeaker]:Kit;
        Comms(EN?Speaker.NameEN:Speaker.Name,Reply?(EN?TEXT("SQUAD"):TEXT("DRUŻYNA")):TEXT(""),
            P->PilotSubtitle,Reply?Gold:HudSignalTint);
    }
    if (!CrewOverlay) DrawControls(*P);
    if (InCrew) DrawCrew(*P,Scale);
    if (CrewOverlay) return;
#if !PLATFORM_ANDROID && !PLATFORM_IOS
    if (FrontierMobile::Enabled()) return;
    DrawRect(HudPanelTint,0,H-46*Scale,W,46*Scale);
    const bool bStart = P->CanChoose();
    const TCHAR* Hint=P->Preferences->bAutoAim
        ? (EN?TEXT("WASD   move     Q / E   turn     AUTO + Space   fire     F   jump     Shift   dodge     7 / 8 / 9   medkits"):
              TEXT("WASD   ruch     Q / E   obrót     AUTO + Spacja   ogień     F   skok     Shift   unik     7 / 8 / 9   apteczki"))
        : (EN?TEXT("WASD   move       Q / E   turn       Space   fire       F   jump       Shift   dodge"):
              TEXT("WASD   ruch       Q / E   obrót       Spacja   ogień       F   skok       Shift   unik"));
        if(bStart) Hint=EN?TEXT("Class    1  Scout     2  Assault     3  Medic     4  Technician     5  Titan     6  Breacher"):
                          TEXT("Klasa    1  Zwiadowca     2  Szturmowiec     3  Medyk     4  Technik     5  Tytan     6  Taran");
    Label(Hint,20*Scale,H-34*Scale,HudPaperTint,1.1f);
    Label(InCrew?(EN?TEXT("V   View     P   Squad status"):TEXT("V   Widok     P   Status zespołu")):
        (EN?TEXT("V   View     P   Pause"):TEXT("V   Widok     P   Pauza")),W-371*Scale,H-34*Scale,HudPaperTint,1.1f);
    if (!InCrew && (P->Shared->bShip || P->Shared->MapId==FrontierMissions::Last)) Label(P->Shared->bShip ? (EN?TEXT("M    Map 21"):TEXT("M    Mapa 21")) :
        (EN?TEXT("M    Frontier ship"):TEXT("M    Statek Frontier")),W-186*Scale,H-34*Scale,HudSignalTint,1.1f);
#endif
}
