#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierMenuSave.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

void AFrontierHUD::DrawControls(AFrontierPilot& Pilot)
{
    using Key=FrontierTouch::EControl;
    const FrontierTouch::FLayout Layout(Canvas->SizeX,Canvas->SizeY);
    const auto& Pads=Pilot.Pads;
    const float S=Layout.Scale;
    const bool EN=Pilot.Preferences->bEnglish;
    // Targets sit near the horizon in shoulder and first-person views. Keep the
    // same reach and hit areas, but let enemies show through unpressed controls.
    const bool CloseView=Pilot.Preferences->ViewMode!=0;
    const FLinearColor Aqua(.14f,.95f,.89f), White(.91f,.98f,1.f), Amber(1.f,.63f,.19f);
    const FLinearColor Back(.003f,.012f,.026f,.84f);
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
        const bool Active=Pads.Held(I==0?Key::Left:Key::Right);
        const FVector2D Center=Layout.Hat[I];
        const FVector2D Thumb=Center+Pads.Stick[I]*(96*S);
        Tile(Center,288,0,0,300,Active?.94f:(CloseView?.48f:.74f));
        if (Active)
        {
            Ring(Center,146,Movement?Aqua:Amber,1);
            DrawLine(Center.X,Center.Y,Thumb.X,Thumb.Y,Movement?Aqua:Amber,6*S);
        }
        Tile(Thumb,120,600,Movement?0:172,160,CloseView && !Active?.58f:1.f);
        Caption(Center+FVector2D(0,164*S),
            Movement?(EN?TEXT("MOVE"):TEXT("RUCH")):!Pilot.Preferences->bAutoFire?(EN?TEXT("AIM"):TEXT("CELUJ")):(Pilot.Preferences->ViewMode==0?(EN?TEXT("TURN / FIRE"):TEXT("OBRÓT / OGIEŃ")):(EN?TEXT("AIM / FIRE"):TEXT("CEL / OGIEŃ"))),
            Active?(Movement?Aqua:Amber):White,1.34f,true);
    }
    auto Action=[&](Key K,FVector2D Center,float X,float Y,float Size,float Side,
                    const FString& Str,float Timer,float Total)
    {
        const bool Active=Pads.Held(K);
        const float Opacity=CloseView && !Active ? (Timer>0?.30f:.43f) : (Timer>0?.68f:.96f);
        Tile(Center,Side,X,Y,Size,Opacity);
        if (Timer>0) Ring(Center,Side*.47f,Amber,FMath::Clamp(Timer/FMath::Max(Total,.01f),0.f,1.f));
        else if (Active) Ring(Center,Side*.48f,Aqua,1);
        Caption(Center+FVector2D(0,Side*.22f*S),Timer>0?FString::Printf(TEXT("%.1f s"),Timer):Str,
            Timer>0?Amber:White,1.28f,false);
    };
    const auto Trigger=Layout.Trigger;
    const bool Shooting=Pads.Held(Key::Fire);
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
    Action(Key::Jump,Layout.Jump,210,310,200,163,EN?TEXT("JUMP"):TEXT("SKOK"),0,0);
    Action(Key::Dodge,Layout.Dodge,0,310,200,163,EN?TEXT("DODGE"):TEXT("UNIK"),
           Pilot.PilotMotion.Remaining(),FFrontierMotion::RecoverySeconds);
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
