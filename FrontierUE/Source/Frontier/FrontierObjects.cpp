#include "FrontierMissionState.h"
#include "FrontierMissions.h"
#include "FrontierGame.h"
#include "FrontierIdentity.h"
#include "FrontierGate.h"
#include "FrontierMissionProps.h"
#include "Components/StaticMeshComponent.h"

namespace FrontierObjects
{
    using FrontierIdentity::Key;
    // The operation number distinguishes repeated interactions at one site.
    static FString Goal(int32 Map,int32 Index,bool Side,const FVector& Site)
    {
        const int32 Type=int32(FrontierMissionProps::Resolve(Map,Index,Side));
        return Key(Map,Side?TEXT("side"):TEXT("job"),Site,Type*100+Index);
    }

    static FString Airlock(int32 Index)
    {
        return Key(1,TEXT("lock"),FVector(800,FrontierShip::Depths[Index],0));
    }
    static FString ShipSite(int32 Index)
    {
        using namespace FrontierShip;
        if (Index==0) return Key(1,TEXT("flight-data"),FVector(MainNorth,MainEast,0));
        if (Index==1) return Key(1,TEXT("terminal"),FVector(SideNorth,SideEast,0));
        return Key(1,TEXT("extract"),FVector(EvacNorth,EvacEast,0));
    }
    static FString Stage(int32 Map) { return Key(Map,TEXT("checkpoint"),FVector::ZeroVector); }

    static bool Pool(const FFrontierObjectState& S,float Life,float Armor)
    {
        return S.Flags==0 && S.Z==0 && S.X>=0 && S.X<=Life && S.Y>=0 && S.Y<=Armor && (S.X>0 || S.Y==0);
    }
    static bool Toggle(const FFrontierObjectState& S,int32 Limit=1)
    {
        return S.Flags>=0 && S.Flags<=Limit && S.X==0 && S.Y==0 && S.Z==0 && S.At.IsZero();
    }
}

bool AFrontierMissionState::Catalog(FFrontierObjects& Out)
{
    using namespace FrontierObjects;
    auto* P=Director.Get();
    if (!HasAuthority() || !P || !P->bReady || bFinal || bCleared || !FrontierMissions::Playable(MapId) || bShip!=(MapId==1)) return false;
    WorldFx.PrepareObjects(*P);
    if (!WorldFx.CaptureObjects(Out) || !Out.Add(Stage(MapId),{0,0,0,Crew.Stage,Crew.Checkpoint})) return false;
    if (bShip)
    {
        for (const auto& G:Patrol.Guards)
            if (!Out.Add(G.ObjectId,{G.HP.Life,G.HP.Armor,0,0,G.Location})) return false;
        const auto& M=Patrol.Mission;
        for (int32 I=0;I<4;++I)
            if (!Out.Add(Airlock(I),{0,0,0,int32(M.Open(I) && (!Crew.Count || I<=Crew.Stage))})) return false;
        return Out.Add(ShipSite(0),{0,0,0,int32(M.Main)}) &&
               Out.Add(ShipSite(1),{0,0,0,int32(M.Side)+2*M.Variant}) &&
               Out.Add(ShipSite(2),{M.Extraction,0,0,int32(M.Sealed)+2*int32(M.Extracting)});
    }

    for (const auto& A:Field.Agents)
    {
        const float HP=A.Boss?Duel.HP:FMath::Max(0.f,A.HP);
        if (!Out.Add(A.ObjectId,{HP,A.Boss?Duel.Armor:0.f,0,0,A.Feet})) return false;
    }
    if (Crew.Count)
        for (int32 I=0;I<FrontierCoopStages::Count;++I)
            if (!Out.Add(Key(MapId,TEXT("lock"),Field.Lines[I].Centre),{0,0,0,int32(I<Crew.Stage)})) return false;
    if (MapId==2)
    {
        // Reserve both identities even before the convoy reaches the ambush.
        if (Field.Ambush==INDEX_NONE)
            for (int32 Side:{-1,1})
                if (!Out.Add(Field.AmbushId(Side),{0,0,0,1})) return false;
        if (!Out.Add(Key(2,TEXT("convoy"),FVector::ZeroVector),{Field.Depth})) return false;
    }
    const auto& C=P->Campaign;
    for (int32 I=0;I<C.Jobs.Num();++I)
        if (!Out.Add(Goal(MapId,I,false,C.Jobs[I].Point),{I==0?Field.Breakable:0.f,0,0,
            int32(JobIndex>I)+2*int32(Patrol.Solved(I))})) return false;
    for (int32 I=0;I<Field.Optional.Num();++I)
        if (!Out.Add(Goal(MapId,I,true,MapId==2?FVector::ZeroVector:Field.Optional[I]),
            {0,0,0,int32(Field.Progress>I)+2*int32(Patrol.Solved(100+I))})) return false;
    return Out.Add(Key(MapId,TEXT("gate"),C.Gate),{0,0,0,bCheckpoint?2:int32(JobIndex==C.Jobs.Num())}) &&
           Out.Add(Key(MapId,TEXT("extract"),C.Exit),{0,0,0,int32(Duel.HP<=0)});
}

