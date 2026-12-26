#include "FrontierColony.h"
#include "FrontierTraversal.h"
#include "FrontierWorld.h"
#include "FrontierData.h"
#include "FrontierHabitatView.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

// FCR5 contains just the sampled travel curves, authored objective names and
// validated anchor points. Each FCO5 is a separately compressed scenery survey.
// Loading one route never builds the other thirteen environments.
namespace FrontierColony
{
struct FReader
{
    const TArray<uint8>& Bytes;
    int32 Pos=0;
    bool bOK=true;
    bool Available(int32 Length)
    {
        bOK=bOK && Length>=0 && Length<=Bytes.Num()-Pos;
        return bOK;
    }
    bool Magic(const char* Text)
    {
        if (!Available(4) || FMemory::Memcmp(Bytes.GetData(),Text,4)!=0) return false;
        Pos+=4;
        return true;
    }
    template<typename T> T Get()
    {
        T Value{};
        if (Available(sizeof(T)))
        {
            FMemory::Memcpy(&Value,Bytes.GetData()+Pos,sizeof(T));
            Pos+=sizeof(T);
        }
        return Value;
    }
    int32 Int() { return Get<int32>(); }
    float Number()
    {
        const float V=Get<float>();
        if (!FMath::IsFinite(V) || FMath::Abs(V)>200000.f) bOK=false;
        return V;
    }
    FVector Point()
    {
        FVector V;
        V.X=Number();V.Y=Number();V.Z=Number();
        return V;
    }
    FString Label()
    {
        int32 Size=Int();
        if (Size<1 || Size>512 || !Available(Size)) { bOK=false; return {}; }
        const FUTF8ToTCHAR Value(reinterpret_cast<const UTF8CHAR*>(Bytes.GetData()+Pos),Size);
        Pos+=Size;
        return FString(Value.Length(),Value.Get());
    }
    bool Done() const { return bOK && Pos==Bytes.Num(); }
};

struct FSurvey
{
    int32 Count=0;
    TArray<FVector2D> Centre;
    TArray<FFrontierJob> Jobs;
    TArray<FString> English;
    TArray<FVector> Extras;
    TArray<FVector> Guards;
    bool Read(FReader& In)
    {
        Count=In.Int();
        const int32 Size=In.Int();
        if (Count<5 || Count>12 || Size<500 || Size>1300) return false;
        Centre.Reserve(Size);
        for(int32 I=0;I<Size;I++)
        {
            const int16 Lateral=In.Get<int16>();
            const int16 Elevation=In.Get<int16>();
            if (FMath::Abs(int32(Lateral))>1200 || Elevation<0 || Elevation>800) return false;
            Centre.Emplace(Lateral,Elevation);
        }
        const int32 Tasks=In.Int();
        if (Tasks<1 || Tasks>14) return false;
        for(int32 I=0;I<Tasks;I++)
        {
            auto& Job=Jobs.AddDefaulted_GetRef();
            Job.Point=In.Point();Job.Label=In.Label();
            English.Add(In.Label());
            Job.Hold=In.Number();
            if (!(Job.Hold>0 && Job.Hold<=20)) return false;
        }
        const int32 SideCount=In.Int();
        if (SideCount<2 || SideCount>4) return false;
        for(int32 I=0;I<SideCount;I++) Extras.Add(In.Point());
        const int32 GuardCount=In.Int();
        if (GuardCount<1 || GuardCount>100) return false;
        for(int32 I=0;I<GuardCount;I++) Guards.Add(In.Point());
        return In.bOK;
    }
};

const FSurvey* Survey(int32 MapId)
{
    static const TArray<FSurvey> Routes=[]()
    {
        TArray<FSurvey> Result;
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("FrontierData/ColonyRoutes.bin"))))
            return Result;
        FReader R{Bytes};
        if(!R.Magic("FCR5"))return Result;
        Result.SetNum(15);
        for(int32 Id=2;Id<=16;Id++)
            if (R.Int()!=Id || !Result[Id-2].Read(R)) { Result.Reset(); return Result; }
        if(!R.Done())Result.Reset();
        return Result;
    }();
    return MapId>=2 && MapId<=16 && Routes.Num()==15 ? &Routes[MapId-2] : nullptr;
}

