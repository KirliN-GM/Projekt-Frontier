#include "FrontierPatrol.h"

#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"

namespace FrontierShip
{
    FVector Job(int32 Index);

    namespace Screen
    {
        const FLinearColor Ink(.006f,.018f,.035f,.97f), Surface(.018f,.06f,.091f), Rim(.055f,.16f,.21f),
            Text(.90f,.96f,1), Teal(.09f,1,.75f), Gold(1,.62f,.1f), Blue(.05f,.68f,1), Muted(.43f,.65f,.73f);
        struct FRect
        {
            float X,Y,W,H;
            bool Hit(FVector2D Pos) const
            { return Pos.X>=X && Pos.X<X+W && Pos.Y>=Y && Pos.Y<Y+H; }
            float CX() const { return X+.5f*W; }
            float CY() const { return Y+.5f*H; }
        };
        constexpr FRect Use{507,627,426,78}, Stop{1102,74,185,69}, Help{926,640,357,78};
        static FRect Key(int32 Id,int32 Code,const FCircuit& Board)
        {
            if (Code<0) return {Id%2 ? 1186.f:869.f,Code== -1?265.f+171.f*(Id/2):221.f+126.f*(Id/2),88.f,107.f};
            const float Pitch=384.f/Board.Rows;
            return {723.f+Pitch*(Id%Board.Columns-Board.Columns*.5f),212.f+Pitch*(Id/Board.Columns),Pitch-6,Pitch-6};
        }
        struct FCaption : FCanvasTextItem
        {
            using FCanvasTextItem::FCanvasTextItem;
            using FCanvasTextItem::GetTextSize;
        };
        struct FDraw
        {
            UCanvas& Canvas;
            FrontierDeck::FLayout Layout;
            explicit FDraw(UCanvas& C) : Canvas(C), Layout(C.SizeX,C.SizeY) {}
            FVector2D ToScreen(double X,double Y) const
            { return Layout.Offset+FVector2D(X,Y)*Layout.Scale; }
            void Box(FRect Rect,FLinearColor Color) const
            {
                if (Rect.W<=0 || Rect.H<=0) return;
                FCanvasTileItem T(ToScreen(Rect.X,Rect.Y),FVector2D(Rect.W,Rect.H)*Layout.Scale,Color);
                T.BlendMode=SE_BLEND_Translucent;
                Canvas.DrawItem(T);
            }
            void Line(float X,float Y,float U,float V,float Width,FLinearColor Color) const
            {
                FCanvasLineItem L(ToScreen(X,Y),ToScreen(U,V));
                L.SetColor(Color);
                L.LineThickness=FMath::Max(1.f,Width*Layout.Scale);
                Canvas.DrawItem(L);
            }
            void Label(const FString& S,float X,float Y,float Width,float Height,FLinearColor Color,float Anchor=.5f) const
            {
                const auto Font=FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),FMath::Max(6,FMath::RoundToInt(Height*Layout.Scale)));
                FCaption LabelItem(FVector2D::ZeroVector,FText::FromString(S),Font,Color);
                if (!LabelItem.Font) LabelItem.Font=GEngine->GetMediumFont();
                if (!LabelItem.Font) return;
                const auto Size=LabelItem.GetTextSize(1.f);
                const double Fit=FMath::Min(1.,Width*Layout.Scale/FMath::Max(1.,Size.X));
                LabelItem.Scale={Fit,Fit};
                LabelItem.Position=ToScreen(X,Y)-FVector2D(Anchor*Size.X,.5*Size.Y)*Fit;
                Canvas.DrawItem(LabelItem);
            }
            void Button(FRect Rect,const FString& Title,FLinearColor Fill,FLinearColor Foreground) const
            {
                Box(Rect,Fill);
                Box({Rect.X,Rect.Y+Rect.H-4,Rect.W,4},Rim);
                Label(Title,Rect.CX(),Rect.CY()-1,Rect.W-24,20,Foreground);
            }
        };
        static FString Action(bool EN,int32 Panel,int32 Variant)
        {
            if (Panel==0) return EN?TEXT("Download flight data"):TEXT("Zgraj dane lotu");
            if (Variant==0) return EN?TEXT("Recover the files"):TEXT("Zbierz dokumenty");
            if (Variant==1) return EN?TEXT("Tune the receiver"):TEXT("Dostrój odbiornik");
            return EN?TEXT("Rewire the airlock"):TEXT("Połącz obwód śluzy");
        }
        static FString Tell(bool EN,const FRegent& R)
        {
            if (R.Transition>0) return EN?TEXT("Phase change"):TEXT("Zmiana fazy");
            switch (R.Attack)
            {
            case FRegent::Drill: return EN?TEXT("Regent drill    /    Dodge twice"):TEXT("Świder regenta    /    Dwa uderzenia");
            case FRegent::Rivets: return EN?TEXT("Rivet barrage    /    Take cover"):TEXT("Salwa nitów    /    Znajdź osłonę");
            case FRegent::Magnets: return EN?TEXT("Magnetic charges    /    Back away"):TEXT("Ładunki magnetyczne    /    Cofnij się");
            case FRegent::Ram: return EN?TEXT("Hydraulic ram    /    Sidestep"):TEXT("Taran hydrauliczny    /    Unik w bok");
            case FRegent::Crown: return EN?TEXT("Crown    /    Back away"):TEXT("Korona    /    Oddal się od Regenta");
            case FRegent::Decree: return R.Beat==0
                ? (EN?TEXT("Decree    /    Move closer"):TEXT("Dekret    /    Zbliż się do Regenta"))
                : (EN?TEXT("Echo    /    Back away"):TEXT("Echo    /    Oddal się od Regenta"));
            default: return FString();
            }
        }
    }
}

