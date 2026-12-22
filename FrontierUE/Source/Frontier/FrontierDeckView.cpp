#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierMenuSave.h"
#include "FrontierCareer.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"

namespace
{
    struct FDeckText : FCanvasTextItem
    {
        using FCanvasTextItem::FCanvasTextItem;
        using FCanvasTextItem::GetTextSize;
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
    const auto& PilotClass=Data.Classes[D.Role];
    const auto& Map=Data.Maps[D.Destination-1];
    const FString RoleName=(EN?PilotClass.NameEN:PilotClass.Name).ToUpper();
    const FString Planet=(EN?Map.NameEN:Map.Name).ToUpper();
    const FString Skill=EN?PilotClass.AbilityEN:PilotClass.Ability;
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
        if(Str.IsEmpty()) return;
        auto Font=FCoreStyle::GetDefaultFontStyle(Bold?TEXT("Bold"):TEXT("Regular"),FMath::Max(6,FMath::RoundToInt(pt*S)));
        FDeckText Item(FVector2D::ZeroVector,FText::FromString(Str),Font,Col);
        // Canvas still reads UFont::FontCacheType for a Slate composite font in UE 5.9.
        if (!Item.Font) Item.Font=GEngine->GetMediumFont();
        if (!Item.Font) return;
        const auto Measured=Item.GetTextSize(1.f);
        const double Shrink=FMath::Min(1.,w*S/FMath::Max(1.,Measured.X));
        Item.Scale={Shrink,Shrink};
        Item.Position={FMath::RoundToDouble(X+x*S+Align*(w*S-Measured.X*Shrink)),FMath::RoundToDouble(Y+y*S-Measured.Y*Shrink*.50)};
        Canvas->DrawItem(Item);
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
        if (D.Destination<=10) Image(TEXT("planetAtlas"),x,y,w,h,2,5,D.Destination-1);
        else if (D.Destination>=14) Image(D.Destination==16?TEXT("RedArsenal"):D.Destination==15?TEXT("PolarStation"):TEXT("NeonArcade"),x,y,w,h);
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
    // Full-bleed Unity artwork. Keep the operator's face inside the centre column on wide screens.
    const TCHAR* Art[]={TEXT("menuArt"),TEXT("assault"),TEXT("medic"),TEXT("tech"),TEXT("heavyArt")};
    const float BgWidth=FMath::Max(1440.f,W/S);
    Box(-X/S,-Y/S,W/S,H/S,Night);
    if (D.Role==2 || D.Role==3)
    {
        // Medic and technician use multi-view model sheets. Only show the textured front view.
        Image(TEXT("heavyArt"),-X/S,84,BgWidth,631,2,1,1,.41f);
        Box(-X/S,84,BgWidth,631,FLinearColor(.001f,.008f,.019f,.55f));
        const float Mid=658, Height=bHome?490.f:535.f, Top=bHome?105.f:132.f;
        const float Width=Height*(D.Role==2?.505f:.49f);
        const float Left=Mid-Width*.5f;
        Box(Left-30,Top-7,Width+60,Height+14,Panel);
        Image(Art[D.Role],Left,Top,Width,Height,4,1,D.Role==2?0:1,0);
        for(int32 N=0;N<27;N++)
        {
            FLinearColor C=Night;
            C.A=FMath::Square(1-N/27.f);
            Box(Left+N,Top,1.1f,Height,C);
            Box(Left+Width-1-N,Top,1.1f,Height,C);
        }
        for (const int Sign : {-1,1})
        {
            const float X0=Mid+Sign*(Width/2+17);
            Box(X0,Top+1,2,25,Aqua);
            Box(X0,Top+Height-26,2,25,Aqua);
            Box(X0-(Sign>0?24:0),Top+1,26,2,Aqua);
            Box(X0-(Sign>0?24:0),Top+Height-3,26,2,Aqua);
            for (int32 N=1;N<20;N++)
                Box(X0-(Sign>0 && N%5==0?7:0),Top+N*Height/20,N%5==0?9:3,1,Edge);
        }
    }
    else
    {
        Image(Art[D.Role],-X/S,84,BgWidth,631,1,1,0,D.Role==1?.13f:.07f);
    }
    if (!bHome && D.Page!=P::Classes && D.Page!=P::Weapons) Box(-X/S,-Y/S,W/S,H/S,FLinearColor(.001f,.005f,.012f,.76f));
    // Gradients darken only the navigation and the two edges of the photograph.
    for(int32 N=0;N<40;++N)
    {
        const float Alpha=FMath::Square(1-N/40.f)*.78f;
        const FLinearColor Shade(.001f,.004f,.01f,Alpha);
        Box(-X/S,84+N,W/S,1.1f,Shade);
        Box(-X/S,715-(N+1)*3,W/S,3.1f,Shade);
        Box(-X/S+N*12,84,12.1f,631,Shade);
    }
    Box(-X/S,-Y/S,W/S,84+Y/S,Panel);
    Box(-X/S,83,W/S,1.5f,Edge);
    Box(-X/S,715,W/S,95+Y/S,Panel);
    Box(-X/S,715,W/S,1,Edge);
    const bool CanReturn=!bHome && !bModal;
    if (CanReturn)
    {
        const bool Hot=Button(A::Home,TEXT(""),32,15,62,54);
        Icon(I::Back,63,42,26,Hot?Aqua:White);
    }
    const float Logo=CanReturn?122:42;
    Icon(I::Orbit,Logo+24,41,53,Aqua);
    Text(TEXT("F R O N T I E R"),Logo+65,41,249,24,White);
    if(!bModal)
    {
        Box(460,22,1,40,Edge);
        Text(L(TEXT("POKŁAD"),TEXT("FLIGHT DECK")),488,42,147,13,Ice);
        Icon(I::Launch,667,42,22,Aqua);
        Text(D.bPaused?L(TEXT("MISJA WSTRZYMANA"),TEXT("MISSION PAUSED")):TEXT("FRONTIER"),691,42,230,14,Aqua);
        const bool ProfileHot=Hit(A::Profile,0,1084,10,244,64);
        if(ProfileHot) Box(1084,10,244,64,Active);
        Portrait(Pref.Portrait,1094,15,54);
        EdgeBox(1094,15,54,54,Aqua);
        Text(FString::Printf(TEXT("%s %d"),*L(TEXT("Poziom"),TEXT("Level")),Stats.Level),1164,29,148,16,White);
        Text(RoleName,1164,55,148,12,Aqua);
        Button(A::Quit,TEXT(""),1348,15,57,54);
        Icon(I::Power,1376,42,25,White);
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
    if (D.bSaveError)
        Text(L(TEXT("Błąd zapisu ustawień"),TEXT("Cannot save settings")),876,42,198,12,Gold);

    if (bHome)
    {
        const FString Labels[]={L(TEXT("Profil"),TEXT("Profile")),L(TEXT("Ekwipunek"),TEXT("Inventory")),L(TEXT("Magazyn"),TEXT("Storage")),
            L(TEXT("Baza"),TEXT("Base")),L(TEXT("Skrzynka"),TEXT("Inbox")),L(TEXT("Gildia"),TEXT("Guild")),L(TEXT("Sklep"),TEXT("Shop")),
            L(TEXT("Wydarzenia"),TEXT("Events")),L(TEXT("Bestiariusz"),TEXT("Bestiary"))};
        const I Marks[]={I::Pilot,I::GearBag,I::Crate,I::Base,I::Mail,I::Shield,I::Shop,I::Calendar,I::Beast};
        for(int i=0;i<9;i++)
        {
            const float Y0=125+i*61;
            const bool Enabled=i<3;
            const bool Hot=Button(i==0?A::Profile:i==1?A::Weapons:i==2?A::Stash:A::None,TEXT(""),35,Y0,292,55);
            Icon(Marks[i],67,Y0+27.5f,24,Enabled?Aqua:Faded);
            Text(Labels[i],98,Y0+27.5f,175,16,Enabled?White:Ice,0,Enabled);
            Icon(Enabled?I::Arrow:I::Lock,299,Y0+27.5f,Enabled?18:16,Hot?Aqua:Faded);
        }
        Box(971,185,434,362,Panel);
        DestinationArt(971,185,434,167);
        EdgeBox(971,185,434,362,Edge);
        Box(971,185,83,4,Aqua);
        Text(FString::Printf(TEXT("%s   /   %02d"),*L(TEXT("CEL LOTU"),TEXT("DESTINATION")),D.Destination),995,380,377,13,Aqua);
        Text(Planet,995,423,381,25,White);
        Text(Description,995,461,384,15,Ice,0,false);
        Button(D.bPaused?A::Leave:A::Maps,D.bPaused?L(TEXT("OPUŚĆ MISJĘ"),TEXT("LEAVE MISSION")):L(TEXT("ZMIEŃ MAPĘ"),TEXT("CHANGE MAP")),991,485,394,47);
        const bool Play=Button(D.bPaused?A::Resume:A::Start,TEXT(""),971,562,434,91,true);
        Icon(I::Launch,1056,607,34,Night);
        Text(D.bPaused?L(TEXT("WZNÓW"),TEXT("RESUME")):L(TEXT("GRAJ"),TEXT("PLAY")),1090,607,193,25,Night,.5f);
        Icon(I::Arrow,1355+(Play?5:0),607,24,Night);
        const bool Hot=Button(D.bPaused?A::Weapons:A::Classes,TEXT(""),458,606,417,68);
        Icon(I::Classes,499,640,30,Aqua);
        Text(RoleName,536,640,249,20,White);
        Icon(I::Arrow,839,640,23,Hot?Aqua:Ice);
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
    if (D.Page==P::Stash)
    {
        const auto& Items=Career.GetItems();
        const int32 Count=Items.Num();
        const int32 PageSize=6;
        const int32 Start=(D.Item/PageSize)*PageSize;
        const auto GradeColor=[&](int32 Grade)
        {
            const FLinearColor Tints[]={Ice,Aqua,FLinearColor(.24f,.56f,1),FLinearColor(.77f,.35f,1),Gold,FLinearColor(1.f,.26f,.13f)};
            return Tints[FMath::Clamp(Grade,0,5)];
        };
        Box(35,111,752,579,Panel);
        Box(803,111,602,579,Panel);
        EdgeBox(35,111,752,579,Edge);
        EdgeBox(803,111,602,579,Edge);
        Box(35,111,115,4,Aqua);
        Icon(I::Crate,78,157,34,Aqua);
        Text(L(TEXT("WSPÓLNY MAGAZYN"),TEXT("SHARED STORAGE")),115,157,340,19,White);
        Text(FString::Printf(TEXT("%d KR    /    %d PREM."),Career.GetCredits(),Career.GetPremium()),464,157,296,14,Gold,1);
        for (int32 N=0;N<PageSize && Start+N<Count;++N)
        {
            const int32 Id=Start+N;
            const auto& Entry=Items[Id];
            const float Pos=202+N*66;
            const bool Equipped=Entry.IsEquipped(D.Role);
            const bool Selected=Id==D.Item;
            Button(A::PickItem,TEXT(""),56,Pos,709,59,false,Selected,Id);
            const FLinearColor Mark=GradeColor(Entry.Grade);
            Icon(Entry.ArmorType>=0?I::Shield:I::GearBag,91,Pos+29,26,Mark);
            Text(Entry.Label(EN),123,Pos+29,285,16,Selected?Aqua:White);
            Text(Entry.Type(EN),417,Pos+29,150,13,Ice);
            Text(FString::Printf(TEXT("G%d"),Entry.Grade+1),572,Pos+29,45,14,Mark);
            Text(Equipped?L(TEXT("ZAŁOŻONO"),TEXT("EQUIPPED")):FString::Printf(TEXT("#%04d"),Id+1),
                622,Pos+29,125,12,Equipped?Aqua:Ice,1);
        }
        if (!Count) Text(L(TEXT("Magazyn jest pusty."),TEXT("Storage is empty.")),60,360,697,17,Ice,.5f);
        if (Start>0) Button(A::PickItem,L(TEXT("POPRZEDNIA"),TEXT("PREVIOUS")),56,612,205,54,false,false,Start-1);
        Text(FString::Printf(TEXT("%d   /   %d"),Start/PageSize+1,FMath::Max(1,(Count+PageSize-1)/PageSize)),278,640,264,15,Ice,.5f);
        if (Start+PageSize<Count) Button(A::PickItem,L(TEXT("NASTĘPNA"),TEXT("NEXT")),560,612,205,54,false,false,Start+PageSize);
        Portrait(Pref.Portrait,837,142,63);
        Text(RoleName,926,158,307,19,White);
        Text(FString::Printf(TEXT("%s %d"),EN?TEXT("Level"):TEXT("Poziom"),Stats.Level),926,193,307,14,Aqua);
        Icon(I::GearBag,1340,174,42,Aqua);
        Box(837,228,532,1,Edge);
        if (Items.IsValidIndex(D.Item))
        {
            const auto& Pick=Items[D.Item];
            Text(Pick.Label(EN),837,269,532,21,GradeColor(Pick.Grade));
            Text(Pick.Type(EN),837,309,300,15,Ice);
            Text(FString::Printf(TEXT("G%d    /    %d %s"),Pick.Grade+1,Pick.Stars,EN?TEXT("stars"):TEXT("gw.")),1148,309,217,15,White,1);
            Row(L(TEXT("Wymagany poziom"),TEXT("Required level")),FString::FromInt(Pick.RequiredLevel),837,355,532);
            Row(L(TEXT("Broń główna"),TEXT("Primary weapon")),PilotClass.Weapon,837,407,532);
            Row(L(TEXT("Obrażenia / HP"),TEXT("Damage / HP")),FString::Printf(TEXT("%.1f   /   %.0f"),PilotClass.Hit,PilotClass.HP),837,459,532);
            const bool Equipped=Pick.IsEquipped(D.Role);
            const bool CanUse=!D.bPaused && Career.CanEquip(D.Role,D.Item);
            const FString Reason=D.bPaused?L(TEXT("Zmiana sprzętu jest dostępna poza misją."),TEXT("Change gear outside a mission.")):
                (D.bEquipError || Career.IsReadOnly())?L(TEXT("Nie można zapisać wyposażenia."),TEXT("Cannot save gear.")):
                !CanUse?L(TEXT("Sprawdź wymagania klasy i poziomu."),TEXT("Check the class and level requirements.")):
                L(TEXT("Zmiana dotyczy tej klasy i zapisuje się od razu."),TEXT("Applies to this class and saves immediately."));
            Text(Reason,837,529,532,14,CanUse && !D.bEquipError?Ice:Gold,.5f,false);
            if (CanUse)
                Button(A::Equip,Equipped?L(TEXT("ZDEJMIJ"),TEXT("UNEQUIP")):L(TEXT("ZAŁÓŻ"),TEXT("EQUIP")),837,579,532,75,true);
            else Button(A::Home,L(TEXT("WRÓĆ"),TEXT("BACK")),837,579,532,75);
        }
        return;
    }
    if (D.Page==P::Classes || D.Page==P::Weapons)
    {
        const bool Kits=D.Page==P::Weapons;
        Box(35,128,337,549,Panel);
        Text(Kits?L(TEXT("BROŃ KLASOWA"),TEXT("CLASS WEAPONS")):L(TEXT("WYBIERZ KLASĘ"),TEXT("SELECT CLASS")),55,164,293,17,Aqua);
        for (int32 N=0;N<Data.Classes.Num();N++)
        {
            const float Pos=201+N*92;
            const auto& Entry=Data.Classes[N];
            const bool Sel=N==D.Role;
            const bool Hot=Button(D.bPaused?A::None:A::Role,TEXT(""),49,Pos,309,81,false,Sel,N);
            const FString Title=EN?Entry.NameEN:Entry.Name;
            Text(FString::Printf(TEXT("0%d"),N+1),65,Pos+40,40,16,Sel||Hot?Aqua:Faded);
            Text(Kits?Entry.Weapon:Title,119,Pos+28,211,18,Sel?Aqua:White);
            Text(Kits?Title:Entry.Weapon,119,Pos+55,210,14,Ice,0,false);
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
            Button(D.bPaused?A::Home:A::Classes,D.bPaused?L(TEXT("WRÓĆ"),TEXT("BACK")):L(TEXT("PRZEJDŹ DO KLASY"),TEXT("VIEW CLASS")),959,589,421,64);
        }
        else
        {
            Row(L(TEXT("Zdrowie"),TEXT("Health")),FString::Printf(TEXT("%.0f"),PilotClass.HP),Origin,247,Span);
            Row(L(TEXT("Pancerz"),TEXT("Armor")),FString::Printf(TEXT("%.0f%%"),PilotClass.Armor),Origin,302,Span);
            Row(L(TEXT("Ruch"),TEXT("Speed")),FString::Printf(TEXT("%.1f m/s"),PilotClass.Speed),Origin,357,Span);
            Row(L(TEXT("Uzbrojenie"),TEXT("Weapon")),PilotClass.Weapon,Origin,412,Span);
            Text(L(TEXT("ZDOLNOŚĆ SPECJALNA"),TEXT("SPECIAL ABILITY")),Origin,476,Span,13,Aqua);
            Text(Skill,Origin,509,Span,18,White);
            Text(FString::Printf(TEXT("%s %.1f s     /     %s %.1f s"),*L(TEXT("Czas"),TEXT("Duration")),PilotClass.Duration,
                *L(TEXT("Odnowienie"),TEXT("Cooldown")),PilotClass.Cooldown),Origin,546,Span,14,Ice,0,false);
            Button(A::Apply,L(TEXT("WYBIERZ KLASĘ"),TEXT("SELECT CLASS")),959,589,421,64,true);
        }
        return;
    }
    if (D.Page==P::Maps)
    {
        Box(35,111,443,579,Panel);
        const int32 Group=(D.Destination-1)/6;
        Text(L(TEXT("KAMPANIA"),TEXT("CAMPAIGN")),58,151,390,21,White);
        for (int32 N=0;N<3;N++)
        {
            const int32 First=1+6*N;
            Button(A::Browse,FString::Printf(TEXT("%02d – %02d"),First,FMath::Min(First+5,Data.Maps.Num())),
                55+N*137,188,128,48,false,Group==N,First);
        }
        for (int32 N=0;N<6;N++)
        {
            const int32 Id=6*Group+N+1;
            if (!Data.Maps.IsValidIndex(Id-1)) break;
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
        Text(Planet,532,354,560,26,White);
        Text(Description,532,394,550,16,Ice,0,false);
        Text(FString::Printf(TEXT("%s  %d"),*L(TEXT("SEKTORY"),TEXT("SECTORS")),Map.Sectors.Num()),1120,352,251,14,Aqua,1);
        Text(FString(TEXT("Boss   /   "))+Boss,1100,394,271,15,White,1);
        Box(532,427,839,1,Edge);
        for (int32 N=0;N<2;N++)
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
        Button(A::Home,L(TEXT("GOTOWE"),TEXT("DONE")),239,591,346,62,true);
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
            Career.UsedBackup()?L(TEXT("Odzyskano poprzedni zapis"),TEXT("Previous save recovered")):
            L(TEXT("Statystyki są zapisywane osobno dla każdej klasy."),TEXT("Each class has its own progress."));
        if (Career.CanImportUnity() && !D.bPaused)
            Button(A::Import,L(TEXT("IMPORT Z UNITY"),TEXT("IMPORT FROM UNITY")),626,591,571,62);
        else Text(Status,626,622,571,15,Problem?Gold:Aqua,.5f,false);
        return;
    }
    const bool Options=D.Page==P::Options;
    Icon(Options?I::Settings:I::Control,262,167,34,Aqua);
    Text(Options?L(TEXT("USTAWIENIA"),TEXT("SETTINGS")):L(TEXT("STEROWANIE"),TEXT("CONTROLS")),304,167,589,21,White);
    if (Options)
    {
        const FString Labels[]={L(TEXT("Język menu"),TEXT("Menu language")),L(TEXT("Efekty dźwiękowe"),TEXT("Sound effects")),
            L(TEXT("Limit klatek w grze"),TEXT("Frame rate limit")),L(TEXT("Joystick ruchu"),TEXT("Movement stick")),L(TEXT("Widok kamery"),TEXT("Camera view"))};
        const FString Values[]={EN?TEXT("ENGLISH"):TEXT("POLSKI"),Pref.bMuted?L(TEXT("WYŁĄCZONE"),TEXT("OFF")):L(TEXT("WŁĄCZONE"),TEXT("ON")),
            FString::Printf(TEXT("%d FPS"),Pref.FrameRate),Pilot.bSwap?L(TEXT("PRAWY"),TEXT("RIGHT")):L(TEXT("LEWY"),TEXT("LEFT")),
            Pref.ViewMode==0?L(TEXT("Z GÓRY"),TEXT("TOP DOWN")):Pref.ViewMode==1?L(TEXT("ZZA RAMIENIA"),TEXT("SHOULDER")):L(TEXT("Z OCZU POSTACI"),TEXT("FIRST PERSON"))};
        const A Actions[]={A::Language,A::Mute,A::Rate,A::Swap,A::Camera};
        const I Marks[]={I::Language,I::Sound,I::Display,I::Control,I::Camera};
        for(int32 N=0;N<5;++N)
        {
            const float Pos=205+N*73;
            const bool Hot=Button(Actions[N],TEXT(""),241,Pos,958,63);
            Icon(Marks[N],283,Pos+31,29,Hot?White:Aqua);
            Text(Labels[N],325,Pos+31,470,18,White);
            Text(Values[N],832,Pos+31,289,17,Aqua,1);
            Icon(I::Arrow,1159,Pos+31,19,Hot?White:Ice);
        }
        Button(A::Controls,L(TEXT("STEROWANIE"),TEXT("CONTROLS")),241,588,468,68);
        Button(D.bPaused?A::Resume:A::Home,D.bPaused?L(TEXT("WZNÓW"),TEXT("RESUME")):L(TEXT("GOTOWE"),TEXT("DONE")),731,588,468,68,true);
        return;
    }
    const FString Moves[]={L(TEXT("Ruch"),TEXT("Move")),L(TEXT("Obrót"),TEXT("Turn")),L(TEXT("Strzał"),TEXT("Fire")),L(TEXT("Skok"),TEXT("Jump")),
        L(TEXT("Unik"),TEXT("Dodge")),L(TEXT("Umiejętność"),TEXT("Ability")),L(TEXT("Menu i pauza"),TEXT("Menu / pause")),
        L(TEXT("Zmiana joysticków"),TEXT("Swap sticks")),L(TEXT("Zmiana mapy"),TEXT("Change map")),L(TEXT("Ponów po śmierci"),TEXT("Retry after death")),
        L(TEXT("Zmień widok"),TEXT("Change view")),L(TEXT("Ustawienia"),TEXT("Settings"))};
    const FString Keys[]={TEXT("W A S D"),TEXT("Q / E"),L(TEXT("LPM / Spacja"),TEXT("LMB / Space")),TEXT("F"),
        TEXT("Shift"),TEXT("C"),TEXT("P / Esc"),TEXT("Tab"),TEXT("M"),TEXT("R"),TEXT("V"),TEXT("O")};
    for (int32 N=0;N<12;++N) Row(Moves[N],Keys[N],241+(N/6)*494,224+N%6*53,456);
    Text(L(TEXT("Przeciągnij drążki palcem lub myszą. Przytrzymaj celownik, aby strzelać."),TEXT("Drag either stick with a finger or mouse. Hold the crosshair to fire.")),241,552,958,15,Ice,0,false);
    Button(A::Options,L(TEXT("WRÓĆ DO USTAWIEŃ"),TEXT("BACK TO SETTINGS")),241,588,958,68);
}