struct FClimate
{
    uint32 Sun, Fill, Haze, Signal;
    float Intensity, Density;
};
constexpr FClimate Climate[]={
    {0xFFDEAA,0xBACFE2,0xE2B18A,0xFFB05F,2.52f,.014f}, // Khepri
    {0xBAEBFF,0x759DAC,0x366273,0x79ECFF,1.58f,.023f}, // Nereida
    {0xFFE7D6,0xCBC5FF,0xC69EAE,0xFFA8CD,2.20f,.014f}, // Stratos
    {0xF9E4AC,0xA6C8CE,0x789F84,0xA9FA78,2.25f,.020f}, // Eden
    {0xE0F5FF,0x92CCFF,0x88BCDE,0x32FFE3,2.11f,.018f}, // Borealis
    {0xFFBE91,0xC5866B,0x82322B,0xFF5F20,1.88f,.022f}, // Vulcan
    {0xD5EDFF,0xA0B1C3,0x19364A,0xFFC655,1.80f,.015f}, // Helix
    {0xA5E6FA,0xAC82EA,0x18365A,0x75EFFF,1.69f,.024f}, // Lumen
    {0xFFD49D,0xBA96EB,0x32294E,0xFF7C98,1.86f,.019f}, // Nexus
    {0xFFD9A2,0xAEBBCF,0xBF8D62,0xFFAD5D,2.46f,.013f}, // Rusthaven
    {0xDAEAFF,0x95AECE,0x426781,0x88EBFF,1.96f,.017f}, // Helios
    {0xFFD3A6,0xCAA284,0x69402C,0xFF8438,1.82f,.022f}, // Ferrum
    {0x9CC8FF,0xB690E9,0x30214E,0xFF55CB,1.32f,.019f}, // Night Arcade
    {0xE6F5FF,0x97C3E4,0xA4C7DD,0x5FFFE3,2.22f,.021f}  // Polar Station
};
FLinearColor Color(uint32 Code)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(Code>>16),uint8(Code>>8),uint8(Code),255));
}

struct FCut
{
    TWeakObjectPtr<UProceduralMeshComponent> Component;
    int32 Kind=0, Sector=0;
};
struct FView
{
    TArray<FCut> Parts;
    double Motor=0;
};
// Play-in-editor may run several worlds at once. Do not retain components from
// the previous mission or move another world's tram when switching cameras.
TMap<TWeakObjectPtr<UWorld>,FView> Views;

template<typename T> T* Piece(AActor& Site)
{
    T* Part=NewObject<T>(&Site,NAME_None,RF_Transient);
    Part->SetupAttachment(Site.GetRootComponent());
    return Part;
}