bool FFrontierPatrol::HandleConsole(AFrontierPilot& P,APlayerController& PC,float Seconds)
{
    if (P.Deck.bOpen || P.Deck.bTravel || P.bCleared || P.Life<=0) return false;
    const int32 Near=Panel<0?Nearby(P):Panel;
    const int32 Code=Near==0?1:Mission.Variant==0?0:Mission.Variant==1?-1:1;
    return HandlePanel(P,PC,Seconds,Near,Code);
}

bool FFrontierPatrol::HandleGround(AFrontierPilot& P,APlayerController& PC,float Seconds,int32 Code,bool Near,int32 OverrideKey)
{
    Offered=INDEX_NONE;
    if (P.Deck.bOpen || P.Deck.bTravel || P.bCleared || P.Life<=0) return false;
    if (Panel>=0) return HandlePanel(P,PC,Seconds,Panel,PanelCode);
    const int32 Id=OverrideKey>=0?OverrideKey:P.JobIndex;
    if (!Near || Code==0 || Code>4 || Code< -3 || Solved(Id) || P.PilotMotion.Dodging() ||
        !P.GetCharacterMovement()->IsMovingOnGround()) return false;
    Offered=Id;
    PanelCode=Code;
    return HandlePanel(P,PC,Seconds,Offered,Code);
}

