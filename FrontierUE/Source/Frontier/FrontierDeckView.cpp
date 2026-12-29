#include "FrontierGame.h"
#include "FrontierVoiceIds.h"
#include "FrontierCallsign.h"
#include "FrontierInspection.h"
#include "FrontierAres.h"
#include "FrontierPersonalLoot.h"
#include "FrontierBalance.h"
#include "FrontierGlyphs.h"
#include "FrontierMobile.h"
#include "FrontierStory.h"
#include "FrontierMenuSave.h"
#include "FrontierPlaylist.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "FrontierCareer.h"
#include "FrontierTraining.h"
#include "FrontierCodex.h"
#include "CanvasItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace
{
    // Let the GPU interpolate alpha across each triangle instead of layering hundreds
    // of tiny translucent rectangles over the same screen pixels on mobile.
    struct FMobileShade : FCanvasTriangleItem
    {
        FMobileShade() : FCanvasTriangleItem(FCanvasUVTri(),
            FCanvasTileItem(FVector2D::ZeroVector, FVector2D(1,1), FLinearColor::White).Texture)
        {
            BlendMode = SE_BLEND_Translucent;
            TriangleList.Reset(24);
        }

        void Triangle(FVector2D A, FVector2D B, FVector2D C, float AlphaA, float AlphaB, float AlphaC)
        {
            FCanvasUVTri& T = TriangleList.AddDefaulted_GetRef();
            T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = C;
            T.V0_Color = FLinearColor(.001f,.004f,.01f,AlphaA);
            T.V1_Color = FLinearColor(.001f,.004f,.01f,AlphaB);
            T.V2_Color = FLinearColor(.001f,.004f,.01f,AlphaC);
        }

        void Fade(FVector2D Start, FVector2D Along, FVector2D Across)
        {
            for (int32 N=0; N<4; ++N)
            {
                const float T0=N*.25f, T1=T0+.25f;
                const float A=.78f*FMath::Square(1.f-T0), B=.78f*FMath::Square(1.f-T1);
                const FVector2D P=Start+Along*T0, Q=Start+Along*T1;
                Triangle(P,P+Across,Q,A,A,B);
                Triangle(Q,P+Across,Q+Across,B,A,B);
            }
        }
    };
}