void Atmosphere(AActor& Site,int32 MapId,const FFrontierData& Data)
{
    const FClimate& C=Climate[MapId-2];
    for(TActorIterator<AActor> It(Site.GetWorld());It;++It)
    {
        if(auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
        {
            const bool Primary=Sun->ForwardShadingPriority>0;
            Sun->SetLightColor(Color(Primary?C.Sun:C.Fill));
            Sun->SetIntensity(Primary?C.Intensity:1.04f);
        }
    }
    auto* Fog=Piece<UExponentialHeightFogComponent>(Site);
    Fog->SetRelativeLocation(FVector(0,0,350));
    Fog->SetFogHeightFalloff(.11f);
    Fog->SetFogDensity(C.Density);
    Fog->SetFogMaxOpacity(.92f);
    Fog->SetFogInscatteringColor(Color(C.Haze)*.74f);
    Fog->SetDirectionalInscatteringColor(Color(C.Sun)*.19f);
    Fog->SetDirectionalInscatteringExponent(5.f);
    Fog->SetStartDistance(1800.f);
    Fog->SetVolumetricFog(false);
    Fog->RegisterComponent();
    auto Glow=[&](FVector At,FLinearColor Hue)
    {
        auto* Lamp=Piece<UPointLightComponent>(Site);
        Lamp->SetRelativeLocation(At);
        Lamp->SetCastShadows(false);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(MapId==14?18.f:10.f);
        Lamp->SetSourceRadius(42.f);
        Lamp->SetAttenuationRadius(575.f);
        Lamp->SetLightColor(Hue);
        Lamp->SetMaxDrawDistance(3200.f);
        Lamp->RegisterComponent();
    };
    for(const auto& Job:Data.Jobs)Glow(Job.Point+FVector(0,0,230),Color(C.Signal));
    Glow(Data.Exit+FVector(0,0,280),Color(0x49FFB3));
}

bool LoadMap(int32 MapId,TArray<uint8>& Out)
{
    TArray<uint8> Bytes;
    const auto Relative=FString::Printf(TEXT("FrontierData/Colony%02d.bin"),MapId);
    if(!FFileHelper::LoadFileToArray(Bytes,*FPaths::Combine(FPaths::ProjectContentDir(),Relative)))return false;
    FReader In{Bytes};
    if(!In.Magic("FCO5")||In.Int()!=MapId)return false;
    const int32 Size=In.Int();
    if(Size<1024||Size>48*1024*1024||!In.Available(8))return false;
    Out.SetNumUninitialized(Size);
    return FCompression::UncompressMemory(NAME_Zlib,Out.GetData(),Size,Bytes.GetData()+In.Pos,Bytes.Num()-In.Pos);
}

// One invisible instance batch per world. These volumes are queried by the
// character capsule only, including swept rolls and class rushes.
void ProtectWalls(AActor& Site,UStaticMesh* Box,int32 MapId,const TArray<FTransform>& Solids,
                  const TArray<FTransform>& Decks)
{
    using namespace FrontierTraversal;
    TArray<FTransform> Limits;
    const FSurvey* Path=Survey(MapId);
    int32 Low=0,FixedLow=0,Slopes=0,Supports=0;
    for (const FTransform& Solid : Solids)
    {
        const FVector Centre=Solid.GetLocation(), Size=Solid.GetScale3D();
        const double Top=Centre.Z+50.*Size.Z;
        const double Floor=MapId==1 ? 0. : FFrontierColony::Route(MapId,Centre.X*.01).Z;
        const auto Kind=Surface(MapId,Size.X*100.,Size.Y*100.,Size.Z*100.,Top,Floor);
        if (Kind==ESurface::Ground) continue;
        if (Kind==ESurface::LowObstacle) { ++Low; continue; }
        if (Top-Floor>=NaturalWall)
        {
            const auto Axis=Solid.GetRotation().GetAxisX();
            const double HalfX=(FMath::Abs(Axis.X)*Size.X+FMath::Abs(Axis.Y)*Size.Y)*50.;
            if (!Path || !ReachableFromSlope(Top,Centre.X,HalfX,Path->Centre.Num(),
                [Path](int I){return Path->Centre[I].Y;})) continue;
            ++Slopes;
        }
        // Upper decks on the late routes have columns ending just under the
        // grating. Extending those columns would block the playable walkway.
        if (Decks.ContainsByPredicate([&](const FTransform& Deck)
        {
            const FVector Local=Deck.GetRotation().UnrotateVector(Centre-Deck.GetLocation());
            const FVector Half=Deck.GetScale3D()*50.;
            return SupportsDeck(Top,Deck.GetLocation().Z-Half.Z,Local.X,Local.Y,Half.X,Half.Y);
        })) { ++Supports; continue; }
        if (Top-Floor<=CoverHeight+.01) ++FixedLow;
        const FVector At(Centre.X,Centre.Y,Top+GuardHeight*.5-Overlap);
        Limits.Emplace(Solid.GetRotation(),At,FVector(Size.X,Size.Y,GuardHeight*.01));
    }
    if (Limits.IsEmpty()) return;
    auto* Walls=Piece<UInstancedStaticMeshComponent>(Site);
    Walls->SetMobility(EComponentMobility::Static);
    Walls->SetStaticMesh(Box);
#if WITH_DEV_AUTOMATION_TESTS
    Walls->ComponentTags.Add(TEXT("FrontierTraversalGuards"));
#endif
    Walls->SetCanEverAffectNavigation(false);
    Walls->SetGenerateOverlapEvents(false);
    Walls->SetCastShadow(false);
    Walls->SetVisibility(false);
    Walls->SetHiddenInGame(true);
    Walls->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Walls->SetCollisionObjectType(ECC_WorldStatic);
    Walls->SetCollisionResponseToAllChannels(ECR_Ignore);
    Walls->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Walls->CanCharacterStepUpOn=ECB_No;
    Walls->AddInstances(Limits,false,false,false);
    Walls->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_WALL_GUARDS map=%d count=%d fixedLow=%d vaultable=%d uphill=%d supports=%d"),
        MapId,Limits.Num(),FixedLow,Low,Slopes,Supports);
}

