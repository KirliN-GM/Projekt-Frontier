#include "FrontierFirstAid.h"
#include "UObject/StrongObjectPtr.h"

// This fixture is deliberately unavailable in packaged builds. Never copy a
// claimed item, combat stat, inventory or class change from a player command.
struct FFrontierLinkedLoadout
{
    TStrongObjectPtr<UFrontierCareer> Profile;
    FFrontierClass Kit;
    int32 Tier=0;
    uint32 Checksum=0;
};

const FFrontierClass& FFrontierLink::Loadout(const AFrontierPilot& P,int32 Index,int32 Role) const
{
    if(Index>=0 && Index<3 && Loadouts[Index] && Loadouts[Index]->Kit.Id==Role)
        return Loadouts[Index]->Kit;
    return P.BaseClasses[Role];
}

uint32 FFrontierLink::GearDigest(int32 Joined) const
{
    uint32 Result=0;
    for(int32 I=0;I<Joined;++I)
        Result=FCrc::MemCrc32(&Loadouts[I]->Checksum,sizeof(uint32),Result);
    return Result;
}

bool FFrontierLink::EquipSeat(const TArray<FFrontierClass>& Classes,int32 I,int32 Role,const FPacket& V,bool Fresh)
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    const auto& Route=V.Route;
    if(I<0 || I>=3 || !Classes.IsValidIndex(Role) || !V.Run.IsValid() ||
        !Route.Gear || Route.Gear>3 || (Fresh && !Authority)) return false;
    auto Entry=MakeShared<FFrontierLinkedLoadout>();
    Entry->Tier=Route.Gear==3?(I&1):int32(Route.Gear)-1;
    Entry->Profile.Reset(UFrontierCareer::NewSimulatedProfile());
    auto* Profile=Entry->Profile.Get();
    if(!Profile || !Profile->IsTransientCareer()) return false;
    if(Authority)
    {
        if(!Seats[I].Owner.IsValid()) return false;
        Profile->ProfileId=Seats[I].Owner;
    }
    const int32 Tier=Entry->Tier;
    if(!Profile->EquipTrial(Role,Tier) || !Profile->ValidStash()) return false;
    auto& Kit=Entry->Kit;
    Kit=Classes[Role];
    Profile->ApplyLoadout(Role,Kit);
    const auto& Track=Profile->ForRole(Role);
    const int32 Gun=Profile->EquippedAt(Role,0);
    if(!Profile->GetItems().IsValidIndex(Gun) || Profile->GetItems()[Gun].Id!=Kit.Weapon ||
       Profile->GetItems()[Gun].Grade!=(Tier?2:0) || Track.Level!=(Tier?15:1) ||
       !FrontierWeaponClock::Valid(Role,Kit) || Kit.Id!=Role || Kit.TalentMask!=Track.Talents ||
       !(Kit.HP>Classes[Role].HP && Kit.Armor>=Classes[Role].Armor)) return false;

    const int32 Identity[]={I,Role,Tier,Track.Level,Track.Talents,Kit.Capacity};
    const float Stats[]={Kit.HP,Kit.Armor,Kit.Hit,Kit.Range,Kit.Rate,Kit.Reload,Kit.Speed,Kit.Duration,Kit.Cooldown};
    Entry->Checksum=FCrc::MemCrc32(Stats,sizeof(Stats),FCrc::MemCrc32(Identity,sizeof(Identity),
        FCrc::StrCrc32(*Kit.Weapon)));
    int64 Replayed=0;
    for(int32 J=0;J<3;++J)
    {
        const int32 Initial=Profile->Kits(J);
        if(Initial!=(J==2?1:2)) return false;
        if(Fresh) World.Route.Stock[I][J]=uint8(Initial);
        if(!Fresh && Authority)
        {
            // Recreate just this owner's transient ledger from the persisted
            // balance. Never apply the historical healing to the restored HP.
            if(Route.Stock[I][J]>Initial) return false;
            for(int32 N=Initial;N>Route.Stock[I][J];--N)
            {
                float Dummy=1.f;
                if(Profile->SpendKit(Seats[I].Owner,V.Run,++Replayed,J,Dummy,Kit.HP)!=
                    FrontierPersonalLoot::EClaim::Granted) return false;
            }
        }
    }
    if(Fresh) World.Route.Kits[I]=5;
    Loadouts[I]=Entry;
    if(Authority)
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_GEAR EQUIP seat=%d role=%d tier=%d level=%d weapon=%s hp=%.1f armor=%.1f dmg=%.1f magazine=%d restored=%d"),
            I,Role,Tier,Track.Level,*Kit.Weapon,Kit.HP,Kit.Armor,Kit.Hit,Kit.Capacity,int32(Replayed));
    return true;