bool AFrontierMissionState::CaptureObjects(TArray<uint8>& Bytes)
{
    FFrontierObjects Table;
    Bytes.Reset();
    if (!Catalog(Table) || !Table.Encode(MapId,Crew.Count,Bytes)) return false;
#if WITH_DEV_AUTOMATION_TESTS
    if (Director->bCheckRun && Updates>0)
    {
        FFrontierObjects Parsed;
        if (!Parsed.Decode(MapId,Crew.Count,Bytes,Table) || !ApplyObjects(Parsed,false)) return false;
    }
#endif
    return true;
}

bool AFrontierMissionState::RestoreObjects(const TArray<uint8>& Bytes)
{
    // One import into a newly built authority, before controllers can interact.
    // Never rewind a live match, a paid career or an already imported world.
    if (bObjectsRestored || Updates || Settlements || Crew.Stage || JobIndex || bCheckpoint || !Defeated.IsEmpty()) return false;
    FFrontierObjects Local,Loaded;
    if (!Catalog(Local) || !Loaded.Decode(MapId,Crew.Count,Bytes,Local) || !ApplyObjects(Loaded,false)) return false;
    bObjectsRestored=ApplyObjects(Loaded,true);
    if (bObjectsRestored && Crew.Stage)
    {
        CapturedStage=Crew.Stage;
        CheckpointObjects=Bytes;
    }
    return bObjectsRestored;
}