bool Install(AActor& Site,int32 MapId,FReader& In,FView* View)
{
    auto* Box=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!Box)return false;
    const int32 Count=In.Int();
    if(Count<20||Count>4096)return false;
    TArray<FTransform> Transforms;
    TArray<FTransform> Solids,Decks;
    Transforms.Reserve(Count);
    for(int32 I=0;I<Count;I++)
    {
        const FVector Centre=In.Point(), Size=In.Point();
        const float Yaw=In.Number(), Pitch=In.Number();
        const int32 Ground=In.Int();
        if(!In.bOK||Size.GetMin()<=0||Size.GetMax()>700.||Ground<0||Ground>1)return false;
        Transforms.Emplace(FRotator(Pitch,Yaw,0),Centre,Size);
        if (Pitch==0.f && !Ground) Solids.Add(Transforms.Last());
        if (Pitch==0.f && Ground && Size.Z<=.5) Decks.Add(Transforms.Last());
    }
    auto* Hull=Piece<UInstancedStaticMeshComponent>(Site);
    Hull->SetMobility(EComponentMobility::Static);
    Hull->SetStaticMesh(Box);
    Hull->SetCanEverAffectNavigation(false);
    Hull->SetGenerateOverlapEvents(false);
    Hull->SetCastShadow(false);
    Hull->SetVisibility(false);
    Hull->SetHiddenInGame(true);
    Hull->SetCollisionProfileName(TEXT("BlockAll"));
    Hull->AddInstances(Transforms,false,false,false);
    Hull->RegisterComponent();
    ProtectWalls(Site,Box,MapId,Solids,Decks);

    constexpr uint32 RGB[]={0,0xFF6522,0x57FFC0,0x48DFFF,0xFF53D7,0xFFCE68,0xEBF6FF};
    UMaterialInterface* Materials[UE_ARRAY_COUNT(RGB)]={};
    UMaterialInterface* Glow=nullptr;
    bool bAlloy=false;
    if(View)
    {
        auto* Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail"));
        if(!Basic) Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if(!Basic||!Glow)return false;
        Materials[0]=FrontierHabitat::Coating(Basic);
        bAlloy=Materials[0]!=Basic;
    }
    const bool bHandheld=View && FrontierMobile::Enabled();
    const int32 Chunks=In.Int();
    if(Chunks<1||Chunks>512)return false;
    int32 Total=0;
    for(int32 K=0;K<Chunks;K++)
    {
        const int32 Sec=In.Get<uint8>(), Cut=In.Get<uint8>(), Light=In.Get<uint8>(), Pad=In.Get<uint8>();
        const int32 Vertices=In.Int(), Indices=In.Int();
        if(Sec>11||Cut>4||Light>=int32(UE_ARRAY_COUNT(RGB))||Pad!=0||Vertices<3||Vertices>65535||
            Indices<3||Indices>1000000||Indices%3||!In.Available(18*Vertices+2*Indices))return false;
        Total+=Vertices;
        if(Total>1500000)return false;
        if(View && !Materials[Light])
        {
            auto* Signal=UMaterialInstanceDynamic::Create(Glow,&Site);
            Signal->SetVectorParameterValue(TEXT("Color"),Color(RGB[Light])*(MapId==14?1.18f:.79f));
            Materials[Light]=Signal;
        }
        FProcMeshSection Mesh;
        if(View) Mesh.ProcVertexBuffer.Reserve(Vertices);
        for(int32 I=0;I<Vertices;I++)
        {
            // Validate the identical survey on both paths. Headless missions
            // keep boxes and shields only, without allocating render buffers.
            FVector Position;
            Position.X=.1*In.Int();Position.Y=.1*In.Int();Position.Z=.1*In.Int();
            if(Position.GetAbsMax()>120000.)return false;
            if(!View) { In.Pos+=6; continue; } // packed normal and RGB, range checked above
            auto& V=Mesh.ProcVertexBuffer.AddDefaulted_GetRef();
            V.Position=Position;
            V.Normal.X=In.Get<int8>()/127.;V.Normal.Y=In.Get<int8>()/127.;V.Normal.Z=In.Get<int8>()/127.;
            V.Normal.Normalize();
            FVector Tangent,Second;
            V.Normal.FindBestAxisVectors(Tangent,Second);
            const uint8 R=In.Get<uint8>(),G=In.Get<uint8>(),B=In.Get<uint8>();
            const uint32 Code=(uint32(R)<<16)|(uint32(G)<<8)|uint32(B);
            FrontierHabitat::FinishVertex(V,Tangent,Second,Code,MapId,bAlloy&&Light==0);
            Mesh.SectionLocalBox+=V.Position;
        }
        if(View) Mesh.ProcIndexBuffer.Reserve(Indices);
        for(int32 I=0;I<Indices;I++)
        {
            const int32 Index=In.Get<uint16>();
            if(Index>=Vertices)return false;
            if(View) Mesh.ProcIndexBuffer.Add(Index);
        }
        if(!View) continue;
        auto* Part=Piece<UProceduralMeshComponent>(Site);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(!bHandheld && Light==0 && Cut!=1);
        Part->SetCullDistance(bHandheld?(Light?7400.f:9900.f):(Light?11000.f:14300.f));
        Part->SetMaterial(0,Materials[Light]);
        Part->SetProcMeshSection(0,Mesh);
        Part->RegisterComponent();
        if(Cut>0)View->Parts.Add(FCut{Part,Cut,Sec});
    }
    if(!In.Done()) return false;
    if(!View)FrontierHabitat::InstallShields(Site,MapId);
    else if(const auto* Info=Survey(MapId))FrontierHabitat::Build(Site,MapId,Info->Count,Solids);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_COLONY map=%d chunks=%d vertices=%d solids=%d"),MapId,Chunks,Total,Count);
    return In.Done();
}
} // namespace FrontierColony

