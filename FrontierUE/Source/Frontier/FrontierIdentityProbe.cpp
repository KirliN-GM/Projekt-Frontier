#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierIdentity.h"
#include "FrontierGate.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"

void AFrontierPilot::VerifyObjectState()
{
    auto& M=*Shared;
    auto& F=M.Field;
    auto& Ship=M.Patrol;
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("FrontierIdentityRead"));
    const auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_IDENTITY FAIL map=%d read=%d reason=%s"),M.MapId,int32(Read),Why);
    };
    FString FStringForUserDir;
    if (GIsEditor || !bCheckRun || !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),FStringForUserDir))
        return Fail(TEXT("isolated-test-only"));
    const auto CheckDoor=[&](UStaticMeshComponent* Door,bool Open)
    {
        if (!Door) return false;
        UBoxComponent* Limit=FrontierGate::Limit(*Door);
        if (!Limit || !Limit->IsRegistered() || Door->IsQueryCollisionEnabled()==Open ||
            Limit->IsQueryCollisionEnabled()==Open || Limit->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block ||
            Limit->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore ||
            Limit->GetCollisionResponseToChannel(ECC_Camera)!=ECR_Ignore) return false;
        const FVector Point=Door->GetComponentLocation()+FVector(0,0,50.*Door->GetComponentScale().Z+99.);
        TArray<FOverlapResult> Overlaps;
        GetWorld()->OverlapMultiByChannel(Overlaps,Point,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(48,98));
        return Open!=Overlaps.ContainsByPredicate([Limit](const FOverlapResult& R){ return R.GetComponent()==Limit; });
    };
    const auto CheckPassages=[&](bool Advanced)
    {
        if (!M.bShip) return CheckDoor(M.Gate.Get(),Advanced && !M.bCheckpoint);
        for (int32 I=0;I<4;++I)
            if (!CheckDoor(Ship.Doors[I].Wall.Get(),Advanced && Ship.Mission.Open(I) && (!CoopSize() || I<=CoopStage()))) return false;
        return true;
    };
    if (!CheckPassages(false)) return Fail(TEXT("closed-door"));
    M.WorldFx.PrepareObjects(*this);
    if (!M.WorldFx.VerifyRestore(*this)) return Fail(TEXT("environment"));
    // Rebuild the live lists in the opposite order, keeping the authored
    // leader and the ship regent last and remapping stage slot references.
    if (Read)
    {
        if (M.bShip)
        {
            for (int32 I=0,N=Ship.Guards.Num()-1;I<N/2;++I) Ship.Guards.Swap(I,N-I-1);
        }
        else
        {
            const int32 Count=F.Leader;
            for (int32 I=0;I<Count/2;++I) F.Agents.Swap(I,Count-I-1);
            if (CoopSize())
                for (auto& Line:F.Lines)
                    for (int32& Id:Line.Squad.Post) Id=Count-1-Id;
        }
    }

    TArray<uint8> Fresh,Changed,After;
    if (!M.CaptureObjects(Fresh) || Fresh.Num()<128) return Fail(TEXT("initial-catalog"));
    FString Root=FPaths::ProjectSavedDir()/TEXT("ObjectQA");
    if (FParse::Param(FCommandLine::Get(),TEXT("FrontierAllMaps")))
        Root/=FString::FromInt(M.MapId);
    const FString InitialPath=Root/TEXT("Initial.bin"),ChangedPath=Root/TEXT("Changed.bin");
    int32 Count=0;
    FMemory::Memcpy(&Count,Fresh.GetData()+12,4);
    if (Count<12) return Fail(TEXT("count"));
    FFrontierObjects Unique;
    const FString Base=FrontierIdentity::Key(M.MapId,TEXT("unit"),FVector(100,50,0));
    if (!Unique.Add(Base,{}) || Unique.Add(Base,{}) ||
        !Unique.Add(FrontierIdentity::Key(M.MapId,TEXT("unit"),FVector(100,50,420)),{}))
        return Fail(TEXT("floor-or-duplicate"));
    // Two seats exercise the re-locked final arena. Other sizes test
    // the first opened gates, early objectives and a still-closed boundary.
    const bool Late=CoopSize()==2;
    const int32 TargetStage=Late?3:int32(CoopSize()!=0);
    if (!Read)
    {
        if (!M.WorldFx.DamageProbe(*this)) return Fail(TEXT("impact"));
        if (M.bShip)
        {
            for (auto& G:Ship.Guards)
                if (G.Post.Sector<2 && G.Alive()) Ship.HitGuard(*this,&G,G.HP.Life+G.HP.Armor+100.f);
            if (!Ship.Mission.Complete(true)) return Fail(TEXT("ship-site"));
            if (Late)
            {
                for (auto& G:Ship.Guards)
                    if (G.Post.Sector==2 && G.Alive()) Ship.HitGuard(*this,&G,G.HP.Life+G.HP.Armor+100.f);
                if (!Ship.Mission.Complete(false)) return Fail(TEXT("main-console"));
                Ship.AdvanceShip(*this,0.f);
                for (auto& G:Ship.Guards)
                    if (G.Post.Sector==3 && G.Alive()) Ship.HitGuard(*this,&G,G.HP.Life+G.HP.Armor+100.f);
                if (!Ship.Mission.EnterBridge()) return Fail(TEXT("bridge"));
                M.bCheckpoint=true;
                Ship.Guards.Last().HP.Armor*=.375f;
            }
            else
            {
                Ship.Guards[10].HP.Life*=.5f;
                Ship.Guards[10].Location.X+=8.;
            }
            Ship.AdvanceShip(*this,0.f);
        }
        else
        {
            if (CoopSize())
            {
                for (int32 I=0;I<TargetStage;++I)
                {
                    for (int32 Id:F.Lines[I].Squad.Post)
                    {
                        auto& A=F.Agents[Id];
                        if (A.HP>0) F.HitAgent(*this,A,A.Feet,FVector::ForwardVector,A.HP+10.f);
                    }
                    F.UnlockCoop(*this);
                }
            }
            else F.Agents[0].HP=0;
            for (auto& A:F.Agents)
                if (!A.Boss && A.HP>0) { A.HP*=.375f; A.Feet.Y+=7.; break; }
            M.JobIndex=Campaign.Jobs.Num();
            FrontierGate::Open(*M.Gate,true);
            M.Gate->SetVisibility(false);
            if (Late)
            {
                M.bCheckpoint=true;
                M.Duel.bActive=true;
                M.Duel.Armor*=.3125f;
                M.Crew.Checkpoint=Campaign.Gate+FVector(500,0,0);
                FrontierGate::Open(*M.Gate,false);
                M.Gate->SetVisibility(true);
            }
            F.Breakable=0;
            for (int32 I=0;I<Campaign.Jobs.Num();++I)
                if (FrontierEncounters::Circuits[M.MapId-1][I]) Ship.Finished.Add(I);
            if (M.MapId==2)
            {
                F.Depth=82;
                Ship.Finished.Add(101);
                F.Progress=3;
                F.SpawnAmbush(*this);
                F.Agents[F.Ambush].HP=0;
                F.RefreshEscortTarget();
            }
            else if (!F.Optional.IsEmpty())
            {
                F.Progress=1;
                if (FrontierEncounters::SideCodes[M.MapId-1][0]) Ship.Finished.Add(100);
            }
        }
        if (CoopStage()!=TargetStage || !M.CaptureObjects(Changed) || Changed==Fresh ||
            !FFileHelper::SaveArrayToFile(Fresh,*InitialPath) || !FFileHelper::SaveArrayToFile(Changed,*ChangedPath))
            return Fail(TEXT("write"));
    }
    else
    {
        TArray<uint8> Expected;
        if (!FFileHelper::LoadFileToArray(Expected,*InitialPath) || Expected!=Fresh)
            return Fail(TEXT("manifest-mismatch"));
        if (!FFileHelper::LoadFileToArray(Changed,*ChangedPath) || Changed.Num()!=Fresh.Num() || Changed==Fresh) return Fail(TEXT("load"));

        // Exercise semantic validation past the checksum, and prove that none
        // of the rejected attempts can consume the valid import or mutate it.
        for (int32 I=0;I<11;++I)
        {
            TArray<uint8> Bad=Changed;
            if (I==0) Bad[33]^=1;
            if (I==1) Bad.SetNum(12);
            if (I>=2)
            {
                if (I<=7) Bad[(I-2)*4]^=1; // version, map, party, count, key length, key
                if (I==8) Bad.Insert(uint8(42),Bad.Num()-4);
                if (I==9 || I==10)
                {
                    int32 KeyLength=0;
                    FMemory::Memcpy(&KeyLength,Bad.GetData()+16,4);
                    if (KeyLength<=0 || KeyLength>128 || 24+KeyLength>Bad.Num()) return Fail(TEXT("key-size"));
                    const uint32 InvalidState=I==9?0x7FC00000u:0xBF800000u; // NaN or finite -1
                    FMemory::Memcpy(Bad.GetData()+20+KeyLength,&InvalidState,4);
                }
                const uint32 CRC=FCrc::MemCrc32(Bad.GetData(),Bad.Num()-4);
                FMemory::Memcpy(Bad.GetData()+Bad.Num()-4,&CRC,4);
            }
            if (M.RestoreObjects(Bad) || !M.CaptureObjects(After) || After!=Fresh)
                return Fail(TEXT("corruption"));
        }
        const float HP=PilotGear->Life;
        const int32 AudioCount=PendingSounds.Num();
        if (!M.RestoreObjects(Changed)) return Fail(TEXT("restore"));
        if (!M.WorldFx.CheckDamageProbe()) return Fail(TEXT("collision"));
        if (!M.CaptureObjects(After) || After!=Changed || M.RestoreObjects(Fresh) ||
            HP!=PilotGear->Life || PendingSounds.Num()!=AudioCount || M.Settlements || !M.Defeated.Num())
            return Fail(TEXT("round-trip-or-side-effect"));
        if (M.bCheckpoint!=Late || CoopStage()!=TargetStage ||
            (CoopSize() && NetworkDesk->Directory.Room(M.Crew.Room).Stage!=TargetStage))
            return Fail(TEXT("checkpoint"));
        if (M.bShip)
        {
            if (!Ship.Mission.Side || Ship.Mission.Sealed!=Late || Ship.Mission.Main!=Late ||
                !Ship.Mission.Open(0) || !Ship.Mission.Open(1) || Ship.Mission.Open(2)!=Late ||
                Ship.Mission.Open(3)) return Fail(TEXT("airlocks"));
        }
        else if (M.JobIndex!=Campaign.Jobs.Num() || M.Duel.bActive!=Late ||
            (CoopSize() && (F.Lines[0].Wall->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
                (F.Lines[1].Wall->GetCollisionEnabled()==ECollisionEnabled::NoCollision)!=Late)) ||
            (M.MapId==2 && (F.Progress!=3 || !Ship.Solved(101) || F.Ambush<0 || F.Agents[F.Ambush].HP>0)))
            return Fail(TEXT("gates-or-convoy"));
    }
    if (!CheckPassages(true)) return Fail(TEXT("door-guard"));
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_IDENTITY PASS map=%d size=%d read=%d records=%d fresh=%08x changed=%08x"),
        M.MapId,CoopSize(),int32(Read),Count,FCrc::MemCrc32(Fresh.GetData(),Fresh.Num()-4),
        FCrc::MemCrc32(Changed.GetData(),Changed.Num()-4));
}
#endif
