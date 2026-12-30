#include "FrontierLink.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierCatalog.h"
#include "Misc/AutomationTest.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierBoundaryTest,"Frontier.Data.Boundaries",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierBoundaryTest::RunTest(const FString&)
{
    TSet<uint32> Catalogs;
    for(int32 Map=1;Map<=FrontierArenas::Count;++Map)
    {
        FrontierArenas::FLayout A,B;
        A.Build(Map); B.Build(Map);
        const uint32 Code=FrontierCatalog::Arena(A);
        if(!TestTrue(TEXT("Repeatable, unique arena topology"),
            !Catalogs.Contains(Code) && !B.Blocks.IsEmpty() && Code==FrontierCatalog::Arena(B))) return false;
        Catalogs.Add(Code);
        B.Blocks[0].Ladder+=1.;
        if(!TestNotEqual(TEXT("One changed ladder rejects the catalog"),FrontierCatalog::Arena(B),Code)) return false;
    }
    using T=FFrontierLink;
    T L;
    L.Authority=true;
    L.World.Run=FGuid::NewGuid();
    L.Frame=450;
    int32 Valid=0, Invalid=0;
    for(const int32 Count:{2,3,6,10})
    {
        L.World.Count=L.World.Joined=Count;
        L.Expedition=Count<=3;
        for(int32 I=0;I<Count;++I) L.Seats[I].Key=FGuid::NewGuid();
        for(int32 I=0;I<Count;++I)
        {
            auto& Seat=L.Seats[I];
            Seat.Cast=8; Seat.Ack=61;
            T::FPacket D;
            D.Op=T::Input; D.Key=Seat.Key; D.Run=L.World.Run;
            D.Sequence=62; D.Ack=450; D.Cast=8; D.Angle=180; D.Forward=1; D.Firing=1;
            D.Route.Actions=L.Expedition?15:8;
            for(int32 A=0;A<256;++A)
            {
                auto V=D; V.Route.Actions=uint8(A);
                const bool Expected=L.Expedition ? A<16 : (A==0 || A==8);
                if(L.ValidOrder(V,I)!=Expected) return TestTrue(TEXT("Allowed action set"),false);
                Expected ? ++Valid : ++Invalid;
            }
            if(!TestTrue(TEXT("Seat, authority and bounds"),L.ValidOrder(D,I) &&
                !L.ValidOrder(D,(I+1)%Count) && !L.ValidOrder(D,-1) && !L.ValidOrder(D,Count))) return false;
            for(int32 Fault=0;Fault<20;++Fault)
            {
                auto V=D;
                switch(Fault)
                {
                case 0: V.Key=FGuid(); break;
                case 1: V.Run=FGuid::NewGuid(); break;
                case 2: V.Seat=I; break;
                case 3: V.Sequence=61; break;
                case 4: V.Sequence=60; break;
                case 5: V.Sequence=MAX_uint32; break;
                case 6: V.Ack=451; break;
                case 7: V.Cast=7; break;
                case 8: V.Cast=73; break;
                case 9: V.Forward=std::numeric_limits<float>::quiet_NaN(); break;
                case 10: V.Right=std::numeric_limits<float>::infinity(); break;
                case 11: V.Angle=-361; break;
                case 12: V.Route.ReadyMask=3; break;
                case 13: V.MVP=1; break;
                case 14: V.Op=T::State; break;
                case 15: V.Mask=1; break;
                case 16: V.Op=T::Leave; break;
                case 17: V.Leader=1; break;
                case 18: V.Firing=2; break;
                case 19: V.Menu=2; break;
                }
                if(!TestFalse(TEXT("Reject malformed packet before mutating state"),L.ValidOrder(V,I))) return false;
                ++Invalid;
            }
            D={}; D.Key=Seat.Key; D.Run=L.World.Run; D.Sequence=62; D.Op=T::Leave;
            if(!TestTrue(TEXT("Explicit departure"),L.ValidOrder(D,I))) return false;
            D.Op=T::Confirm;
            if(!TestFalse(TEXT("Cannot acknowledge before settlement"),L.ValidOrder(D,I))) return false;
            L.Finish=1;
            if(!TestTrue(TEXT("Acknowledge after settlement"),L.ValidOrder(D,I))) return false;
            L.Finish=0;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOUNDARY arenas=%d accepted=%d rejected=%d"),Catalogs.Num(),Valid,Invalid);
    return true;
}
#endif
