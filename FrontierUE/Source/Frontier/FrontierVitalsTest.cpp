#include "FrontierVitals.h"
#include "FrontierMissions.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierCareer.h"
#include "FrontierColony.h"
#include "FrontierCodex.h"
#include "FrontierCoopStages.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierVitalsTest,"Frontier.Data.BestiaryAndVitals",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierVitalsTest::RunTest(const FString&)
{
    using namespace FrontierEncounters;
    using V=FFrontierVitals;
    auto* Journal=UFrontierCareer::NewSimulatedProfile();
    Journal->Encounters.Init(0,42);
    Journal->Encounters[6]=12;
    Journal->Encounters[41]=3;
    TArray<int32> Kills;
    TSet<int32> Pages;
    for(int32 I=0;I<32;++I)
    {
        const int32 Id=PageKey(I);
        if(!IsUnit(Id))return false;
        Pages.Add(Id);
        if(Id<FirstVariant)continue;
        Journal->Observe(Id);
        Journal->Observe(Id,true);
        if(!TestTrue(TEXT("Independent page, same reward"),Journal->Sighting(Id)==2 && IsDrop(Id) &&
            Unit(Id).XP==Species[BaseId(Id)].XP && !IsBoss(Id))) return false;
        Kills.Add(Id);
    }
    for(int32 Id=26;Id<=40;++Id) Pages.Add(Id);
    TestTrue(TEXT("Preserve 42-slot journal incl. retired record"),Journal->Sighting(6)==12 &&
        Journal->Sighting(41)==3 && Journal->Encounters.Num()==48 && Pages.Num()==47 && !Pages.Contains(41));
    TestTrue(TEXT("Allow variant salvage"),Journal->RecordEvacuation(1,10,120,1,&Kills));
    TestTrue(TEXT("No boss or invalid drop alias"),!IsDrop(-1)&&!IsDrop(10)&&!IsDrop(26)&&!IsDrop(41)&&!IsDrop(48));
    TestTrue(TEXT("Lock > hit > alert > idle"),V::Priority(true,false,9,500)>V::Priority(false,true,0,20) &&
        V::Priority(false,false,2,500)>V::Priority(false,true,5,50) && !V::Priority(false,false,3,200));
    int32 Pools=0,Count[CatalogCount]={};
    for(int32 Map=2;Map<=FrontierMissions::Last;++Map) if(FrontierMissions::Playable(Map))
    {
        FPopulation Roster(Map);
        int32 Ordinal[26]={},K=0;
        for(int32 S=0;S<Finals[Map-1].Sectors-1;++S)
        {
            const auto Posts=FFrontierColony::Posts(Map,S);
            for(int32 I=0;I<Posts.Num();++I)
            {
                const int32 Pick=Map==2?Canyon[FMath::Min(K++,27)][0]:Preferred(Map,S+1,I,Posts.Num());
                const int32 Base=Roster.Select(Pick,Map>=12 && Posts[I].Z>220);
                ++Count[VariantId(Base,Ordinal[Base]++)];
            }
        }
        for(int32 Id:Pages) if(IsDrop(Id))
        {
            const auto& T=Levels[BaseId(Id)][Map-1];
            const auto& Row=FrontierCodex::Records[Id];
            if(Map<=15 && !TestTrue(TEXT("Journal matches combat data"),FMath::Abs(Row.HP[Map-1]-(T.Integrity-T.Armor))<.51f &&
                FMath::Abs(Row.Armor[Map-1]-T.Armor)<.51f)) return false;
            for(int32 Size:{0,2,3}) for(bool Leader:{false,true})
            {
                const float Scale=FrontierCoopStages::Scale(Size,Leader),Top=T.Integrity*Scale;
                const auto Full=V::Field(Id,Map,Scale,Top);
                const auto Break=V::Field(Id,Map,Scale,Full.MaxLife);
                const auto Half=V::Field(Id,Map,Scale,Full.MaxLife*.5f);
                if(!TestTrue(TEXT("Plating breaks first, no extra HP"),Full.Active() &&
                    FMath::Abs(Full.Life+Full.Armor-Top)<.005f && !Break.Armor && Break.Life==Full.Life &&
                    !Half.Armor && Half.Life==Full.Life*.5f && !V::Field(Id,Map,Scale,-1).Active())) return false;
                ++Pools;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_VITALS pages=%d pools=%d spawns=%d,%d,%d,%d,%d,%d"),Pages.Num(),Pools,
        Count[42],Count[43],Count[44],Count[45],Count[46],Count[47]);
    for(int32 I=42;I<48;++I)
        TestTrue(FString::Printf(TEXT("Variant %d present without replacing all original encounters"),I),
            Count[I]>0 && Count[BaseId(I)]>0);
    return true;
}
#endif
