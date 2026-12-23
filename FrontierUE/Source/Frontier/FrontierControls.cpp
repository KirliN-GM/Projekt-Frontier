#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierMenuSave.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace FrontierTouch
{
void FStickEditor::Begin(const UFrontierMenuSave* Preferences)
{
    Draft=FStickConfig(Preferences);
    Drag=INDEX_NONE;
}

void FStickEditor::Apply(UFrontierMenuSave* Preferences) const
{
    if (!Preferences) return;
    Preferences->StickLX=Draft.Center[0].X;
    Preferences->StickLY=Draft.Center[0].Y;
    Preferences->StickRX=Draft.Center[1].X;
    Preferences->StickRY=Draft.Center[1].Y;
    Preferences->StickLSize=Draft.Size[0];
    Preferences->StickRSize=Draft.Size[1];
}

EStickResult FStickEditor::Input(float W,float H,FVector2D Point,bool Pressed,bool Down)
{
    if ((!Pressed && !Down) || W<=0 || H<=0)
    {
        Drag=INDEX_NONE;
        return EStickResult::None;
    }
    if (!Pressed && Drag==INDEX_NONE) return EStickResult::None;
    const FLayout Layout(W,H,Draft);
    const FStickPanel Panel{W,Layout.Scale};
    if (Pressed)
    {
        Drag=INDEX_NONE;
        if (Panel.Command(0).IsInsideOrOn(Point))
        {
            const bool Manual=Draft.bManualFire;
            Draft=FStickConfig{};
            Draft.bManualFire=Manual;
            return EStickResult::None;
        }
        if (Panel.Command(1).IsInsideOrOn(Point)) return EStickResult::Cancel;
        if (Panel.Command(2).IsInsideOrOn(Point)) return EStickResult::Apply;
        for (int32 I=0;I<2;++I)
        {
            const bool Plus=Panel.Step(I,true).IsInsideOrOn(Point);
            if (Plus || Panel.Step(I,false).IsInsideOrOn(Point))
            {
                const int32 Steps=FMath::RoundToInt(Draft.Size[I]*20)+(Plus?1:-1);
                Draft.Size[I]=FMath::Clamp(Steps/20.f,FStickConfig::MinSize,FStickConfig::MaxSize);
                return EStickResult::None;
            }
            if (Panel.Slider(I).IsInsideOrOn(Point)) { Drag=I+2; break; }
            if ((Point-Layout.Hat[I]).SizeSquared()<=FMath::Square(Layout.StickRadius[I]))
            {
                Drag=I;
                Offset=Layout.Hat[I]-Point;
                break;
            }
        }
    }
    if (Drag>=2)
    {
        const FBox2D Bar=Panel.Slider(Drag-2);
        const double Start=Bar.Min.X+20*Layout.Scale;
        const double Span=Bar.GetSize().X-40*Layout.Scale;
        const double T=FMath::Clamp((Point.X-Start)/Span,0.,1.);
        Draft.Size[Drag-2]=FMath::RoundToInt(FMath::Lerp(double(FStickConfig::MinSize),
            double(FStickConfig::MaxSize),T)*20.)/20.f;
    }
    else if (Drag!=INDEX_NONE && !Pressed)
    {
        // Keep the grab point under the finger and save the constrained position
        // seen in the preview, never off-screen coordinates or the default sentinel.
        const FVector2D Target=Point+Offset;
        if (!Target.Equals(Layout.Hat[Drag],.25))
        {
            const FVector2D View(W,H);
            Draft.Center[Drag]={FMath::Clamp(Target.X/W,0.,1.),FMath::Clamp(Target.Y/H,0.,1.)};
            Draft.Center[Drag]=FLayout(W,H,Draft).Hat[Drag]/View;
        }
    }
    if (!Down) Drag=INDEX_NONE;
    return EStickResult::None;
}
}

