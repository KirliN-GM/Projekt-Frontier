#include "FrontierTouch.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierHudProfilesTest, "Frontier.Data.HudProfiles",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierHudProfilesTest::RunTest(const FString&)
{
    using namespace FrontierTouch;
    for (const FIntPoint Screen : {FIntPoint(960,540),FIntPoint(1280,720),FIntPoint(1440,1080),
        FIntPoint(2170,1080),FIntPoint(2400,1080)})
    {
        const float W=Screen.X,H=Screen.Y;
        auto* Preferences=NewObject<UFrontierMenuSave>();
        // Model the pre-profile fields of a returning player.
        Preferences->StickLX=.21f;
        Preferences->StickLY=.62f;
        Preferences->MoveSensitivity=140;
        Preferences->ButtonOpacity=85;
        Preferences->HudSizes.Init(100,SavedCount);
        Preferences->HudSizes[3]=85; // formerly the swap key
        Preferences->HudSizes[SavedSlot(IndexOf(EControl::Fire))]=145;
        Preferences->HudCenters.Init(FVector2D(-1.,-1.),SavedCount);
        Preferences->HudCenters[IndexOf(EControl::Jump)]={.38,.36};
        Preferences->bSwap=true;
        Preferences->bAutoAim=true;
        FStickEditor Editor;
        const FStickPanel Panel{W,FLayout(W,H,Preferences).Scale};
        const auto Tap=[&](const FBox2D& Rect){return Editor.Input(W,H,Rect.GetCenter(),true,false);};
        const auto SelectProfile=[&](int32 Slot)
        {
            Tap(Panel.Profile(Slot));
            TestEqual(TEXT("Touch selects requested HUD"),Editor.ActiveProfile,Slot);
        };
        const auto Reload=[&]()
        {
            TArray<uint8> Bytes;
            if (!UGameplayStatics::SaveGameToMemory(Preferences,Bytes)) return false;
            Preferences=Cast<UFrontierMenuSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            return Preferences!=nullptr;
        };
        const auto IsOriginal=[&]()
        {
            return Editor.Draft.Center[0].Equals(FVector2D(.21,.62),.0001) &&
                Editor.Draft.Custom[IndexOf(EControl::Jump)].Equals(FVector2D(.38,.36),.0001) &&
                Editor.Draft.ButtonSize[IndexOf(EControl::Fire)]==145 &&
                Editor.Draft.MoveSensitivity==140 && Editor.Draft.ButtonOpacity==85;
        };
        Editor.Begin(Preferences);
        TestTrue(TEXT("Previous preferences open as A"),Editor.ActiveProfile==0 && IsOriginal());
        SelectProfile(1);
        TestTrue(TEXT("B starts at defaults, inherits only global mode"),Editor.Draft.ButtonOpacity==100 &&
            !Editor.Draft.bManualFire && !Editor.Draft.bCustom && Editor.Draft.Center[0].X<0);
        Tap(Panel.Tab(1));
        Tap(Panel.SizeStep(false));
        Tap(Panel.Select(true));
        Tap(Panel.SizeStep(true));
        Tap(Panel.Select(true));
        Tap(Panel.SizeStep(true));
        SelectProfile(2);
        Tap(Panel.Tab(2));
        Tap(Panel.Step(1,true));
        Tap(Panel.Tab(3));
        Tap(Panel.Step(0,false));
        SelectProfile(0);
        TestTrue(TEXT("B and C edits do not affect A"),IsOriginal());
        SelectProfile(1);
        TestTrue(TEXT("Draft changes survive switching and stay off the live HUD"),
            Editor.Draft.ButtonSize[0]==105 && Preferences->ActiveHudProfile==0 && Preferences->HudSizes[0]==100);
        TestTrue(TEXT("Apply button"),Tap(Panel.Command(2))==EStickResult::Apply);
        Editor.Apply(Preferences);
        if (!TestTrue(TEXT("Round-trip active B"),Reload())) return false;
        TestTrue(TEXT("The correct active HUD feeds input and rendering"),Preferences->ActiveHudProfile==1 &&
            FMath::IsNearlyEqual(Preferences->StickLSize,1.45f,1.e-6f) &&
            FMath::IsNearlyEqual(Preferences->StickRSize,1.05f,1.e-6f) &&
            FStickConfig(Preferences).ButtonSize[0]==105 && Preferences->HudCenters.IsEmpty() &&
            Preferences->bSwap && Preferences->bAutoAim);
        Editor.Begin(Preferences);
        SelectProfile(0);
        Tap(Panel.Command(0));
        SelectProfile(2);
        TestTrue(TEXT("C restored independently"),Editor.Draft.AimSensitivity==105 &&
            Editor.Draft.StickOpacity==95 && Editor.Draft.ButtonSize[0]==100);
        Tap(Panel.Command(0));
        TestTrue(TEXT("Cancel discards edits on multiple profiles"),Tap(Panel.Command(1))==EStickResult::Cancel);
        Preferences->bAutoAim=false;
        Editor.Begin(Preferences);
        TestTrue(TEXT("Cancel retains B as the active profile"),Editor.ActiveProfile==1);
        SelectProfile(0);
        TestTrue(TEXT("Pro reveals stored A trigger after cancelled reset"),IsOriginal() && Editor.Draft.bManualFire);
        SelectProfile(2);
        TestTrue(TEXT("C unchanged after cancel"),Editor.Draft.AimSensitivity==105 && Editor.Draft.StickOpacity==95);
        Tap(Panel.Command(0));
        Editor.Apply(Preferences);
        if (!TestTrue(TEXT("Round-trip active C"),Reload())) return false;
        Editor.Begin(Preferences);
        TestTrue(TEXT("Reset applies only to C"),Editor.ActiveProfile==2 && Editor.Draft.AimSensitivity==100 &&
            Editor.Draft.StickOpacity==100 && Editor.Draft.bManualFire);
        SelectProfile(1);
        TestTrue(TEXT("B retained after C reset"),Editor.Draft.ButtonSize[0]==105);
        SelectProfile(0);
        TestTrue(TEXT("A retained after C reset"),IsOriginal());
        Editor.Apply(Preferences);
        if (!TestTrue(TEXT("Round-trip active A"),Reload())) return false;
        Editor.Begin(Preferences);
        TestTrue(TEXT("Original trigger remains available in Pro"),Editor.ActiveProfile==0 && IsOriginal() &&
            FLayout(W,H,Preferences).bManualFire);

        FStickConfig Large;
        for (auto& V:Large.ButtonSize) V=150;
        const FLayout Bounds(W,H,Large);
        const auto FirstKey=Bounds.Bounds(IndexOf(EControl::Camera),Bounds.Camera);
        TestTrue(TEXT("Profiles clear toolbar, tabs and command buttons"),
            Panel.Tab(3).Max.X<Panel.Profile(0).Min.X && Panel.Profile(0).Max.X<Panel.Profile(1).Min.X &&
            Panel.Profile(1).Max.X<Panel.Profile(2).Min.X && Panel.Profile(2).Max.X<Panel.Command(0).Min.X &&
            Panel.Command(2).Max.X<FirstKey.Center.X-FirstKey.Half.X && Panel.Profile(0).Max.Y<Panel.Card(1).Min.Y);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierTwinSticksTest, "Frontier.Data.TwinSticks",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierTwinSticksTest::RunTest(const FString&)
{
    using namespace FrontierTouch;
    const FIntPoint Sizes[] = {{960,540}, {1280,720}, {1600,720}, {1440,1080}, {2400,1080}, {2312,1080}};
    for (const FIntPoint Size : Sizes)
    {
        FLayout Layout(Size.X,Size.Y);
        const FVector2D Left = Layout.Hat[0], Right = Layout.Hat[1];
        const FVector2D Up(0,-Layout.StickRadius[0]), East(Layout.StickRadius[1],0);
        const FVector2D Middle(Size.X*.5, Size.Y*.5);
        FState State;
        FSample Sample{};
        FFrontierMotion::FInput Input;
        bool Fire=false, Ability=false, Menu=false, Camera=false, Settings=false;
        auto Read = [&](bool Swapped=false)
        {
            Input = FFrontierMotion::FInput{};
            Fire = Ability = Menu = Camera = Settings = false;
            State.Read(Layout,Sample,Swapped,Input,Fire,Ability,Menu,Camera,Settings);
            for (auto& Contact : Sample.Contacts) Contact.New = false;
        };
        auto Press = [&](int32 Id, FVector2D Point)
        {
            Sample.Contacts[Id] = FContact{Point,true,true};
        };
        auto Check = [&](bool Ok, const TCHAR* Reason)
        {
            TestTrue(FString::Printf(TEXT("%dx%d %s"),Size.X,Size.Y,Reason),Ok);
        };
        Check(FMath::IsNearlyEqual(Layout.StickRadius[0],216*Layout.Scale) &&
              FMath::IsNearlyEqual(Layout.StickRadius[1],144*Layout.Scale),
              TEXT("physical left 150%, physical right 100%"));
        Check(Layout.Hit(Left+Up*.98)==EControl::Left && Layout.Hit(Left+Up*1.02)==EControl::None &&
              Layout.Hit(Right+East*.98)==EControl::Right && Layout.Hit(Right+East*1.02)==EControl::None,
              TEXT("touch radii match drawn rings"));
        Press(0,Right+East*.6);
        State.Read(Layout,Sample,false,Input,Fire,Ability,Menu,Camera,Settings,false);
        Check(Input.bLookHeld && !Fire,TEXT("manual aiming does not fire"));
        Press(1,Layout.Trigger);
        State.Read(Layout,Sample,false,Input,Fire,Ability,Menu,Camera,Settings,false);
        Check(Input.bLookHeld && Fire && State.Held(EControl::Fire),TEXT("aim and separate trigger"));
        State.Clear();
        Sample=FSample{};
        Press(FSample::Mouse,Layout.Settings);
        Press(3,Layout.Camera);
        Read();
        Check(Settings && Camera && !Menu && !Fire,TEXT("toolbar captures without firing"));
        Read();
        Check(!Settings && !Camera && !Fire,TEXT("hold does not cycle camera"));
        Check(Layout.Menu.X<Layout.Settings.X && Layout.Menu.X>Size.X*.8f &&
            Layout.Hit(Layout.Menu+FVector2D(47,45)*Layout.Scale)==EControl::Menu &&
            Layout.Hit(Layout.Camera-FVector2D(48,47)*Layout.Scale)==EControl::Camera,
            TEXT("separate toolbar buttons stay inside their visible corners"));
        State.Clear();
        Sample=FSample{};
        Press(7,Left+Up*.75);
        Press(1,Right-East*.5);
        Read();
        Check(Input.bMoveHeld && Input.bLookHeld && Fire && Input.StickForward>.74f &&
            FMath::IsNearlyEqual(Input.StickTurn,-.5f),TEXT("independent movement and aim"));
        Press(0,Left-Up*.5);
        Read();
        Check(State.Captured[0]==EControl::None && Input.StickForward>.74f,TEXT("owner keeps stick"));
        Sample.Contacts[7].Point = Right;
        Read();
        Check(State.Captured[7]==EControl::Left && Input.StickRight>.99f &&
            FMath::IsNearlyEqual(State.Stick[0].Size(),1.) && Input.StickTurn<0,
            TEXT("drag beyond boundary and clamp thumb"));
        Sample.Contacts[1].Down=false;
        Read();
        Check(!Fire && !Input.bLookHeld && Input.bMoveHeld && State.Stick[1].IsNearlyZero(),
            TEXT("release aim only"));
        Sample.Contacts[7].Down=false;
        Read();
        Check(!Input.bMoveHeld && State.Stick[0].IsNearlyZero(),TEXT("release movement without reacquiring stale finger"));
        Sample=FSample{};
        Press(FSample::Mouse,Left);
        Read();
        Sample.Contacts[FSample::Mouse].Point=Middle;
        Read();
        Check(Input.bMoveHeld && !Fire && Input.StickRight>0,TEXT("mouse drag never fires from movement stick"));
        Press(FSample::Mouse,Middle);
        Read();
        Check(Fire && !Input.bLookHeld && !Input.bMoveHeld,TEXT("mouse fires outside controls"));
        Sample=FSample{};
        Press(0,Layout.Jump);
        Press(1,Layout.Dodge);
        Press(2,Layout.Power);
        Check(Layout.Hit(Layout.Camera-FVector2D(112*Layout.Scale,0))==EControl::None,TEXT("retired swap region is free"));
        Press(3,Layout.Camera);
        Press(4,Layout.Menu);
        Read();
        Check(Input.bJump && Input.bDodge && Ability && Camera && Menu && !Fire,TEXT("action hit regions"));
        Read();
        Check(!Input.bJump && !Input.bDodge && !Ability && !Camera && !Menu && !Fire,TEXT("actions only on press"));
        Sample=FSample{};
        Press(2,Right-FVector2D(0,Layout.StickRadius[1]*.8));
        Press(9,Left+FVector2D(Layout.StickRadius[0]*.6,0));
        Read(true);
        Check(Input.bMoveHeld && Input.bLookHeld && Input.StickForward>.79f && Input.StickTurn>.59f && Fire,
            TEXT("swapped layout"));
        Sample.Contacts[9].Down=false;
        Read(true);
        Check(!Fire && Input.bMoveHeld && !Input.bLookHeld,TEXT("swapped movement alone"));
        State.Clear();
        Read(true);
        Check(!Input.bMoveHeld && !Input.bLookHeld && !Fire,TEXT("ignore existing finger after reset"));

        FFrontierMotion Motion;
        Sample=FSample{};
        Press(0,Left+Up*.07);
        Press(1,Right+East*.07);
        Read();
        const auto Tiny=Motion.Step(.02f,Input);
        Check(Tiny.X==0 && Tiny.Y==0 && Tiny.TurnDegrees==0,TEXT("dead zones"));
        Sample.Contacts[0].Point=Left+Up*.5;
        Sample.Contacts[1].Point=Right+East*.54;
        Read();
        const auto Active=Motion.Step(.02f,Input);
        Check(FMath::IsNearlyEqual(Active.X,.5f,.0001f) && FMath::IsNearlyEqual(Active.TurnDegrees,1.5f,.0001f),
            TEXT("Unity analog movement and turn response"));
        Sample=FSample{};
        Read();
        const auto Released=Motion.Step(.02f,Input);
        Check(!Fire && Released.X==0 && Released.Y==0 && Released.TurnDegrees==0,TEXT("no drift after releasing both"));
        const FVector2D OtherGun(258*Layout.Scale,263*Layout.Scale);
        Check(Layout.Hit(OtherGun)==EControl::None,TEXT("no swap button with a single gun"));
        Layout.WeaponKey=true;
        Press(FSample::Mouse,OtherGun);
        Read();
        Check(State.WeaponPressed && !Fire,TEXT("switching must not fire"));
        Read();
        Check(!State.WeaponPressed && !Fire,TEXT("holding does not repeat switching"));

        UFrontierMenuSave* Preferences=NewObject<UFrontierMenuSave>();
        Preferences->bAutoAim=true;
        Layout=FLayout(Size.X,Size.Y,Preferences);
        Check(Layout.Hit(Layout.Trigger)==EControl::Fire,TEXT("auto keeps manual trigger"));
        State.Clear();
        Sample=FSample{};
        Press(0,Layout.Trigger);
        Press(FSample::Mouse,Layout.Trigger);
        Press(2,Right+East*.7);
        Read();
        Check(Input.bLookHeld && Fire && State.Held(EControl::Fire),TEXT("explicit trigger with auto aim"));
        Sample.Contacts[0]={};
        Sample.Contacts[FSample::Mouse]={};
        Read();
        Check(Input.bLookHeld && !Fire && !State.Held(EControl::Fire),TEXT("no ghost fire with touch or mouse"));
        for(int32 I=0;I<3;++I)
        {
            Press(0,Layout.Pocket(I));
            Read();
            Check(State.AidPressed==I && !Fire && Input.bLookHeld,TEXT("quick slot while aiming"));
            Read();
            Check(State.AidPressed==INDEX_NONE && !Fire,TEXT("held slot never consumes twice"));
        }
        State.Clear();
        Sample=FSample{};
        Preferences->bAutoAim=false;
        FStickEditor Editor;
        const FStickPanel Panel{float(Size.X),Layout.Scale};
        auto Drag=[&](FVector2D Start,FVector2D End)
        {
            Editor.Input(Size.X,Size.Y,Start,true,true);
            Editor.Input(Size.X,Size.Y,End,false,true);
            Editor.Input(Size.X,Size.Y,End,false,false);
        };
        auto Tap=[&](const FBox2D& Rect)
        {
            return Editor.Input(Size.X,Size.Y,Rect.GetCenter(),true,false);
        };
        Editor.Begin(Preferences);
        Tap(Panel.Tab(1));
        Tap(Panel.SizeStep(false));
        Tap(Panel.Select(true));
        Tap(Panel.SizeStep(true));
        // Fast FP can evaluate 21 / 20.f as 21 * .05f, one ULP above 1.05f.
        constexpr float StepTolerance=1.e-6f;
        Check(FMath::IsNearlyEqual(Editor.Draft.Size[0],1.45f,StepTolerance) &&
            FMath::IsNearlyEqual(Editor.Draft.Size[1],1.05f,StepTolerance),TEXT("independent 5% steps"));
        Tap(Panel.Select(false));
        Drag(Panel.SizeSlider().GetCenter(),{0,0});
        Tap(Panel.Select(true));
        Drag(Panel.SizeSlider().GetCenter(),{float(Size.X),0});
        Check(Editor.Draft.Size[0]==.75f && Editor.Draft.Size[1]==2.f,TEXT("slider clamps at both limits"));
        Check(Tap(Panel.Command(1))==EStickResult::Cancel && Preferences->StickLSize==1.5f &&
            Preferences->StickRSize==1.f,TEXT("cancel preserves saved sizes"));
        Editor.Begin(Preferences);
        const FVector2D Delta(70*Layout.Scale,-45*Layout.Scale);
        const FVector2D Grip=East*.25;
        Drag(Left+Grip,Left+Grip+Delta);
        FLayout Preview(Size.X,Size.Y,Editor.Draft);
        Check(Preview.Hat[0].Equals(Left+Delta,.01) && Preview.Hat[1].Equals(Right,.01),
            TEXT("off-centre grab keeps offset and moves only left"));
        Drag(Right,Right+FVector2D(-90,-130)*Layout.Scale);
        Tap(Panel.Tab(1));
        Editor.Input(Size.X,Size.Y,Right+FVector2D(-90,-130)*Layout.Scale,true,false);
        Tap(Panel.SizeStep(false));
        Preview=FLayout(Size.X,Size.Y,Editor.Draft);
        Check(Preview.Hat[0].Equals(Left+Delta,.01) && Preview.Hat[1].Equals(Right+FVector2D(-90,-130)*Layout.Scale,.01),
            TEXT("independent right position"));
        Check(Tap(Panel.Command(2))==EStickResult::Apply && Preferences->StickLX==-1.f,
            TEXT("draft only committed by apply handler"));
        Editor.Apply(Preferences);
        Layout=FLayout(Size.X,Size.Y,Preferences);
        Check(Preview.Hat[0].Equals(Layout.Hat[0],.01) && Preview.Hat[1].Equals(Layout.Hat[1],.01) &&
            FMath::IsNearlyEqual(Preferences->StickRSize,.95f,StepTolerance) && Layout.Hit(Layout.Trigger)==EControl::Fire,
            TEXT("preview equals saved layout in manual mode"));
        const FLayout Twice(Size.X*2,Size.Y*2,Preferences);
        Check((Layout.Hat[0]*2).Equals(Twice.Hat[0],.01) && (Layout.Hat[1]*2).Equals(Twice.Hat[1],.01),
            TEXT("normalized positions follow screen resolution"));
        // All eight action keys use normalized centres, not just the visible
        // four combat tiles. The weapon key remains editable with one gun.
        Editor.Begin(Preferences);
        Tap(Panel.Command(0));
        Editor.Apply(Preferences);
        for (int32 I=0;I<ButtonCount;++I)
        {
            Editor.Begin(Preferences);
            FLayout Initial(Size.X,Size.Y,Editor.Draft);
            const FVector2D To=FVector2D(640,348)*Initial.Scale;
            const FVector2D Grab(4*Initial.Scale,-5*Initial.Scale);
            Drag(Initial.Position(I)+Grab,To+Grab);
            FLayout Moved(Size.X,Size.Y,Editor.Draft);
            Moved.WeaponKey=true;
            Check(Moved.Position(I).Equals(To,.01) && Moved.Hit(To)==Buttons[I],TEXT("drag button and dispatch at new location"));
            Check(Moved.Hit(Initial.Position(I))!=Buttons[I],TEXT("previous location no longer handles taps"));
            Drag(To,Left);
            Drag(To,Initial.Position((I+1)%ButtonCount));
            Drag(To,Panel.Tab(0).GetCenter());
            Check(FLayout(Size.X,Size.Y,Editor.Draft).Position(I).Equals(To,.01),TEXT("reject occupied button, stick or tab"));
            Editor.Apply(Preferences);
            FLayout Restored(Size.X*2,Size.Y*2,Preferences);
            Restored.WeaponKey=true;
            Check(Restored.Position(I).Equals(To*2,.01) && Restored.Hit(To*2)==Buttons[I],TEXT("button scales on restore"));
            Preferences->HudCenters.Reset();
        }
        Editor.Begin(Preferences);
        Tap(Panel.Tab(2));
        Drag(Panel.Slider(0).GetCenter(),{0,0});
        Drag(Panel.Slider(1).GetCenter(),{float(Size.X),0});
        Tap(Panel.Tab(3));
        Tap(Panel.Step(0,false));
        Drag(Panel.Slider(1).GetCenter(),{0,0});
        Check(Preferences->MoveSensitivity==100 && Preferences->ButtonOpacity==100,TEXT("draft separate from saved game"));
        Editor.Apply(Preferences);
        Check(Preferences->MoveSensitivity==50 && Preferences->AimSensitivity==200 &&
            Preferences->StickOpacity==95 && Preferences->ButtonOpacity==25,TEXT("independent gain and opacity"));
        Layout=FLayout(Size.X,Size.Y,Preferences);
        State.Clear();
        Sample=FSample{};
        Press(0,Left+Up*.5);
        Press(1,Right+East*.5);
        Read();
        Check(Input.StickForward<.44f && Input.StickTurn>.58f &&
            FMath::IsNearlyEqual(State.Stick[0].Size(),.5,1.e-5),TEXT("movement and look response without distorting thumb"));
        Sample.Contacts[0].Point=Left+FVector2D(0,-Layout.StickRadius[0]*.5);
        Sample.Contacts[1].Point=Right+East*.5;
        Read(true);
        Check(Input.StickRight<.44f && State.LookY<-.58f,TEXT("gain follows swapped roles and vertical aim"));
        Check(Response({0,.07},200).Y==.07 && Response({1,0},50).X==1.,TEXT("gain preserves dead zone and full speed"));
        Preferences->StickRSize=.95f;
        Preferences->bAutoAim=true;
        Editor.Begin(Preferences);
        Tap(Panel.Command(0));
        Preview=FLayout(Size.X,Size.Y,Editor.Draft);
        Check(Preview.Hat[0].Equals(Left,.01) && Preview.Hat[1].Equals(Right,.01) &&
            !Preview.bManualFire && FMath::IsNearlyEqual(Preferences->StickRSize,.95f,StepTolerance),
            TEXT("reset previews defaults only"));
        Editor.Apply(Preferences);
        Check(Preferences->StickLX==-1.f && Preferences->StickRX==-1.f && Preferences->StickLY==-1.f &&
            Preferences->StickRY==-1.f && Preferences->StickLSize==1.5f && Preferences->StickRSize==1.f &&
            Preferences->bAutoAim && Preferences->MoveSensitivity==100 && Preferences->AimSensitivity==100 &&
            Preferences->StickOpacity==100 && Preferences->ButtonOpacity==100 &&
            Preferences->HudCenters.IsEmpty() && Preferences->HudSizes.IsEmpty(),
            TEXT("reset preserves auto mode and restores all HUD preferences"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierButtonSizeTest, "Frontier.Data.ButtonSizes",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierButtonSizeTest::RunTest(const FString&)
{
    using namespace FrontierTouch;
    for (const FIntPoint Screen : {FIntPoint(1280,720),FIntPoint(1920,1080),FIntPoint(2400,1080),
        FIntPoint(1440,1080),FIntPoint(2312,1080)})
    {
        const float W=Screen.X,H=Screen.Y;
        auto* Preferences=NewObject<UFrontierMenuSave>();
        Preferences->bAutoAim=false;
        FStickEditor Editor;
        const FStickPanel Panel{W,FLayout(W,H,Preferences).Scale};
        const auto Tap=[&](const FBox2D& Rect){return Editor.Input(W,H,Rect.GetCenter(),true,false);};
        Editor.Begin(Preferences);
        Tap(Panel.Tab(1));
        Tap(Panel.Select(false));
        TestTrue(TEXT("previous wraps to weapon key"),Editor.Selected==ButtonCount+1);
        for (int32 I=0;I<ButtonCount;++I)
        {
            const FLayout Layout(W,H,Editor.Draft);
            Editor.Input(W,H,Layout.Position(I),true,false);
            TestTrue(TEXT("touch selects each key including weapon and Pro fire"),
                Editor.Selected==I+2 && Editor.Maximum()==150 && Editor.Value(Editor.Selected)==100);
            Tap(Panel.SizeStep(true));
            TestTrue(TEXT("button size advances five percent"),Editor.Draft.ButtonSize[I]==105);
            const bool Big=I%2==0;
            Editor.Input(W,H,Panel.SizeSlider().GetCenter(),true,true);
            Editor.Input(W,H,{Big?W:0.f,H},false,true);
            Editor.Input(W,H,{Big?W:0.f,H},false,false);
            TestTrue(TEXT("clamped button size and independent stick values"),
                Editor.Draft.ButtonSize[I]==(Big?150:75) && Editor.Draft.Size[0]==1.5f && Editor.Draft.Size[1]==1.f);
        }
        TestTrue(TEXT("save has no unconfirmed sizes"),Preferences->HudSizes.IsEmpty());
        Editor.Apply(Preferences);
        TestTrue(TEXT("legacy save order, empty swap slot"),Preferences->HudSizes.Num()==SavedCount && Preferences->HudSizes[3]==100);
        const FLayout Preview(W,H,Editor.Draft);
        FLayout Reload(W*2,H*2,Preferences);
        Reload.WeaponKey=true;
        for (int32 I=0;I<ButtonCount;++I)
        {
            const auto Key=Buttons[I];
            const FVector2D C=Reload.Position(I);
            const double Width=Key==EControl::Weapon?234.:Key==EControl::Fire?85.:Key==EControl::Power?92.:I<3?83.:50.;
            const double Reach=Width*Reload.Scale*(I%2==0?1.5:.75);
            TestTrue(TEXT("scaled hit edges match saved controls after resolution change"),
                C.Equals(Preview.Position(I)*2,.1) && Reload.Hit(C+FVector2D(Reach*.98,0))==Key &&
                Reload.Hit(C+FVector2D(Reach*1.02,0))!=Key);
        }
        Preferences->bAutoAim=true;
        Editor.Begin(Preferences);
        Tap(Panel.Tab(1));
        Editor.Input(W,H,FLayout(W,H,Editor.Draft).Settings,true,false);
        Tap(Panel.Select(true));
        TestTrue(TEXT("automatic mode edits trigger"),Editor.Selected==2+IndexOf(EControl::Fire));
        Tap(Panel.Select(false));
        TestTrue(TEXT("reverse returns to settings"),Editor.Selected==2+IndexOf(EControl::Settings));
        Tap(Panel.Command(0));
        TestTrue(TEXT("cancel after reset preserves saved sizes"),
            Tap(Panel.Command(1))==EStickResult::Cancel && FStickConfig(Preferences).ButtonSize[0]==150);
        Editor.Begin(Preferences);
        Tap(Panel.Command(0));
        Editor.Apply(Preferences);
        TestTrue(TEXT("applied reset restores empty legacy defaults"),Preferences->HudSizes.IsEmpty());

        // Sweep every step, then stress the compact arrangement with all nine
        // controls at maximum. Test actual hit edges, not just button centres.
        for (int32 Percent=75;Percent<=150;Percent+=5)
        for (int32 X=0;X<=4;++X)
        for (int32 Y=0;Y<=4;++Y)
        for (const bool Manual:{false,true})
        {
            FStickConfig Config;
            for (auto& V:Config.ButtonSize) V=Percent;
            Config.Size[0]=Config.Size[1]=2.f;
            Config.Center[0]={X*.125,Y*.25};
            Config.Center[1]={1.-X*.125,Y*.25};
            Config.bManualFire=Manual;
            FLayout Layout(W,H,Config);
            Layout.WeaponKey=true;
            for (int32 I=0;I<ButtonCount;++I)
            {
                const auto B=Layout.Bounds(I,Layout.Position(I));
                const double DX=B.Half.X+B.Radius,DY=B.Half.Y+B.Radius;
                bool Safe=B.Center.X>DX && B.Center.X+DX<W && B.Center.Y>DY && B.Center.Y+DY<H &&
                    Layout.Hit(B.Center)==Buttons[I] && Layout.Hit(B.Center-FVector2D(DX*.99,0))==Buttons[I] &&
                    Layout.Hit(B.Center+FVector2D(0,DY*.99))==Buttons[I] &&
                    Layout.Hit(B.Center+FVector2D(DX*1.01,0))!=Buttons[I] &&
                    Layout.Hit(B.Center-FVector2D(0,DY*1.01))!=Buttons[I];
                for (int32 J=0;J<2;++J)
                    Safe&=!B.Overlaps({Layout.Hat[J],FVector2D::ZeroVector,Layout.StickReach[J]},.1);
                for (int32 J=0;J<I;++J)
                    Safe&=!B.Overlaps(Layout.Bounds(J,Layout.Position(J)),.1);
                Safe&=!B.Overlaps({Layout.AidCenter,FVector2D(186,48)*Layout.Scale,0},.1);
                if (!Safe)
                {
                    AddError(FString::Printf(TEXT("Button %d overlap at %dx%d, %d%%, sample (%d,%d), manual %d"),
                        I,Screen.X,Screen.Y,Percent,X,Y,int32(Manual)));
                    return false;
                }
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierStickBoundsTest, "Frontier.Data.StickBounds",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierStickBoundsTest::RunTest(const FString&)
{
    using namespace FrontierTouch;
    for (const FIntPoint Screen : {FIntPoint(1280,720),FIntPoint(1920,1080),FIntPoint(2400,1080),
        FIntPoint(1440,1080),FIntPoint(2312,1080)})
    {
        const float W=Screen.X,H=Screen.Y;
        FStickConfig Config;
        Config.Size[0]=Config.Size[1]=2.f;
        Config.Center[0]=Config.Center[1]={0,0};
        const FLayout Min(W,H,Config);
        Config.Center[0]=Config.Center[1]={1,1};
        const FLayout Max(W,H,Config);
        TestTrue(TEXT("both 200% pads can still move in both axes"),
            Max.Hat[0].Y-Min.Hat[0].Y>60*Min.Scale && Max.Hat[1].Y-Min.Hat[1].Y>220*Min.Scale &&
            Max.Hat[0].X-Min.Hat[0].X>190*Min.Scale && Max.Hat[1].X-Min.Hat[1].X>190*Min.Scale);
        for (int32 Percent=75;Percent<=200;Percent+=5)
        for (int32 X=0;X<=16;++X)
        for (int32 Y=0;Y<=16;++Y)
        for (const bool Manual : {true,false})
        {
            Config.Size[0]=Config.Size[1]=Percent*.01f;
            Config.Center[0]={X/32.,Y/16.};
            Config.Center[1]={1.-X/32.,Y/16.};
            Config.bManualFire=Manual;
            FLayout Layout(W,H,Config);
            Layout.WeaponKey=true;
            const float S=Layout.Scale;
            const FStickPanel Panel{W,S};
            const auto Right=Layout.Hat[1];
            const auto Left=Layout.Hat[0];
            const auto L=Layout.StickReach[0], R=Layout.StickReach[1];
            bool Safe=Left.X>=L && Right.X+R<=W && Left.Y+L<=H && Right.Y+R<=H &&
                Left.Y-L>Panel.Card(0).Max.Y && Right.X-R>Panel.Card(1).Max.X &&
                Right.Y-R>Panel.Command(2).Max.Y && Left.X+L<Right.X-R &&
                Layout.Hit(Left)==EControl::Left && Layout.Hit(Right)==EControl::Right &&
                Layout.Hit(FVector2D(258,263)*S)==EControl::Weapon;
            const FVector2D Actions[]={Layout.Jump,Layout.Dodge,Layout.Power,Layout.Trigger};
            const EControl Keys[]={EControl::Jump,EControl::Dodge,EControl::Power,EControl::Fire};
            for (int32 I=0;I<4;++I)
            {
                const FVector2D B=Actions[I];
                const float Margin=92*S;
                Safe&=Layout.Hit(B)==Keys[I] && B.X+Margin<=W && B.Y+Margin<=H &&
                    B.Y-Margin>Layout.Settings.Y+50*S && B.X-Margin>Panel.Card(1).Max.X &&
                    (B-Right).Size()>R+Margin && (B-Left).Size()>L+Margin;
                for (int32 J=0;J<I;++J) Safe&=(B-Actions[J]).Size()>2*Margin;
            }
            if (!Safe)
            {
                AddError(FString::Printf(TEXT("Stick overlap at %dx%d, %d%%, sample (%d,%d), manual %d"),
                    Screen.X,Screen.Y,Percent,X,Y,int32(Manual)));
                return false;
            }
        }
    }
    return true;
}
#endif
