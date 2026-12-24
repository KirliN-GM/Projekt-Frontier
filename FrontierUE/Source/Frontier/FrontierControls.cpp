#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierMenuSave.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace FrontierTouch
{
void FLayout::PlaceButtons(float W,float H,float Floor,const FStickConfig& Config)
{
    // The automatic layout above is a known-safe fallback. Work in physical
    // pixels and install saved coordinates as a group, so exchanging two keys
    // works even if each was dropped on the other's original home.
    FVector2D* const Keys[]={&Jump,&Dodge,&Power,&Swap,&Camera,&Menu,&Settings,&Trigger,&Weapon};
    static_assert(UE_ARRAY_COUNT(Keys)==ButtonCount);
    struct FFootprint
    {
        FVector2D Center,Half;
        double Radius;
        bool Overlaps(const FFootprint& Other,double Gap) const
        {
            const FVector2D D=Center-Other.Center;
            const double X=FMath::Abs(D.X)-Half.X-Other.Half.X;
            const double Y=FMath::Abs(D.Y)-Half.Y-Other.Half.Y;
            if (Radius+Other.Radius==0.) return X<Gap && Y<Gap;
            return FMath::Square(FMath::Max(0.,X))+FMath::Square(FMath::Max(0.,Y))<
                FMath::Square(Radius+Other.Radius+Gap);
        }
    };
    auto Bounds=[&](int32 I,FVector2D Pos)->FFootprint
    {
        const auto Key=Buttons[I];
        if (Key==EControl::Weapon) return {Pos,FVector2D(234,34)*Scale,0};
        if (Key>=EControl::Swap && Key<=EControl::Settings) return {Pos,FVector2D(50,50)*Scale,0};
        return {Pos,FVector2D::ZeroVector,92*Scale};
    };
    const auto Valid=[&](const FFootprint& B)
    {
        const double X=B.Radius+B.Half.X, Y=B.Radius+B.Half.Y;
        if (B.Center.X-X<12*Scale || B.Center.X+X>W-12*Scale ||
            B.Center.Y-Y<18*Scale || B.Center.Y+Y>Floor-8*Scale) return false;
        // Keep health, objectives, editor tabs, FPS counter and reticle visible.
        if (B.Center.X-X<W-492*Scale && B.Center.Y-Y<226*Scale) return false;
        if (B.Center.Y-Y<180*Scale && B.Center.Y+Y>130*Scale) return false;
        const FVector2D Middle(W*.5,H*.5);
        if (B.Overlaps({Middle,FVector2D(80,82)*Scale,0},8*Scale)) return false;
        if (B.Overlaps({{Middle.X-96*Scale,H-168*Scale},FVector2D(438,61)*Scale,0},6*Scale)) return false;
        for (int32 I=0;I<2;++I)
        {
            if (B.Overlaps({Hat[I],FVector2D::ZeroVector,StickReach[I]},4*Scale)) return false;
            const FVector2D Label=Hat[I]+FVector2D(0,StickRadius[I]+20*Scale);
            if (B.Overlaps({Label,FVector2D(66,24)*Scale,0},4*Scale)) return false;
        }
        return true;
    };
    FVector2D Fallback[ButtonCount];
    bool Changed[ButtonCount]{};
    for (int32 I=0;I<ButtonCount;++I)
    {
        Fallback[I]=*Keys[I];
        const auto& P=Config.Custom[I];
        if ((!bManualFire && Buttons[I]==EControl::Fire) || P.X<0 || P.Y<0) continue;
        const FVector2D Target(P.X*W,P.Y*H);
        if (Valid(Bounds(I,Target)))
        {
            Changed[I]=true;
            *Keys[I]=Target;
        }
    }
    // Re-check after every rollback. At most nine keys can be rolled back.
    for (int32 Pass=0;Pass<ButtonCount;++Pass)
    {
        bool Resolved=true;
        for (int32 I=ButtonCount-1;I>=0;--I) if (Changed[I])
        {
            const FFootprint B=Bounds(I,*Keys[I]);
            for (int32 J=0;J<ButtonCount;++J)
            {
                if (J==I || (!bManualFire && Buttons[J]==EControl::Fire)) continue;
                if (!B.Overlaps(Bounds(J,*Keys[J]),6*Scale)) continue;
                *Keys[I]=Fallback[I];
                Changed[I]=false;
                Resolved=false;
                break;
            }
        }
        if (Resolved) break;
    }
}

void FStickEditor::Begin(const UFrontierMenuSave* Preferences)
{
    Draft=FStickConfig(Preferences);
    Page=0;
    Blocked=false;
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
    Preferences->MoveSensitivity=Draft.MoveSensitivity;
    Preferences->AimSensitivity=Draft.AimSensitivity;
    Preferences->StickOpacity=Draft.StickOpacity;
    Preferences->ButtonOpacity=Draft.ButtonOpacity;
    Preferences->HudCenters.Reset();
    if (Draft.bCustom) Preferences->HudCenters.Append(Draft.Custom,ButtonCount);
}

int32 FStickEditor::Value(int32 I) const
{
    if (Page==2) return I?Draft.AimSensitivity:Draft.MoveSensitivity;
    if (Page==3) return I?Draft.ButtonOpacity:Draft.StickOpacity;
    return FMath::RoundToInt(Draft.Size[I]*100);
}

void FStickEditor::SetValue(int32 I,int32 Percent)
{
    Percent=FMath::Clamp(Percent,Minimum(),Maximum());
    if (Page==2) (I?Draft.AimSensitivity:Draft.MoveSensitivity)=Percent;
    else if (Page==3) (I?Draft.ButtonOpacity:Draft.StickOpacity)=Percent;
    else Draft.Size[I]=Percent*.01f;
}

EStickResult FStickEditor::Input(float W,float H,FVector2D Point,bool Pressed,bool Down)
{
    if ((!Pressed && !Down) || W<=0 || H<=0)
    {
        Drag=INDEX_NONE;
        Blocked=false;
        return EStickResult::None;
    }
    if (!Pressed && Drag==INDEX_NONE) return EStickResult::None;
    FLayout Layout(W,H,Draft);
    Layout.WeaponKey=true;
    const FStickPanel Panel{W,Layout.Scale};
    if (Pressed)
    {
        Drag=INDEX_NONE;
        Blocked=false;
        for (int32 I=0;I<4;++I)
            if (Panel.Tab(I).IsInsideOrOn(Point))
            {
                Page=I;
                return EStickResult::None;
            }
        if (Panel.Command(0).IsInsideOrOn(Point))
        {
            const bool Manual=Draft.bManualFire;
            Draft=FStickConfig{};
            Draft.bManualFire=Manual;
            return EStickResult::None;
        }
        if (Panel.Command(1).IsInsideOrOn(Point)) return EStickResult::Cancel;
        if (Panel.Command(2).IsInsideOrOn(Point)) return EStickResult::Apply;
        if (Page>0) for (int32 I=0;I<2;++I)
        {
            const bool Plus=Panel.Step(I,true).IsInsideOrOn(Point);
            if (Plus || Panel.Step(I,false).IsInsideOrOn(Point))
            {
                SetValue(I,Value(I)+(Plus?5:-5));
                return EStickResult::None;
            }
            if (Panel.Slider(I).IsInsideOrOn(Point)) { Drag=I+2; break; }
        }
        if (Drag==INDEX_NONE)
        {
            const EControl Key=Layout.Hit(Point);
            if (Key==EControl::Left || Key==EControl::Right)
            {
                Drag=Key==EControl::Left?0:1;
                Offset=Layout.Hat[Drag]-Point;
            }
            else if (!Page)
            {
                for (int32 I=0;I<ButtonCount;++I)
                    if (Key==Buttons[I])
                    {
                        Drag=4+I;
                        Offset=Layout.Position(I)-Point;
                        break;
                    }
            }
        }
    }
    if (Drag>=4)
    {
        const int32 I=Drag-4;
        Ghost=Point+Offset;
        if (!Pressed && !Ghost.Equals(Layout.Position(I),.25))
        {
            FStickConfig Trial=Draft;
            Trial.bCustom=true;
            Trial.Custom[I]={FMath::Clamp(Ghost.X/W,0.,1.),FMath::Clamp(Ghost.Y/H,0.,1.)};
            const FLayout Proposed(W,H,Trial);
            Blocked=!Proposed.Position(I).Equals(Ghost,.25);
            for (int32 J=0;J<ButtonCount && !Blocked;++J)
                if (I!=J && !Proposed.Position(J).Equals(Layout.Position(J),.25)) Blocked=true;
            if (!Blocked) Draft=Trial;
        }
        else Blocked=false;
    }
    else if (Drag>=2)
    {
        const FBox2D Bar=Panel.Slider(Drag-2);
        const double Start=Bar.Min.X+20*Layout.Scale;
        const double Span=Bar.GetSize().X-40*Layout.Scale;
        const double T=FMath::Clamp((Point.X-Start)/Span,0.,1.);
        SetValue(Drag-2,5*FMath::RoundToInt(FMath::Lerp(double(Minimum()),double(Maximum()),T)/5.));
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
    const auto& Editor=Pilot.StickEditor;
    const auto Config=Editing?Editor.Draft:FrontierTouch::FStickConfig(Pilot.Preferences.Get());
    const FrontierTouch::FLayout Layout(ScreenW,ScreenH,Config);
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
        DrawRect(FLinearColor(.006f,.018f,.035f),0,0,ScreenW,ScreenH);
        const FLinearColor Guide(.025f,.075f,.103f);
        const float CX=ScreenW*.5f, CY=ScreenH*.5f;
        // A faint alignment grid is local to the editor, never the active HUD.
        for (int32 I=-4;I<=4;++I)
            DrawLine(CX+I*200*S,138*S,CX+I*200*S,ScreenH,Guide,S);
        for (int32 I=-2;I<=2;++I)
            DrawLine(0,CY+I*184*S,ScreenW,CY+I*184*S,Guide,S);
        DrawRect(FLinearColor(.013f,.034f,.055f),0,0,ScreenW,224*S);
        const FLinearColor Mark(.115f,.37f,.42f);
        for (const float Sign:{-1.f,1.f})
        {
            DrawLine(CX+12*S*Sign,CY,CX+40*S*Sign,CY,Mark,3*S);
            DrawLine(CX,CY+12*S*Sign,CX,CY+40*S*Sign,Mark,3*S);
        }
    }
    auto EditorBar=[&]()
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
        const TCHAR* Tabs[]={EN?TEXT("POSITION"):TEXT("POŁOŻENIE"),EN?TEXT("SIZE"):TEXT("ROZMIAR"),
            EN?TEXT("SENSITIVITY"):TEXT("CZUŁOŚĆ"),EN?TEXT("OPACITY"):TEXT("WIDOCZNOŚĆ")};
        for (int32 I=0;I<4;++I)
        {
            const FBox2D Tab=Panel.Tab(I);
            const bool Current=Editor.Page==I;
            Box(Tab,Current?FLinearColor(.018f,.176f,.208f):Blue);
            if (Current) DrawRect(Aqua,Tab.Min.X,Tab.Max.Y-4*S,Tab.GetSize().X,4*S);
            Label(Tabs[I],Tab.GetCenter(),184,20,Current?Aqua:White);
        }
        const TCHAR* Commands[]={EN?TEXT("RESET"):TEXT("DOMYŚLNE"),EN?TEXT("CANCEL"):TEXT("ANULUJ"),
            EN?TEXT("APPLY"):TEXT("ZASTOSUJ")};
        for (int32 I=0;I<3;++I)
        {
            const FBox2D Button=Panel.Command(I);
            Box(Button,I==2?Aqua:Highlight);
            Label(Commands[I],Button.GetCenter(),164,21,I==2?Navy:White);
        }
        if (Editor.Page==0)
        {
            const bool Warning=Editor.Blocked && Editor.Drag>=4;
            const FLinearColor Red(1.f,.19f,.12f);
            const TCHAR* Hint=Warning?
                (EN?TEXT("Space reserved. Release to keep the last valid position."):TEXT("Zajęte miejsce. Puść, aby zachować ostatnią wolną pozycję.")):
                (EN?TEXT("Drag a stick or a button to move it. Apply to save your layout."):
                    TEXT("Przeciągaj drążki i przyciski. Wybierz ZASTOSUJ, aby zapisać układ."));
            Label(EN?TEXT("HUD LAYOUT"):TEXT("UKŁAD HUD"),{26*S,166*S},215,24,White,0);
            Label(Hint,{256*S,166*S},1100,21,Warning?Red:Aqua,0);
            if (Warning)
            {
                const FVector2D V=Editor.Ghost;
                for (const float Sign:{-1.f,1.f})
                    DrawLine(V.X-21*S,V.Y-Sign*21*S,V.X+21*S,V.Y+Sign*21*S,Red,6*S);
            }
            return;
        }
        for (int32 I=0;I<2;++I)
        {
            FLinearColor Accent=((I==0)!=Pilot.bSwap)?Aqua:Amber;
            const FBox2D Card=Panel.Card(I), Bar=Panel.Slider(I);
            const int32 Value=Editor.Value(I);
            const TCHAR* Title=I?(EN?TEXT("RIGHT STICK"):TEXT("PRAWY DRĄŻEK")):(EN?TEXT("LEFT STICK"):TEXT("LEWY DRĄŻEK"));
            if (Editor.Page==2) Title=I?(EN?TEXT("AIM"):TEXT("CELOWANIE")):(EN?TEXT("MOVEMENT"):TEXT("RUCH"));
            if (Editor.Page==3) Title=I?(EN?TEXT("BUTTONS"):TEXT("PRZYCISKI")):(EN?TEXT("STICKS"):TEXT("DRĄŻKI"));
            if (Editor.Page==2) Accent=I?Amber:Aqua;
            Box(Card,Blue);
            DrawRect(Accent,Card.Min.X,Card.Min.Y,Card.GetSize().X,3*S);
            Label(FString::Printf(TEXT("%s   %d%%"),Title,Value),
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
            const float Filled=Span*(Value-Editor.Minimum())/(Editor.Maximum()-Editor.Minimum());
            DrawRect(Highlight,X,Y-5*S,Span,10*S);
            DrawRect(Accent,X,Y-5*S,Filled,10*S);
            DrawRect(Pilot.StickEditor.Drag==I+2?White:Accent,X+Filled-11*S,Y-24*S,22*S,48*S);
        }
    };
    float Alpha=Config.StickOpacity*.01f;
    auto Dim=[&](FLinearColor Col)
    {
        Col.A*=Alpha;
        return Col;
    };
    const auto ActiveKey=[&](Key K)
    {
        return Editing?(Editor.Drag>=4 && FrontierTouch::Buttons[Editor.Drag-4]==K):Pads.Held(K);
    };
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
    auto Tile=[&](FVector2D Center,float D,float X,float Y,float Size,float Weight)
    {
        if (!Tex) return;
        const float Side=D*S;
        DrawTexture(Tex,Center.X-Side*.5f,Center.Y-Side*.5f,Side,Side,(X+.5f)/768,(Y+.5f)/512,
            (Size-1)/768,(Size-1)/512,FLinearColor(1,1,1,Weight*Alpha),BLEND_Translucent);
    };
    auto Caption=[&](FVector2D Center, const FString& Str, FLinearColor Tint,float Zoom, bool Plate)
    {
        UFont* Font=FrontierDeck::CaptionFont();
        const float TextScale=FrontierDeck::CaptionScale(Font,S*Zoom);
        float W=0,H=0;
        GetTextSize(Str,W,H,Font,TextScale);
        if (Plate) DrawRect(Dim(Back),Center.X-W*.5f-14*S,Center.Y-H*.5f-4*S,W+28*S,H+8*S);
        DrawText(Str,Dim(Tint),Center.X-W*.5f,Center.Y-H*.5f,Font,TextScale,false);
    };
    auto Ring=[&](FVector2D Center, float R, FLinearColor Tint,float Fill)
    {
        const int Steps=R<40?20:44;
        Tint=Dim(Tint);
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
            if (!Editing) DrawLine(Center.X,Center.Y,Thumb.X,Thumb.Y,Dim(Movement?Aqua:Amber),6*S);
        }
        Tile(Thumb,120*Factor,600,Movement?0:172,160,CloseView && !Active?.58f:1.f);
        Caption(Center+FVector2D(0,Layout.StickRadius[I]+20*S),
            Movement?(EN?TEXT("MOVE"):TEXT("RUCH")):(EN?TEXT("AIM"):TEXT("CELUJ")),
            Active?(Movement?Aqua:Amber):White,Editing?1.8f:1.34f,true);
    }
    Alpha=Config.ButtonOpacity*.01f;
    auto Action=[&](Key K,FVector2D Center,float X,float Y,float Size,float Side,
                    const FString& Str,float Timer,float Total)
    {
        const bool Active=ActiveKey(K);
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
        const bool Shooting=ActiveKey(Key::Fire);
        Tile(Trigger,166,0,0,300,Shooting?1.f:(CloseView?.42f:.82f));
        Ring(Trigger,78,Shooting?Aqua:Amber,1);
        Ring(Trigger-FVector2D(0,14*S),23,White,1);
        for (const FVector2D V:{FVector2D(1,0),FVector2D(0,1)})
        {
            const auto Start=Trigger-FVector2D(0,14*S)-V*32*S;
            const auto Finish=Start+V*64*S;
            DrawLine(Start.X,Start.Y,Finish.X,Finish.Y,Dim(White),3*S);
        }
        Caption(Trigger+FVector2D(0,38*S),EN?TEXT("FIRE"):TEXT("OGIEŃ"),Amber,1.35f,false);
    }
    Action(Key::Jump,Layout.Jump,210,310,200,163,EN?TEXT("JUMP"):TEXT("SKOK"),0,0);
    Action(Key::Dodge,Layout.Dodge,0,310,200,163,EN?TEXT("DODGE"):TEXT("UNIK"),
           Editing?0:Pilot.PilotMotion.Remaining(),FFrontierMotion::RecoverySeconds);
    Action(Key::Power,Layout.Power,310,0,280,183,EN?TEXT("SKILL"):TEXT("MOC"),
           Editing?0:Pilot.PowerLeft>0?Pilot.PowerLeft:Pilot.PowerCooldown,
           Editing?0:Pilot.PowerLeft>0?Pilot.Campaign.Classes[Pilot.RoleIndex].Duration:Pilot.Campaign.Classes[Pilot.RoleIndex].Cooldown);
    if (Editing || (Pilot.SecondaryIndex!=INDEX_NONE && Pilot.Life>0 && !Pilot.bCleared))
    {
        const FVector2D Origin=Layout.Weapon-FVector2D(234,34)*S;
        const bool Active=ActiveKey(Key::Weapon);
        DrawRect(Dim(Active?FLinearColor(.025f,.24f,.27f,.96f):Back),Origin.X,Origin.Y,468*S,68*S);
        DrawRect(Dim(Active?Aqua:Amber),Origin.X,Origin.Y,5*S,68*S);
        const FString Name=Editing?(EN?TEXT("SWITCH WEAPON"):TEXT("ZMIEŃ BROŃ")):
            FString::Printf(TEXT("X   /   %s   %s"),Pilot.Magazines.Second?TEXT("I"):TEXT("II"),*Pilot.Holstered.Weapon);
        const FString Rounds=Editing?TEXT("X"):FString::Printf(TEXT("%d / %d"),Pilot.Magazines.Other,Pilot.Holstered.Capacity);
        FrontierDeck::DrawCaption(*Canvas,Name,Origin+FVector2D(19,34)*S,324*S,19.5f*S,Dim(Amber),0);
        FrontierDeck::DrawCaption(*Canvas,Rounds,Origin+FVector2D(343,34)*S,104*S,16.5f*S,Dim(White),1);
    }
    using Icon=FrontierDeck::EIcon;
    const auto Toolbar=[&](Key K,FVector2D Center,Icon Mark,const TCHAR* Title)
    {
        const bool Active=ActiveKey(K);
        const FLinearColor Ink=Dim(Active?White:Aqua);
        DrawRect(Dim(Active?FLinearColor(.025f,.24f,.27f,.96f):Back),Center.X-50*S,Center.Y-50*S,100*S,100*S);
        DrawRect(Ink,Center.X-50*S,Center.Y+47*S,100*S,3*S);
        FrontierDeck::Glyph(*this,Mark,Center.X,Center.Y-14*S,42*S,Ink);
        Caption(Center+FVector2D(0,23*S),Title,White,1.30f,false);
    };
    Toolbar(Key::Swap,Layout.Swap,Icon::Swap,EN?TEXT("SWAP"):TEXT("ZAMIEŃ"));
    Toolbar(Key::Camera,Layout.Camera,Icon::Camera,EN?TEXT("VIEW"):TEXT("WIDOK"));
    Toolbar(Key::Menu,Layout.Menu,Icon::Pause,EN?TEXT("PAUSE"):TEXT("PAUZA"));
    Toolbar(Key::Settings,Layout.Settings,Icon::Settings,EN?TEXT("SETTINGS"):TEXT("OPCJE"));
    if (Editing) EditorBar();
}