void AFrontierHUD::DrawDeck(AFrontierPilot& Pilot)
{
    using I = FrontierDeck::EIcon;
    using A = FrontierDeck::EAction;
    using P = FrontierDeck::EPage;
    auto& D = Pilot.Deck;
    D.Targets.Reset();
    const auto& Data = Pilot.Campaign;
    const auto& Pref = *Pilot.Preferences;
    const auto& Career = *Pilot.Career;
    const auto& Stats = Career.ForRole(D.Role);
    const bool EN = Pref.bEnglish;
    auto L=[EN](const TCHAR* PL,const TCHAR* English)->FString {return EN?English:PL;};
    // Inventory comparisons always use the saved primary, even when pausing with weapon II in hand.
    const bool UsingSide=D.bPaused && D.Role==Pilot.RoleIndex && Pilot.PilotGear->Magazines.Second;
    const auto& PilotClass=UsingSide && (D.Page==P::Stash || D.Page==P::Builds)?Pilot.PilotGear->Holstered:Data.Classes[D.Role];
    const auto& Map=Data.Maps[D.Destination-1];
    const FString RoleName=(EN?PilotClass.NameEN:PilotClass.Name).ToUpper();
    const FString Planet=(EN?Map.NameEN:Map.Name).ToUpper();
    FString Skill=EN?PilotClass.AbilityEN:PilotClass.Ability;
    if (D.Role==2)
        Skill+=FString::Printf(TEXT("  ·  %s +%.0f%%/s, %s +%.0f%%/s"),EN?TEXT("Self"):TEXT("Ty"),
            100.f*FrontierBalance::MedicSelfPerSecond,EN?TEXT("field"):TEXT("pole"),100.f*FrontierBalance::MedicHealPerSecond);
    const FString Boss=EN?Map.BossEN:Map.Boss;
    const FString Description=EN?Map.DescriptionEN:Map.Description;
    const bool bModal=D.Page==P::Exit || D.Page==P::Leave;
    const bool bHome=D.Page==P::Home;
    const float W=Canvas->SizeX, H=Canvas->SizeY;
    if (W<=0 || H<=0) return;
    const FrontierDeck::FLayout Layout(W,H);
    const float S=Layout.Scale, X=Layout.Offset.X, Y=Layout.Offset.Y;
    const FLinearColor White(.92f,.97f,1), Ice(.54f,.72f,.81f), Faded(.31f,.43f,.50f);
    const FLinearColor Aqua(.10f,.92f,.81f), Gold(1,.56f,.085f), Night(.003f,.009f,.019f);
    const FLinearColor Panel(.003f,.012f,.026f,.93f), Glass(.006f,.023f,.042f,.86f);
    const FLinearColor Edge(.13f,.29f,.37f,.62f), Active(.01f,.14f,.177f,.92f);
    auto Box=[&](float x,float y,float w,float h,FLinearColor c)
    {
        DrawRect(c,X+x*S,Y+y*S,w*S,h*S);
    };
    auto EdgeBox=[&](float x,float y,float w,float h,FLinearColor c)
    {
        Box(x,y,w,1,c); Box(x,y+h-1,w,1,c); Box(x,y,1,h,c); Box(x+w-1,y,1,h,c);
    };
    // Size fonts for the real viewport to preserve crisp edges at different resolutions.
    auto Text=[&](const FString& Str,float x,float y,float w,float pt,FLinearColor Col,float Align=0.f,bool Bold=true)
    {
        FrontierDeck::DrawCaption(*Canvas,Str,{X+(x+Align*w)*S,Y+y*S},w*S,pt*S,Col,Align,Bold);
    };
    auto Icon=[&](I Type,float x,float y,float Size,FLinearColor Color)
    {
        FrontierDeck::Glyph(*this,Type,X+x*S,Y+y*S,Size*S,Color);
    };
    auto Hit=[&](A Action,int32 N,float x,float y,float w,float h)
    {
        if(Action==A::None) return false;
        const FBox2D Rect({x,y},{x+w,y+h});
        const int32 Slot=D.Targets.Add(FrontierDeck::FTarget{Action,N,Rect});
        return D.bKeyboard ? D.Focus==Slot : Rect.IsInsideOrOn(D.Pointer);
    };
    auto Button=[&](A Action,const FString& Title,float x,float y,float w,float h,bool Primary=false,bool Selected=false,int32 Index=0)
    {
        const bool Hot=Hit(Action,Index,x,y,w,h);
        const FLinearColor Fill=Primary?(Hot?FLinearColor(1,.74f,.25f):Gold):(Selected||Hot?Active:Glass);
        Box(x,y,w,h,Fill);
        EdgeBox(x,y,w,h,Primary?FLinearColor(1,.85f,.42f):(Hot||Selected?Aqua:Edge));
        if (Selected) Box(x,y,4,h,Aqua);
        if (!Title.IsEmpty()) Text(Title,x+12,y+h*.5f,w-24,Primary?21:15,Primary?Night:(Hot||Selected?Aqua:White),.5f);
        return Hot;
    };
    auto Image=[&](const TCHAR* Asset,float x,float y,float w,float h,int Cols=1,int Rows=1,int Id=0,float Bias=.5f)
    {
        const FName Key(Asset);
        if (!DeckArt.Contains(Key))
        {
            const FString Path=FString::Printf(TEXT("/Game/Frontier/Textures/%s.%s"),Asset,Asset);
            UTexture2D* Loaded=LoadObject<UTexture2D>(nullptr,*Path);
#if WITH_EDITOR
            if (Loaded && Loaded->IsCompiling()) Loaded->BlockOnAnyAsyncBuild();
#endif
            DeckArt.Add(Key,Loaded);
        }
        auto* Tex=DeckArt.FindChecked(Key).Get();
        if (!Tex || Tex->GetSizeY()==0) return;
        float U=(Id%Cols+.005f)/Cols,V=(Id/Cols+.005f)/Rows,DU=.99f/Cols,DV=.99f/Rows;
        const float Natural=Tex->GetSizeX()*DU/(Tex->GetSizeY()*DV), Aspect=w/h;
        if (Natural>Aspect) { U+=.5f*DU*(1-Aspect/Natural); DU*=Aspect/Natural; }
        else { V+=Bias*DV*(1-Natural/Aspect); DV*=Natural/Aspect; }
        DrawTexture(Tex,X+x*S,Y+y*S,w*S,h*S,U,V,DU,DV,FLinearColor::White,BLEND_Opaque);
    };
    auto DestinationArt=[&](float x,float y,float w,float h)
    {
        if (FrontierMissions::Voyage(D.Destination))
            Image(*FString::Printf(TEXT("T_Voyage%d"),D.Destination),x,y,w,h);
        else if (D.Destination<=10) Image(TEXT("planetAtlas"),x,y,w,h,2,5,D.Destination-1);
        else if (D.Destination>=14) Image(D.Destination==15?TEXT("PolarStation"):TEXT("NeonArcade"),x,y,w,h);
        else
        {
            Box(x,y,w,h,Panel);
            Icon(I::Globe,x+w*.5f,y+h*.5f,h*.52f,Ice);
        }
    };
    auto Portrait=[&](int Id,float x,float y,float Width)
    {
        Image(TEXT("FrontierFaces"),x,y,Width,Width,6,6,Id);
    };
    constexpr int32 BreacherRole=5;
    const bool Breacher=D.Role==BreacherRole;
    const TCHAR* Art[]={TEXT("menuArt"),TEXT("assault"),TEXT("medic"),TEXT("tech"),TEXT("heavyArt")};
    auto PaintPortrait=[&](float x,float y,float w,float h)
    {
        UTexture2D* ArtTexture=ClassArt(D.Role);
        if(!ArtTexture || !ArtTexture->GetSizeY()) return false;
        const float Natural=float(ArtTexture->GetSizeX())/ArtTexture->GetSizeY();
        const float Aspect=w/h;
        const float DU=FMath::Min(1.f,Aspect/Natural),DV=FMath::Min(1.f,Natural/Aspect);
        DrawTexture(ArtTexture,X+x*S,Y+y*S,w*S,h*S,(1.f-DU)*.5f,(1.f-DV)*.25f,DU,DV,
                    FLinearColor::White,BLEND_Opaque);
        return true;
    };
    const float BgWidth=W/S;
    Box(-X/S,-Y/S,W/S,H/S,Night);
    const auto GradeColor=[&](int32 Grade)
    {
        const FLinearColor Tints[]={Ice,FLinearColor(.24f,1,.47f),FLinearColor(.24f,.56f,1),FLinearColor(.77f,.35f,1),Gold,FLinearColor(1.f,.26f,.13f)};
        return Tints[FMath::Clamp(Grade,0,5)];
    };
#include "FrontierInspectionView.inl"
    const bool Dossier=D.bDossier && (D.Page==P::Classes || D.Page==P::Profile);
    const bool Roster=bHome || D.Page==P::Classes || D.Page==P::Weapons;
    // Both heavy operators deploy from the armored bay.
    if(D.Page!=P::Base) Image(TEXT("RoleHangars"),-X/S,84,BgWidth,631,2,3,Breacher?4:D.Role,.54f);
#include "FrontierLobbyView.inl"
    if (Roster && !RosterMaterial)
    {
        auto* Ink=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Roster.M_Roster"));
        if(Ink) RosterMaterial=UMaterialInstanceDynamic::Create(Ink,this);
    }
    // Swapping the two views keeps the live rig playing in the thumbnail.
    // Only one scene capture is sampled in either arrangement.
    auto PaintOperator=[&](float x,float y,float w,float h,float visible=1.f)
    {
        UTexture* Body=Pilot.SuitRig.Preview(Pilot,D.Role,D.PreviewYaw);
        if(!Body || !RosterMaterial) return false;
        RosterMaterial->SetTextureParameterValue(TEXT("Operator"),Body);
        DrawMaterial(RosterMaterial,X+x*S,Y+y*S,w*S,h*S,0,0,1,visible);
        return true;
    };
    if (Roster && !Dossier)
    {
        // Use the full gap between the two panels for the close-up. Trim the
        // lower edge at the navigation bar without stretching the operator.
        const float Height=bHome?506.f:D.bSuitZoom?632.f:622.f;
        const float FrameHeight=D.bSuitZoom?708.f:Height, Width=.75f*FrameHeight;
        const float Mid=bHome?650.f:653.f, Left=Mid-Width*.5f, Top=bHome?144.f:83.f;
        // Soft contact shadow projected on the floor, out of the costume capture.
        const float Ground=Top+Height*(D.Role==4?.844f:(D.Role==0 || Breacher)?.866f:.878f);
        if (!D.bSuitZoom && FrontierMobile::Enabled())
        {
            FMobileShade Shadow;
            const FVector2D Centre(X+(Mid-7)*S,Y+Ground*S);
            const float Radius=Height*.196f*S;
            FVector2D Previous=Centre+FVector2D(Radius,0);
            for (int32 Step=1; Step<=24; ++Step)
            {
                float Sin, Cos;
                FMath::SinCos(&Sin,&Cos,Step*(2.f*PI/24.f));
                const FVector2D Next=Centre+FVector2D(Cos*Radius,Sin*23*S);
                Shadow.Triangle(Centre,Previous,Next,.58f,0,0);
                Previous=Next;
            }
            Canvas->DrawItem(Shadow);
        }
        else if(!D.bSuitZoom) for(int32 I2=0;I2<23;++I2)
        {
            const float F=I2/23.f;
          for(int Layer=0;Layer<7;++Layer)
          {
              const float Half=Height*(.07f+.021f*Layer)*FMath::Sqrt(1.f-F*F);
              for (float Sign:{-1.f,1.f}) Box(Mid-Half-7,Ground+Sign*I2,2*Half,1.08f,
                  FLinearColor(.001f,.003f,.005f,.115f*(1.f-F)));
          }
        }
        if(!PaintOperator(Left,Top,Width,Height,Height/FrameHeight))
        {
            if(Breacher) PaintPortrait(Left,Top,Width,Height);
            else Image(Art[D.Role],Left,Top,Width,Height,D.Role==2||D.Role==3?4:1,1,D.Role==3?1:0);
        }
        if(!bHome) Hit(A::Rotate,0,Left,Top+26,Width,Height-(D.Page==P::Classes?96:62));
        if(D.Page==P::Classes)
        {
            Button(A::SuitZoom,D.bSuitZoom ? L(TEXT("CAŁA POSTAĆ"),TEXT("FULL BODY")) :
                L(TEXT("ZBLIŻENIE 3D"),TEXT("3D CLOSE-UP")),Mid-(Breacher?101:207),644,202,48,false,D.bSuitZoom);
            if(!Breacher)
                Button(A::Dossier,L(TEXT("PORTRET KLASY"),TEXT("CLASS PORTRAIT")),Mid+5,644,202,48,false,false,0);
        }
    }
    else if (!Roster && RosterMaterial)
    {
        RosterMaterial->SetTextureParameterValue(TEXT("Operator"),nullptr);
        RosterMaterial=nullptr;
    }
    if (Dossier && D.Page==P::Classes)
    {
        PaintPortrait(453,96,400,600);
        EdgeBox(453,96,400,600,Gold);
        Hit(A::Dossier,1,453,96,400,600);
        if(!Breacher)
            Button(A::Dossier,L(TEXT("MODEL 3D"),TEXT("3D MODEL")),552,644,202,48,false,true,0);
    }
    if (!bHome && D.Page!=P::Classes && D.Page!=P::Weapons) Box(-X/S,-Y/S,W/S,H/S,FLinearColor(.001f,.005f,.012f,.76f));
    // Gradients darken only the navigation and the two edges of the photograph.
    if (FrontierMobile::Enabled())
    {
        FMobileShade Shade;
        Shade.Fade({0,Y+84*S},{0,40*S},{W,0});
        Shade.Fade({0,Y+715*S},{0,-120*S},{W,0});
        Shade.Fade({0,Y+84*S},{480*S,0},{0,631*S});
        Canvas->DrawItem(Shade);
    }
    else for(int32 N=0;N<40;++N)
    {
        const float Alpha=FMath::Square(1-N/40.f)*.78f;
        const FLinearColor Shade(.001f,.004f,.01f,Alpha);
        Box(-X/S,84+N,W/S,1.1f,Shade);
        Box(-X/S,715-(N+1)*3,W/S,3.1f,Shade);
        Box(-X/S+N*12,84,12.1f,631,Shade);
    }
    const bool bColony=D.Page==P::Base && D.BaseTab==0;
    if (!bColony)
    {
    Box(-X/S,-Y/S,W/S,84+Y/S,FLinearColor::FromSRGBColor(FColor(7,22,35)));
    Box(-X/S,83,W/S,1.5f,Edge);
    Box(-X/S,715,W/S,95+Y/S,Panel);
    Box(-X/S,715,W/S,1,Edge);
    const bool CanReturn=!bHome && !bModal;
    if (CanReturn)
    {
        const bool Hot=Button(D.Page==P::Account || D.Page==P::Controls?A::Options:A::Home,TEXT(""),32,15,62,54);
        Icon(I::Back,63,42,26,Hot?Aqua:White);
    }
    const float Logo=CanReturn?122:42;
    static const FName EmblemKey(TEXT("FrontierInsignia"));
    if (!DeckArt.Contains(EmblemKey))
    {
        TArray<uint8> Encoded;
        const FString File=FPaths::ProjectContentDir()/TEXT("FrontierData/Insignia.png");
        UTexture2D* Mark=FFileHelper::LoadFileToArray(Encoded,*File) && Encoded.Num()<1024*1024 ?
            FImageUtils::ImportBufferAsTexture2D(Encoded) : nullptr;
        DeckArt.Add(EmblemKey,Mark);
        if (!Mark) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_CARD failed Insignia")); }
    }
    if (auto* Mark=DeckArt.FindChecked(EmblemKey).Get())
        DrawTexture(Mark,X+(Logo-12)*S,Y+5*S,72*S,72*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    else Icon(I::Orbit,Logo+24,41,53,Aqua);
    Text(TEXT("F R O N T I E R"),Logo+65,41,249,24,White);
    if(!bModal)
    {
        if(bHome || D.Page==P::Options)
        {
            const auto Tint=Pref.MusicLevel?Aqua:Ice;
            const bool BackHot=Button(A::Track,TEXT(""),432,15,62,54,false,false,-1);
            const bool NextHot=Button(A::Track,TEXT(""),806,15,62,54,false,false,1);
            Icon(I::Back,463,42,22,BackHot?White:Tint);
            Icon(I::Arrow,837,42,19,NextHot?White:Tint);
            Icon(I::Sound,525,42,26,Tint);
            Text(FString::Printf(TEXT("%s   %02d / %02d"),Pref.MusicLevel?(EN?TEXT("MUSIC"):TEXT("MUZYKA")):
                (EN?TEXT("MUTED"):TEXT("WYCISZONO")),Pref.MusicTrack+1,FrontierPlaylist::Count),552,27,246,12,Tint);
            Text(FrontierPlaylist::Title(Pref.MusicTrack),552,53,246,17,White);
            if(D.bPaused) Text(EN?TEXT("PAUSED"):TEXT("PAUZA"),884,42,144,14,Gold,.5f);
        }
        else
        {
            Box(460,22,1,40,Edge);
            Text(L(TEXT("POKŁAD"),TEXT("FLIGHT DECK")),488,42,147,13,Ice);
            Icon(I::Launch,667,42,22,Aqua);
            Text(D.bPaused?L(TEXT("MISJA WSTRZYMANA"),TEXT("MISSION PAUSED")):TEXT("FRONTIER"),691,42,230,14,Aqua);
        }
        const bool ProfileHot=Hit(A::Profile,0,1084,10,244,64);
        if(ProfileHot) Box(1084,10,244,64,Active);
        Portrait(Pref.Portrait,1094,15,54);
        EdgeBox(1094,15,54,54,Aqua);
        Text(Pref.Nick.IsEmpty()?FString::Printf(TEXT("%s %d"),*L(TEXT("Poziom"),TEXT("Level")),Stats.Level):Pref.Nick,1164,29,148,16,White);
        Text(RoleName,1164,55,148,12,Aqua);
        Button(A::Quit,TEXT(""),1348,15,57,54);
        Icon(I::Power,1376,42,25,White);
    }
    }
    if(!bModal)
    {
        const A Links[]={A::Classes,A::Maps,A::Weapons,A::Options};
        const P Tabs[]={P::Classes,P::Maps,P::Weapons,P::Options};
        const I Marks[]={I::Classes,I::Globe,I::Weapon,I::Settings};
        const FString Names[]={L(TEXT("KLASY"),TEXT("CLASSES")),L(TEXT("MAPY"),TEXT("MAPS")),L(TEXT("UZBROJENIE"),TEXT("ARSENAL")),L(TEXT("USTAWIENIA"),TEXT("SETTINGS"))};
        for(int i=0;i<4;i++)
        {
            const float X0=35+i*345;
            const bool Enabled=!D.bPaused || i>1;
            const bool Sel=D.Page==Tabs[i];
            const bool Hot=Button(Enabled?Links[i]:A::None,TEXT(""),X0,733,335,60,false,Sel);
            const auto C=!Enabled?Faded:(Sel||Hot?Aqua:White);
            Icon(Marks[i],X0+74,763,29,C);
            Text(Names[i],X0+105,763,208,17,C);
            if(!Enabled) Icon(I::Lock,X0+302,763,17,Faded);
        }
    }
    if (D.bSaveError && !bColony)
    {
        Box(873,16,207,51,Night);
        Text(L(TEXT("Błąd zapisu ustawień"),TEXT("Cannot save settings")),876,42,198,12,Gold);
    }

    if (bHome)
    {
        const FString Labels[]={L(TEXT("Profil"),TEXT("Profile")),L(TEXT("Ekwipunek"),TEXT("Inventory")),L(TEXT("Magazyn"),TEXT("Storage")),
            L(TEXT("Baza"),TEXT("Base")),L(TEXT("Skrzynka"),TEXT("Inbox")),L(TEXT("Gildia"),TEXT("Guild")),L(TEXT("Sklep"),TEXT("Shop")),
            L(TEXT("Wydarzenia"),TEXT("Events")),L(TEXT("Bestiariusz"),TEXT("Bestiary"))};
        const I Marks[]={I::Pilot,I::GearBag,I::Crate,I::Base,I::Mail,I::Shield,I::Shop,I::Calendar,I::Beast};
        for(int i=0;i<9;i++)
        {
            const float Y0=125+i*61;
            const bool Enabled=i<3 || (i==3 && !D.bPaused) || i==4 || i==7 || i==8;
            const bool Hot=Button(i==0?A::Profile:i==1?A::Stash:i==2?A::Storage:i==3 && !D.bPaused?A::Base:i==8?A::Guide:i==4||i==7?A::Account:A::None,TEXT(""),35,Y0,292,55,false,false,i==4?1:i==7?2:0);
            Icon(Marks[i],67,Y0+27.5f,24,Enabled?Aqua:Faded);
            Text(Labels[i],98,Y0+27.5f,175,16,Enabled?White:Ice,0,Enabled);
            Icon(Enabled?I::Arrow:I::Lock,299,Y0+27.5f,Enabled?18:16,Hot?Aqua:Faded);
        }
        const bool ClassHot=Button(D.bPaused?A::Weapons:A::Classes,TEXT(""),461,105,378,54);
        Icon(I::Classes,495,132,27,Aqua);
        Text(RoleName,525,132,250,20,White,.5f);
        Icon(I::Arrow,806,132,20,ClassHot?Aqua:Ice);
        if (!D.bPaused)
        {
            const auto ModeCard=[&](float Left,bool Versus)
            {
                constexpr float Top=117,Width=211,Height=142;
                const FLinearColor Tint=Versus?FLinearColor(1.f,.29f,.14f):Aqua;
                const bool Hot=Hit(Versus?A::CrewPvP:A::CrewOpen,0,Left,Top,Width,Height);
                const FString FileName=Versus?FString::Printf(TEXT("Pvp%d"),FMath::Clamp(D.MatchArtwork,0,2)+1):FString(TEXT("Pve"));
                const FName Key(*FileName);
                if(!DeckArt.Contains(Key))
                {
                    TArray<uint8> Encoded;
                    const FString File=FPaths::ProjectContentDir()/TEXT("FrontierData/Modes")/(FileName+TEXT(".jpg"));
                    UTexture2D* ArtTexture=nullptr;
                    if(FFileHelper::LoadFileToArray(Encoded,*File) && Encoded.Num()<1024*1024)
                        ArtTexture=FImageUtils::ImportBufferAsTexture2D(Encoded);
                    DeckArt.Add(Key,ArtTexture);
                    if(!ArtTexture) { UE_LOG(LogTemp,Error,TEXT("FRONTIER_CARD failed %s"),*FileName); }
                    else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_CARD %s %dx%d"),*FileName,ArtTexture->GetSizeX(),ArtTexture->GetSizeY()); }
                }
                if(auto* Picture=DeckArt.FindChecked(Key).Get())
                    DrawTexture(Picture,X+Left*S,Y+Top*S,Width*S,Height*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
                else Image(TEXT("RoleHangars"),Left,Top,Width,Height,2,3,Versus?1:4);
                Box(Left,Top+Height-41,Width,41,Hot?Active:FLinearColor(.002f,.008f,.018f,.86f));
                Box(Left,Top+Height-41,4,41,Tint);
                Text(Versus?TEXT("PvP"):TEXT("PvE"),Left,Top+Height-21,Width,22,White,.5f);
                EdgeBox(Left,Top,Width,Height,Hot?White:Tint);
            };
            ModeCard(971,true);
            ModeCard(1194,false);
            const bool RangeHot=Button(A::Range,TEXT(""),971,618,434,56);
            Icon(I::Weapon,1011,646,27,Aqua);
            Text(L(TEXT("STRZELNICA"),TEXT("FIRING RANGE")),1044,646,285,16,White,.5f);
            Icon(I::Arrow,1371,646,19,RangeHot?Aqua:Ice);
        }
        const float CardY=D.bPaused?201:275;
        Box(971,CardY,434,326,Panel);
        DestinationArt(971,CardY,434,141);
        EdgeBox(971,CardY,434,326,Edge);
        Box(971,CardY,83,4,Aqua);
        Text(FString::Printf(TEXT("%s   /   %02d"),*L(TEXT("CEL LOTU"),TEXT("DESTINATION")),D.Destination),992,CardY+165,390,13,Aqua);
        Text(Planet,992,CardY+201,390,23,White);
        Text(Description,992,CardY+236,390,15,Ice,0,false);
        Button(D.bPaused?A::Leave:A::Maps,D.bPaused?L(TEXT("OPUŚĆ MISJĘ"),TEXT("LEAVE MISSION")):L(TEXT("ZMIEŃ MAPĘ"),TEXT("CHANGE MAP")),991,CardY+260,394,50);
        const bool Play=Button(D.bPaused?A::Resume:A::Start,TEXT(""),441,603,418,71,true);
        Icon(I::Launch,493,638,32,Night);
        Text(D.bPaused?L(TEXT("WZNÓW"),TEXT("RESUME")):L(TEXT("GRAJ"),TEXT("PLAY")),530,638,240,24,Night,.5f);
        Icon(I::Arrow,811+(Play?5:0),638,22,Night);
        if(Pilot.CollectionNotice>0 && !D.bPaused)
        {
            Box(388,542,525,48,Night);
            Box(388,542,4,48,Aqua);
            Text(FString::Printf(TEXT("%s   × %d"),EN?TEXT("Squad rewards received"):TEXT("Odebrano nagrody drużyny"),
                Pilot.CollectionCount),399,566,502,18,Aqua,.5f);
        }
        return;
    }
    if (bModal)
    {
        const bool Leaving=D.Page==P::Leave;
        Box(354,263,732,284,Panel);
        EdgeBox(354,263,732,284,Edge);
        Box(354,263,99,4,Gold);
        Icon(Leaving?I::Exit:I::Power,720,317,42,Gold);
        Text(Leaving?L(TEXT("Opuścić misję?"),TEXT("Leave this mission?")):L(TEXT("Zakończyć grę?"),TEXT("Exit the game?")),386,374,668,24,White,.5f);
        Text(D.bPaused?L(TEXT("Stracisz postęp tej misji."),TEXT("You will lose progress in this mission.")):
            L(TEXT("Wrócisz na pulpit."),TEXT("You will return to the desktop.")),386,412,668,15,Ice,.5f,false);
        Button(A::Home,L(TEXT("WRÓĆ"),TEXT("CANCEL")),388,455,324,60);
        Button(A::Confirm,Leaving?L(TEXT("OPUŚĆ"),TEXT("LEAVE")):L(TEXT("WYJDŹ"),TEXT("EXIT")),728,455,324,60,true);
        return;
    }
    auto Row=[&](const FString& Key,const FString& Value,float x,float y,float Width)
    {
        Text(Key,x,y,Width*.55f,15,Ice,0,false);
        Text(Value,x+Width*.56f,y,Width*.44f,16,White,1);
        Box(x,y+24,Width,1,Edge);
    };
    if (D.Page==P::Import)
    {
        Box(260,207,920,378,Panel);
        EdgeBox(260,207,920,378,Edge);
        Box(260,207,116,4,Aqua);
        Icon(I::Pilot,321,264,38,Aqua);
        Text(L(TEXT("IMPORT PROFILU Z UNITY"),TEXT("IMPORT UNITY PROFILE")),365,264,740,22,White);
        const bool OK=D.ImportResult>0;
        Text(OK?L(TEXT("Profil wczytany. Postępy znajdziesz w profilu i magazynie."),TEXT("Profile loaded. Check your profile and storage.")):
             L(TEXT("Jednorazowy import na nową karierę. Zastąpi sprzęt startowy i część ustawień."),TEXT("One-time import for new careers. Replaces starting gear and some settings.")),
             302,328,838,16,Ice,0,false);
        Text(TEXT("Saved / Import / FrontierUnity.json"),302,377,838,18,Aqua);
        if (D.ImportResult<0)
            Text(D.ImportResult==-1?L(TEXT("Nie znaleziono pliku eksportu."),TEXT("Export file not found.")):
                L(TEXT("Nie udało się odczytać lub zapisać profilu. Sprawdź plik."),TEXT("Could not read or save the profile. Check the file.")),
                302,430,838,15,Gold);
        Button(A::Profile,OK?L(TEXT("PROFIL"),TEXT("PROFILE")):L(TEXT("ANULUJ"),TEXT("CANCEL")),302,474,397,68);
        if (!OK && Career.CanImportUnity())
            Button(A::ImportConfirm,L(TEXT("IMPORTUJ"),TEXT("IMPORT")),723,474,415,68,true);
        else Button(A::Stash,L(TEXT("MAGAZYN"),TEXT("STORAGE")),723,474,415,68,true);
        return;
    }
    auto Studio=[&](float x,float y,float Width)
    {
        const float Height=Width*4.f/3.f;
        Box(x,y,Width,Height,Night);
        if (UTexture* Preview=Pilot.SuitRig.Preview(Pilot,D.Role,D.PreviewYaw))
            DrawTexture(Preview,X+x*S,Y+y*S,Width*S,Height*S,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        else if(Breacher) PaintPortrait(x,y,Width,Height);
        else Image(Art[D.Role],x,y,Width,Height);
        const bool Turning=Hit(A::Rotate,0,x,y,Width,Height);
        EdgeBox(x,y,Width,Height,Turning || D.Drag==A::Rotate?Aqua:Edge);
        for (int32 Sign:{-1,1})
        {
            const float X0=Sign<0?x:x+Width-2;
            Box(X0,y,2,24,Aqua); Box(X0,y+Height-24,2,24,Aqua);
            for (int32 K=1;K<12;++K)
            {
                const float Tick=K%3?4:10;
                Box(X0+(Sign<0?4:-Tick-2),y+Height*K/12,Tick,1,Ice);
            }
        }
        const float Bottom=y+Height-54;
        Button(A::Rotate,TEXT("‹"),x+10,Bottom,47,44,false,false,-30);
        Button(A::Rotate,TEXT("›"),x+Width-57,Bottom,47,44,false,false,30);
        Text(L(TEXT("OBRÓT  360°"),TEXT("ROTATE  360°")),x+13,y+20,Width-26,10,Ice,0);
    };
    auto Roles=[&](float x,float y,float Width)
    {
        const float Cell=(Width+6)/Data.Classes.Num();
        for(int32 N=0;N<Data.Classes.Num();++N)
        {
            const auto& R=Data.Classes[N];
            const bool Hot=Button(D.bPaused?A::None:A::Role,TEXT(""),x+N*Cell,y,Cell-6,50,false,N==D.Role,N);
            Text(EN?R.NameEN:R.Name,x+N*Cell+6,y+25,Cell-18,Cell<100?13:15,N==D.Role || Hot?Aqua:White,.5f);
        }
    };
    struct FLesson { const TCHAR* PL; const TCHAR* EN; };
    static const FLesson Lessons[]={
        {TEXT("Lekki krok    +3% szybkości"),TEXT("Light feet    +3% speed")},
        {TEXT("Kamizelka    +1% pancerza"),TEXT("Flak vest    +1% armor")},
        {TEXT("Długi cień    +1 s mocy"),TEXT("Long shadow    +1 s ability")},
        {TEXT("Celny strzał    +4% obrażeń"),TEXT("Deadeye    +4% damage")},
        {TEXT("Krótka seria    +2% szybkostrzelności"),TEXT("Short burst    +2% fire rate")},
        {TEXT("Zniknięcie    −1 s odnowy"),TEXT("Vanish    −1 s cooldown")},
        {TEXT("Szybki zamek    +4% szybkostrzelności"),TEXT("Rapid bolt    +4% fire rate")},
        {TEXT("Pełny płaszcz    +3% obrażeń"),TEXT("Full jacket    +3% damage")},
        {TEXT("Drugi oddech    +1 s mocy"),TEXT("Second wind    +1 s ability")},
        {TEXT("Kondycja    +5 HP"),TEXT("Conditioning    +5 HP")},
        {TEXT("Twarda stal    +2% pancerza"),TEXT("Hardened steel    +2% armor")},
        {TEXT("Zryw    −1 s odnowy"),TEXT("Surge    −1 s cooldown")},
        {TEXT("Witalność    +6 HP"),TEXT("Vitality    +6 HP")},
        {TEXT("Szybka pomoc    −2 s odnowy"),TEXT("First response    −2 s cooldown")},
        {TEXT("Intensywna opieka    +1 s mocy"),TEXT("Intensive care    +1 s ability")},
        {TEXT("Ewakuacja    +3% szybkości"),TEXT("Evacuation    +3% speed")},
        {TEXT("Osłona    +1% pancerza"),TEXT("Cover    +1% armor")},
        {TEXT("Ogień osłonowy    +3% szybkostrzelności"),TEXT("Covering fire    +3% fire rate")},
        {TEXT("Kompozyt    +2% pancerza"),TEXT("Composite    +2% armor")},
        {TEXT("Egzoszkielet    +4 HP"),TEXT("Exoskeleton    +4 HP")},
        {TEXT("Serwis drona    −2 s odnowy"),TEXT("Drone service    −2 s cooldown")},
        {TEXT("Wzmacniacz    +3% obrażeń"),TEXT("Amplifier    +3% damage")},
        {TEXT("Chłodzenie    +3% szybkostrzelności"),TEXT("Cooling    +3% fire rate")},
        {TEXT("Akumulator    +1 s mocy"),TEXT("Battery    +1 s ability")},
        {TEXT("Płyty czołowe    +2% pancerza"),TEXT("Front plating    +2% armor")},
        {TEXT("Siłowniki    +3% szybkości"),TEXT("Actuators    +3% speed")},
        {TEXT("Taran    +12% tarana"),TEXT("Ram    +12% ram damage")},
        {TEXT("Wytrzymałość    +8 HP"),TEXT("Endurance    +8 HP")},
        {TEXT("Napęd luf    +3% szybkostrzelności"),TEXT("Barrel drive    +3% fire rate")},
        {TEXT("Ciężki kaliber    +4% obrażeń"),TEXT("Heavy caliber    +4% damage")},
        {TEXT("Stalowy krok    +0,15 m/s"),TEXT("Steel stride    +0.15 m/s")},
        {TEXT("Grodź    +2% pancerza"),TEXT("Bulkhead    +2% armor")},
        {TEXT("Oblężenie    +1 s Wyłomu"),TEXT("Siege    +1 s Breach")},
        {TEXT("Kartacz    +4% obrażeń"),TEXT("Buckshot    +4% damage")},
        {TEXT("Podajnik    −5% czasu przeładowania"),TEXT("Shell feeder    −5% reload time")},
        {TEXT("Drugi wyłom    −1 s odnowy"),TEXT("Second breach    −1 s cooldown")},
    };
    static_assert(UE_ARRAY_COUNT(Lessons)==36);
    if (D.Page==P::Profile && !D.bPortraits)
    {
        Box(35,108,344,584,Panel); EdgeBox(35,108,344,584,Edge);
        Box(35,108,109,4,Aqua);
        Text(L(TEXT("PROFIL PILOTA"),TEXT("PILOT PROFILE")),57,142,298,17,Aqua);
        Portrait(Pref.Portrait,57,175,88);
        const bool FaceHot=Hit(A::Portraits,0,57,175,88,88);
        EdgeBox(57,175,88,88,FaceHot?White:Aqua);
        Text(Pref.Nick.IsEmpty()?RoleName:Pref.Nick,163,197,196,20,White);
        Text(FString::Printf(TEXT("%s   %02d"),EN?TEXT("LEVEL"):TEXT("POZIOM"),Stats.Level),163,230,190,14,Gold);
        Text(RoleName,57,290,152,13,Ice);
        Text(Stats.Threshold()==0 ? TEXT("MAX") : FString::Printf(TEXT("%d / %d XP"),Stats.Experience,Stats.Threshold()),197,290,160,13,White,1);
        Box(57,310,300,6,Edge);
        Box(57,310,300*(Stats.Threshold()>0?float(Stats.Experience)/Stats.Threshold():1.f),6,Aqua);
        const FString Metrics[]={L(TEXT("Cele misji"),TEXT("Objectives")),L(TEXT("Pokonani bossowie"),TEXT("Bosses defeated")),
            L(TEXT("Ewakuacje"),TEXT("Extractions")),L(TEXT("Zdobyte skrzynie"),TEXT("Chests")),
            L(TEXT("Zgony"),TEXT("Deaths")),L(TEXT("Kredyty"),TEXT("Credits")),TEXT("Premium")};
        const int32 Counts[]={Stats.Objectives,Stats.Bosses,Stats.Evacuations,Stats.Chests,Stats.Deaths,Career.GetCredits(),Career.GetPremium()};
        for (int32 N=0;N<7;++N)
        {
            const float Pos=348+N*33;
            Text(Metrics[N],57,Pos,189,13,Ice,0,false);
            Text(FString::FromInt(Counts[N]),240,Pos,117,15,N>=5?Gold:White,1);
            Box(57,Pos+16,300,1,Edge);
        }
        Button(A::Portraits,L(TEXT("ZMIEŃ PORTRET"),TEXT("CHANGE PORTRAIT")),56,581,302,43);
        if (Career.CanImportUnity() && !D.bPaused)
            Button(A::Import,L(TEXT("IMPORT Z UNITY"),TEXT("IMPORT FROM UNITY")),56,631,302,43);
        else if (Career.IsReadOnly() || Pilot.bCareerWriteError)
            Text(L(TEXT("Problem z zapisem kariery"),TEXT("Career unavailable")),56,652,302,14,Gold,.5f);
            else if (Career.UsedBackup()) Text(L(TEXT("Odzyskano zapis kariery"),TEXT("Save recovered")),56,652,302,13,Gold,.5f);
        else Button(A::Account,L(TEXT("KONTO I POMOC"),TEXT("ACCOUNT & HELP")),56,631,302,43);
        if (Dossier)
        {
            PaintPortrait(395,108,438,584);
            EdgeBox(395,108,438,584,Gold);
        }
        else Studio(395,108,438);
        Button(A::Dossier,Dossier?L(TEXT("MODEL 3D"),TEXT("3D MODEL")):L(TEXT("PORTRET KLASY"),TEXT("CLASS PORTRAIT")),
               493,638,242,44,false,Dossier);
        Box(850,108,555,584,Panel); EdgeBox(850,108,555,584,Edge);
        Roles(865,125,525);
        Button(A::Details,L(TEXT("SPRZĘT"),TEXT("LOADOUT")),865,188,171,47,false,D.ProfileTab==0);
        Button(A::Details,L(TEXT("PARAMETRY"),TEXT("STATS")),1042,188,171,47,false,D.ProfileTab==1,1);
        Button(A::Details,L(TEXT("TALENTY"),TEXT("TALENTS")),1219,188,171,47,false,D.ProfileTab==2,2);
        if (D.ProfileTab==0)
        {
            const int32 Slots[]={0,22,16,17,19,20,18,21};
            const TCHAR* PL[]={TEXT("Broń główna"),TEXT("Broń II"),TEXT("Głowa"),TEXT("Tułów"),TEXT("Dłonie"),TEXT("Nogi"),TEXT("Stopy"),TEXT("Plecy")};
            const TCHAR* Keys[]={TEXT("Primary"),TEXT("Secondary"),TEXT("Head"),TEXT("Torso"),TEXT("Hands"),TEXT("Legs"),TEXT("Feet"),TEXT("Back")};
            for (int32 N=0;N<8;++N)
            {
                const int32 Index=N==1?Career.SecondaryAt(D.Role):Career.EquippedAt(D.Role,Slots[N]);
                const auto* Item=Index>=0?&Career.GetItems()[Index]:nullptr;
                const float Pos=245+N*45;
                const bool Held=D.bPaused && N==(UsingSide?1:0);
                const bool Hot=Button(A::Slot,TEXT(""),865,Pos,525,41,false,Held,Slots[N]);
                const auto Ink=Item?GradeColor(Item->Grade):Faded;
                Box(865,Pos,4,41,Ink);
                Text(EN?Keys[N]:PL[N],881,Pos+23,121,13,Hot?White:Ice,0,false);
                Text(Item?Item->Label(EN):!N?PilotClass.Weapon:L(TEXT("Wolne"),TEXT("Empty")),1005,Pos+23,212,15,Item?White:Ice);
                if (Item) Text(Item->Rarity(EN),1215,Pos+23,139,12,Ink,1);
                Icon(I::Arrow,1371,Pos+23,14,Hot?White:Aqua);
            }
        }
        else if (D.ProfileTab==2)
        {
            using namespace FrontierTraining;
            const int32 Build=Stats.Talents;
            const bool Locked=D.bPaused || Career.IsReadOnly();
            const FString Title=D.bEquipError?L(TEXT("Zapis odrzucony"),TEXT("Save failed")):
                Locked?L(TEXT("Tylko podgląd"),TEXT("Preview only")):
                L(TEXT("Wolne punkty   "),TEXT("Available points   "))+FString::FromInt(Free(Stats.Level,Build));
            Text(Title,875,258,228,14,Gold);
            Text(L(TEXT("Kolejny talent wymaga rangi II"),TEXT("Next talent requires rank II")),1095,258,286,12,Ice,1,false);
            for (int32 N=0;N<6;++N)
            {
                const auto& Lesson=Lessons[6*D.Role+N];
                const float Pos=280+N*53+(N>=3?9:0);
                const bool Learn=!Locked && CanLearn(Stats.Level,Build,N);
                const int32 Learned=Rank(Build,N);
                const bool Hot=Button(Learn?A::Talent:A::None,TEXT(""),865,Pos,525,46,false,false,N);
                const FString Info=Learn?L(TEXT("+ ULEPSZ"),TEXT("+ TRAIN")):
                    Stats.Level<LevelFor(N)?L(TEXT("POZ. "),TEXT("LV "))+FString::FromInt(LevelFor(N)):
                    N%3 && Rank(Build,N-1)<2?L(TEXT("BLOKADA"),TEXT("LOCKED")):Learned==3?TEXT("MAX"):TEXT("");
                Box(865,Pos,4,46,N<3?Aqua:Gold);
                Text(EN?Lesson.EN:Lesson.PL,878,Pos+23,330,13,Hot?White:Ice,0,false);
                Text(FString::Printf(TEXT("%d / 3"),Learned),1208,Pos+23,64,14,White,.5f);
                Text(Info,1277,Pos+23,101,12,Learn?Aqua:Ice,1);
            }
        }
        else
        {
            Row(L(TEXT("Zdrowie"),TEXT("Health")),FString::Printf(TEXT("%.0f HP"),PilotClass.HP),878,271,498);
            Row(L(TEXT("Pancerz"),TEXT("Armor")),FString::Printf(TEXT("%.1f%%"),PilotClass.Armor),878,319,498);
            Row(L(TEXT("Prędkość"),TEXT("Speed")),FString::Printf(TEXT("%.1f m/s"),PilotClass.Speed),878,367,498);
            Row(L(TEXT("Obrażenia na strzał"),TEXT("Damage per shot")),FString::Printf(TEXT("%.1f"),PilotClass.Hit),878,415,498);
            Row(L(TEXT("Szybkostrzelność"),TEXT("Fire rate")),FString::Printf(TEXT("%.1f / s"),PilotClass.Rate),878,463,498);
            Row(L(TEXT("Zasięg"),TEXT("Range")),FString::Printf(TEXT("%.1f m"),PilotClass.Range),878,511,498);
            const FString AbilityLabel=(D.Role==2 || D.Role==3)
                ? FString::Printf(TEXT("%s  ·  %d m"),*(EN?PilotClass.AbilityEN:PilotClass.Ability),FrontierBalance::SupportMetres)
                : Skill;
            Row(L(TEXT("Zdolność"),TEXT("Ability")),AbilityLabel,878,559,498);
        }
        Button(A::Builds,L(TEXT("BUILDY"),TEXT("BUILDS")),865,614,230,60);
        Button(A::Stash,L(TEXT("EKWIPUNEK"),TEXT("INVENTORY")),1103,614,287,60,true);
        return;
    }
#include "FrontierStorageView.inl"
#include "FrontierBaseView.inl"
#include "FrontierWorkshopView.inl"
#include "FrontierGuideView.inl"
#include "FrontierBuildView.inl"
    if (D.Page==P::Stash)
    {
        const auto& Items=D.bCollection?UFrontierCareer::Library(D.CatalogGrade):Career.GetItems();
        const int32 Count=D.ItemOrder.Num(), PageSize=5;
        const int32 Start=FMath::Max(0,D.ItemOrder.IndexOfByKey(D.Item))/PageSize*PageSize;
        const FLinearColor Red(1,.004f,.012f),RedInk(1,.81f,.81f);
        const FString Filters[]={L(TEXT("Wszystko"),TEXT("All items")),L(TEXT("Broń"),TEXT("Weapons")),L(TEXT("Pancerz"),TEXT("Armor")),
            L(TEXT("Moduły"),TEXT("Modules")),L(TEXT("Założone"),TEXT("Equipped")),L(TEXT("Ulubione"),TEXT("Favorites")),L(TEXT("Użytkowe"),TEXT("Utility"))};
        const FString Sorts[]={L(TEXT("Najnowsze"),TEXT("Newest")),L(TEXT("Rzadkość"),TEXT("Rarity")),TEXT("A – Z"),L(TEXT("Poziom"),TEXT("Level"))};
        Box(35,108,540,584,Panel); EdgeBox(35,108,540,584,Edge);
        Box(587,108,301,584,Panel); EdgeBox(587,108,301,584,Edge);
        Box(900,108,505,584,Panel); EdgeBox(900,108,505,584,Edge);
        Roles(48,120,827);
        Button(!D.bCollection?A::None:A::Collection,L(TEXT("PLECAK"),TEXT("OWNED")),48,183,161,45,false,!D.bCollection);
        Button(D.bCollection?A::None:A::Collection,L(TEXT("KATALOG"),TEXT("CATALOG")),216,183,148,45,false,D.bCollection);
        Button(A::Fit,L(TEXT("Pasuje do klasy"),TEXT("Fits class")),371,183,191,45,false,D.bFit);
        Button(A::Filter,D.SlotFilter>=0?L(TEXT("Wyczyść slot"),TEXT("Clear slot")):Filters[D.Filter],48,235,155,45,false,D.Filter>0||D.SlotFilter>=0);
        Button(A::Sort,D.bCollection && !D.Sort?L(TEXT("Typ"),TEXT("Type")):Sorts[D.Sort],210,235,145,45,false,D.Sort>0);
        const int G=D.bCollection?D.CatalogGrade:D.Rarity;
        Button(A::Rarity,G<0?L(TEXT("Każda rzadkość"),TEXT("Any rarity")):FFrontierItem::GradeName(G,EN),362,235,200,45,false,G>=0);
        for (int32 N=0;N<PageSize && Start+N<Count;++N)
        {
            const int32 Id=D.ItemOrder[Start+N];
            const auto& Entry=Items[Id];
            const bool Wrong=!Entry.FitsClass(D.Role),Current=Id==D.Item;
            const float Pos=289+N*65;
            const bool Hot=Hit(A::PickItem,Id,48,Pos,514,59);
            const auto Mark=GradeColor(Entry.Grade);
            Box(48,Pos,514,59,Wrong?(Hot||Current?FLinearColor(.81f,.006f,.012f):FLinearColor(.49f,.002f,.007f)):
                (Hot||Current?Active:Glass));
            EdgeBox(48,Pos,514,59,Current?White:Wrong?Red:Hot?Aqua:Edge);
            Box(48,Pos,5,59,Wrong?Red:Mark);
            Text(Entry.Label(EN),65,Pos+18,267,15,White);
            Text(Entry.Mount(EN)+FString::Printf(TEXT("    /    %s %d"),EN?TEXT("LV"):TEXT("POZ."),Entry.RequiredLevel)
                +(Entry.SourceMap>0?FString::Printf(TEXT("    /    M%02d    ·    %d ◆"),Entry.SourceMap,Entry.BonusCount()):FString()),65,Pos+41,236,12,Wrong?RedInk:Ice,0,false);
            Text(Entry.Rarity(EN),320,Pos+18,222,13,Wrong?White:Mark,1);
            const FString State=Wrong?L(TEXT("×  INNA KLASA"),TEXT("×  WRONG CLASS")):
                Entry.IsSecondary(D.Role)?L(TEXT("BROŃ II"),TEXT("SECONDARY")):
                Entry.IsEquipped(D.Role)?L(TEXT("ZAŁOŻONO"),TEXT("EQUIPPED")):
                Entry.RequiredLevel>Stats.Level?L(TEXT("ZA NISKI POZIOM"),TEXT("LEVEL LOCK")):
                D.bCollection?TEXT("") : Career.InBuild(Id)?L(TEXT("W BUILDZIE"),TEXT("IN A BUILD")):FString::Printf(TEXT("#%04d     +%d"),Id+1,Entry.Rank);
            Text(State,310,Pos+41,232,11,Wrong?White:Entry.IsEquipped(D.Role)?Aqua:Ice,1);
        }
        if (!Count)
        {
            Text(L(TEXT("Brak pasujących przedmiotów"),TEXT("No matching items")),59,393,490,18,White,.5f);
            Text(L(TEXT("Zmień filtr lub przełącz widok katalogu."),TEXT("Change a filter or switch to the catalog.")),59,438,490,14,Ice,.5f,false);
        }
        if (Start>0) Button(A::PickItem,L(TEXT("WSTECZ"),TEXT("PREVIOUS")),48,622,145,53,false,false,D.ItemOrder[Start-1]);
        Text(FString::Printf(TEXT("%d / %d  ·  %d"),Count?Start/PageSize+1:0,(Count+4)/5,Count),199,649,210,14,Ice,.5f);
        if (Start+PageSize<Count) Button(A::PickItem,L(TEXT("DALEJ"),TEXT("NEXT")),415,622,147,53,false,false,D.ItemOrder[Start+PageSize]);
        Studio(600,186,276);
        Text(RoleName,601,582,274,16,White,.5f);
        Text(FString::Printf(TEXT("%s %d    /    %d KR"),EN?TEXT("LEVEL"):TEXT("POZIOM"),Stats.Level,Career.GetCredits()),600,610,275,13,Ice,.5f);
        Button(A::Builds,L(TEXT("BUILDY"),TEXT("BUILDS")),600,633,108,45);
        const bool AtBase=!D.bPaused && !D.bCollection && Items.IsValidIndex(D.Item);
        Button(AtBase?A::Bench:A::None,L(TEXT("WARSZTAT"),TEXT("WORKSHOP")),715,633,160,45,false,AtBase);
        if (!Items.IsValidIndex(D.Item)) return;
        const auto& Pick=Items[D.Item];
        const bool Wrong=!Pick.FitsClass(D.Role);
        const bool Secondary=Pick.IsSecondary(D.Role);
        const bool Equipped=Pick.IsEquipped(D.Role);
        const bool Primary=Equipped && Pick.Slot()==0;
        const bool CanUse=!D.bPaused && !D.bCollection && Career.CanEquip(D.Role,D.Item);
        FFrontierClass Next=Pilot.BaseClasses[D.Role];
        const bool Compare=Primary?false:Equipped?Career.PreviewLoadout(D.Role,D.Item,Next):Career.Inspect(D.Role,Pick,Next);
        Box(900,108,505,4,Wrong?Red:GradeColor(Pick.Grade));
        if (Wrong) Box(901,112,503,86,FLinearColor(.66f,.002f,.01f));
        Text(Pick.Label(EN),922,144,295,19,White);
        Text(Pick.Rarity(EN),1222,144,161,14,Wrong?White:GradeColor(Pick.Grade),1);
        Text(FString::Printf(TEXT("%s     /     %s %d     /     %d ★    +%d"),*Pick.Mount(EN),EN?TEXT("Level"):TEXT("Poziom"),Pick.RequiredLevel,Pick.Stars,Pick.Rank),
            922,177,460,13,Wrong?RedInk:Ice,0,false);
        FString Who;
        for (const auto& Eligible:Data.Classes) if (Pick.FitsClass(Eligible.Id))
            Who+=(Who.IsEmpty()?FString():FString(TEXT("  ·  ")))+(EN?Eligible.NameEN:Eligible.Name);
        const bool HasModel=Pick.Slot()==0;
        if (HasModel)
            Button(A::InspectWeapon,L(TEXT("PODGLĄD 3D"),TEXT("INSPECT 3D")),1230,205,153,49,false,true);
        Text(Who.IsEmpty()?L(TEXT("Model rezerwowy • brak przypisanej klasy"),TEXT("Reserve model • no class assigned")):Who,922,222,HasModel?296:460,14,Wrong?RedInk:Aqua);
        const int32 ActiveSlot=Career.EquippedAt(D.Role,Pick.Slot());
        const FString Against=ActiveSlot>=0?Career.GetItems()[ActiveSlot].Label(EN):Pick.Slot()==0?PilotClass.Weapon:L(TEXT("Pusty slot"),TEXT("Empty slot"));
        Text((UsingSide?L(TEXT("Zestaw I   /   "),TEXT("Loadout I   /   ")):L(TEXT("Założone   /   "),TEXT("Equipped   /   ")))+Against,922,254,HasModel?296:460,13,Ice,0,false);
        Text(L(TEXT("PARAMETR"),TEXT("STAT")),922,281,185,12,Ice);
        Text(L(TEXT("TERAZ"),TEXT("NOW")),1110,281,98,12,Ice,1);
        Text(Primary?L(TEXT("AKTYWNA"),TEXT("ACTIVE")):Equipped?L(TEXT("PO ZDJĘCIU"),TEXT("REMOVED")):L(TEXT("PO ZAŁOŻENIU"),TEXT("EQUIPPED")),1212,281,171,12,Aqua,1);
        auto Diff=[&](int32 N,const FString& Name,double From,double To,bool Less=false)
        {
            const float Pos=305+N*23;
            const double Delta=(Less?-1.:1.)*(To-From);
            const auto Tint=!Compare||FMath::Abs(Delta)<.005?Ice:Delta>0?Aqua:FLinearColor(1,.24f,.14f);
            Box(922,Pos-11,461,1,Edge);
            Text(Name,922,Pos,195,13,Ice,0,false);
            Text(FString::Printf(TEXT("%.2f"),From),1110,Pos,98,13,White,1);
            Text(Compare?FString::Printf(TEXT("%.2f"),To):FString(TEXT("—")),1215,Pos,168,13,Tint,1);
        };
        Diff(0,L(TEXT("Obrażenia"),TEXT("Damage")),PilotClass.Hit,Next.Hit);
        Diff(1,L(TEXT("Strzały / s"),TEXT("Shots / s")),PilotClass.Rate,Next.Rate);
        Diff(2,L(TEXT("Magazynek"),TEXT("Magazine")),PilotClass.Capacity,Next.Capacity);
        Diff(3,L(TEXT("Przeładowanie (s)"),TEXT("Reload (s)")),PilotClass.Reload,Next.Reload,true);
        Diff(4,L(TEXT("Zasięg (m)"),TEXT("Range (m)")),PilotClass.Range,Next.Range);
        Diff(5,L(TEXT("Zdrowie"),TEXT("Health")),PilotClass.HP,Next.HP);
        Diff(6,L(TEXT("Pancerz (%)"),TEXT("Armor (%)")),PilotClass.Armor,Next.Armor);
        const int32 RollCount=Pick.BonusCount();
        Box(922,456,461,1,Edge);
        if (Pick.SourceMap>0)
            Text(Pick.ScaleLabel(EN),922,472,291,14,White);
        if (RollCount>0)
        {
            Text(FString::Printf(TEXT("%s  /  %d"),EN?TEXT("BONUSES"):TEXT("BONUSY"),RollCount),1220,472,163,13,GradeColor(Pick.Grade),1);
            for (int32 J=0;J<RollCount && J<4;++J)
            {
                const float RollX=922+(J%2)*234, RollY=499+(J/2)*26;
                Box(RollX,RollY-11,227,22,Glass);
                Box(RollX,RollY-9,3,18,GradeColor(Pick.Grade));
                Text(Pick.BonusLabel(J,EN),RollX+9,RollY,212,13,Ice);
            }
        }
        const FString Reason=Wrong?L(TEXT("Niedostępny dla tej klasy"),TEXT("Unavailable for this class")):
            D.bCollection?L(TEXT("Katalog pokazuje modele i ich parametry."),TEXT("Preview of catalog models and stats.")):
            D.bPaused?L(TEXT("Zmień sprzęt po misji."),TEXT("Change gear after the mission.")):
            (D.bEquipError || Career.IsReadOnly())?L(TEXT("Nie można zapisać wyposażenia."),TEXT("Cannot save gear.")):
            Primary?L(TEXT("Wybierz inną broń, aby wymienić główną."),TEXT("Pick a different primary to replace it.")):
            !CanUse?L(TEXT("Wymagany poziom postaci   "),TEXT("Required level   "))+FString::FromInt(Pick.RequiredLevel):
            L(TEXT("Zmiana dotyczy tylko tej klasy."),TEXT("Applies to this class only."));
        Text(Reason,920,558,464,14,Wrong?RedInk:CanUse&&!D.bEquipError?Ice:Gold,.5f,false);
        const bool Markable=!D.bPaused && !D.bCollection && !Career.IsReadOnly();
        if (Markable)
            Button(A::Favorite,Pick.bFavorite?L(TEXT("★ ULUBIONE"),TEXT("★ SAVED")):L(TEXT("☆ ULUBIONE"),TEXT("☆ SAVE")),1214,596,169,75,false,Pick.bFavorite);
        if (CanUse && Pick.Slot()==0)
        {
            Button(A::Equip,L(TEXT("GŁÓWNA"),TEXT("PRIMARY")),922,596,134,75,true);
            Button(A::Secondary,Secondary?L(TEXT("ZDEJMIJ II"),TEXT("REMOVE II")):L(TEXT("BROŃ II"),TEXT("SECONDARY")),1063,596,144,75,false,Secondary,D.Item);
        }
        else if (CanUse)
            Button(A::Equip,Equipped?L(TEXT("ZDEJMIJ"),TEXT("UNEQUIP")):L(TEXT("ZAŁÓŻ"),TEXT("EQUIP")),922,596,Markable?282:461,75,true);
        else if (D.bCollection)
            Button(A::Collection,L(TEXT("MÓJ PLECAK"),TEXT("MY INVENTORY")),922,596,461,75);
        else Button(A::Home,L(TEXT("WRÓĆ"),TEXT("BACK")),922,596,Markable?282:461,75);
        return;
    }
    if (D.Page==P::Classes || D.Page==P::Weapons)
    {
        const bool Kits=D.Page==P::Weapons;
        Box(35,128,337,549,Panel);
        Text(Kits?L(TEXT("BROŃ KLASOWA"),TEXT("CLASS WEAPONS")):L(TEXT("WYBIERZ KLASĘ"),TEXT("SELECT CLASS")),55,164,293,17,Aqua);
        for (int32 N=0;N<Data.Classes.Num();N++)
        {
            const float Pos=194+N*79;
            const auto& Entry=Data.Classes[N];
            const bool Sel=N==D.Role;
            const bool Hot=Button(D.bPaused?A::None:A::Role,TEXT(""),49,Pos,309,71,false,Sel,N);
            const FString Title=EN?Entry.NameEN:Entry.Name;
            Text(FString::Printf(TEXT("0%d"),N+1),65,Pos+35,40,16,Sel||Hot?Aqua:Faded);
            Text(Kits?Entry.Weapon:Title,119,Pos+24,211,18,Sel?Aqua:White);
            Text(Kits?Title:Entry.Weapon,119,Pos+48,210,14,Ice,0,false);
        }
        Box(934,128,471,549,Panel);
        EdgeBox(934,128,471,549,Edge);
        Box(934,128,115,4,Aqua);
        Icon(Kits?I::Weapon:I::Classes,978,179,35,Aqua);
        Text(Kits?PilotClass.Weapon.ToUpper():RoleName,1018,179,360,24,White);
        const float Origin=962, Span=415;
        if (Kits)
        {
            Text(RoleName,Origin,239,Span,15,Aqua);
            Row(L(TEXT("Obrażenia"),TEXT("Damage")),FString::Printf(TEXT("%.1f"),PilotClass.Hit),Origin,293,Span);
            Row(L(TEXT("Szybkostrzelność"),TEXT("Fire rate")),FString::Printf(TEXT("%.1f / s"),PilotClass.Rate),Origin,353,Span);
            Row(L(TEXT("Magazynek"),TEXT("Magazine")),FString::FromInt(PilotClass.Capacity),Origin,413,Span);
            Row(L(TEXT("Przeładowanie"),TEXT("Reload")),FString::Printf(TEXT("%.1f s"),PilotClass.Reload),Origin,473,Span);
            Row(L(TEXT("Zasięg"),TEXT("Range")),FString::Printf(TEXT("%.1f m"),PilotClass.Range),Origin,533,Span);
            Button(A::InspectWeapon,L(TEXT("KATALOG 3D"),TEXT("3D CATALOG")),959,589,180,64,true);
            Button(A::Stash,L(TEXT("EKWIPUNEK KLASY"),TEXT("CLASS INVENTORY")),1149,589,231,64);
        }
        else if(Breacher)
        {
            const float PortraitX=1231, PortraitW=146;
            if(Dossier)
            {
                Box(PortraitX,210,PortraitW,PortraitW*1.5f,Active);
                if(!PaintOperator(PortraitX,207,PortraitW,PortraitW*4.f/3.f))
                    Icon(I::Classes,PortraitX+73,302,52,Aqua);
            }
            else PaintPortrait(PortraitX,210,PortraitW,PortraitW*1.5f);
            const bool ArtHot=Hit(A::Dossier,0,PortraitX,210,PortraitW,PortraitW*1.5f);
            EdgeBox(PortraitX,210,PortraitW,PortraitW*1.5f,ArtHot?Aqua:Gold);
            Box(PortraitX+1,395,PortraitW-2,33,Panel);
            Text(Dossier?L(TEXT("MODEL 3D"),TEXT("3D MODEL")):L(TEXT("POWIĘKSZ"),TEXT("ENLARGE")),
                 PortraitX+3,411,PortraitW-6,12,ArtHot?Aqua:Gold,.5f);
            Text(L(TEXT("PIERWSZA LINIA"),TEXT("FRONT LINE")),Origin,234,254,13,Gold);
            Text(L(TEXT("Ciężki pancerz"),TEXT("Heavy armor")),Origin,266,249,18,White);
            Text(L(TEXT("Tylko strzelby"),TEXT("Shotguns only")),Origin,291,249,15,Aqua);
            Row(L(TEXT("Zdrowie"),TEXT("Health")),FString::Printf(TEXT("%.0f"),PilotClass.HP),Origin,331,247);
            Row(L(TEXT("Pancerz"),TEXT("Armor")),FString::Printf(TEXT("%.0f%%"),PilotClass.Armor),Origin,366,247);
            Row(L(TEXT("Ruch"),TEXT("Speed")),FString::Printf(TEXT("%.1f m/s"),PilotClass.Speed),Origin,401,247);
            Text(Skill.ToUpper(),Origin,459,139,17,Gold);
            Text(FString::Printf(TEXT("%s %.1f s   /   %s %.1f s"),EN?TEXT("Duration"):TEXT("Czas"),PilotClass.Duration,
                 EN?TEXT("Cooldown"):TEXT("Odnowienie"),PilotClass.Cooldown),Origin+140,459,Span-140,13,Ice,1,false);
            Text(L(TEXT("Od razu uzupełniasz magazynek."),TEXT("Instantly fills your magazine.")),Origin,495,Span,15,White);
            Text(L(TEXT("Otrzymujesz o 35% mniej obrażeń."),TEXT("You take 35% less damage.")),Origin,522,Span,15,White);
            Text(L(TEXT("Do 5 m zadajesz o 40% więcej obrażeń."),TEXT("Deal 40% more damage within 5 m.")),Origin,549,Span,15,White);
            Button(A::Apply,L(TEXT("WYBIERZ KLASĘ"),TEXT("SELECT CLASS")),959,589,421,64,true);
        }
        else
        {
            Row(L(TEXT("Zdrowie"),TEXT("Health")),FString::Printf(TEXT("%.0f"),PilotClass.HP),Origin,247,Span);
            Row(L(TEXT("Pancerz"),TEXT("Armor")),FString::Printf(TEXT("%.0f%%"),PilotClass.Armor),Origin,302,Span);
            Row(L(TEXT("Ruch"),TEXT("Speed")),FString::Printf(TEXT("%.1f m/s"),PilotClass.Speed),Origin,357,Span);
            const TCHAR* NamesPL[]={TEXT("Karabin snajperski"),TEXT("Karabin szturmowy"),TEXT("Pistolet maszynowy"),TEXT("Laser"),TEXT("Broń ciężka")};
            const TCHAR* NamesEN[]={TEXT("Sniper rifle"),TEXT("Assault rifle"),TEXT("Submachine gun"),TEXT("Laser"),TEXT("Heavy weapon")};
            Row(L(TEXT("Broń"),TEXT("Weapon")),EN?NamesEN[D.Role]:NamesPL[D.Role],Origin,412,Span);
            const bool Support=D.Role==2 || D.Role==3;
            FString Effect;
            switch (D.Role)
            {
            case 0: Effect=L(TEXT("Podczas kamuflażu zadajesz o 20% więcej obrażeń"),TEXT("Cloak  ·  +20% damage")); break;
            case 1: Effect=L(TEXT("Podczas szturmu obrażenia rosną o 15%"),TEXT("Assault  ·  +15% damage")); break;
            case 2:
                Effect=EN?FString::Printf(TEXT("Heals allies within %d m of the cast point"),FrontierBalance::SupportMetres)
                         :FString::Printf(TEXT("Pole leczy do %d m od miejsca aktywacji"),FrontierBalance::SupportMetres);
                break;
            case 3:
                Effect=EN?FString::Printf(TEXT("Allies within %d m of you take 25%% less damage"),FrontierBalance::SupportMetres)
                         :FString::Printf(TEXT("Sojusznicy w promieniu %d m  ·  −25%% obrażeń"),FrontierBalance::SupportMetres);
                break;
            case 4: Effect=L(TEXT("Podczas szarży strzelasz o 50% szybciej"),TEXT("Charge  ·  +50% fire rate")); break;
            }
            Text(Support?L(TEXT("WSPARCIE"),TEXT("SUPPORT")):L(TEXT("OBRAŻENIA"),TEXT("DAMAGE")),Origin,457,Span,13,Aqua);
            Text(Effect,Origin,515,Span,14,White);
            Text(Skill,Origin,485,Span,16,White);
            Text(FString::Printf(TEXT("%s %.1f s     /     %s %.1f s"),*L(TEXT("Czas"),TEXT("Duration")),PilotClass.Duration,
                *L(TEXT("Odnowienie"),TEXT("Cooldown")),PilotClass.Cooldown),Origin,546,Span,14,Ice,0,false);
            Button(A::Apply,L(TEXT("WYBIERZ KLASĘ"),TEXT("SELECT CLASS")),959,589,421,64,true);
        }
        return;
    }
    if (D.Page==P::Maps)
    {
        Box(35,111,443,579,Panel);
        const int32 Group=(FrontierMissions::Ordinal(D.Destination)-1)/6;
        Text(L(TEXT("KAMPANIA"),TEXT("CAMPAIGN")),58,151,390,21,White);
        for (int32 N=0;N<(FrontierMissions::Count+5)/6;N++)
        {
            const int32 First=FrontierMissions::Id(1+6*N);
            Button(A::Browse,FString::Printf(TEXT("%02d – %02d"),First,FrontierMissions::Id(FMath::Min(6*N+6,FrontierMissions::Count))),
                55+N*103,188,95,48,false,Group==N,First);
        }
        for (int32 N=0;N<6;N++)
        {
            const int32 Id=FrontierMissions::Id(6*Group+N+1);
            if (!D.Playable(Id) || !Data.Maps.IsValidIndex(Id-1)) break;
            const auto& Entry=Data.Maps[Id-1];
            const float Pos=253+N*71;
            const bool Sel=Id==D.Destination;
            const bool Hot=Button(A::Map,TEXT(""),55,Pos,402,62,false,Sel,Id);
            Text(FString::Printf(TEXT("%02d"),Id),72,Pos+31,46,16,Hot||Sel?Aqua:Faded);
            Text(EN?Entry.NameEN:Entry.Name,122,Pos+31,278,17,Sel?Aqua:White);
            Icon(D.Playable(Id)?I::Launch:I::Lock,427,Pos+31,21,D.Playable(Id)?Aqua:Faded);
        }
        Box(502,111,903,579,Panel);
        DestinationArt(502,111,903,200);
        EdgeBox(502,111,903,579,Edge);
        Box(502,111,105,4,Aqua);
        Box(524,258,205,36,Night);
        Text(FString::Printf(TEXT("%s  /  %02d"),*L(TEXT("MAPA"),TEXT("MAP")),D.Destination),540,276,175,14,Aqua);
        Button(A::Briefing,D.bBriefing?L(TEXT("CELE MISJI"),TEXT("OBJECTIVES")):L(TEXT("ODPRAWA"),TEXT("BRIEFING")),1135,239,236,54,false,D.bBriefing);
        Text(Planet,532,354,560,26,White);
        Text(Description,532,394,550,16,Ice,0,false);
        Text(FString::Printf(TEXT("%s  %d"),*L(TEXT("SEKTORY"),TEXT("SECTORS")),Map.Sectors.Num()),1120,352,251,14,Aqua,1);
        Text(FString(TEXT("Boss   /   "))+Boss,1100,394,271,15,White,1);
        Box(532,427,839,1,Edge);
        if (D.bBriefing)
        {
            const auto& Radio=FrontierStory::Chapters[Map.Id-1];
            auto Dispatch=[&](const TCHAR* Who,const FString& Speech,float Row,FLinearColor Tint)
            {
                FString First,Second;
                FrontierStory::Split(Speech,First,Second,65);
                Text(FString(Who).ToUpper(),532,Row,145,13,Tint);
                Text(First,691,Row,680,14,White,0,false);
                if (!Second.IsEmpty()) Text(Second,691,Row+20,680,14,White,0,false);
            };
            Dispatch(Radio.Sender.Name,FrontierStory::Say(Radio.Sender,EN),449,Aqua);
            Dispatch(Radio.Pilot.Name,FrontierStory::Say(Radio.Pilot,EN),497,Ice);
            Dispatch(Radio.Rescue.Name,Map.Request.IsEmpty()?(EN?Map.SideEN:Map.Side):(EN?Map.RequestEN:Map.Request),545,Gold);
        }
        else for (int32 N=0;N<2;N++)
        {
            const float Pos=532+N*435;
            Text(N?L(TEXT("ZADANIE POBOCZNE"),TEXT("SIDE MISSION")):L(TEXT("ZADANIE GŁÓWNE"),TEXT("MAIN MISSION")),Pos,459,396,13,Aqua);
            Text(N?(EN?Map.SideEN:Map.Side):(EN?Map.MissionEN:Map.Mission),Pos,494,395,17,White);
            Text(FString::Printf(TEXT("%d XP   /   %d %s"),N?Map.SideXP:Map.MainXP,N?Map.SideCredits:Map.MainCredits,
                *L(TEXT("kredytów"),TEXT("credits"))),Pos,532,395,14,Ice,0,false);
        }
        if (D.Playable(D.Destination))
            Button(A::Apply,L(TEXT("WYBIERZ MAPĘ"),TEXT("SELECT MAP")),532,593,842,69,true);
        else
        {
            Box(532,593,842,69,Glass);
            Icon(I::Lock,572,627,26,Gold);
            Text(L(TEXT("Podgląd misji • Poziom jeszcze niedostępny"),TEXT("Mission preview • Level not available yet")),606,627,743,17,Ice);
        }
        return;
    }
    if (D.Page==P::Account)
    {
        const FString Sections[]={L(TEXT("Profil"),TEXT("Profile")),L(TEXT("Skrzynka"),TEXT("Inbox")),
            L(TEXT("Wydarzenia i alerty"),TEXT("Events & alerts")),L(TEXT("Aktualizacje"),TEXT("Updates")),
            L(TEXT("Prywatność"),TEXT("Privacy")),L(TEXT("Wsparcie"),TEXT("Support")),L(TEXT("Wyjdź z gry"),TEXT("Exit game"))};
        const I Marks[]={I::Pilot,I::Mail,I::Calendar,I::Launch,I::Shield,I::Control,I::Power};
        const int32 Section=D.AccountSection;
        Box(35,111,366,579,Panel); EdgeBox(35,111,366,579,Edge); Box(35,111,121,4,Aqua);
        Box(417,111,988,579,Panel); EdgeBox(417,111,988,579,Edge);
        Text(L(TEXT("KONTO I POMOC"),TEXT("ACCOUNT & HELP")),62,153,305,19,White);
        for (int32 N=0;N<7;++N)
        {
            const float Pos=192+N*69;
            const bool Hot=Button(A::Account,TEXT(""),52,Pos,332,60,false,N==Section,N);
            Icon(Marks[N],83,Pos+30,22,N==6?Gold:Aqua);
            Text(Sections[N],112,Pos+30,207,15,Hot||N==Section?Aqua:White);
            if (N==1 && Pref.Unread()) Text(FString::FromInt(Pref.Unread()),330,Pos+30,34,16,Gold,.5f);
            else Icon(I::Arrow,347,Pos+30,16,Ice);
        }
        Icon(Marks[Section],469,157,30,Aqua);
        Text(Sections[Section].ToUpper(),506,157,539,20,White);
        Button(A::Options,L(TEXT("USTAWIENIA"),TEXT("SETTINGS")),1138,131,231,53);
        Box(453,201,916,1,Edge);
        auto Caption=[&](const FString& Title,float Pos,FLinearColor Color)
        {
            Text(Title,463,Pos,881,17,Color,0,false);
        };
        if (Section==0)
        {
            Portrait(Pref.Portrait,459,238,123); EdgeBox(459,238,123,123,Aqua);
            Text(Pref.Nick.IsEmpty()?RoleName:Pref.Nick,613,257,413,23,White);
            Text(FString::Printf(TEXT("%s   /   %s %d"),*RoleName,EN?TEXT("Level"):TEXT("Poziom"),Stats.Level),613,302,443,15,Ice);
            Text(!Stats.Threshold()?TEXT("MAX"):FString::Printf(TEXT("%d / %d EXP"),Stats.Experience,Stats.Threshold()),613,339,428,14,Aqua);
            Button(A::Profile,L(TEXT("ZMIEŃ AWATAR"),TEXT("CHANGE AVATAR")),1070,239,299,57);
            Button(A::Links,L(TEXT("POŁĄCZENIA KONT"),TEXT("LINKED ACCOUNTS")),1070,306,299,57,false,D.AccountDetail>=0);
            Box(453,398,916,1,Edge);
            if (D.AccountDetail>=0)
            {
                Caption(L(TEXT("Łączenie kont będzie dostępne w wersji online."),TEXT("Account linking will be available online.")),457,Ice);
                for (int32 N=0;N<2;++N)
                {
                    const float Pos=459+459*N;
                    Box(Pos,506,443,80,Glass); EdgeBox(Pos,506,443,80,Edge);
                    Icon(I::Lock,Pos+39,546,21,Ice);
                    Text(N?TEXT("Facebook"):TEXT("Google"),Pos+74,546,333,17,Ice);
                }
            }
            else
            {
                const bool NeedsCorrection=!Pref.Nick.IsEmpty() && !FrontierCallsign::Valid(Pref.Nick);
                Caption(NeedsCorrection?L(TEXT("Stary nick możesz poprawić jeden raz."),TEXT("You can correct your old nickname once.")):
                    L(TEXT("Nick można ustawić raz na tym urządzeniu."),TEXT("Set your nickname once on this device.")),455,Ice);
                if (Pref.Nick.IsEmpty() || NeedsCorrection) Button(A::Nick,L(TEXT("USTAW NICK"),TEXT("SET NICKNAME")),459,502,444,73,true);
                else Caption(Pref.Nick,538,Aqua);
                const FString LocalId=Career.OwnerId().ToString(EGuidFormats::Digits).Left(8);
                Caption(Career.HasSavedOwner() && !Career.IsTransientCareer() ?
                    L(TEXT("Profil lokalny "),TEXT("Local profile "))+LocalId+
                        L(TEXT("  •  Zapis "),TEXT("  •  Save "))+LexToString(Career.CurrentRevision()) :
                    L(TEXT("Postęp i ustawienia są zapisane lokalnie."),TEXT("Progress and settings are stored locally.")),637,Faded);
            }
        }
        else if (Section==1 || Section==2)
        {
            const bool Mail=Section==1;
            const FString Dates[]={TEXT("11.12.2026"),TEXT("10.12.2026"),TEXT("12.12.2026"),TEXT("11.12.2026"),TEXT("10.12.2026")};
            const FString Titles[]={L(TEXT("Witaj w Project Frontier"),TEXT("Welcome to Project Frontier")),
                L(TEXT("Układ joysticków"),TEXT("Joystick layout")),L(TEXT("Trening w hangarze"),TEXT("Hangar training")),
                L(TEXT("Promocja • Zestaw zwiadowcy"),TEXT("Promotion • Scout pack")),L(TEXT("Aktualizacja • Skrzynka gracza"),TEXT("Update • Player inbox"))};
            const FString Bodies[]={L(TEXT("Dziękujemy za testowanie prototypu. To przykładowa wiadomość w lokalnej skrzynce."),TEXT("Thanks for testing the prototype. This is a sample message in the local inbox.")),
                L(TEXT("Układ joysticków możesz zmienić w ustawieniach sterowania."),TEXT("Change your joystick layout in the control settings.")),
                L(TEXT("Przykładowe wydarzenie. Wypróbuj walkę, unik i zdobywanie doświadczenia."),TEXT("Sample event. Try combat, dodging and earning experience.")),
                L(TEXT("Przykładowa promocja. Zakupy i nagrody są niedostępne w prototypie."),TEXT("Sample promotion. Purchases and rewards are unavailable in the prototype.")),
                L(TEXT("Skrzynka obsługuje podgląd i usuwanie lokalnych wiadomości."),TEXT("Open and delete local messages from your inbox."))};
            if (D.AccountDetail<0)
            {
                int32 RowIndex=0;
                for (int32 N=0;N<(Mail?2:3);++N)
                {
                    if (Mail && (Pref.InboxDeleted&(1<<N))) continue;
                    const int32 Id=Mail?N:N+2;
                    const bool Unread=!((Mail?Pref.InboxRead:Pref.NoticesRead)&(1<<N));
                    const float Pos=230+RowIndex++*102;
                    Button(A::Read,TEXT(""),456,Pos,913,89,false,false,N);
                    Text(Titles[Id],480,Pos+29,625,17,White);
                    Text((Mail?L(TEXT("Zespół Project Frontier   /   "),TEXT("Project Frontier Team   /   ")):FString())+Dates[Id],480,Pos+60,620,13,Ice);
                    if (Unread) Text(L(TEXT("NOWE"),TEXT("NEW")),1148,Pos+46,134,14,Gold,1);
                    Icon(I::Arrow,1327,Pos+45,20,Aqua);
                }
                if (!RowIndex) Caption(L(TEXT("Brak wiadomości"),TEXT("No messages")),374,Ice);
                if (!Mail && Pref.Unread()) Button(A::Account,L(TEXT("Nowe wiadomości   /   "),TEXT("Unread messages   /   "))+FString::FromInt(Pref.Unread()),456,558,913,73,false,false,1);
            }
            else
            {
                const int32 Id=D.AccountDetail+(Mail?0:2);
                Caption(Dates[Id],256,Aqua);
                Text(Titles[Id],463,314,871,23,White);
                Caption(D.bDelete?L(TEXT("Usunąć tę wiadomość?"),TEXT("Delete this message?")):Bodies[Id],412,D.bDelete?Gold:Ice);
                Button(D.bDelete?A::Remove:A::Account,D.bDelete?L(TEXT("ANULUJ"),TEXT("CANCEL")):L(TEXT("WRÓĆ"),TEXT("BACK")),456,561,439,73,false,false,Section);
                if (Mail) Button(D.bDelete?A::ConfirmRemove:A::Remove,D.bDelete?L(TEXT("USUŃ"),TEXT("DELETE")):
                    L(TEXT("USUŃ WIADOMOŚĆ"),TEXT("DELETE MESSAGE")),910,561,459,73,D.bDelete);
            }
        }
        else if (Section==3)
        {
            const FString Releases[]={L(TEXT("Powiadomienia i skalowalne menu"),TEXT("Notifications and responsive menu")),
                L(TEXT("Skrzynka gracza"),TEXT("Player inbox")),L(TEXT("Ustawienia i prywatność"),TEXT("Settings and privacy")),
                L(TEXT("Rozwój postaci i nagrody EXP"),TEXT("Character progression and EXP rewards")),L(TEXT("Pasek zdrowia gracza"),TEXT("Player health bar"))};
            const I Symbols[]={I::Calendar,I::Mail,I::Settings,I::Classes,I::Pilot};
            for (int32 N=0;N<3 && N+D.UpdatePage*3<5;++N)
            {
                const int32 Id=N+D.UpdatePage*3;
                const float Pos=228+N*102;
                Box(456,Pos,913,90,Glass); Icon(Symbols[Id],506,Pos+44,31,Aqua);
                Text(Id==4?TEXT("10.12.2026"):TEXT("11.12.2026"),558,Pos+25,431,13,Ice);
                Text(Releases[Id],558,Pos+58,755,18,White);
            }
            Button(A::AccountPage,D.UpdatePage?L(TEXT("NOWSZE"),TEXT("NEWER")):L(TEXT("STARSZE"),TEXT("OLDER")),1047,566,322,67,false,false,1-D.UpdatePage);
            Caption(D.UpdatePage?TEXT("2   /   2"):TEXT("1   /   2"),600,Ice);
        }
        else if (Section==4)
        {
            Caption(L(TEXT("Polityka prywatności"),TEXT("Privacy policy")),275,White);
            Caption(L(TEXT("Pełna treść zostanie dodana przed publikacją."),TEXT("The full policy will be added before release.")),342,Ice);
            Caption(L(TEXT("Ta wersja przechowuje profil gry i stan skrzynki na urządzeniu."),TEXT("This build stores your profile and inbox status on this device.")),417,Ice);
        }
        else
        {
            const FString Topics[]={L(TEXT("Pomoc techniczna"),TEXT("Technical issue")),L(TEXT("Zgłoś gracza"),TEXT("Report a player")),L(TEXT("Sugestia"),TEXT("Suggestion"))};
            for (int32 N=0;N<3;++N) Button(A::Topic,Topics[N],456+N*308,235,297,63,false,D.Topic==N,N);
            const bool Editing=Button(A::Describe,TEXT(""),456,320,913,135);
            Text(D.Report.IsEmpty()?L(TEXT("Opisz problem…"),TEXT("Describe the issue…")):D.Report.Left(72).Replace(TEXT("\n"),TEXT(" ")),481,365,863,16,Editing?Aqua:White);
            Text(FString::Printf(TEXT("%d / 1000"),D.Report.Len()),481,423,853,13,Ice,1);
            Caption(D.Feedback==1?L(TEXT("Wybierz temat zgłoszenia."),TEXT("Choose a topic.")):
                D.Feedback==2?L(TEXT("Wpisz co najmniej 10 znaków."),TEXT("Enter at least 10 characters.")):
                D.Feedback==3?L(TEXT("Nie wysłano. Serwer wsparcia nie jest skonfigurowany."),TEXT("Not sent. No support server is configured.")):
                L(TEXT("Wersja lokalna. Wysyłka zgłoszeń jest niedostępna."),TEXT("Offline prototype. Sending is unavailable.")),513,D.Feedback?Gold:Ice);
            Button(A::Submit,L(TEXT("SPRAWDŹ ZGŁOSZENIE"),TEXT("CHECK REPORT")),456,565,913,70);
        }
        return;
    }
    if (D.Page==P::Options)
    {
        Box(35,111,445,579,Panel); EdgeBox(35,111,445,579,Edge); Box(35,111,115,4,Aqua);
        Box(497,111,908,211,Panel); EdgeBox(497,111,908,211,Edge);
        Box(497,337,908,353,Panel); EdgeBox(497,337,908,353,Edge);
        Icon(I::Settings,82,146,30,Aqua);
        Text(L(TEXT("USTAWIENIA"),TEXT("SETTINGS")),119,146,325,20,White);
        const FString Labels[]={L(TEXT("Język"),TEXT("Language")),L(TEXT("Kamera"),TEXT("Camera")),
            L(TEXT("Sterowanie i wysokość kamery"),TEXT("Controls & camera height")),
            L(TEXT("Układ i czułość HUD"),TEXT("HUD & sensitivity")),L(TEXT("Konto i pomoc"),TEXT("Account & help"))};
        const FString Values[]={EN?TEXT("English"):TEXT("Polski"),
            Pref.ViewMode==0?L(TEXT("Z góry"),TEXT("Top down")):Pref.ViewMode==1?L(TEXT("Zza ramienia"),TEXT("Shoulder")):L(TEXT("Z oczu postaci"),TEXT("First person"))};
        const A Actions[]={A::Language,A::Camera,A::Controls,A::Sticks,A::Account};
        const I Marks[]={I::Language,I::Camera,I::Control,I::Settings,I::Pilot};
        for(int32 N=0;N<UE_ARRAY_COUNT(Actions);++N)
        {
            const float Pos=172+N*55;
            const bool Hot=Button(Actions[N],TEXT(""),56,Pos,403,51);
            Icon(Marks[N],89,Pos+25,23,Hot?White:Aqua);
            Text(Labels[N],119,Pos+25,N<2?117:282,16,White);
            if (N<2) Text(Values[N],240,Pos+25,163,15,Aqua,1);
            Icon(I::Arrow,430,Pos+25,16,Hot?White:Ice);
        }
        Text(L(TEXT("CELOWANIE I OGIEŃ"),TEXT("AIM AND FIRE")),56,466,403,14,Ice);
        Button(A::AimMode,L(TEXT("Asysta + auto"),TEXT("Assist + auto")),56,484,197,49,false,Pref.bAutoAim,0);
        Button(A::AimMode,L(TEXT("Ręczne Pro"),TEXT("Manual Pro")),262,484,197,49,false,!Pref.bAutoAim,1);
        if (Pref.bAutoAim)
        {
            const FString Rules[]={L(TEXT("Zrównoważony"),TEXT("Balanced")),L(TEXT("Najbliższy"),TEXT("Nearest")),
                L(TEXT("Najmniej HP %"),TEXT("Lowest HP %")),L(TEXT("Najgroźniejszy"),TEXT("Highest threat"))};
            Button(A::AimPriority,TEXT(""),56,542,403,51);
            Text(L(TEXT("Priorytet"),TEXT("Priority")),72,567,120,15,White);
            Text(Rules[Pref.AimPriority],196,567,208,15,Aqua,1);
            Icon(I::Arrow,430,568,16,Aqua);
        }
        else Text(L(TEXT("Cel i moment strzału wybierasz sam."),TEXT("Pick your target and fire manually.")),56,567,403,14,Ice,.5f,false);
        Button(D.bPaused?A::Resume:A::Home,D.bPaused?L(TEXT("WZNÓW"),TEXT("RESUME")):L(TEXT("GOTOWE"),TEXT("DONE")),56,608,403,60,true);
        Icon(I::Display,547,155,30,Aqua);
        Text(L(TEXT("GRAFIKA"),TEXT("GRAPHICS")),578,155,174,19,White);
        const int32 Battery=Pref.BatteryMode;
        const int32 RunCap=FrontierMobile::ActiveFPS(Pref.FrameRate,Battery);
        const int32 IdleCap=FrontierMobile::MenuFPS(Pref.FrameRate,Battery);
        Text(FString::Printf(TEXT("%s %d   /   %s %d FPS"),EN?TEXT("Game"):TEXT("Gra"),RunCap,
            EN?TEXT("Idle menu"):TEXT("Menu po 4 s"),IdleCap),748,155,320,14,Ice,1);
        const int32 Ceiling=FrontierMobile::RenderPercent(Pref.Quality,Battery);
        if(FrontierMobile::Enabled())
        {
            const FString ScaleLabel=Pref.bAdaptiveResolution
                ? FString::Printf(TEXT("3D  /  Auto   %d–%d%%"),FrontierMobile::ScaleFloor(Ceiling),Ceiling)
                : FString::Printf(TEXT("3D  /  %s   %d%%"),EN?TEXT("Fixed"):TEXT("Stała"),Ceiling);
            Button(A::Adaptive,TEXT(""),1092,130,283,48,false,Pref.bAdaptiveResolution);
            Text(ScaleLabel,1108,154,223,15,White);
            Icon(I::Arrow,1352,154,16,Aqua);
        }
        else Text(FString::Printf(TEXT("%s   %d%%"),EN?TEXT("3D scale"):TEXT("Skala 3D"),Ceiling),1108,155,265,15,Aqua,1);
        const FString Presets[]={L(TEXT("Niska"),TEXT("Low")),L(TEXT("Średnia"),TEXT("Medium")),L(TEXT("Wysoka"),TEXT("High")),TEXT("Ultra")};
        for (int32 N=0;N<4;++N) Button(A::Quality,Presets[N],526+N*215,189,204,51,false,Pref.Quality==N,N);
        Button(A::Rate,FString::Printf(TEXT("%s    /    %d FPS"),EN?TEXT("Frame limit"):TEXT("Limit klatek"),Pref.FrameRate),526,251,248,51);
        Button(A::Meter,L(TEXT("Licznik FPS"),TEXT("FPS counter"))+FString(TEXT("   /   "))+
            (Pref.bMeter?L(TEXT("WŁ."),TEXT("ON")):L(TEXT("WYŁ."),TEXT("OFF"))),785,251,232,51,false,Pref.bMeter);
        const FString Modes[]={L(TEXT("Wył."),TEXT("Off")),TEXT("Auto"),L(TEXT("Oszczędny"),TEXT("Saver"))};
        const bool EnergyHot=Button(A::Battery,TEXT(""),1028,251,347,51,false,Battery==2);
        const FLinearColor BatteryTint=Battery==2?Gold:Battery||EnergyHot?Aqua:Ice;
        EdgeBox(1048,269,29,15,BatteryTint);
        Box(1078,273,3,7,BatteryTint);
        for(int32 Cell=0;Cell<3;++Cell) Box(1051+8*Cell,272,6,9,Cell<=Battery?BatteryTint:Edge);
        Text(L(TEXT("Bateria"),TEXT("Battery")),1094,277,104,15,White);
        Text(Modes[Battery],1198,277,131,15,BatteryTint,1);
        Icon(I::Arrow,1352,277,16,BatteryTint);
        Icon(I::Sound,547,374,32,Aqua);
        Text(L(TEXT("DŹWIĘK"),TEXT("AUDIO")),583,374,220,19,White);
        Button(A::CrewReplies,L(TEXT("Odpowiedzi drużyny"),TEXT("Squad replies"))+
            FString(Pref.bCrewReplies?(EN?TEXT("   ON"):TEXT("   WŁ.")):(EN?TEXT("   OFF"):TEXT("   WYŁ."))),835,351,306,46,false,Pref.bCrewReplies);
        Button(A::Mute,Pref.bMuted?L(TEXT("Włącz efekty"),TEXT("Enable effects")):L(TEXT("Wycisz efekty"),TEXT("Mute effects")),1152,351,223,46,false,Pref.bMuted);
        const A Channels[]={A::Effects,A::Music,A::Dialogue};
        const int32 Levels[]={Pref.EffectsLevel,Pref.MusicLevel,Pref.DialogueLevel};
        const FString ChannelText[]={L(TEXT("Efekty w grze"),TEXT("Game effects")),L(TEXT("Muzyka"),TEXT("Music")),L(TEXT("Dialogi"),TEXT("Dialogue"))};
        for (int32 N=0;N<3;++N)
        {
            const A Mode=Channels[N];
            const int32 Value=Levels[N];
            const float Pos=434+58*N;
            const auto Tint=!N && Pref.bMuted?Faded:Aqua;
            Text(ChannelText[N],526,Pos,194,16,White);
            Button(Mode,TEXT("−"),730,Pos-25,60,50,false,false,-1);
            Button(Mode,TEXT("+"),1230,Pos-25,60,50,false,false,-2);
            const bool Hot=Hit(Mode,-3,D.BarStart-15,Pos-27,D.BarWidth+30,54);
            const float Fill=D.BarWidth*Value*.01f;
            Box(D.BarStart,Pos-4,D.BarWidth,8,Edge);
            if (Fill>0) Box(D.BarStart,Pos-4,Fill,8,Tint);
            Box(D.BarStart+Fill-6,Pos-17,12,34,Hot||D.Drag==Mode?Gold:White);
            Text(FString::Printf(TEXT("%d%%"),Value),1295,Pos,80,16,Tint,1);
        }
        const TCHAR* Voices[]={TEXT("Nova"),TEXT("Atlas"),TEXT("Echo"),TEXT("Grom"),TEXT("Luz"),TEXT("Lila"),TEXT("Major")};
        static_assert(UE_ARRAY_COUNT(Voices)==FrontierPilotVoice::Voices);
        const FString Delivery[]={TEXT("Nova"),TEXT("Atlas"),TEXT("Echo"),
            L(TEXT("Grom  /  twardy baryton"),TEXT("Grom  /  tough baritone")),
            L(TEXT("Luz  /  po imprezie"),TEXT("Luz  /  after hours")),
            L(TEXT("Lila  /  delikatny głos"),TEXT("Lila  /  soft-spoken")),
            L(TEXT("Major  /  surowa dowódczyni"),TEXT("Major  /  gruff officer"))};
        for (int32 N=0;N<FrontierPilotVoice::Voices;++N)
            Button(A::PilotVoice,Voices[N],526+N*101,591,94,52,false,Pref.PilotVoice==N,N);
        const bool Audible=Pref.DialogueLevel>0;
        const bool PreviewHot=Button(Audible?A::VoiceSample:A::None,TEXT(""),1233,591,142,52);
        Icon(I::Sound,1257,617,21,Audible?(PreviewHot?White:Aqua):Faded);
        Text(L(TEXT("Odsłuch"),TEXT("Preview")),1273,617,92,15,Audible?White:Faded,.5f);
        const FString Hint=!Audible?L(TEXT("Zwiększ głośność dialogów, aby usłyszeć postać."),TEXT("Raise the dialogue volume to hear the pilot.")):
            !Pilot.PilotSubtitle.IsEmpty()?Pilot.PilotSubtitle:
            L(TEXT("Wybierz głos, aby usłyszeć kwestię swojej klasy."),TEXT("Select a voice to hear a line from your class."));
        Text(L(TEXT("Głos  /  "),TEXT("Voice  /  "))+Delivery[FMath::Clamp(Pref.PilotVoice,0,FrontierPilotVoice::Voices-1)],526,664,334,14,Aqua);
        Text(Hint,864,664,511,14,Ice,1,false);
        return;
    }
    Box(205,113,1030,574,Panel);
    EdgeBox(205,113,1030,574,Edge);
    Box(205,113,128,4,Aqua);
    if (D.Page==P::Profile)
    {
        Text(L(TEXT("PROFIL PILOTA"),TEXT("PILOT PROFILE")),239,157,315,20,White);
        Portrait(Pref.Portrait,239,196,93);
        EdgeBox(239,196,93,93,Aqua);
        Text(RoleName,354,215,230,18,White);
        Text(FString::Printf(TEXT("%s %d"),*L(TEXT("Poziom"),TEXT("Level")),Stats.Level),354,252,159,15,Aqua);
        Text(Stats.Threshold()==0 ? TEXT("MAX") : FString::Printf(TEXT("%d / %d XP"),Stats.Experience,Stats.Threshold()),
             459,252,126,13,Ice,1);
        Box(354,279,231,7,Glass);
        Box(354,279,231*(Stats.Threshold()>0?float(Stats.Experience)/Stats.Threshold():1.f),7,Aqua);
        const FString Metrics[]={L(TEXT("Ukończone cele"),TEXT("Objectives completed")),L(TEXT("Pokonani bossowie"),TEXT("Bosses defeated")),
            L(TEXT("Ewakuacje"),TEXT("Evacuations")),L(TEXT("Zdobyte skrzynie"),TEXT("Chests earned")),
            L(TEXT("Zgony"),TEXT("Deaths")),L(TEXT("Wspólne kredyty"),TEXT("Shared credits"))};
        const int32 Counts[]={Stats.Objectives,Stats.Bosses,Stats.Evacuations,Stats.Chests,Stats.Deaths,Career.GetCredits()};
        for (int32 N=0;N<6;N++)
        {
            const float Pos=326+N*43;
            Text(Metrics[N],239,Pos,280,15,Ice,0,false);
            Text(FString::FromInt(Counts[N]),520,Pos,65,16,N==5?Gold:White,1);
            Box(239,Pos+21,346,1,Edge);
        }
        Button(A::Portraits,L(TEXT("GOTOWE"),TEXT("DONE")),239,591,346,62,true);
        Text(L(TEXT("WYBIERZ PORTRET"),TEXT("CHOOSE A PORTRAIT")),626,157,572,17,Ice);
        for(int32 N=0;N<24;++N)
        {
            const float X0=626+N%6*97,Y0=198+N/6*97;
            const bool Hot=Hit(A::Face,N,X0,Y0,86,86);
            Portrait(N,X0,Y0,86);
            EdgeBox(X0,Y0,86,86,Hot?White:Edge);
            if (Pref.Portrait==N || Hot)
            {
                EdgeBox(X0-2,Y0-2,90,90,Hot?White:Aqua);
                Box(X0,Y0+82,86,4,Hot?White:Aqua);
            }
        }
        const bool Problem=Career.IsReadOnly() || Pilot.bCareerWriteError;
        const FString Status=Problem?L(TEXT("Problem z zapisem kariery"),TEXT("Career save unavailable")):
            Career.UsedBackup()?L(TEXT("Odzyskano zapis kariery"),TEXT("Career save recovered")):
            L(TEXT("Statystyki są zapisywane osobno dla każdej klasy."),TEXT("Each class has its own progress."));
        if (Career.CanImportUnity() && !D.bPaused)
            Button(A::Import,L(TEXT("IMPORT Z UNITY"),TEXT("IMPORT FROM UNITY")),626,591,571,62);
        else Text(Status,626,622,571,15,Problem?Gold:Aqua,.5f,false);
        return;
    }
    Icon(I::Control,262,151,34,Aqua);
    Text(L(TEXT("STEROWANIE"),TEXT("CONTROLS")),304,151,300,21,White);
    Button(A::Swap,TEXT(""),639,121,560,60,false,Pilot.bSwap);
    Icon(I::Swap,673,151,26,Aqua);
    Text(L(TEXT("Zamień joysticki"),TEXT("Swap sticks")),702,151,203,17,White);
    Text(Pilot.bSwap?L(TEXT("Ruch prawym"),TEXT("Move with right")):L(TEXT("Ruch lewym"),TEXT("Move with left")),
        910,151,260,16,Aqua,1);
    Text(L(TEXT("WYSOKOŚĆ KAMERY Z GÓRY"),TEXT("TOP VIEW HEIGHT")),241,220,500,17,White);
    Text(FString::Printf(TEXT("%.1f m"),Pref.TopCameraCm*.01f),1104,220,95,20,Gold,1);
    Button(A::Altitude,TEXT("−"),241,256,55,52,false,false,-1);
    Button(A::Altitude,TEXT("+"),1144,256,55,52,false,false,-2);
    Button(A::Altitude,L(TEXT("Domyślna"),TEXT("Default")),946,195,148,48,false,false,0);
    const bool DragHeight=Hit(A::Altitude,-3,D.HeightStart-14,251,D.HeightWidth+28,62);
    const float Fraction=(Pref.TopCameraCm-UFrontierMenuSave::MinTopCm)/(UFrontierMenuSave::MaxTopCm-UFrontierMenuSave::MinTopCm);
    Box(D.HeightStart,278,D.HeightWidth,8,Edge);
    Box(D.HeightStart,278,D.HeightWidth*Fraction,8,Aqua);
    Box(D.HeightStart+D.HeightWidth*Fraction-7,264,14,36,DragHeight||D.Drag==A::Altitude?Gold:White);
    if (FrontierMobile::Enabled())
    {
        Text(L(TEXT("STEROWANIE DOTYKOWE"),TEXT("TOUCH CONTROLS")),241,341,640,14,Aqua);
        const auto HintRow=[&](I Symbol,int32 Slot,const FString& Title,const FString& Detail)
        {
            const float X0=241+(Slot%2)*494, Y0=389+(Slot/2)*78;
            Icon(Symbol,X0+19,Y0+4,30,Aqua);
            Text(Title,X0+53,Y0-9,399,17,White);
            Text(Detail,X0+53,Y0+15,399,15,Ice,0,false);
            if(Slot<4) Box(X0,Y0+42,456,1,Edge);
        };
        const bool Right=Pilot.bSwap;
        HintRow(I::Control,0,L(TEXT("Ruch"),TEXT("Move")),Right ?
            L(TEXT("Przeciągnij prawy joystick."),TEXT("Drag the right stick.")):
            L(TEXT("Przeciągnij lewy joystick."),TEXT("Drag the left stick.")));
        HintRow(I::Orbit,1,L(TEXT("Celowanie"),TEXT("Aim")),Right ?
            L(TEXT("Przeciągnij lewy joystick."),TEXT("Drag the left stick.")):
            L(TEXT("Przeciągnij prawy joystick."),TEXT("Drag the right stick.")));
        HintRow(I::Weapon,2,Pref.bAutoAim?TEXT("AUTO"):TEXT("PRO"),Pref.bAutoAim ?
            L(TEXT("W beczki i skrzynie strzelaj przyciskiem OGIEŃ."),TEXT("Hold FIRE to shoot barrels and crates.")):
            L(TEXT("Przytrzymaj OGIEŃ, żeby strzelać."),TEXT("Hold FIRE to shoot.")));
        HintRow(I::Camera,3,L(TEXT("Kamera"),TEXT("Camera")),
            L(TEXT("Dotknij WIDOK, żeby zmienić perspektywę."),TEXT("Tap VIEW to switch perspective.")));
        HintRow(I::Shield,4,L(TEXT("Leczenie"),TEXT("Healing")),
            L(TEXT("Dotknij apteczki na dole ekranu."),TEXT("Tap a medkit at the bottom of the screen.")));
        HintRow(I::Settings,5,L(TEXT("Układ przycisków"),TEXT("Button layout")),
            L(TEXT("Wybierz profil i przeciągnij przyciski w edytorze."),TEXT("Choose a profile and drag controls in the editor.")));
    }
    else
    {
        Text(L(TEXT("SKRÓTY KLAWISZOWE"),TEXT("KEYBOARD SHORTCUTS")),241,335,640,13,Aqua);
        const FString Moves[]={L(TEXT("Ruch"),TEXT("Move")),L(TEXT("Obrót"),TEXT("Turn")),L(TEXT("Strzał"),TEXT("Fire")),L(TEXT("Skok"),TEXT("Jump")),
            L(TEXT("Unik"),TEXT("Dodge")),L(TEXT("Umiejętność"),TEXT("Ability")),L(TEXT("Menu i pauza"),TEXT("Menu / pause")),
            L(TEXT("Sloty apteczek"),TEXT("Medkit slots")),L(TEXT("Zmień broń I / II"),TEXT("Switch weapon I / II")),L(TEXT("Przeładuj / ponów"),TEXT("Reload / retry")),
            L(TEXT("Zmień widok"),TEXT("Change view")),L(TEXT("Ustawienia"),TEXT("Settings"))};
        const FString Keys[]={TEXT("W A S D"),TEXT("Q / E"),L(TEXT("LPM / Spacja"),TEXT("LMB / Space")),TEXT("F"),
            TEXT("Shift"),TEXT("C"),TEXT("P / Esc"),TEXT("7 / 8 / 9"),TEXT("X"),TEXT("R"),TEXT("V"),TEXT("O")};
        for (int32 N=0;N<12;++N)
        {
            const float Column=241+(N/6)*494, YKey=366+N%6*34;
            Text(Moves[N],Column,YKey,245,15,Ice,0,false);
            Text(Keys[N],Column+250,YKey,206,16,White,1);
            Box(Column,YKey+17,456,1,Edge);
        }
        Text(Pref.bAutoAim?
            L(TEXT("AUTO strzela do wrogów. Przytrzymaj OGIEŃ, aby strzelić prosto w beczkę lub skrzynię. Apteczki 7 / 8 / 9."),
              TEXT("AUTO fires at enemies. Hold FIRE to shoot straight at barrels and crates. Medkits 7 / 8 / 9.")):
                L(TEXT("W trybie Pro celuj drążkiem lub myszą z wciśniętym PPM. Strzelaj przyciskiem OGIEŃ, spacją lub LPM."),
                  TEXT("In Pro, aim with the stick or hold RMB and move the mouse. Shoot with FIRE, Space or LMB.")),241,583,958,15,Ice,0,false);
    }
    Button(A::Sticks,L(TEXT("UKŁAD I CZUŁOŚĆ HUD"),TEXT("HUD & SENSITIVITY")),241,611,462,58);
    Button(A::Options,L(TEXT("WRÓĆ DO USTAWIEŃ"),TEXT("BACK TO SETTINGS")),717,611,482,58);
}
