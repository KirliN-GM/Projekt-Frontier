#include "FrontierWeaponClock.h"
#include "FrontierGame.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierCareer.h"
#include "Misc/AutomationTest.h"
#include <limits>
#endif

bool FrontierWeaponClock::Valid(int Role,const FFrontierClass& Kit)
{
    return Timing(Kit.Capacity,Kit.Rate,Kit.Reload) &&
        Kit.Range>0.f && Kit.Range<=1000.f && Kit.Hit>0.f && Kit.Hit<=1.e6f &&
        !Kit.Muzzle.ContainsNaN() && Kit.Muzzle.X>0 && Kit.Muzzle.Z>0 && Kit.Muzzle.SizeSquared()<=350.*350. &&
        !Kit.Weapon.IsEmpty() && Kit.Weapon.Len()<=64 && Kit.Weapon.Len()==FCString::Strlen(*Kit.Weapon) &&
        Permitted(Role,Kit.Id,TCHAR_TO_UTF8(*Kit.Weapon));
}

bool FrontierWeaponClock::Matches(const FFrontierClass& Kit,const FFrontierClass& Approved)
{
    return Kit.Id==Approved.Id && Kit.Weapon.Equals(Approved.Weapon,ESearchCase::CaseSensitive) &&
        Kit.Hit==Approved.Hit && Kit.Range==Approved.Range && Kit.Capacity==Approved.Capacity &&
        Kit.Rate==Approved.Rate && Kit.Reload==Approved.Reload && Kit.Muzzle==Approved.Muzzle &&
        Kit.TalentMask==Approved.TalentMask;
}

bool AFrontierPilot::IsWeaponReady() const
{
    if (!HasMissionAuthority() || !IsMissionRoleValid() || !Campaign.Classes.IsValidIndex(RoleIndex) ||
        !PilotGear || !(PilotGear->Life>0.f) || !FMath::IsFinite(PilotGear->Life)) return false;
    const auto& Kit=Campaign.Classes[RoleIndex];
    const bool Secondary=PilotGear->Magazines.Second;
    return (!Secondary || PilotGear->SecondaryIndex!=INDEX_NONE) &&
        FrontierWeaponClock::Valid(RoleIndex,Kit) &&
        FrontierWeaponClock::Matches(Kit,Secondary?PilotGear->Secondary:PilotGear->Primary) &&
        FrontierWeaponClock::Magazine(Kit.Capacity,PilotGear->Ammo,PilotGear->GunDelay,PilotGear->Reload);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierWeaponClockTest,"Frontier.Data.WeaponClock",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierWeaponClockTest::RunTest(const FString&)
{
    using namespace FrontierWeaponClock;
    FFrontierData Data;
    FString Error;
    if (!Data.Load(Error) || Data.Classes.Num()!=FrontierStash::RoleCount)
    {
        AddError(FString(TEXT("Missing campaign weapon data "))+Error);
        return false;
    }
    auto* Profile=UFrontierCareer::NewSimulatedProfile();
    if (!TestNotNull(TEXT("Transient profile"),Profile)) return false;
    int32 Pairs=0,Approved=0,Timelines=0;
    for (const auto& Item:UFrontierCareer::Library(0))
    {
        if (Item.Slot()!=0) continue;
        for (int32 Role=0;Role<Data.Classes.Num();++Role)
        {
            ++Pairs;
            auto Kit=Data.Classes[Role];
            Kit.Weapon=Item.Id;
            const bool Fits=Item.FitsClass(Role);
            TestEqual(TEXT("Catalog and mission agree on class"),Valid(Role,Kit),Fits);
            if (!Fits) continue;
            ++Approved;
            Kit=Data.Classes[Role];
            if (!Profile->Inspect(Role,Item,Kit) || !Valid(Role,Kit) || Kit.Weapon!=Item.Id)
            {
                AddError(FString(TEXT("Invalid server loadout "))+Item.Id);
                continue;
            }
            // Forging a stat within otherwise plausible bounds must also fail.
            auto Bad=Kit; Bad.Hit+=1; TestFalse(TEXT("Damage"),Matches(Bad,Kit));
            Bad=Kit; Bad.Rate+=.5f; TestFalse(TEXT("Cadence"),Matches(Bad,Kit));
            Bad=Kit; ++Bad.Capacity; TestFalse(TEXT("Magazine"),Matches(Bad,Kit));
            Bad=Kit; Bad.Range+=1; TestFalse(TEXT("Range"),Matches(Bad,Kit));
            Bad=Kit; Bad.Reload*=.95f; TestFalse(TEXT("Reload"),Matches(Bad,Kit));
            Bad=Kit; ++Bad.Muzzle.X; TestFalse(TEXT("Barrel origin"),Matches(Bad,Kit));
            Bad=Kit; Bad.Id=(Role+1)%6; TestFalse(TEXT("Class"),Valid(Role,Bad));
            Bad=Kit; Bad.Rate=std::numeric_limits<float>::quiet_NaN();
            TestFalse(TEXT("Non-finite rate"),Valid(Role,Bad));
            constexpr int32 Duration=20;
            int32 Reference=0;
            const double Cycle=(Kit.Capacity-1)/double(Kit.Rate)+Kit.Reload;
            for (int32 Clip=0;Clip*Cycle<Duration;++Clip)
                for (int32 Round=0;Round<Kit.Capacity;++Round)
                    Reference+=Clip*Cycle+Round/double(Kit.Rate)<Duration-.00005;
            for (const int32 Hz:{15,30,60,120})
            {
                int32 Ammo=Kit.Capacity,Shots=0;
                float Delay=0,Reload=0;
                for (int32 Frame=0;Frame<Hz*Duration;++Frame)
                    Advance(1.f/Hz,Kit.Capacity,Kit.Rate,Kit.Reload,true,Ammo,Delay,Reload,
                        [](){return true;},[&Shots](){++Shots;return true;});
                TestEqual(FString::Printf(TEXT("%s at %d Hz"),*Kit.Weapon,Hz),Shots,Reference);
                ++Timelines;
            }
        }
    }
    TestEqual(TEXT("All designs against every role"),Pairs,534);
    TestEqual(TEXT("Playable combinations"),Approved,60);
    TestEqual(TEXT("All active weapon timelines"),Timelines,240);
    return true;
}
#endif