bool AFrontierMissionState::ApplyObjects(const FFrontierObjects& In,bool Apply)
{
    using namespace FrontierObjects;
    // Decode has already matched every key of this exact world. Validate the
    // complete graph first. Mutations never emit hit, payout or quest events.
    auto& P=*Director.Get();
    const auto& C=P.Campaign;
    if (!WorldFx.RestoreObjects(P,In,Apply)) return false;
    const auto& Progress=*In.Find(Stage(MapId));
    const int32 Step=Progress.Flags;
    if (Step<0 || Step>(Crew.Count?3:0) || Progress.X!=0 || Progress.Y!=0 || Progress.Z!=0) return false;
    if (Crew.Count)
    {
        if (!P.NetworkDesk) return false;
        auto Directory=P.NetworkDesk->Directory;
        const int32 Existing=Directory.Room(Crew.Room).Stage;
        if (Existing>Step) return false;
        for (int32 I=Existing+1;I<=Step;++I) if (!Directory.Checkpoint(Crew.Room,I)) return false;
        if (Apply) P.NetworkDesk->Directory=MoveTemp(Directory);
    }
    if (Apply)
    {
        Crew.Stage=Step;
        Crew.Checkpoint=Progress.At;
        Defeated.Reset();
        Assists.Reset();
        Patrol.Finished.Reset();
        CompletedGoals.Reset();
    }
    auto Kill=[&](int32 Id)
    {
        if (Apply && FrontierEncounters::IsDrop(Id)) Defeated.Add(Id);
    };
    if (bShip)
    {
        FrontierShip::FProgress M;
        for (auto& G:Patrol.Guards)
        {
            const auto& Row=*In.Find(G.ObjectId);
            if (!Pool(Row,G.MaxHP,G.MaxArmor)) return false;
            if (Row.X==0)
            {
                ++M.Down[G.Post.Sector];
                if (G.Post.Sector!=4) Kill(G.Post.Id);
            }
            if (!Apply) continue;
            G.Location=G.Goal=Row.At;
            G.HP={Row.X,Row.Y};
        }
        const auto& Main=*In.Find(ShipSite(0));
        const auto& Side=*In.Find(ShipSite(1));
        const auto& Exit=*In.Find(ShipSite(2));
        if (!Toggle(Main) || !Toggle(Side,5) || Exit.Flags<0 || Exit.Flags>3 || Exit.X<0 || Exit.X>=1.5f ||
            Exit.Y || Exit.Z || !Exit.At.IsZero()) return false;
        M.Main=Main.Flags!=0;
        M.Side=(Side.Flags&1)!=0;
        M.Variant=Side.Flags/2;
        M.Sealed=(Exit.Flags&1)!=0;
        M.Extracting=(Exit.Flags&2)!=0;
        M.Extraction=Exit.X;
        if ((M.Main && !M.Open(1)) || (M.Side && !M.Open(0)) || (M.Sealed && (!M.Cleared(3) || (Crew.Count && Step!=3))) ||
            (M.Down[4] && !M.Sealed) || (M.Extracting && !M.Cleared(4)) || (!M.Extracting && M.Extraction!=0)) return false;
        for (int32 I=0;I<4;++I)
        {
            if ((I && M.Down[I] && !M.Open(I-1)) || (I>0 && I<=Step && !M.Cleared(I))) return false;
            auto& Door=Patrol.Doors[I];
            const auto& Lock=*In.Find(Airlock(I));
            const bool Open=M.Open(I) && (!Crew.Count || I<=Step);
            if (!Door.Wall.IsValid() || !Toggle(Lock) || Lock.Flags!=int32(Open)) return false;
            if (!Apply) continue;
            Door.Unlocked=Open;
            // PresentShip interpolates the leaves from the current visual state.
            FrontierGate::Open(*Door.Wall.Get(),Open);
        }
        if (Apply)
        {
            Patrol.Mission=M;
            bCheckpoint=M.Sealed;
            if (M.Main) CompletedGoals.Add(0);
            if (M.Side) CompletedGoals.Add(100);
            JobIndex=int32(M.Down[0]>0);
        }
        return true;
    }

    int32 Main=0,Side=0;
    float Device=0;
    for (int32 I=0;I<C.Jobs.Num();++I)
    {
        const auto& R=*In.Find(Goal(MapId,I,false,C.Jobs[I].Point));
        const float Limit=I==0 && MapId<=3?(MapId==2?390.f:840.f):0.f;
        if (R.Flags<0 || R.Flags>3 || R.X<0 || R.X>Limit || R.Y || R.Z || !R.At.IsZero()) return false;
        const bool HasPanel=FrontierEncounters::Circuits[MapId-1][I]!=0;
        if ((R.Flags&2) && (!HasPanel || I>Main)) return false;
        if (R.Flags&1)
        {
            if (I!=Main || R.X>0 || (HasPanel && !(R.Flags&2))) return false;
            ++Main;
            if (Apply) CompletedGoals.Add(I);
        }
        if (!I) Device=R.X;
        if (Apply && (R.Flags&2)) Patrol.Finished.Add(I);
    }
    for (int32 I=0;I<Field.Optional.Num();++I)
    {
        const auto& R=*In.Find(Goal(MapId,I,true,MapId==2?FVector::ZeroVector:Field.Optional[I]));
        if (!Toggle(R,3)) return false;
        const bool HasPanel=I<8 && FrontierEncounters::SideCodes[MapId-1][I]!=0;
        if ((R.Flags&2) && (!HasPanel || I>Side)) return false;
        if (R.Flags&1)
        {
            if (I!=Side || (HasPanel && !(R.Flags&2))) return false;
            ++Side;
            if (Apply) CompletedGoals.Add(100+I);
        }
        if (Apply && (R.Flags&2)) Patrol.Finished.Add(100+I);
    }
    const auto& Lock=*In.Find(Key(MapId,TEXT("gate"),C.Gate));
    const auto& Exit=*In.Find(Key(MapId,TEXT("extract"),C.Exit));
    const bool Arena=Lock.Flags==2;
    if (!Gate || !Toggle(Lock,2) || !Toggle(Exit) || (Lock.Flags!=0)!=(Main==C.Jobs.Num()) ||
        (Arena && Crew.Count && Step!=3)) return false;
    if (Crew.Count)
        for (int32 I=0;I<FrontierCoopStages::Count;++I)
        {
            auto& Line=Field.Lines[I];
            const auto& Barrier=*In.Find(Key(MapId,TEXT("lock"),Line.Centre));
            if (!Line.Wall.IsValid() || !Toggle(Barrier) || Barrier.Flags!=int32(I<Step)) return false;
            if (I<Step)
            {
                for (int32 Post:Line.Squad.Post)
                    if (In.Find(Field.Agents[Post].ObjectId)->X>0) return false;
                if (Apply)
                {
                    Line.Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Line.Wall->GetOwner()->SetActorHiddenInGame(true);
                }
            }
        }
    if (MapId==2)
    {
        const auto& Truck=*In.Find(Key(2,TEXT("convoy"),FVector::ZeroVector));
        constexpr float Min[]={47,58,58,82,82,107},Max[]={58,58,82,82,107,107};
        if (Side>5 || Truck.X<Min[Side] || Truck.X>Max[Side] || Truck.Y || Truck.Z || Truck.Flags || !Truck.At.IsZero()) return false;
        for (int32 Flank:{-1,1})
        {
            const auto& R=*In.Find(Field.AmbushId(Flank));
            const float Limit=FrontierEncounters::Levels[Flank<0?5:25][1].Integrity*FrontierCoopStages::Scale(Crew.Count);
            if (Side<3 ? (!Toggle(R) || R.Flags!=1) : (!Pool(R,Limit,0) || (Side>3 && R.X>0))) return false;
        }
        if (Apply)
        {
            Field.Depth=Truck.X;
            if (Side>=3) Field.SpawnAmbush(P);
        }
    }
    for (auto& A:Field.Agents)
    {
        const auto& R=*In.Find(A.ObjectId);
        if (A.Boss)
        {
            if (!Pool(R,Duel.MaxHP,Duel.MaxArmor) || Exit.Flags!=int32(R.X<=0) || (!Arena && Exit.Flags)) return false;
            if (Apply)
            {
                Duel.HP=R.X;
                Duel.Armor=R.Y;
                Duel.X=R.At.Y*.01;
                Duel.Z=R.At.X*.01;
                Duel.bActive=Arena && R.X>0;
            }
        }
        else
        {
            const float Limit=FrontierEncounters::Levels[A.Id][MapId-1].Integrity*FrontierCoopStages::Scale(Crew.Count,A.Captain);
            if (!Pool(R,Limit,0)) return false;
            if (R.X==0) Kill(A.RecordId());
        }
        if (Apply)
        {
            A.HP=R.X+R.Y;
            A.Feet=R.At;
        }
    }
    if (Apply)
    {
        JobIndex=Main;
        Field.Progress=Side;
        Field.Breakable=Device;
        if (MapId==2) Field.RefreshEscortTarget();
        Field.MainEquipment=Field.SideEquipment=INDEX_NONE;
        Field.Shots.Reset();
        bCheckpoint=Arena;
        const bool Closed=Lock.Flags!=1;
        FrontierGate::Open(*Gate,!Closed);
        Gate->SetVisibility(Closed);
        if (P.Objective) P.Objective->SetVisibility(C.Jobs.IsValidIndex(Main));
    }
    return true;
}
