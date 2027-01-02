#include "FrontierRelief.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"

// Explicit post-bake QA. The in-game fallback must not mask a stale cook.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSurfacePackagesTest,"Frontier.Art.SurfacePackages",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FFrontierSurfacePackagesTest::RunTest(const FString&)
{
    const TCHAR* Variants[]={TEXT("Receiver"),TEXT("Actuator"),TEXT("Chitin"),TEXT("Alloy"),
        TEXT("Vehicle"),TEXT("Armour"),TEXT("Deck"),TEXT("Dry"),TEXT("Frost"),TEXT("Orbital"),
        TEXT("Ground"),TEXT("Dock"),TEXT("DockFloor"),TEXT("Ship"),TEXT("Pathfinder"),
        TEXT("Vanguard"),TEXT("Lifeline"),TEXT("Relay"),TEXT("Bulwark"),TEXT("Breacher")};
    const TCHAR* Maps[]={TEXT("Machined"),TEXT("Woven"),TEXT("Shale"),
        TEXT("Carapace"),TEXT("Deck"),TEXT("Ice")};
    for(const TCHAR* Variant:Variants)
    {
        auto* Surface=FrontierRelief::Select(Variant);
        if(TestNotNull(Variant,Surface))
            TestEqual(TEXT("Resolved actual finish"),Surface->GetName(),FString(TEXT("M_PF_"))+Variant);
    }
    for(const TCHAR* Map:Maps)
    {
        const FString Path=FString::Printf(TEXT("/Game/Frontier/Surfaces/Relief/T_PF_%s.T_PF_%s"),Map,Map);
        auto* Detail=LoadObject<UTexture2D>(nullptr,*Path);
        if(!TestNotNull(Map,Detail))continue;
        TestFalse(TEXT("Linear masks"),bool(Detail->SRGB));
        TestTrue(TEXT("Packed roughness and normal data"),Detail->CompressionSettings==TC_Masks);
        TestTrue(TEXT("Square detail tile"),Detail->GetSizeX()>0 && Detail->GetSizeX()==Detail->GetSizeY());
        if(!PLATFORM_ANDROID)
            TestTrue(TEXT("Full resolution source"),Detail->GetSizeX()==2048);
    }
    TestNull(TEXT("Missing finish is optional"),FrontierRelief::Select(TEXT("Unshipped")));
    return true;
}
#endif