#else
    return false;
#endif
}

bool FFrontierLink::MatchLoadouts(const TArray<FFrontierClass>& Classes,const FPacket& V)
{
    if(V.Duel || V.Count<1 || V.Count>3 || V.Joined<1 || V.Joined>V.Count) return false;
    for(int32 I=0;I<V.Joined;++I)
    {
        const auto& R=V.Rows[I];
        if(!Loadouts[I] && (Authority || !EquipSeat(Classes,I,R.Role,V,false))) return false;
        const auto& Kit=Loadouts[I]->Kit;
        if(R.Role!=Kit.Id || !FMath::IsFinite(R.HP) || R.HP>Kit.HP+.01f || R.Ammo>Kit.Capacity) return false;
        int32 Left=0;
        for(int32 J=0;J<3;++J)
        {
            const int32 Count=V.Route.Stock[I][J];
            if(Count>(J==2?1:2) || (Authority && Count!=Loadouts[I]->Profile->Kits(J))) return false;
            Left+=Count;
        }
        if(Left!=V.Route.Kits[I]) return false;
    }
    return GearDigest(V.Joined)==V.Route.LoadoutCRC;
}

void FFrontierLink::UseEquippedKit(int32 I,uint8 Slot,uint8 Expected)
{
    if(!Authority || I<0 || I>=3 || !Loadouts[I] || Slot>=3) return;
    auto& R=World.Rows[I];
    auto& Route=World.Route;
    auto& S=Seats[I];
    auto* Profile=Loadouts[I]->Profile.Get();
    const float Life=Loadouts[I]->Kit.HP;
    const float Before=R.HP,After=FrontierFirstAid::After(Slot,Before,Life);
    if(Expected!=Route.Kits[I] || !Route.Stock[I][Slot] || Now<S.HealUntil || !(After>Before)) return;
    using EResult=FrontierPersonalLoot::EClaim;
    const int64 Action=6-Route.Kits[I],Revision=Profile->CurrentRevision();
    if(Profile->SpendKit(S.Owner,World.Run,Action,Slot,R.HP,Life)!=EResult::Granted ||
        !FMath::IsNearlyEqual(R.HP,After) || Profile->Kits(Slot)!=Route.Stock[I][Slot]-1 ||
        Profile->SpendKit(S.Owner,World.Run,Action,Slot,R.HP,Life)!=EResult::AlreadyClaimed ||
        !FMath::IsNearlyEqual(R.HP,After) || Profile->CurrentRevision()!=Revision+1)
    {
        Fail(TEXT("Equipment kit transaction mismatch"));
        return;
    }
    --Route.Stock[I][Slot];
    --Route.Kits[I];
    S.HealUntil=Now+2.;
    NextSave=0;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_GEAR SPEND seat=%d slot=%d hp=%.1f->%.1f left=%d replay=1"),
        I,int32(Slot),Before,After,int32(Route.Kits[I]));
}

bool FFrontierLink::GearAudit(const TArray<FFrontierClass>& Classes)
{
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    const auto& V=Authority?World:View;
    if(V.Joined!=V.Count || !MatchLoadouts(Classes,V)) return false;
    int32 Left=0,Replay=0;
    for(int32 I=0;I<V.Count;++I)
    {
        Left+=V.Route.Kits[I];
        if(!Authority) continue;
        auto* Profile=Loadouts[I]->Profile.Get();
        const int32 Used=5-V.Route.Kits[I];
        if(!Profile->IsTransientCareer() || Profile->OwnerId()!=Seats[I].Owner ||
            Profile->KitActions.FindRef(V.Run)!=Used || !Profile->ValidStash()) return false;
        const auto Revision=Profile->CurrentRevision();
        for(int32 N=1;N<=Used;++N)
        {
            float Dummy=1.f;
            if(Profile->SpendKit(Seats[I].Owner,V.Run,N,0,Dummy,Loadouts[I]->Kit.HP)!=
               FrontierPersonalLoot::EClaim::AlreadyClaimed || Dummy!=1.f || Revision!=Profile->CurrentRevision())
                return false;
            ++Replay;
        }
    }
    if(Authority)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_GEAR PASS seats=%d spent=%d left=%d replay=%d"),
            V.Count,5*V.Count-Left,Left,Replay);
    }
    else
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_GEAR VIEW seats=%d spent=%d left=%d"),V.Count,5*V.Count-Left,Left);
    }
    return true;
#else
    return false;