bool FFrontierPatrol::HandlePanel(AFrontierPilot& P,APlayerController& PC,float Seconds,int32 Near,int32 Code)
{
    using namespace FrontierShip;
    namespace S=FrontierShip::Screen;
    if (Near<0 || (Panel<0 && P.Deck.bSuppressFire)) return false;
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    const FrontierDeck::FLayout Layout(W,H);
    auto Press=[&](FKey Key)
    {
#if WITH_DEV_AUTOMATION_TESTS
        // Route verification uses the player's open and single-step hint actions.
        // Proximity, visibility, successful solution and close timer still apply.
        if (P.bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute")))
            return Key==(Panel<0?EKeys::Enter:EKeys::H);
#endif
        return PC.WasInputKeyJustPressed(Key);
    };
    bool Touched=false;
    FVector2D Point(-1,-1);
    float X=0,Y=0;
    if (W>0 && H>0)
    {
        for (int32 I=0;I<FrontierTouch::FSample::Fingers;++I)
        {
            bool Down=false;
            PC.GetInputTouchState(static_cast<ETouchIndex::Type>(I),X,Y,Down);
            Touched|=Down;
            if (!Press(EKeys::TouchKeys[I])) continue;
            Point=Layout.ToDeck({X,Y});
            Touched=true;
            if (Panel>=0 || S::Use.Hit(Point)) break;
        }
        if (!Touched && Press(EKeys::LeftMouseButton) && PC.GetMousePosition(X,Y))
            Point=Layout.ToDeck({X,Y});
    }
    if (Panel<0)
    {
        if (!Press(EKeys::Enter) && !S::Use.Hit(Point)) return false;
        P.Pads.Clear();
        P.Deck.bSuppressFire=true;
        P.GetCharacterMovement()->StopMovementImmediately();
        P.PilotMotion.Stop();
        if (P.bShip && Code==0)
            FinishObjective(P,true);
        else
        {
            P.GetCharacterMovement()->SetComponentTickEnabled(false);
            Panel=Near;
            PanelCode=Code;
            Selection=0;
            SolvedTime=0;
            if (Code>0) Circuit.Open(Code);
            else Receiver.Open(-Code);
            P.PlayCue(TEXT("Uplink"));
        }
        return true;
    }

    auto Close=[&](bool Success)
    {
        if (Success)
        {
            if (P.bShip) FinishObjective(P,Panel==1);
            else Finished.Add(Panel);
        }
        Panel=INDEX_NONE;
        Offered=INDEX_NONE;
        P.Pads.Clear();
        P.Deck.bSuppressFire=true;
        P.GetCharacterMovement()->SetComponentTickEnabled(true);
    };
    if (SolvedTime>0)
    {
        SolvedTime-=Seconds;
        if (SolvedTime<=0) Close(true);
        return true;
    }
    if (S::Stop.Hit(Point) || Press(EKeys::Escape) || Press(EKeys::Android_Back))
    {
        Close(false);
        return true;
    }
    const bool Radio=PanelCode<0;
    const int32 Count=Radio?Receiver.Count()*2:Circuit.Count(), Stride=Radio?2:Circuit.Columns;
    if (Press(EKeys::Left)) Selection=(Selection+Count-1)%Count;
    if (Press(EKeys::Right)) Selection=(Selection+1)%Count;
    if (Press(EKeys::Down)) Selection=(Selection+Stride)%Count;
    if (Press(EKeys::Up)) Selection=(Selection+Count-Stride)%Count;
    int32 Pick=Press(EKeys::Enter)?Selection:INDEX_NONE;
    for (int32 I=0;I<Count;++I)
        if (S::Key(I,PanelCode,Circuit).Hit(Point)) Pick=I;
    if (S::Help.Hit(Point) || Press(EKeys::H)) Pick=Radio?Receiver.Assist():Circuit.Next;
    if (Pick>=0)
    {
        Selection=Pick;
        const bool Changed=Radio?Receiver.Step(Pick):Circuit.Turn(Pick);
        if (Changed)
        {
            if ((Radio?Receiver.Error():Circuit.Optimal)==0) SolvedTime=Radio?.5f:.42f;
            P.PlayCue(SolvedTime>0?TEXT("Cleared"):TEXT("Hit"));
        }
    }
    return true;
}

bool FFrontierPatrol::DrawConsole(AFrontierPilot& P,AFrontierHUD&,UCanvas& Canvas) const
{
    return DrawPanel(P,Canvas,P.Preferences->bEnglish);
}

bool FFrontierPatrol::DrawGround(AFrontierPilot& P,AFrontierHUD&,UCanvas& Canvas,bool English) const
{
    if (P.Deck.bOpen || P.Deck.bTravel || P.bCleared || P.Life<=0) return false;
    if (Panel>=0) return DrawPanel(P,Canvas,English);
    if (Offered>=0 && (Offered>=100 || Offered==P.JobIndex) && !Solved(Offered))
    {
        namespace S=FrontierShip::Screen;
        const TCHAR* Title=PanelCode>0?(English?TEXT("Restore power"):TEXT("Przywróć zasilanie")):
            (English?TEXT("Tune receiver"):TEXT("Dostrój odbiornik"));
        S::FDraw(Canvas).Button(S::Use,FString(TEXT("Enter   /   "))+Title,Offered>=100?S::Gold:S::Teal,S::Ink);
    }
    return false;
}

bool FFrontierPatrol::DrawPanel(AFrontierPilot& P,UCanvas& Canvas,bool EN) const
{
    if (Panel<0) return false;
    using namespace FrontierShip::Screen;
    namespace S=FrontierShip::Screen;
    const FDraw D(Canvas);
    const bool Radio=PanelCode<0;
    auto L=[&](const TCHAR* PL,const TCHAR* Eng){return EN?Eng:PL;};
    FCanvasTileItem Shade({0,0},FVector2D(Canvas.SizeX,Canvas.SizeY),FLinearColor(.002f,.006f,.017f,.90f));
    Shade.BlendMode=SE_BLEND_Translucent;
    Canvas.DrawItem(Shade);
    D.Box({114,48,1212,710},Rim);
    D.Box({116,50,1208,706},Ink);
    D.Box({116,50,290,5},Radio?Gold:Teal);
    const auto& Data=P.Campaign.Maps[P.MapId-1];
    const FString Location=P.bShip?FString(Panel==0?L(TEXT("03    /    LABORATORIUM"),TEXT("03    /    LABORATORY")):
                     L(TEXT("02    /    SORTOWNIA"),TEXT("02    /    CARGO BAY"))):
        FString::Printf(TEXT("%s    /    %s %02d"),*(EN?Data.NameEN:Data.Name).ToUpper(),
            Radio?L(TEXT("SYGNAŁ"),TEXT("SIGNAL")):L(TEXT("OBWÓD"),TEXT("CIRCUIT")),FMath::Abs(PanelCode));
    D.Label(Location,165,86,850,14,Teal,0);
    const auto* RadioTitle=P.MapId==9?L(TEXT("Zbadaj widmo próbki"),TEXT("Analyse sample spectrum")):
        PanelCode== -1?L(TEXT("Namierz sygnał SOS"),TEXT("Locate the SOS signal")):
        PanelCode== -2?L(TEXT("Namierz wrak"),TEXT("Locate the wreck")):L(TEXT("Odszyfruj sygnał"),TEXT("Decode the signal"));
    D.Label(Radio?RadioTitle:
                  L(TEXT("Przywróć zasilanie"),TEXT("Restore power")),165,131,880,30,Text,0);
    D.Button(S::Stop,L(TEXT("ANULUJ"),TEXT("CANCEL")),Surface,Text);
    D.Label(Radio?L(TEXT("Dopasuj niebieską falę do złotego wzorca przyciskami + i −."),
                    TEXT("Use + and − to match the blue wave to the gold reference.")):
                  L(TEXT("Obróć płytki, aby połączyć wejście z wyjściem. Dotknij płytki lub użyj strzałek i Enter."),
                    TEXT("Connect input to output. Tap a tile or use the arrow keys and Enter.")),
            165,178,1110,17,Muted,0);
    D.Box({158,614,1124,2},Rim);
    D.Button(Help,Radio?L(TEXT("H    /    DOSTRÓJ O KROK"),TEXT("H    /    AUTO STEP")):
                         L(TEXT("H    /    OBRÓĆ ZA MNIE"),TEXT("H    /    AUTO ROTATE")),Teal,Ink);
    if (!Radio)
    {
        const bool Connected=Circuit.Optimal==0;
        const FLinearColor Exit=Connected?Teal:Gold;
        const FRect Left=Key(Circuit.Columns*Circuit.Input,PanelCode,Circuit);
        const FRect Right=Key(Circuit.Columns*(Circuit.Output+1)-1,PanelCode,Circuit);
        const float In=Left.CY(), Out=Right.CY();
        D.Label(L(TEXT("WEJŚCIE"),TEXT("INPUT")),237,In-40,160,17,Teal);
        D.Label(L(TEXT("WYJŚCIE"),TEXT("OUTPUT")),1203,Out-40,160,17,Exit);
        D.Line(237,In,Left.X,In,8,Teal);
        D.Line(Right.X+Right.W,Out,1203,Out,8,Exit);
        D.Box({228,In-9,18,18},Teal);
        D.Box({1194,Out-9,18,18},Exit);
        for (int32 I=0;I<Circuit.Count();++I)
        {
            const FRect Tile=Key(I,PanelCode,Circuit);
            const float X=Tile.CX(),Y=Tile.CY();
            const float Half=(Tile.W+6)*.5f;
            const bool Live=(Circuit.Powered&(1<<I))!=0;
            const auto Wire=Live?Teal:Muted;
            D.Box(Tile,I==Selection?Gold:Rim);
            D.Box({Tile.X+3,Tile.Y+3,Tile.W-6,Tile.H-6},Live?Surface:Ink);
            for (int32 J=0;J<4;++J)
            {
                if (!(Circuit.Cells[I]&(1<<J))) continue;
                const int32 DX=FrontierShip::FCircuit::DX(J),DY=FrontierShip::FCircuit::DY(J);
                D.Line(X,Y,X+DX*Half,Y+DY*Half,19,Wire);
                D.Line(X,Y,X+DX*Half,Y+DY*Half,5,Live?Text:Rim);
                D.Box({X+DX*(Half-20)-11,Y+DY*(Half-20)-11,22,22},Wire);
            }
            D.Box({X-17,Y-17,34,34},Wire);
            D.Box({X-8,Y-8,16,16},Ink);
        }
        D.Label(FString::Printf(TEXT("%s   %d"),L(TEXT("Obroty"),TEXT("Turns")),Circuit.Turns),167,679,184,19,Text,0);
        D.Label(Connected?L(TEXT("Zasilanie przywrócone"),TEXT("Power restored")):
                       L(TEXT("Obwód otwarty"),TEXT("Circuit open")),592,679,403,20,Connected?Teal:Muted);
    }
    else
    {
        using R=FrontierShip::FReceiver;
        D.Box({170,237,645,330},Surface);
        for (int32 I=0;I<=12;++I) D.Line(189+I*50,258,189+I*50,544,1,Rim);
        for (int32 I=0;I<=6;++I) D.Line(189,258+I*48,789,258+I*48,1,Rim);
        for (int32 Pass=0;Pass<2;++Pass)
        {
            const float Cycles=R::Hz(Pass?Receiver.Dial[0]:Receiver.Goal(0))/120.f;
            const float Amp=R::Gain(Pass?Receiver.Dial[1]:Receiver.Goal(1))*1.18f;
            const float Offset=FMath::DegreesToRadians(float(R::Phase(Pass?Receiver.Dial[2]:Receiver.Goal(2))));
            auto Trace=[&](int32 I)
            {
                const float T=I/256.f;
                const float X=2.f*PI*Cycles*T+Offset;
                float Y=FMath::Sin(X);
                if (Receiver.Stage==2) Y=(Y+.27f*FMath::Sin(2*X+.7f))/1.27f;
                if (Receiver.Stage==3) Y=(Y+.28f*FMath::Cos(3*X)+.15f*FMath::Sin(5*X))*
                    ((.84f+.16f*FMath::Sin(4*PI*T))/1.43f);
                return 400.f-Amp*Y;
            };
            for (int32 I=1;I<=256;++I)
                if (Pass || (I%7)<4)
                    D.Line(189.f+(I-1)*600.f/256,Trace(I-1),189.f+I*600.f/256,Trace(I),Pass?3:6,Pass?Blue:Gold);
        }
        D.Label(L(TEXT("Wzorzec"),TEXT("Target")),275,272,155,15,Gold);
        D.Label(L(TEXT("Odbiornik"),TEXT("Receiver")),707,272,155,15,Blue);
        for (int32 I=0;I<Receiver.Count()*2;++I)
        {
            const bool Enabled=I%2?Receiver.Dial[I/2]<8:Receiver.Dial[I/2]>0;
            D.Button(Key(I,PanelCode,Circuit),I%2?TEXT("+"):TEXT("−"),Selection==I?Rim:Surface,Enabled?Teal:Muted);
        }
        for (int32 I=0;I<Receiver.Count();++I)
        {
            const float Row=Key(I*2,PanelCode,Circuit).CY();
            D.Label(I==2?L(TEXT("Faza"),TEXT("Phase")):I?L(TEXT("Wzmocnienie"),TEXT("Gain")):
                L(TEXT("Częstotliwość"),TEXT("Frequency")),1070,Row-21,210,17,Muted);
            const auto Value=I==2?FString::Printf(TEXT("%d°"),R::Phase(Receiver.Dial[2])):
                I?FString::Printf(TEXT("%d%%"),R::Gain(Receiver.Dial[1])):
                  FString::Printf(TEXT("%d Hz"),R::Hz(Receiver.Dial[0]));
            D.Label(Value,1070,Row+21,210,21,Receiver.Dial[I]==Receiver.Goal(I)?Teal:Text);
        }
        D.Label(Receiver.Error()?FString::Printf(TEXT("%s   %d%%"),L(TEXT("Zgodność"),TEXT("Match")),
            FMath::RoundToInt(100.f-100.f*Receiver.Error()/(Receiver.Count()*8.f))):FString(L(TEXT("Sygnał odebrany"),TEXT("Signal acquired"))),
            168,679,550,22,Receiver.Error()?Text:Teal,0);
    }
    return true;
}

void FFrontierPatrol::DrawWarnings(AFrontierPilot& P,AFrontierHUD& Hud) const
{
    if (P.bCleared || P.Life<=0 || !Hud.Canvas) return;
    using namespace FrontierShip;
    namespace S=FrontierShip::Screen;
    const S::FDraw D(*Hud.Canvas);
    const bool EN=P.Preferences->bEnglish;
    auto L=[&](const TCHAR* PL,const TCHAR* Eng){ return EN?Eng:PL; };
    auto Strip=[&](FString Label,FLinearColor Hue)
    {
        D.Box({394,103,652,47},S::Ink);
        D.Box({394,103,4,47},Hue);
        D.Label(Label,720,126,618,15,Hue);
    };
    if (Current!=4)
    {
        const int32 Near=Nearby(P);
        if (Near>=0)
        {
            const FString Title=FString(TEXT("Enter   /   "))+S::Action(EN,Near,Mission.Variant);
            D.Button(S::Use,Title,Near==0?S::Teal:S::Gold,S::Ink);
        }
        if (Notice>0)
        {
            const auto& Data=P.Campaign.Maps[0];
            Strip(FString::Printf(TEXT("%s    /    +%d XP   +%d CR   %s"),
                LastAward==1?L(TEXT("Cel poboczny"),TEXT("Side objective")):L(TEXT("Dane zgrane"),TEXT("Data recovered")),
                LastAward==1?Data.SideXP:Data.MainXP,LastAward==1?Data.SideCredits:Data.MainCredits,
                L(TEXT("po ewakuacji"),TEXT("on extraction"))),LastAward==1?S::Gold:S::Teal);
        }
        else if (Current==3 && !Mission.Side && P.Feet().Y>14500.)
            Strip(L(TEXT("Za śluzą stracisz cel poboczny w sortowni"),TEXT("The airlock will seal off the side objective")),S::Gold);
        else if ((Current==1 && !Mission.Side) || (Current==2 && !Mission.Main))
        {
            const int32 Id=Current==1?1:0;
            const auto Hue=Id==1?S::Gold:S::Teal;
            const auto Site=Job(Id);
            const auto Delta=Site-P.Feet();
            const auto Local=P.GetActorTransform().InverseTransformVector(Delta);
            const double Angle=FMath::Atan2(Local.Y,Local.X);
            Strip(FString::Printf(TEXT("%s    /    %s    ·    %.0f m"),
                Id==1?L(TEXT("Poboczne"),TEXT("Optional")):L(TEXT("Główne"),TEXT("Main")),
                *S::Action(EN,Id,Mission.Variant),Delta.Size2D()*.01),Hue);
            const float X=428.f,Y=126.f;
            const float DX=FMath::Sin(Angle), DY=-FMath::Cos(Angle);
            D.Line(X-11*DX,Y-11*DY,X+11*DX,Y+11*DY,3,Hue);
            for (float Sign:{-1.f,1.f})
                D.Line(X+11*DX,Y+11*DY,X+2*DX+Sign*7*DY,Y+2*DY-Sign*7*DX,3,Hue);
            Hud.Arc(Site+FVector(0,0,9),220.,0,2.*PI,Hue);
        }
        return;
    }
    if (Mission.Cleared(4))
    {
        Hud.Arc(Job(2)+FVector(0,0,18),212.,0,2.*PI,S::Teal);
        if (Mission.Extracting)
        {
            D.Box({459,105,522,9},S::Ink);
            D.Box({459,105,522*FMath::Clamp(Mission.Extraction/1.5f,0.f,1.f),9},S::Teal);
        }
        return;
    }

    using R=FRegent;
    auto World=[](FPoint Pt,double Z=12.) {return FVector(Pt.X,Pt.Y,Z);};
    if (Regent.Transition>0)
    {
        const auto Color=Regent.Phase==2?S::Teal:FLinearColor(1.f,.06f,.78f);
        Hud.Arc(Guards.Last().Location+FVector(0,0,10),180.+100.*Regent.Transition,0,2.*PI,Color);
        Strip(S::Tell(EN,Regent),Color);
    }
    else if (Regent.Attack!=R::Rest)
    {
        const float Progress=FMath::Clamp(1.f-Regent.Delay/Regent.Period,0.f,1.f);
        const auto Start=Regent.Attack==R::Crown?S::Teal:Regent.Attack==R::Decree?
            FLinearColor(1,.08f,.83f):S::Gold;
        const auto Color=FMath::Lerp(Start,FLinearColor(1,.065f,.02f),Progress);
        const auto Spec=R::Get(Regent.Attack);
        Strip(S::Tell(EN,Regent),S::Text);
        D.Box({394,147,652*Progress,4},Color);
        if (Regent.Attack==R::Drill)
        {
            const auto Blade=Regent.Blade();
            const double Axis=FMath::Atan2(Blade.Y,Blade.X);
            const double Half=FMath::DegreesToRadians(Spec.Width);
            Hud.Arc(World(Regent.Source),Spec.Reach,Axis-Half,2*Half,Color);
            for (double Sign : {-1.,1.})
                Hud.GroundLine(World(Regent.Source),World(Regent.Source+Blade.Spin(Sign*Spec.Width)*Spec.Reach),Color,3);
        }
        else if (Regent.Attack==R::Ram)
        {
            const auto Side=Regent.Axis.Right()*R::Greater(203.,Spec.Width);
            const auto End=Regent.Source+Regent.Axis*Regent.Distance;
            for (double Sign : {-1.,1.})
                Hud.GroundLine(World(Regent.Source+Side*Sign),World(End+Side*Sign),Color,3);
            Hud.GroundLine(World(End-Side),World(End+Side),Color,3);
        }
        else if (Regent.Attack==R::Rivets)
        {
            for (int32 I=0;I<5;++I)
                Hud.GroundLine(World(Regent.Source,100),World(Regent.Source+Regent.Ray(I)*Spec.Reach,100),Color);
        }
        for (int32 I=0;I<Regent.ZoneCount;++I)
        {
            Hud.Arc(World(Regent.Zones[I]),Spec.Width,0,2.*PI,Color);
            Hud.Arc(World(Regent.Zones[I]),Spec.Width*Progress,0,2.*PI,Color);
        }
    }
    for (int32 I=0;I<Regent.ShotCount;++I)
        Hud.Arc(World(Regent.Bolts[I].At,100),23,0,2.*PI,S::Gold);
}