void FFrontierColony::ProtectShip(UWorld& World)
{
    // MapOne was baked as world-space cube instances. Inclines and decks
    // stay walkable. Guards on lintels start above the actual doorway.
    auto* Box=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Box) return;
    TArray<FTransform> Solids;
    for (TActorIterator<AActor> It(&World);It;++It)
    {
        auto* Hull=It->FindComponentByClass<UInstancedStaticMeshComponent>();
        if (!Hull || !Hull->IsQueryCollisionEnabled() || Hull->GetStaticMesh()!=Box ||
            Hull->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block) continue;
        for (int32 I=0;I<Hull->GetInstanceCount();++I)
        {
            FTransform Shape;
            if (!Hull->GetInstanceTransform(I,Shape,true)) continue;
            if (Shape.GetRotation().GetAxisZ().Z<.99999) continue;
            Solids.Add(Shape);
        }
    }
    if (Solids.IsEmpty()) return;
    if (auto* Site=World.SpawnActor<AActor>())
    {
        auto* Root=NewObject<USceneComponent>(Site);
        Root->SetMobility(EComponentMobility::Static);
        Site->SetRootComponent(Root);
        Root->RegisterComponent();
        FrontierColony::ProtectWalls(*Site,Box,1,Solids,{});
    }
}

#if WITH_DEV_AUTOMATION_TESTS
// -FrontierVerify -FrontierTraversalTest. Use the spawned character and the
// registered Chaos scene. No teleportation, damage or mutation of the pilot.
void FFrontierColony::VerifyTraversal(ACharacter& Pilot,int32 MapId)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("FrontierTraversalTest"))) return;
    UWorld* World=Pilot.GetWorld();
    const auto* Capsule=Pilot.GetCapsuleComponent();
    const auto Channel=Capsule->GetCollisionObjectType();
    const auto Shape=Capsule->GetCollisionShape();
    const double Half=Capsule->GetScaledCapsuleHalfHeight();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierTraversalAudit),false,&Pilot);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    int32 Guards=0,Shields=0,Decks=0,Failed=0;
    auto Check=[&](bool Ok,const TCHAR* Label,const FVector& At)
    {
        if (!Ok && ++Failed<=5)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSAL_AUDIT %s map=%d at=%s"),Label,MapId,*At.ToString());
        }
    };
    auto Blocked=[&](const FVector& A,const FVector& B)
    {
        FHitResult Hit;
        return World->SweepSingleByChannel(Hit,A,B,FQuat::Identity,Channel,Shape,Query,Response);
    };
    for (TActorIterator<AActor> It(World);It;++It)
    {
        if (!It->GetActorEnableCollision()) continue;
        TInlineComponentArray<UInstancedStaticMeshComponent*> Meshes(*It);
        for (auto* Instances : Meshes)
        {
            if (!Instances->IsQueryCollisionEnabled()) continue;
            const bool Limit=Instances->ComponentHasTag(TEXT("FrontierTraversalGuards"));
            if (!Limit && MapId<12) continue;
            if (Limit)
                Check(Instances->GetCollisionResponseToChannel(Channel)==ECR_Block &&
                      Instances->GetCollisionResponseToChannel(ECC_Camera)==ECR_Ignore &&
                      Instances->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore,
                      TEXT("channels"),Instances->GetComponentLocation());
            for (int32 I=0;I<Instances->GetInstanceCount();++I)
            {
                FTransform Box;
                if (!Instances->GetInstanceTransform(I,Box,true)) continue;
                if (Limit)
                {
                    // Above the real obstacle so the original hull cannot
                    // satisfy the test in place of its pawn-only extension.
                    const FVector At=Box.GetLocation()+FVector(0,0,Half+12.-50.*Box.GetScale3D().Z);
                    Check(World->OverlapBlockingTestByChannel(At,FQuat::Identity,Channel,Shape,Query,Response),
                          TEXT("wall"),At);
                    ++Guards;
                }
                else if (Box.GetScale3D().Equals(FVector(18.,5.4,.25),.001))
                {
                    const FVector At=Box.GetLocation()+FVector(0,0,12.5+Half+5.);
                    const FVector Edge=Box.GetRotation().GetAxisX()*850.;
                    Check(!Blocked(At-Edge,At+Edge) && Blocked(At,At-FVector(0,0,20)),
                          TEXT("upper deck"),At);
                    ++Decks;
                }
            }
        }
    }
    for (const auto& Entry : FrontierHabitat::Shields)
    {
        if (Entry.level!=MapId) continue;
        const FVector At(Entry.x,Entry.y,Entry.base+Half+5.);
        const FVector Across=MapId==1 ? FVector(0,135,0) : FVector(135,0,0);
        const FVector Above=At+FVector(0,0,Entry.height);
        Check(Blocked(At-Across,At+Across) && !Blocked(Above-Across,Above+Across) &&
              Blocked(Above,Above-FVector(0,0,20)),TEXT("low obstacle"),At);
        ++Shields;
    }
    if (Guards && Shields && (MapId<12 || Decks) && !Failed)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSAL_AUDIT PASS map=%d guards=%d shields=%d upper=%d"),
            MapId,Guards,Shields,Decks);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSAL_AUDIT FAIL map=%d guards=%d shields=%d upper=%d errors=%d"),
            MapId,Guards,Shields,Decks,Failed);
    }
}
#endif