#endif
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "FrontierData.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierLinkedGearTest,"Frontier.Data.LinkedGear",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierLinkedGearTest::RunTest(const FString&)
{
    FFrontierData Data;
    FString Problem;
    if(!TestTrue(TEXT("Read class and equipment data"),Data.Load(Problem) && Data.Classes.Num()==6))
        return false;
    const auto& Classes=Data.Classes;
    for(int32 Tier=0;Tier<2;++Tier)
    for(int32 Base=0;Base<6;Base+=3)
    {
        FFrontierLink Server;
        Server.Authority=true;
        auto& V=Server.World;
        V.Count=V.Joined=3;
        V.Run=FGuid::NewGuid();
        V.Route.Gear=uint8(1+Tier);
        for(int32 I=0;I<3;++I)
        {
            auto& R=V.Rows[I];
            R.Role=Base+I;
            Server.Seats[I].Owner=FGuid::NewGuid();
            if(!TestTrue(TEXT("Validated fixture"),Server.EquipSeat(Classes,I,R.Role,V,true))) return false;
            const auto& Kit=Server.Loadouts[I]->Kit;
            R.HP=Kit.HP;
            R.Ammo=uint16(Kit.Capacity);
            Server.UseEquippedKit(I,2,5);
            R.HP=0;
            Server.UseEquippedKit(I,2,5);
            R.HP=Kit.HP*.1f;
            Server.UseEquippedKit(I,3,5);
            Server.UseEquippedKit(I,2,4);
            if(!TestTrue(TEXT("Full HP, dead, unknown pocket or stale input rejected"),
                !Server.Failed && R.HP==Kit.HP*.1f && V.Route.Kits[I]==5)) return false;
            for(int32 Slot:{0,1,2})
            {
                const uint8 Before=V.Route.Kits[I];
                Server.Now+=3.;
                R.HP=Kit.HP*.1f;
                Server.UseEquippedKit(I,uint8(Slot),Before);
                const float Expected=Kit.HP*(Slot==2?.9f:.6f);
                Server.UseEquippedKit(I,0,uint8(Before-1));
                Server.Now+=3.;
                Server.UseEquippedKit(I,1,Before);
                if(!TestTrue(TEXT("Heal, cooldown and late duplicate"),
                   !Server.Failed && FMath::IsNearlyEqual(R.HP,Expected,.001f) && V.Route.Kits[I]==Before-1))
                    return false;
            }
        }
        V.Route.LoadoutCRC=Server.GearDigest(3);
        if(!TestTrue(TEXT("Three accounts, three ledgers"),Server.GearAudit(Classes))) return false;
        FFrontierLink Restored;
        Restored.Authority=true;
        Restored.World=V;
        for(int32 I=0;I<3;++I)
        {
            Restored.Seats[I].Owner=Server.Seats[I].Owner;
            if(!TestTrue(TEXT("Re-register persisted seat"),
               Restored.EquipSeat(Classes,I,V.Rows[I].Role,Restored.World,false))) return false;
            if(!TestTrue(TEXT("Same owner, same stats and HP, separate account object"),
                Restored.Loadouts[I]->Profile.Get()!=Server.Loadouts[I]->Profile.Get() &&
                Restored.Loadouts[I]->Profile->OwnerId()==Server.Seats[I].Owner &&
                Restored.Loadouts[I]->Checksum==Server.Loadouts[I]->Checksum &&
                Restored.World.Rows[I].HP==V.Rows[I].HP)) return false;
        }
        FFrontierLink Observer;
        Observer.View=V;
        if(!TestTrue(TEXT("Rebuilt ledger and client view"),
            Restored.GearAudit(Classes) && Observer.GearAudit(Classes))) return false;
        ++Observer.View.Route.LoadoutCRC;
        if(!TestFalse(TEXT("Reject mismatched gear digest"),Observer.MatchLoadouts(Classes,Observer.View))) return false;
        ++Restored.World.Route.Stock[1][2];
        if(!TestFalse(TEXT("Reject changed stock"),Restored.MatchLoadouts(Classes,Restored.World))) return false;
        --Restored.World.Route.Stock[1][2];
        auto& R=Restored.World.Rows[1];
        Restored.UseEquippedKit(1,2,2);
        if(!TestEqual(TEXT("Exhausted pocket unchanged"),R.HP,V.Rows[1].HP)) return false;
        Restored.UseEquippedKit(1,1,2);
        if(!TestTrue(TEXT("Resume contiguous debit, clamp and isolate other seats"),
            !Restored.Failed && Restored.World.Route.Kits[0]==2 && Restored.World.Route.Kits[1]==1 &&
            Restored.World.Route.Kits[2]==2 && R.HP==Restored.Loadouts[1]->Kit.HP &&
            Restored.GearAudit(Classes))) return false;
    }
    return true;
}
#endif
