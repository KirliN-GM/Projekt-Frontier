#include "FrontierTouch.h"
#include "FrontierWeaponClock.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierReloadTest,"Frontier.Data.ManualReload",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierReloadTest::RunTest(const FString&)
{
    using namespace FrontierWeaponClock;
    using namespace FrontierTouch;
    float Loading=0.f;
    TestFalse(TEXT("Full"),StartReload(30,30,1.f,Loading));
    TestFalse(TEXT("Over capacity"),StartReload(30,31,1.f,Loading));
    TestFalse(TEXT("No magazine"),StartReload(0,0,1.f,Loading));
    TestFalse(TEXT("Invalid timer"),StartReload(30,1,0.f,Loading));
    TestEqual(TEXT("Rejected requests leave the clock alone"),Loading,0.f);
    auto Yes=[](){return true;};
    int Ammo=29;
    float Delay=.1f;
    TestTrue(TEXT("One round missing, weapon still cycling"),StartReload(30,Ammo,1.f,Loading));
    TestEqual(TEXT("Held trigger blocked"),Advance(.5f,30,12.f,1.f,true,Ammo,Delay,Loading,Yes,Yes),0);
    TestEqual(TEXT("No instant refill"),Ammo,29);
    TestFalse(TEXT("Repeated input"),StartReload(30,Ammo,1.f,Loading));
    TestEqual(TEXT("No timer restart"),Loading,.5f);
    TestEqual(TEXT("Exact reload boundary"),Advance(.5f,30,12.f,1.f,true,Ammo,Delay,Loading,Yes,Yes),0);
    TestEqual(TEXT("Full on completion"),Ammo,30);
    Ammo=1;
    TestEqual(TEXT("Last round still fires"),Advance(.05f,30,12.f,1.f,true,Ammo,Delay,Loading,Yes,Yes),1);
    TestTrue(TEXT("Automatic reload on empty"),Ammo==0 && Loading>0);
    TestFalse(TEXT("Cannot replace automatic reload"),StartReload(30,Ammo,1.f,Loading));

    for(const FIntPoint Extent : {FIntPoint(1280,720),FIntPoint(1536,704),FIntPoint(1024,768),FIntPoint(2340,1080)})
        for(int32 Size:{75,100,150}) for(bool Pro:{false,true}) for(bool Swap:{false,true})
        {
            FStickConfig Config;
            Config.bManualFire=Pro;
            for(auto& Value:Config.ButtonSize) Value=Size;
            Config.Size[0]=Config.Size[1]=2.f;
            const FLayout Layout(Extent.X,Extent.Y,Config);
            const auto Shape=Layout.ReloadButton();
            const auto Drawn=FLayout::Magazine(FMath::Min(Extent.X/1280.f,Extent.Y/720.f));
            TestTrue(TEXT("Rendered reload area matches hit area"),Shape.Center.Equals(Drawn.Center,.001) && Shape.Half.Equals(Drawn.Half,.001));
            for(int32 Y=-4;Y<=4;++Y) for(int32 X=-4;X<=4;++X)
            {
                const FVector2D Offset=(Shape.Half-FVector2D(.5,.5))*FVector2D(X*.25,Y*.25);
                TestTrue(TEXT("Every sampled pixel is reload"),Layout.Hit(Shape.Center+Offset)==EControl::Reload);
            }
            TestTrue(TEXT("Outside edge"),Layout.Hit(Shape.Center+Shape.Half+FVector2D(1,1))!=EControl::Reload);
            FState Pads;
            FSample Sample;
            Sample.Contacts[0]={Layout.Hat[0],true,true};
            Sample.Contacts[1]={Layout.Hat[1],true,true};
            Sample.Contacts[2]={Shape.Center,true,true};
            FFrontierMotion::FInput Motion{};
            bool Fire=false,Power=false,Menu=false,Camera=false,Settings=false;
            Pads.Read(Layout,Sample,Swap,Motion,Fire,Power,Menu,Camera,Settings);
            TestTrue(TEXT("Reload with two sticks"),Pads.ReloadPressed && Pads.Held(EControl::Left) && Pads.Held(EControl::Right));
            for(auto& Finger:Sample.Contacts) Finger.New=false;
            Sample.Contacts[2].Point=Layout.Trigger;
            Pads.Read(Layout,Sample,Swap,Motion,Fire,Power,Menu,Camera,Settings);
            TestTrue(TEXT("Hold and drag cannot retrigger or fire"),!Pads.ReloadPressed && !Fire && !Power && !Menu && !Camera && !Settings);
        }
    return true;
}
#endif