int32 FFrontierColony::Sector(int32 MapId,double Xcm)
{
    if(MapId==2)return Xcm<4400?0:Xcm<9400?1:Xcm<15500?2:Xcm<20700?3:4;
    const auto* Info=FrontierColony::Survey(MapId);
    return Info?FMath::Clamp(int32(FMath::FloorToInt(Xcm/5000.)),0,Info->Count-1):0;
}

FVector FFrontierColony::Route(int32 MapId,double ForwardMetres,double LateralMetres)
{
    const auto* Info=FrontierColony::Survey(MapId);
    FVector2D Axis=FVector2D::ZeroVector;
    if(Info)
    {
        const double T=FMath::Clamp(ForwardMetres*2.,0.,double(Info->Centre.Num()-1));
        const int32 I=FMath::Min(int32(FMath::FloorToInt(T)),Info->Centre.Num()-2);
        Axis=FMath::Lerp(Info->Centre[I],Info->Centre[I+1],T-I);
    }
    return FVector(100.*ForwardMetres,Axis.X+100.*LateralMetres,Axis.Y);
}

TArray<FVector> FFrontierColony::Posts(int32 MapId,int32 SectorIndex)
{
    TArray<FVector> Points;
    if(const auto* Info=FrontierColony::Survey(MapId))
        for(const auto& P:Info->Guards)if(Sector(MapId,P.X)==SectorIndex)Points.Add(P);
    return Points;
}

