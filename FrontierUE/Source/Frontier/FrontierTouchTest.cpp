#include "FrontierTouch.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierTwinSticksTest, "Frontier.Data.TwinSticks",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierTwinSticksTest::RunTest(const FString&)
{
    using namespace FrontierTouch;
    const FIntPoint Sizes[] = {{960,540}, {1280,720}, {1600,720}, {1440,1080}, {2400,1080}};
    for (const FIntPoint Size : Sizes)
    {
        FLayout Layout(Size.X,Size.Y);
        const FVector2D Left = Layout.Hat[0], Right = Layout.Hat[1];
        const FVector2D Up(0,-Layout.Radius), East(Layout.Radius,0);
        const FVector2D Middle(Size.X*.5, Size.Y*.5);
        FState State;
        FSample Sample{};
        FFrontierMotion::FInput Input;
        bool Fire=false, Ability=false, Swap=false, Menu=false, Camera=false, Settings=false;
        auto Read = [&](bool Swapped=false)
        {
            Input = FFrontierMotion::FInput{};
            Fire = Ability = Swap = Menu = Camera = Settings = false;
            State.Read(Layout,Sample,Swapped,Input,Fire,Ability,Swap,Menu,Camera,Settings);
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
        Press(0,Right+East*.6);
        State.Read(Layout,Sample,false,Input,Fire,Ability,Swap,Menu,Camera,Settings,false);
        Check(Input.bLookHeld && !Fire,TEXT("manual aiming does not fire"));
        Press(1,Layout.Trigger);
        State.Read(Layout,Sample,false,Input,Fire,Ability,Swap,Menu,Camera,Settings,false);
        Check(Input.bLookHeld && Fire && State.Held(EControl::Fire),TEXT("aim and separate trigger"));
        State.Clear();
        Sample=FSample{};
        Press(FSample::Mouse,Layout.Settings);
        Press(3,Layout.Camera);
        Read();
        Check(Settings && Camera && !Menu && !Swap && !Fire,TEXT("toolbar captures without firing"));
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
        Press(3,Layout.Swap);
        Press(4,Layout.Menu);
        Read();
        Check(Input.bJump && Input.bDodge && Ability && Swap && Menu && !Fire,TEXT("action hit regions"));
        Read();
        Check(!Input.bJump && !Input.bDodge && !Ability && !Swap && !Menu && !Fire,TEXT("actions only on press"));
        Sample=FSample{};
        Press(2,Right+Up*.8);
        Press(9,Left+East*.6);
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
    }
    return true;
}
#endif