void AFrontierHUD::DrawControls(AFrontierPilot& Pilot)
{
    using Key=FrontierTouch::EControl;
    const bool Editing=Pilot.Deck.bOpen && Pilot.Deck.Page==FrontierDeck::EPage::Sticks;
    const float ScreenW=Canvas->SizeX, ScreenH=Canvas->SizeY;
    const FrontierTouch::FLayout Layout(ScreenW,ScreenH,Editing?Pilot.StickEditor.Draft:
        FrontierTouch::FStickConfig(Pilot.Preferences.Get()));
    const auto& Pads=Pilot.Pads;
    const float S=Layout.Scale;
    const bool EN=Pilot.Preferences->bEnglish;
    // Targets sit near the horizon in shoulder and first-person views. Keep the
    // same reach and hit areas, but let enemies show through unpressed controls.
    const bool CloseView=!Editing && Pilot.Preferences->ViewMode!=0;
    const FLinearColor Aqua(.14f,.95f,.89f), White(.91f,.98f,1.f), Amber(1.f,.63f,.19f);
    const FLinearColor Back(.003f,.012f,.026f,.84f);
    if (Editing)
    {
        using namespace FrontierTouch;
        const FStickPanel Panel{ScreenW,S};
        const FLinearColor Navy(.006f,.018f,.035f), Blue(.015f,.047f,.078f), Highlight(.032f,.12f,.17f);
        auto Box=[&](const FBox2D& R,FLinearColor Color)
        {
            DrawRect(Color,R.Min.X,R.Min.Y,R.GetSize().X,R.GetSize().Y);
        };
        auto Label=[&](const FString& Text,FVector2D Pos,float Width,float Points,FLinearColor Ink,float Align=.5f)
        {
            FrontierDeck::DrawCaption(*Canvas,Text,Pos,Width*S,Points*S,Ink,Align);
        };
        DrawRect(Navy,0,0,ScreenW,ScreenH);
        DrawRect(Blue,0,0,ScreenW,132*S);
        DrawRect(Highlight,0,130*S,ScreenW,2*S);
        Label(EN?TEXT("JOYSTICK LAYOUT"):TEXT("UKŁAD JOYSTICKÓW"),{36*S,42*S},1000,30,White,0);
        Label(EN?TEXT("Drag each stick to move it. Use the sliders to resize."):
            TEXT("Przeciągnij joystick, by go przesunąć. Rozmiar ustaw suwakiem."),
            {36*S,93*S},1010,21,Aqua,0);
        const TCHAR* Commands[]={EN?TEXT("RESET"):TEXT("DOMYŚLNE"),EN?TEXT("CANCEL"):TEXT("ANULUJ"),
            EN?TEXT("APPLY"):TEXT("ZASTOSUJ")};
        for (int32 I=0;I<3;++I)
        {
            const FBox2D Button=Panel.Command(I);
            Box(Button,I==2?Aqua:Highlight);
            Label(Commands[I],Button.GetCenter(),226,23,I==2?Navy:White);
        }
        for (int32 I=0;I<2;++I)
        {
            const FLinearColor Accent=((I==0)!=Pilot.bSwap)?Aqua:Amber;
            const FBox2D Card=Panel.Card(I), Bar=Panel.Slider(I);
            const float Value=Pilot.StickEditor.Draft.Size[I];
            const FString Title=I?(EN?TEXT("RIGHT"):TEXT("PRAWY")):(EN?TEXT("LEFT"):TEXT("LEWY"));
            Box(Card,Blue);
            DrawRect(Accent,Card.Min.X,Card.Min.Y,Card.GetSize().X,3*S);
            Label(FString::Printf(TEXT("%s   %d%%"),*Title,FMath::RoundToInt(Value*100)),
                {Card.GetCenter().X,Card.Min.Y+31*S},450,21,White);
            for (int32 J=0;J<2;++J)
            {
                const FBox2D Button=Panel.Step(I,J==1);
                Box(Button,Highlight);
                const auto Center=Button.GetCenter();
                DrawRect(Accent,Center.X-16*S,Center.Y-2*S,32*S,4*S);
                if (J) DrawRect(Accent,Center.X-2*S,Center.Y-16*S,4*S,32*S);
            }
            const float X=Bar.Min.X+20*S, Y=Bar.GetCenter().Y, Span=Bar.GetSize().X-40*S;
            const float Filled=Span*(Value-FStickConfig::MinSize)/(FStickConfig::MaxSize-FStickConfig::MinSize);
            DrawRect(Highlight,X,Y-5*S,Span,10*S);
            DrawRect(Accent,X,Y-5*S,Filled,10*S);
            DrawRect(Pilot.StickEditor.Drag==I+2?White:Accent,X+Filled-11*S,Y-24*S,22*S,48*S);
        }
    }
    static const FName AtlasName(TEXT("TouchControls"));
    if (!DeckArt.Contains(AtlasName))
    {
        auto* Loaded=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Frontier/Textures/TouchControls.TouchControls"));
#if WITH_EDITOR
        if (Loaded && Loaded->IsCompiling()) Loaded->BlockOnAnyAsyncBuild();
#endif
        DeckArt.Add(AtlasName,Loaded);
    }
    auto* Tex=DeckArt.FindChecked(AtlasName).Get();
    auto Tile=[&](FVector2D Center,float D,float X,float Y,float Size,float Alpha)
    {
        if (!Tex) return;
        const float Side=D*S;
        DrawTexture(Tex,Center.X-Side*.5f,Center.Y-Side*.5f,Side,Side,(X+.5f)/768,(Y+.5f)/512,
            (Size-1)/768,(Size-1)/512,FLinearColor(1,1,1,Alpha),BLEND_Translucent);
    };
    auto Caption=[&](FVector2D Center, const FString& Str, FLinearColor Tint,float Zoom, bool Plate)
    {
        UFont* Font=FrontierDeck::CaptionFont();
        const float TextScale=FrontierDeck::CaptionScale(Font,S*Zoom);
        float W=0,H=0;
        GetTextSize(Str,W,H,Font,TextScale);
        if (Plate) DrawRect(Back,Center.X-W*.5f-14*S,Center.Y-H*.5f-4*S,W+28*S,H+8*S);
        DrawText(Str,Tint,Center.X-W*.5f,Center.Y-H*.5f,Font,TextScale,false);
    };
    auto Ring=[&](FVector2D Center, float R, FLinearColor Tint,float Fill)
    {
        const int Steps=70;
        FVector2D Prev=Center-FVector2D(0,R*S);
        for (int N=1;N<=Steps*Fill;++N)
        {
            const float Angle=(2*PI*N)/Steps;
            const FVector2D Next=Center+FVector2D(FMath::Sin(Angle),-FMath::Cos(Angle))*(R*S);
            DrawLine(Prev.X,Prev.Y,Next.X,Next.Y,Tint,4*S);
            Prev=Next;
        }
    };
    for (int32 I=0;I<2;++I)
    {
        const bool Movement=(I==0)!=Pilot.bSwap;
        const bool Active=Editing?Pilot.StickEditor.Drag==I:Pads.Held(I==0?Key::Left:Key::Right);
        const float Factor=Layout.StickRadius[I]/Layout.Radius;
        const FVector2D Center=Layout.Hat[I];
        const FVector2D Thumb=Editing?Center:Center+Pads.Stick[I]*(Layout.StickReach[I]-60*S*Factor);
        Tile(Center,288*Factor,0,0,300,Active?.94f:(CloseView?.48f:.74f));
        if (Active)
        {
            Ring(Center,146*Factor,Movement?Aqua:Amber,1);
            if (!Editing) DrawLine(Center.X,Center.Y,Thumb.X,Thumb.Y,Movement?Aqua:Amber,6*S);
        }
        Tile(Thumb,120*Factor,600,Movement?0:172,160,CloseView && !Active?.58f:1.f);
        Caption(Center+FVector2D(0,Layout.StickRadius[I]+20*S),
            Movement?(EN?TEXT("MOVE"):TEXT("RUCH")):(EN?TEXT("AIM"):TEXT("CELUJ")),
            Active?(Movement?Aqua:Amber):White,Editing?1.8f:1.34f,true);
    }
    auto Action=[&](Key K,FVector2D Center,float X,float Y,float Size,float Side,
                    const FString& Str,float Timer,float Total)
    {
        const bool Active=!Editing && Pads.Held(K);
        const float Opacity=CloseView && !Active ? (Timer>0?.30f:.43f) : (Timer>0?.68f:.96f);
        Tile(Center,Side,X,Y,Size,Opacity);
        if (Timer>0) Ring(Center,Side*.47f,Amber,FMath::Clamp(Timer/FMath::Max(Total,.01f),0.f,1.f));
        else if (Active) Ring(Center,Side*.48f,Aqua,1);
        Caption(Center+FVector2D(0,Side*.22f*S),Timer>0?FString::Printf(TEXT("%.1f s"),Timer):Str,
            Timer>0?Amber:White,1.28f,false);
    };
    if (Layout.bManualFire)
    {
        const auto Trigger=Layout.Trigger;
        const bool Shooting=!Editing && Pads.Held(Key::Fire);
        Tile(Trigger,166,0,0,300,Shooting?1.f:(CloseView?.42f:.82f));
        Ring(Trigger,78,Shooting?Aqua:Amber,1);
        Ring(Trigger-FVector2D(0,14*S),23,White,1);
        for (const FVector2D V:{FVector2D(1,0),FVector2D(0,1)})
        {
            const auto Start=Trigger-FVector2D(0,14*S)-V*32*S;
            const auto Finish=Start+V*64*S;
            DrawLine(Start.X,Start.Y,Finish.X,Finish.Y,White,3*S);
        }
        Caption(Trigger+FVector2D(0,38*S),EN?TEXT("FIRE"):TEXT("OGIEŃ"),Amber,1.35f,false);
    }
    Action(Key::Jump,Layout.Jump,210,310,200,163,EN?TEXT("JUMP"):TEXT("SKOK"),0,0);
    Action(Key::Dodge,Layout.Dodge,0,310,200,163,EN?TEXT("DODGE"):TEXT("UNIK"),
           Editing?0:Pilot.PilotMotion.Remaining(),FFrontierMotion::RecoverySeconds);
    if (Editing)
    {
        Action(Key::Power,Layout.Power,310,0,280,183,EN?TEXT("SKILL"):TEXT("MOC"),0,0);
        return;
    }
    const auto& Kit=Pilot.Campaign.Classes[Pilot.RoleIndex];
    Action(Key::Power,Layout.Power,310,0,280,183,EN?TEXT("SKILL"):TEXT("MOC"),
           Pilot.PowerLeft>0?Pilot.PowerLeft:Pilot.PowerCooldown,Pilot.PowerLeft>0?Kit.Duration:Kit.Cooldown);
    using Icon=FrontierDeck::EIcon;
    const auto Toolbar=[&](Key K,FVector2D Center,Icon Mark,const TCHAR* Title)
    {
        const bool Active=Pads.Held(K);
        const FLinearColor Ink=Active?White:Aqua;
        DrawRect(Active?FLinearColor(.025f,.24f,.27f,.96f):Back,Center.X-50*S,Center.Y-50*S,100*S,100*S);
        DrawRect(Ink,Center.X-50*S,Center.Y+47*S,100*S,3*S);
        FrontierDeck::Glyph(*this,Mark,Center.X,Center.Y-14*S,42*S,Ink);
        Caption(Center+FVector2D(0,23*S),Title,White,1.30f,false);
    };
    Toolbar(Key::Swap,Layout.Swap,Icon::Swap,EN?TEXT("SWAP"):TEXT("ZAMIEŃ"));
    Toolbar(Key::Camera,Layout.Camera,Icon::Camera,EN?TEXT("VIEW"):TEXT("WIDOK"));
    Toolbar(Key::Menu,Layout.Menu,Icon::Pause,EN?TEXT("PAUSE"):TEXT("PAUZA"));
    Toolbar(Key::Settings,Layout.Settings,Icon::Settings,EN?TEXT("SETTINGS"):TEXT("OPCJE"));
}