TArray<FVector> FFrontierColony::Side(int32 MapId)
{
    if(const auto* Info=FrontierColony::Survey(MapId))return Info->Extras;
    return {};
}

bool FFrontierColony::Build(UWorld& World,int32 MapId,FFrontierData& Data,FString& Error,bool bEnglish,bool WithView)
{
    using namespace FrontierColony;
    const FSurvey* Info=Survey(MapId);
    TArray<uint8> Bytes;
    if(MapId<2 || MapId>15 || !Info || !LoadMap(MapId,Bytes))
    {
        Error=FString::Printf(TEXT("Nie można odczytać trasy mapy %02d"),MapId);
        return false;
    }
    // Operate on this game's transient world. Preserve the reusable RedArsenal
    // level on disk as well as actors created by the player and camera.
    for(TActorIterator<AActor> It(&World);It;++It)
    {
        if(It->GetClass()==AActor::StaticClass() && It->FindComponentByClass<UInstancedStaticMeshComponent>())
        {
            It->SetActorEnableCollision(false);
            It->SetActorHiddenInGame(true);
        }
    }
    auto* Site=World.SpawnActor<AActor>();
    if(!Site){Error=TEXT("Brak aktora terenu");return false;}
    auto* Root=NewObject<USceneComponent>(Site);
    Root->SetMobility(EComponentMobility::Static);
    Site->SetRootComponent(Root);
    Root->RegisterComponent();
    FReader Reader{Bytes};
    FView State;
    if(!Install(*Site,MapId,Reader,WithView?&State:nullptr))
    {
        Site->Destroy();
        Error=FString::Printf(TEXT("Niepoprawna geometria mapy %02d"),MapId);
        return false;
    }
    Data.Jobs=Info->Jobs;
    if(bEnglish)for(int32 I=0;I<Data.Jobs.Num();I++)Data.Jobs[I].Label=Info->English[I];
    Data.Terminal=Data.Jobs[0].Point;
    Data.Key=Data.Jobs.Last().Point;
    Data.Spawn=Route(MapId,6.);
    const double Gate=MapId==2 ? 207. : (Info->Count-1)*50.;
    Data.Gate=FVector(Gate*100.,0,0);
    Data.Boss=FVector((MapId==2?239.:Gate+25.)*100.,0,0);
    Data.Exit=Route(MapId,MapId==2?251.:Gate+61.);
    if(!WithView)return true;
    Atmosphere(*Site,MapId,Data);
    for(auto It=Views.CreateIterator();It;++It)if(!It.Key().IsValid())It.RemoveCurrent();
    Views.Add(TWeakObjectPtr<UWorld>(&World),MoveTemp(State));
    Cutaway(World,Data.Spawn,true);
    return true;
}

void FrontierWeather::SetMotor(UWorld& World,double Clock)
{
    if(auto* State=FrontierColony::Views.Find(TWeakObjectPtr<UWorld>(&World)))State->Motor=Clock;
}

void FFrontierColony::Cutaway(UWorld& World,const FVector& Feet,bool bTopDown)
{
    auto* State=FrontierColony::Views.Find(TWeakObjectPtr<UWorld>(&World));
    if(!State)return;
    const double Clock=State->Motor;
    for(const auto& Item:State->Parts)
    {
        auto* Part=Item.Component.Get();
        if(!Part)continue;
        if(Item.Kind==3 || Item.Kind==4)
        {
            const bool Reverse=Item.Kind==4;
            const double Progress=FMath::Fmod((Reverse?435.:114.)+Clock*(Reverse?23.:20.),832.);
            const double Shift=Reverse ? 435.-Progress : Progress-114.;
            Part->SetRelativeLocation(FVector(100.*Shift,0,0));
            continue;
        }
        // The ramps run 7–16 m and 34–43 m into the sector. A character
        // climbing them reaches Z=235 at 11.7 m from either end. Keep the
        // destination deck visible from both approaches and while ascending.
        const bool Under=Feet.Z<235. && FMath::Abs(Feet.Y)<730. && FMath::Abs(Feet.X-(Item.Sector*5000.+2500.))<1330.;
        const bool Show=!bTopDown || (Item.Kind==2&&!Under);
        if(Part->IsVisible()!=Show)Part->SetVisibility(Show);
    }
}
