#include "FrontierWorld.h"
#include "FrontierRelief.h"
#include "FrontierMissions.h"
#include "FrontierIdentity.h"
#include "Misc/Crc.h"
#include "FrontierCareer.h"
#include "FrontierWorldRules.h"
#include "FrontierHabitatView.h"
#include "FrontierRuinsFX.h"
#include "Camera/CameraComponent.h"
#include "FrontierTraversal.h"
#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierColony.h"
#include "FrontierMenuSave.h"
#include "FrontierRigMesh.h"
#include "FrontierImpact.h"
#include "FrontierRagdoll.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/Reverse.h"
#include "Engine/OverlapResult.h"
#endif
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierWeather
{
    static const FName RoundTank(TEXT("FrontierRoundTank"));
    struct FSite { int32 Map,Kind,X,Y,Z,Yaw; };
    static constexpr FSite Sites[]={
#include "FrontierWorldSites.inl"
    };
    // The local session runs identical exports on all peers. A slot in its
    // destruction mask is the ordinal of a non-vault site within this map.
    // Never silently drop a new object when regenerating WorldSites.
    static constexpr int32 LinkSlots=64;
    static_assert([]() constexpr
    {
        int32 Counts[FrontierMissions::Last+1]={};
        for(const auto& Site:Sites)
        {
            if(Site.Map<1 || Site.Map>=int32(UE_ARRAY_COUNT(Counts)))return false;
            if(Site.Kind>=0 && ++Counts[Site.Map]>LinkSlots)return false;
        }
        return true;
    }(),"Extend the network prop mask before adding more sites");
    struct FLook { FVector Velocity; FLinearColor Hue; const TCHAR* Polish; const TCHAR* English; };
    const FLook Looks[]={
        {{83,170,-35},{.79f,.84f,.67f},TEXT("Awaria filtrów"),TEXT("Filter failure")},
        {{130,500,-300},{.76f,.91f,1.f},TEXT("Śnieżyca"),TEXT("Blizzard")},
        {{-170,300,-1600},{.43f,.73f,1.f},TEXT("Ulewa"),TEXT("Downpour")},
        {{58,60,46},{.58f,1.f,.24f},TEXT("Chmura zarodników"),TEXT("Spore cloud")},
        {{240,750,-42},{1.f,.57f,.23f},TEXT("Burza piaskowa"),TEXT("Sandstorm")}
    };
    // Keep the exported anchor, never the pose of an animated mesh or a
    // runtime component name. Order in WorldSites and view mode are immaterial.
    struct FAnchor
    {
        FString Id;
        FVector At=FVector::ZeroVector;

        static FAnchor Site(int32 Map,const TCHAR* Kind,const FVector& Base,int32 Variant=0)
        {
            const FVector Origin=Base.GridSnap(1.);
            return {FrontierIdentity::Key(Map,Kind,Origin,Variant),Origin};
        }
        const FFrontierObjectState* Read(const FFrontierObjects& In) const
        {
            const auto* Record=In.Find(Id);
            return Record && Record->At==At ? Record : nullptr;
        }
    };
    struct FContainer
    {
        TWeakObjectPtr<UStaticMeshComponent> Skin;
        TWeakObjectPtr<UBoxComponent> Hull;
        int32 Kind=0;
        float HP=0;
        TWeakObjectPtr<UBoxComponent> Guard;
        FAnchor Anchor;
        void SetHealth(float Value)
        {
            HP=FMath::Max(0.f,Value);
            const bool Standing=HP>0;
            if(Hull.IsValid()) Hull->SetCollisionEnabled(Standing?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            if(Guard.IsValid()) Guard->SetCollisionEnabled(Standing?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
            if(Skin.IsValid()) Skin->SetVisibility(Standing);
        }
    };
    struct FSurge
    {
        FPad Pad;
        FVector Centre;
        TWeakObjectPtr<UStaticMeshComponent> Grid;
        FAnchor Anchor;
    };
    struct FFragment
    {
        FVector Centre;
        float Age,Radius;
        FLinearColor Color;
    };
    struct FSun
    {
        TWeakObjectPtr<UDirectionalLightComponent> Light;
        float Base;
    };

    using FArt=FrontierRigMesh::FBuilder;
    constexpr uint32 Frame=0x202B36, Rim=0x798692, Trim=0xDCE8EB, Amber=0xFFAB28, Ice=0x5EEDFF;
    UStaticMesh* ContainerMesh(UMaterialInterface* Material,int32 Index)
    {
        FArt Art;
        const EProp Kind=EProp(Index);
        const bool Fine=FrontierMobile::ArtDetail();
        if(Kind==EProp::Fuel || Kind==EProp::Plasma)
        {
            const uint32 Body=Index?0x225498:0xA72A20;
            const uint32 Band=Index?Ice:Amber;
            Art.Tube({0,0,1},{0,0,204},FrontierAim::TankBody,FrontierAim::TankBody,Body,16);
            Art.Tube({0,0,204},{0,0,219},FrontierAim::TankBody,29,Rim,16);
            Art.Tube({0,0,219},{0,0,225},21,21,Frame);
            Art.Tube({0,0,225},{0,0,229},17,16,Band,12);
            Art.Tube({0,0,229},{0,0,232},11,11,Frame);
            Art.Box({0,0,233},{5,17,3},Trim);
            for(double S:{-1.,1.})
            {
                for(double Y:{-21.,21.})Art.Box({S*32,Y,219},{7,7,24},Frame);
                Art.Box({S*32,0,232},{7,49,6},Rim);
            }
            for(double H:FrontierAim::TankBands)
            {
                Art.Tube({0,0,H},{0,0,H+9},FrontierAim::TankRim,FrontierAim::TankRim,Frame,16);
                Art.Tube({0,0,H+8},{0,0,H+12},FrontierAim::TankRim,FrontierAim::TankRim,Band,16);
            }
            for(int32 I=0;I<4;++I)
            {
                const FRotator Rot(0,90*I,0);
                Art.Box(Rot.RotateVector({55,0,105}),{4,41,57},Trim,Rot);
                Art.Box(Rot.RotateVector({58,0,113}),{3,9,24},Frame,Rot);
                Art.Box(Rot.RotateVector({58,0,90}),{3,9,8},Frame,Rot);
                Art.Box(Rot.RotateVector({54,0,69}),{4,41,7},Band,Rot);
                if(Fine)
                {
                    Art.Box(Rot.RotateVector({39,39,103}),{6,13,99},Frame,{0,45.+90.*I,0});
                    Art.Box(Rot.RotateVector({42,42,113}),{3,6,46},Band,{0,45.+90.*I,0});
                    for(double Y:{-16.,16.}) for(double Z:{81.,129.})
                        Art.Box(Rot.RotateVector({58,Y,Z}),{3,4,4},Rim,Rot);
                }
            }
        }
        else if(Kind==EProp::Barricade)
        {
            Art.Box({0,0,74},{47,307,98},Frame);
            for(double Side:{-132.,132.}) Art.Box({0,Side,67},{75,28,134},Rim);
            for(double H:{35.,114.}) Art.Box({0,0,H},{56,319,11},Trim);
            for(int32 J=-3;J<=3;++J) Art.Box({0,35.*J,75},{51,15,67},Amber,{0,0,22});
            for(double Y:{-132.,132.})
            {
                Art.Box({0,Y,7},{90,51,14},Frame);
                Art.Box({0,Y,133},{76,30,7},Frame);
                Art.Box({0,Y,137},{44,15,3},Amber);
                if(Fine)for(double H:{37.,109.})Art.Tube({-40,Y,H},{40,Y,H},7,7,Frame,6);
            }
        }
        else
        {
            const double Height=Specs[Index].Height;
            Art.Box({0,0,Height*.5},{152,152,Height-6},Kind==EProp::Module?0x364757:0x795644);
            for(double S:{-1.,1.}) for(double T:{-1.,1.})
                Art.Box({S*73,T*73,Height*.5},{18,18,Height},Frame);
            for(double H:{10.,Height-10.}) Art.Box({0,0,H},{164,164,17},Rim);
            Art.Box({0,0,Height-1.},{132,132,5},Frame);
            Art.Box({0,0,Height+2.},{121,111,3},Kind==EProp::Module?0x364757:0x795644);
            for(double Y:{-42.,42.})Art.Box({0,Y,Height+4.},{146,11,3},Rim);
            if(Kind==EProp::Module)
            {
                Art.Tube({0,0,Height+2.},{0,0,Height+5.},34,32,Frame,12);
                for(int32 J=-2;J<=2;++J)
                    Art.Box({0,J*10.,Height+6.},{56.-3.*J*J,4,3},Rim);
                Art.Box({-49,0,Height+5.},{8,47,3},Ice);
            }
            else for(double Y:{-11.,11.}) Art.Box({0,Y,Height+4.},{67,11,3},Amber);
            for(int32 I=0;I<4;++I)
            {
                const FRotator Rot(0,90*I,0);
                if(Fine)for(double Y:{-42.,42.})
                {
                    Art.Box(Rot.RotateVector({81,Y,Height-10.}),{10,19,24},Frame,Rot);
                    Art.Box(Rot.RotateVector({87,Y,Height-11.}),{5,12,7},Trim,Rot);
                    Art.Box(Rot.RotateVector({66,Y,Height+5.}),{24,18,6},Frame,Rot);
                }
                for(double Y:{-48.,48.}) Art.Box(Rot.RotateVector({77,Y,Height*.5}),{8,12,Height-20},Frame,Rot);
                for(int32 J=0;J<6;++J) Art.Box(Rot.RotateVector({77,0,34.+J*(Height-84.)/6}),{7,69,6},Frame,Rot);
                Art.Box(Rot.RotateVector({78,0,Height-42.}),{6,51,10},Kind==EProp::Module?Ice:Amber,Rot);
            }
        }
        Art.FitEquipmentUVs();
        return Art.Bake(Material);
    }

    struct FWorkshop
    {
        AActor* Site;
        UMaterialInterface* Metal;
        UStaticMeshComponent* Model(UStaticMesh* Shape,FVector At,FRotator Yaw=FRotator::ZeroRotator)
        {
            if(!Shape) return nullptr;
            auto* Skin=NewObject<UStaticMeshComponent>(Site);
            Skin->SetStaticMesh(Shape);
            Skin->SetCanEverAffectNavigation(false);
            Skin->SetGenerateOverlapEvents(false);
            Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
#if PLATFORM_ANDROID
            Skin->SetCastShadow(FrontierMobile::ArtDetail());
#endif
            Skin->SetWorldLocationAndRotation(At,Yaw);
            Skin->SetCullDistance(9900);
            Skin->RegisterComponent();
            return Skin;
        }
        UBoxComponent* Solid(FVector At,FVector Size,FRotator Yaw,TWeakObjectPtr<UBoxComponent>* MovingGuard=nullptr)
        {
            auto* Box=NewObject<UBoxComponent>(Site);
            Box->SetCanEverAffectNavigation(false);
            Box->SetGenerateOverlapEvents(false);
            Box->SetBoxExtent(Size*.5);
            Box->SetWorldLocationAndRotation(At,Yaw);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->RegisterComponent();
            if(FrontierTraversal::NeedsGuard(Size.Z,0.))
            {
                constexpr double Height=FrontierTraversal::GuardHeight;
                auto* Guard=NewObject<UBoxComponent>(Site);
                Guard->SetCanEverAffectNavigation(false);
                Guard->SetGenerateOverlapEvents(false);
                Guard->SetBoxExtent(FVector(Size.X,Size.Y,Height)*.5);
                Guard->SetWorldLocationAndRotation(At+FVector(0,0,(Size.Z+Height)*.5-FrontierTraversal::Overlap),Yaw);
                Guard->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Guard->SetCollisionResponseToAllChannels(ECR_Ignore);
                Guard->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
                Guard->CanCharacterStepUpOn=ECB_No;
                Guard->RegisterComponent();
                if(MovingGuard) *MovingGuard=Guard;
            }
            return Box;
        }
        UPointLightComponent* Flash(FVector At,FLinearColor Color,float Radius)
        {
            auto* Light=NewObject<UPointLightComponent>(Site);
            Light->SetWorldLocation(At);
            Light->SetCastShadows(false);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetIntensity(0);
            Light->SetAttenuationRadius(Radius);
            Light->SetLightColor(Color);
            Light->RegisterComponent();
            return Light;
        }
    };
}

struct FFrontierEnvironment
{
    TWeakObjectPtr<AActor> Builder;
    TStrongObjectPtr<UMaterialInterface> BuildMetal;
    TWeakObjectPtr<UStaticMesh> Library[5];
    int32 NextSite=0,BuildPhase=0;
    FrontierImpact::FPool Impacts;
    FFrontierRuinFire Fires;
    FrontierCombatFX::FIndicators Incoming;
    FrontierCombatFX::FContact Marker;
    FrontierWeather::FClock Clock;
    FrontierWeather::FVault Vault;
    FrontierWeather::FAnchor VaultSite;
    TArray<FrontierWeather::FContainer> Props;
    uint64 LinkPresented=0;
    int32 LinkQuality=0;
    TArray<FrontierWeather::FSun> Suns;
    TArray<FrontierWeather::FSurge> Plates;
    TArray<FrontierWeather::FFragment> Bursts;
    TWeakObjectPtr<UPointLightComponent> Alarm, Blast;
    TWeakObjectPtr<UStaticMeshComponent> Door,Lid,Cores,Roof;
    TWeakObjectPtr<UBoxComponent> Lock,LockGuard,Ceiling;
    TWeakObjectPtr<UExponentialHeightFogComponent> Haze;
    TWeakObjectPtr<UInstancedStaticMeshComponent> Particles;
    TArray<FTransform> Grains;
    FTransform Room;
    float Density=0, LastFog=0, LastDip=0, BurstAge=1, Notice=0, AlarmAt=0;
#if PLATFORM_ANDROID
    float LastGrainUpdate=-1.f;
#endif
    bool HasVault=false;
    FString Message;
    int32 Map=0;
    void FadeBurst(float Dt)
    {
        if(BurstAge>=.42f)return;
        BurstAge+=Dt;
        if(Blast.IsValid())Blast->SetIntensity(440*FrontierWeather::Ease(1-BurstAge/.42f));
    }
    void Chamber(FrontierWeather::FWorkshop& W);
    void ChamberView(FrontierWeather::FWorkshop& W);
    void SyncChamber();
    void Atmosphere(FVector Hero,int32 Quality);
};

void FFrontierEnvironment::Chamber(FrontierWeather::FWorkshop& W)
{
    const auto Yaw=Room.Rotator();
    auto At=[&](FVector V){return Room.TransformPosition(V);};
    W.Solid(At({235,0,148}),{22,488,296},Yaw);
    for(double S:{-1.,1.})
    {
        W.Solid(At({0,S*236,148}),{470,24,296},Yaw);
        W.Solid(At({-222,S*193,148}),{20,86,296},Yaw);
    }
    W.Solid(At({116,0,45}),{88,150,90},Yaw);
    Lock=W.Solid(At({-222,0,143}),{17,300,286},Yaw,&LockGuard);
    Ceiling=W.Solid(At({0,0,301}),{480,489,12},Yaw);
    HasVault=true;
    if(W.Metal) ChamberView(W);
}

void FFrontierEnvironment::ChamberView(FrontierWeather::FWorkshop& W)
{
    using namespace FrontierWeather;
    FArt Body,Panel,Cover,Cargo,Canopy;
    auto Wall=[&](FVector Local,FVector Extent)
    {
        Body.Box(Local,Extent,Frame);
    };
    Wall({235,0,148},{22,488,296});
    for(double S:{-1.,1.})
    {
        Wall({0,S*236,148},{470,24,296});
        Wall({-222,S*193,148},{20,86,296});
        for(double K:{-197.,-98.,0.,98.,197.})
        {
            Body.Box({K,S*235,147},{16,41,294},Rim);
            Body.Box({K,S*212,214},{8,6,63},Ice);
        }
        Body.Box({-234,S*165,150},{8,11,245},Amber);
        Body.Box({-237,S*190,160},{13,33,61},Frame);
        for(double Z:{144.,159.,174.})Body.Box({-245,S*190,Z},{4,20,7},Ice);
        for(double H:{47.,218.})
        {
            Panel.Box({-15,S*125,H-143.},{9,47,21},Frame);
            Panel.Box({-20,S*120,H-143.},{5,26,9},Amber);
        }
        Body.Box({-332,S*136,4},{151,7,5},Ice);
        Body.Box({-344,S*38,4},{8,82,5},Trim,{0,S*41,0});
        Body.Box({116,S*71,41},{79,9,77},Rim);
        Cover.Box({-49,S*71,9},{99,10,19},Rim);
    }
    Body.Box({116,0,40},{88,150,80},0x9E6421);
    Body.Box({68,0,55},{10,61,13},Ice);
    Body.Box({-333,0,1.5},{185,290,3},Frame);
    Cover.Box({-49,0,9},{96,145,18},Amber);
    Cover.Box({-54,0,21},{21,100,6},Frame);
    for(double Y:{-35.,0.,35.})
    {
        Cargo.Tube({0,Y,0},{0,Y,33},13,13,Ice);
        Cargo.Tube({0,Y,29},{0,Y,39},15,15,Trim);
    }
    Panel.Box({0,0,0},{17,300,286},0x40566A);
    for(int32 I=-4;I<=4;++I) Panel.Box({-10,0,I*28.},{5,299,6},Frame);
    Panel.Box({-14,0,0},{6,67,67},Frame,{0,0,45});
    Panel.Box({-19,0,0},{6,38,38},Ice,{0,0,45});

    // The shutter rolls into a header and the roof retracts to the rear.
    const uint32 Paint=Clock.Sky==EClimate::Filters?0x394F67:0x704D3F;
    Canopy.Box({0,0,0},{480,489,12},Frame);
    for(int32 I=-2;I<=2;++I)
    {
        Canopy.Box({I*91.,0,8},{81,441,8},Paint);
        for(double Side:{-1.,1.}) Canopy.Box({I*91.,Side*198,15},{53,12,8},Rim);
    }
    Canopy.Box({-201,0,17},{8,150,9},Ice);
    for(double S:{-1.,1.})
    {
        Canopy.Box({0,S*232,8},{453,15,7},Rim);
        for(int32 I=-4;I<=4;++I)
            Canopy.Box({I*46.,S*232,13},{19,14,4},Amber,{0,S*24,0});
    }
    const auto Yaw=Room.Rotator();
    auto At=[&](FVector V){return Room.TransformPosition(V);};
    // Panel vertices start with XY coordinates in centimetres. Use the same
    // tangent basis and physical grain scale as the moving freight hardware.
    for(FArt* PieceMesh:{&Canopy,&Panel,&Cover,&Cargo,&Body}) PieceMesh->FitEquipmentUVs();
    Roof=W.Model(Canopy.Bake(W.Metal),At({0,0,301}),Yaw);
    Door=W.Model(Panel.Bake(W.Metal),At({-222,0,143}),Yaw);
    Lid=W.Model(Cover.Bake(W.Metal),At({165,0,79}),Yaw);
    Cores=W.Model(Cargo.Bake(W.Metal),At({115,0,69}),Yaw);
    if(Cores.IsValid()) Cores->SetVisibility(false);
    W.Model(Body.Bake(W.Metal),Room.GetLocation(),Yaw);
}

// Apply absolute poses and collision in both directions. Restoring a saved
// chamber must never run the scan, award supplies, trigger a sound or a hit.
void FFrontierEnvironment::SyncChamber()
{
    using FrontierWeather::Ease;
    const bool Closed=Vault.Door<1;
    const auto Solid=Closed?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision;
    if(Lock.IsValid()) Lock->SetCollisionEnabled(Solid);
    if(LockGuard.IsValid()) LockGuard->SetCollisionEnabled(Closed?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    if(Ceiling.IsValid()) Ceiling->SetCollisionEnabled(Solid);
    const double Progress=Ease(Vault.Door);
    if(Door.IsValid())
    {
        Door->SetWorldScale3D({1,1,1-.963*Progress});
        Door->SetWorldLocation(Room.TransformPosition({-222,0,143.+143*.963*Progress}));
    }
    if(Roof.IsValid())
    {
        Roof->SetWorldScale3D({1-.938*Progress,1,1});
        Roof->SetWorldLocation(Room.TransformPosition({240*.938*Progress,0,301}));
    }
    if(Lid.IsValid()) Lid->SetWorldRotation(Room.GetRotation()*FRotator(-106*Ease(Vault.Loot*2.35f),0,0).Quaternion());
    if(Cores.IsValid())
    {
        Cores->SetVisibility(Vault.Loot>.27f && Vault.Loot<1);
        Cores->SetWorldLocation(Room.TransformPosition({115,0,71.+136*Vault.Loot}));
    }
}

void FFrontierWorld::Begin(AFrontierPilot& P)
{
    while(!State)StageLanding(P);
}

// The descent is an opportunity to build the actual mission incrementally.
// Observers only see a complete registry, including on an immediate skip.
void FFrontierWorld::StageLanding(AFrontierPilot& P)
{
    if(State)return;
    if(!Preparing)Preparing=MakeShared<FFrontierEnvironment>();
    if(BuildStep(P))
    {
        Preparing->BuildMetal.Reset();
        State=MoveTemp(Preparing);
    }
}

bool FFrontierWorld::BuildStep(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    auto& S=*Preparing;
    UWorld* World=P.GetWorld();
    if(S.BuildPhase==0)
    {
        S.Map=P.Shared->bShip?1:P.Shared->MapId;
        uint32 WeatherSeed=FPlatformTime::Cycles();
    #if WITH_DEV_AUTOMATION_TESTS
        int32 PairMode=INDEX_NONE;
        if(P.bCheckRun && (FParse::Param(FCommandLine::Get(),TEXT("FrontierRoute")) ||
            FParse::Value(FCommandLine::Get(),TEXT("FrontierKitTrial="),PairMode)))
            WeatherSeed=20261225u+S.Map;
    #endif
        S.Clock.Init(S.Map,WeatherSeed);
        if(P.Shared->Survival.Active) S.Clock.Index=3; // Keep ambient effects, skip the campaign bounty and aid schedule.
        AActor* Site=World->SpawnActor<AActor>();
        if(!Site) return true;
        auto* Root=NewObject<USceneComponent>(Site);
        Site->SetRootComponent(Root);
        Root->RegisterComponent();
        const bool WithView=P.HasMissionView();
        S.BuildMetal.Reset(WithView?FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail"))):nullptr);
        if(!WithView && S.Map==1)FrontierHabitat::InstallShields(*Site,1);
        else if(S.Map==1)FrontierHabitat::Build(*Site,1,5,{});
    #if WITH_DEV_AUTOMATION_TESTS
        if(P.bCheckRun && FrontierMissions::Playable(S.Map)) FFrontierColony::VerifyTraversal(P,S.Map);
    #endif
        S.Builder=Site;
        ++S.BuildPhase;
        return false;
    }
    auto* Site=S.Builder.Get();
    if(!Site)return true;
    FWorkshop W{Site,S.BuildMetal.Get()};
    if(S.BuildPhase==1)
    {
        int32 Added=0;
        while(S.NextSite<int32(UE_ARRAY_COUNT(Sites)))
        {
            const FSite& Entry=Sites[S.NextSite++];
            if(P.Shared->Survival.Active)break; // No campaign cache or destructibles in the containment arena.
            if(Entry.Map!=S.Map)continue;
            const FVector Base(Entry.X,Entry.Y,Entry.Z);
            const FRotator Yaw(0,Entry.Yaw,0);
            const int32 Kind=Entry.Kind;
            if(Kind<0)
            {
                S.Room=FTransform(Yaw,Base);
                S.VaultSite=FAnchor::Site(S.Map,TEXT("V"),Base,Entry.Yaw);
                S.Chamber(W);
                return false;
            }
            const bool Fresh=W.Metal && !S.Library[Kind].IsValid();
            if(Fresh)S.Library[Kind]=ContainerMesh(W.Metal,Kind);
            auto* Skin=W.Model(S.Library[Kind].Get(),Base,Yaw);
            const auto& Spec=Specs[Kind];
            TWeakObjectPtr<UBoxComponent> Guard;
            auto* Hull=W.Solid(Base+FVector(0,0,Spec.Height*.5),FVector(Spec.Length,Spec.Width,Spec.Height),Yaw,&Guard);
            if (Spec.Radius>0) Hull->ComponentTags.Add(RoundTank);
            S.Props.Add(FContainer{Skin,Hull,Kind,float(Spec.Health),Guard,
                FAnchor::Site(S.Map,TEXT("P"),Base,Kind*360+(Entry.Yaw%360+360)%360)});
            if(Fresh || ++Added>=4)return false;
        }
        if(S.Map>=6 && S.Map<=10)
        {
            UStaticMesh* Mesh=nullptr;
            if(W.Metal)
            {
                FArt Art;
                Art.Box({0,0,1},{205,891,2},Frame);
                for(double X:{-93.,93.})Art.Box({X,0,3},{11,888,3},Amber);
                for(int32 I=-7;I<=7;++I)
                {
                    Art.Box({0,I*58.,2},{163,39,2},Rim);
                    Art.Box({0,I*58.,4},{45,19,3},Frame);
                    Art.Box({0,I*58.,6},{26,6,2},Ice);
                }
                Art.FitEquipmentUVs();
                Mesh=Art.Bake(W.Metal);
            }
            const int32 A=S.Map==7?3:S.Map==9?5:4;
            const int32 B=S.Map==6?7:S.Map==7?6:S.Map;
            for(int32 Sector:{A,B})
            {
                const FVector At=FFrontierColony::Route(S.Map,(Sector-1)*50+6,((S.Map%2)==0)==(Sector==A)?-.44:.44);
                S.Plates.Add(FSurge{{},At,W.Model(Mesh,At),FAnchor::Site(S.Map,TEXT("H"),At,Sector)});
            }
        }
        if(!W.Metal)return true;
        ++S.BuildPhase;
        return false;
    }
    if(S.BuildPhase==2)
    {
        S.Fires.Create(*Site,S.Map);
        ++S.BuildPhase;
        return false;
    }
    for(TActorIterator<AActor> It(World);It;++It)
    {
        if(auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
        {
            if(S.Map==1 && Sun->ForwardShadingPriority>0 && FrontierMobile::ArtDetail())
            {
                Sun->SetCastShadows(true);
                Sun->SetDynamicShadowDistanceMovableLight(6300.f);
                Sun->SetLightSourceAngle(2.4f);
                Sun->SetShadowBias(.38f);
            }
            S.Suns.Add(FSun{Sun,Sun->Intensity});
        }
        if(auto* Fog=It->FindComponentByClass<UExponentialHeightFogComponent>())
        {
            S.Haze=Fog;
            S.Density=Fog->FogDensity;
        }
    }
    S.Alarm=W.Flash(P.Feet(),{1.f,.047f,.012f},920);
    S.Blast=W.Flash(P.Feet(),FLinearColor::White,770);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    S.Impacts.Init(*Site,W.Metal,Glow,P.RoleIndex,P.Shared->Debrief.Shots);
    if(P.Preferences) S.LinkQuality=P.Preferences->Quality;
    if(P.Cube && Glow)
    {
        auto* Snow=NewObject<UInstancedStaticMeshComponent>(Site);
        Snow->SetStaticMesh(P.Cube);
        Snow->SetCanEverAffectNavigation(false);
        Snow->SetGenerateOverlapEvents(false);
        Snow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Snow->SetCastShadow(false);
        auto* Paint=UMaterialInstanceDynamic::Create(Glow,Snow);
        Paint->SetVectorParameterValue(TEXT("Color"),Looks[int(S.Clock.Sky)].Hue*.85f);
        Snow->SetMaterial(0,Paint);
        Snow->RegisterComponent();
        S.Particles=Snow;
    }
    return true;
}

void FFrontierWorld::PrepareObjects(AFrontierPilot& P)
{
    if(!State) Begin(P);
}

UStaticMeshComponent* FFrontierWorld::ShowFuel(AFrontierPilot& P,const FVector& At)
{
    if(!P.HasMissionView()) return nullptr;
    FrontierWeather::FWorkshop Workshop{&P,FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")))};
    return Workshop.Metal?Workshop.Model(FrontierWeather::ContainerMesh(Workshop.Metal,0),At):nullptr;
}

void FFrontierWorld::LinkTrace(FVector Muzzle,FVector End,int32 Role)
{
    if(State) State->Impacts.Shot(Muzzle,End,FrontierDischarge::Gear(Role),true);
}

bool FFrontierWorld::TraceSight(const UWorld& World,FHitResult& Out,const FVector& From,const FVector& To,
                                const FCollisionQueryParams& Query)
{
    if (!World.LineTraceSingleByChannel(Out,From,To,ECC_Visibility,Query)) return false;
    auto* Hull=Out.GetComponent();
    if (!Hull || !Hull->ComponentHasTag(FrontierWeather::RoundTank)) return true;

    // Keep broad-phase boxes for traversal. A corner is empty space, so
    // continue through it, checking even for cover between box and shell.
    const double Length=(To-From).Size();
    if (Length<=UE_SMALL_NUMBER) return true;
    const FVector Ray=(To-From)/Length;
    FCollisionQueryParams Remaining(Query);
    FHitResult Best;
    double Limit=Length;
    while (Hull && Hull->ComponentHasTag(FrontierWeather::RoundTank))
    {
        const FVector Centre=Hull->GetComponentLocation();
        const FVector Base=Centre-FVector(0,0,FrontierWeather::Specs[0].Height*.5);
        const double At=FrontierAim::TankContact(From,Ray,Limit,Base);
        if (At>=0.)
        {
            Best=Out;
            Limit=At;
            Best.Location=Best.ImpactPoint=From+Ray*At;
            Best.Distance=float(At);
            Best.Time=float(At/Length);
            Best.bStartPenetrating=At<=UE_SMALL_NUMBER;
            const FVector Normal=(Best.ImpactPoint-Centre).GetSafeNormal2D();
            Best.Normal=Best.ImpactNormal=Normal.IsNearlyZero() ? -Ray : Normal;
            if (Best.bStartPenetrating) break;
        }
        Remaining.AddIgnoredComponent(Hull);
        if (!World.LineTraceSingleByChannel(Out,From,To,ECC_Visibility,Remaining) || Out.Distance>Limit) break;
        auto* Next=Out.GetComponent();
        if (Next==Hull) break;
        Hull=Next;
        if (!Hull || !Hull->ComponentHasTag(FrontierWeather::RoundTank)) return true;
    }
    Out=Best;
    return Out.bBlockingHit;
}

int32 FFrontierWorld::LinkBlock(AFrontierPilot& P,FVector From,FVector To,double& Limit) const
{
    if(!State || !P.GetWorld() || From.ContainsNaN() || To.ContainsNaN() || Limit<=0.) return INDEX_NONE;
    FHitResult Hit;
    if(!TraceSight(*P.GetWorld(),Hit,From,To,
        FCollisionQueryParams(SCENE_QUERY_STAT(FrontierLinkBlock),false,&P)) || Hit.Distance>Limit) return INDEX_NONE;
    Limit=Hit.Distance;
    const auto* Surface=Hit.GetComponent();
    if(!Surface) return INDEX_NONE;
    const int32 Count=FMath::Min(State->Props.Num(),FrontierWeather::LinkSlots);
    for(int32 I=0;I<Count;++I)
    {
        const auto& Obj=State->Props[I];
        if(Obj.HP>0 && Obj.Hull.Get()==Surface) return I;
    }
    return INDEX_NONE;
}

uint64 FFrontierWorld::LinkDamage(const float* Damage,TFunctionRef<void(FVector,const FrontierWeather::FSpec&)> Blast)
{
    if(!State || !Damage) return 0;
    const int32 Count=FMath::Min(State->Props.Num(),FrontierWeather::LinkSlots);
    uint64 Broken=0;
    // Resolve direct damage for the whole volley before any blast line-of-sight
    // check. Damage is cumulative, while the callback fires once per rupture.
    for(int32 I=0;I<Count;++I)
    {
        auto& Obj=State->Props[I];
        if(Obj.HP<=0 || !Obj.Hull.IsValid() || Damage[I]<=0 || !FMath::IsFinite(Damage[I])) continue;
        Obj.SetHealth(Obj.HP-Damage[I]);
        if(Obj.HP<=0) Broken|=uint64(1)<<I;
    }
    if(!Broken) return 0;
    float Splash[FrontierWeather::LinkSlots]={};
    for(int32 I=0;I<Count;++I)
    {
        if(!(Broken&(uint64(1)<<I))) continue;
        const auto& Obj=State->Props[I];
        const auto& Spec=FrontierWeather::Specs[Obj.Kind];
        if(!Spec.Radius) continue;
        const FVector Centre=Obj.Hull->GetComponentLocation();
        Blast(Centre,Spec);
        // As in solo, a blast breaks nearby unshielded, non-explosive
        // containers. None of these can expose another in this same volley.
        UWorld* World=Obj.Hull->GetWorld();
        if(!World) continue;
        for(int32 J=0;J<Count;++J)
        {
            const auto& Other=State->Props[J];
            if(Other.HP<=0 || !Other.Hull.IsValid() || FrontierWeather::Specs[Other.Kind].Radius) continue;
            const FVector At=Other.Hull->GetComponentLocation();
            if(!Spec.Reaches(FVector::DistSquared(Centre,At))) continue;
            FHitResult Cover;
            if(World->LineTraceSingleByChannel(Cover,Centre,At,ECC_Visibility,
                FCollisionQueryParams(SCENE_QUERY_STAT(FrontierLinkBlast),false)) &&
                Cover.GetComponent()!=Other.Hull.Get()) continue;
            Splash[J]+=Spec.BlastPower;
        }
    }
    for(int32 I=0;I<Count;++I)
    {
        if(Splash[I]<=0) continue;
        auto& Obj=State->Props[I];
        Obj.SetHealth(Obj.HP-Splash[I]);
        if(Obj.HP<=0) Broken|=uint64(1)<<I;
    }
    return Broken;
}

void FFrontierWorld::LinkBroken(AFrontierPilot& P,uint64 Changed)
{
    if(!State) return;
    // The listen host has already disabled its own colliders in LinkDamage.
    // Deduplicate presentation separately from health, including repeat snapshots.
    Changed&=~State->LinkPresented;
    if(!Changed) return;
    const int32 Count=FMath::Min(State->Props.Num(),FrontierWeather::LinkSlots);
    for(int32 I=0;I<Count;++I)
    {
        const uint64 Bit=uint64(1)<<I;
        if(!(Changed&Bit)) continue;
        auto& Obj=State->Props[I];
        if(Obj.HP>0) Obj.SetHealth(0);
        State->LinkPresented|=Bit;
        if(!Obj.Hull.IsValid() || !P.HasMissionView() || !P.View) continue;
        const FVector Centre=Obj.Hull->GetComponentLocation();
        const auto& Spec=FrontierWeather::Specs[Obj.Kind];
        if(Spec.Radius)
        {
            Explosion(P,Centre,float(Spec.Radius),Obj.Kind==1);
            P.PlayCue(Obj.Kind==1?TEXT("OrbBurst"):TEXT("Wave"));
        }
        else
        {
            if(!FFrontierFrustum(*P.View).Outside(Centre))
                State->Impacts.Spray(Centre,FVector::UpVector,Centre.Z-Spec.Height*.5,Obj.Kind==4,true,false,1.3f);
            P.PlayCue(TEXT("Hit"));
        }
    }
}

void FFrontierWorld::LinkAdvance(float Dt)
{
    if(!State || !State->Impacts.Ready()) return;
    State->Impacts.Advance(Dt,State->LinkQuality);
}

void FFrontierWorld::LinkFX(AFrontierPilot& P,float Seconds)
{
    // The local view consumes server events without advancing any solo hazards.
    if(!State || !P.HasMissionView() || !P.View) return;
    State->FadeBurst(Seconds);
    State->Fires.Update(P.View->GetComponentLocation(),Seconds,State->LinkQuality);
    auto& Pool=State->Impacts;
    if(!Pool.Ready()) return;
    if(P.Preferences) State->LinkQuality=P.Preferences->Quality;
    Pool.Render(FFrontierFrustum(*P.View),P.Feet(),P.Feet(),P.GetActorForwardVector(),false);
}

// The link uses ordinal bits for destroyed props. Verify their exact order,
// including placement and kind, separately from mutable health and visuals.
bool FFrontierWorld::LinkCatalog(const AFrontierPilot& P,int32 Map,uint32& Code,uint64& Allowed) const
{
    using namespace FrontierWeather;
    Code=0; Allowed=0;
    if (!State || State->Map!=Map || !State->HasVault || State->Props.IsEmpty()) return false;
    const auto& S=*State;
    int32 Ordinal=0;
    for (const FSite& Entry:Sites)
    {
        if (Entry.Map!=Map) continue;
        const FVector Site(Entry.X,Entry.Y,Entry.Z);
        const auto Expected=Entry.Kind<0 ? FAnchor::Site(Map,TEXT("V"),Site,Entry.Yaw)
            : FAnchor::Site(Map,TEXT("P"),Site,Entry.Kind*360+(Entry.Yaw%360+360)%360);
        if (Entry.Kind<0)
        {
            if (Expected.Id!=S.VaultSite.Id || Expected.At!=S.VaultSite.At) return false;
        }
        else
        {
            if (Ordinal>=LinkSlots || !S.Props.IsValidIndex(Ordinal)) return false;
            const auto& Item=S.Props[Ordinal];
            if (Item.Anchor.Id!=Expected.Id || Item.Anchor.At!=Expected.At || Item.Kind!=Entry.Kind ||
                !Item.Hull.IsValid()) return false;
            Allowed|=uint64(1)<<Ordinal++;
        }
        Code=FCrc::StrCrc32(*Expected.Id,Code);
    }
    for (const auto& Plate:S.Plates) Code=FCrc::StrCrc32(*Plate.Anchor.Id,Code);
    for(const auto& A:P.Shared->Field.Agents) Code=FCrc::StrCrc32(*A.ObjectId,Code);
    for(const auto& G:P.Shared->Patrol.Guards) Code=FCrc::StrCrc32(*G.ObjectId,Code);
    if (!Code) Code=1;
    return Ordinal==S.Props.Num();
}

bool FFrontierWorld::CaptureObjects(FFrontierObjects& Out) const
{
    using namespace FrontierWeather;
    if(!State || !State->HasVault || State->Props.IsEmpty()) return false;
    const auto& S=*State;
    const auto& V=S.Vault;
    if(!V.Valid() || !Out.Add(S.VaultSite.Id,{V.Scan,V.Door,V.Loot,int32(V.Claimed),S.VaultSite.At})) return false;
    for(const auto& Obj:S.Props)
        if(!(Obj.HP>=0 && Obj.HP<=Specs[Obj.Kind].Health) ||
           !Out.Add(Obj.Anchor.Id,{Obj.HP,0,0,0,Obj.Anchor.At})) return false;
    for(const auto& Grid:S.Plates)
    {
        const auto& Pad=Grid.Pad;
        const int32 Flags=int32(Pad.Phase)|(Pad.Spent?4:0);
        if(!Pad.Valid() || !Out.Add(Grid.Anchor.Id,{Pad.T,0,0,Flags,Grid.Anchor.At})) return false;
    }
    return true;
}

bool FFrontierWorld::RestoreObjects(AFrontierPilot& P,const FFrontierObjects& In,bool Apply)
{
    using namespace FrontierWeather;
    if(!State || !State->HasVault || State->Props.IsEmpty() || !P.Shared ||
       State->Map!=(P.Shared->bShip?1:P.Shared->MapId)) return false;
    auto& S=*State;
    const auto* Cache=S.VaultSite.Read(In);
    if(!Cache || Cache->Flags<0 || Cache->Flags>1) return false;
    const FVault Vault{Cache->X,Cache->Y,Cache->Z,Cache->Flags!=0};
    if(!Vault.Valid() || !S.Lock.IsValid() || !S.LockGuard.IsValid() || !S.Ceiling.IsValid()) return false;
    TArray<float,TInlineAllocator<48>> Health;
    for(const auto& Obj:S.Props)
    {
        const auto* Item=Obj.Anchor.Read(In);
        const auto& Spec=Specs[Obj.Kind];
        if(!Item || !(Item->X>=0 && Item->X<=Spec.Health) || Item->Y!=0 || Item->Z!=0 || Item->Flags!=0 ||
           !Obj.Hull.IsValid() || (FrontierTraversal::NeedsGuard(Spec.Height,0.) && !Obj.Guard.IsValid())) return false;
        Health.Add(Item->X);
    }
    TArray<FPad,TInlineAllocator<2>> Pads;
    for(const auto& Grid:S.Plates)
    {
        const auto* Item=Grid.Anchor.Read(In);
        if(!Item || Item->Y!=0 || Item->Z!=0 || Item->Flags<0 || Item->Flags>7) return false;
        const FPad Pad{FPad::EPhase(Item->Flags&3),Item->X,(Item->Flags&4)!=0};
        if(!Pad.Valid()) return false;
        Pads.Add(Pad);
    }
    // Validate the entire set before changing even one live component.
    if(!Apply) return true;
    for(int32 I=0;I<S.Props.Num();++I) S.Props[I].SetHealth(Health[I]);
    for(int32 I=0;I<S.Plates.Num();++I) S.Plates[I].Pad=Pads[I];
    S.Vault=Vault;
    S.SyncChamber();
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
namespace FrontierWeather
{
    // Query the live physics scene as well as the component. A disabled
    // mesh can otherwise hide a stale blocking shape after an import.
    static bool CheckShape(const UBoxComponent* Box,bool Solid,bool Guard=false)
    {
        if(!Box || !Box->IsRegistered() || Box->IsCollisionEnabled()!=Solid) return false;
        const auto Blocks=[Box](ECollisionChannel Channel)
        {
            TArray<FOverlapResult> Hits;
            Box->GetWorld()->OverlapMultiByChannel(Hits,Box->GetComponentLocation(),FQuat::Identity,
                Channel,FCollisionShape::MakeSphere(1.f));
            return Hits.ContainsByPredicate([Box](const FOverlapResult& Hit)
                {return Hit.bBlockingHit && Hit.GetComponent()==Box;});
        };
        return Blocks(ECC_Pawn)==Solid && Blocks(ECC_Visibility)==(Solid && !Guard);
    }

    static bool CheckProp(const FContainer& Obj,bool Solid)
    {
        const bool Tall=FrontierTraversal::NeedsGuard(Specs[Obj.Kind].Height,0.);
        return (Obj.HP>0)==Solid && (!Obj.Skin.IsValid() || Obj.Skin->IsVisible()==Solid) &&
            CheckShape(Obj.Hull.Get(),Solid) && (Tall?CheckShape(Obj.Guard.Get(),Solid,true):!Obj.Guard.IsValid());
    }

    // Make the same choice on each side of a world reload, irrespective
    // of source row order. Blast splash cannot damage another tank.
    struct FDamageSample
    {
        TArray<const FContainer*> Destroy;
        const FContainer* Partial=nullptr;
        explicit FDamageSample(const FFrontierEnvironment& S)
        {
            TArray<const FContainer*> Sorted;
            for(const auto& Obj:S.Props) Sorted.Add(&Obj);
            Sorted.Sort([](const FContainer& A,const FContainer& B){return A.Anchor.Id.Compare(B.Anchor.Id)<0;});
            TSet<int32> Floors;
            TSet<int32> Kinds;
            for(const auto* Obj:Sorted)
            {
                const int32 Floor=FMath::RoundToInt(Obj->Anchor.At.Z);
                if(!Floors.Contains(Floor) || !Kinds.Contains(Obj->Kind))
                {
                    Floors.Add(Floor);
                    Kinds.Add(Obj->Kind);
                    Destroy.Add(Obj);
                }
                else if(!Partial && Specs[Obj->Kind].Radius>0) Partial=Obj;
            }
        }
    };
}

bool FFrontierWorld::VerifyRestore(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    FFrontierObjects Original,Changed,Corrupt;
    if(!CaptureObjects(Original)) return false;
    auto& S=*State;
    const int32 Sounds=P.PendingSounds.Num(),Award=Supplies();
    const float Life=P.PilotGear->Life;
    bool OK=Original.Num()==S.Props.Num()+S.Plates.Num()+1;
    // A bad value on the final prop must leave earlier props and the lock
    // untouched, even when the caller requests an immediate application.
    OK &= Corrupt.Add(S.VaultSite.Id,{1,1,1,1,S.VaultSite.At});
    for(const auto& Obj:S.Props)
        OK &= Corrupt.Add(Obj.Anchor.Id,{&Obj==&S.Props.Last()?-1.f:0.f,0,0,0,Obj.Anchor.At});
    OK &= !RestoreObjects(P,Corrupt,true) && S.Vault.Scan==0;
    for(const auto& Obj:S.Props) OK &= Obj.HP==Specs[Obj.Kind].Health;
    for(auto& Obj:S.Props) Obj.SetHealth(0);
    S.Vault={1,.5f,0,false};
    S.SyncChamber();
    for(auto& Grid:S.Plates) Grid.Pad={FPad::EPhase::Charge,.75f,false};
    OK &= CaptureObjects(Changed);
    OK &= RestoreObjects(P,Original,true);
    OK &= RestoreObjects(P,Changed,false) && S.Vault.Door==0;
    for(const auto& Obj:S.Props) OK &= CheckProp(Obj,true);
    uint32 InitialCode=0, RestoredCode=0;
    uint64 InitialMask=0, RestoredMask=0;
    OK &= LinkCatalog(P,S.Map,InitialCode,InitialMask) && InitialCode && InitialMask;
    Algo::Reverse(S.Props);
    OK &= !LinkCatalog(P,S.Map,RestoredCode,RestoredMask);
    for(int32 Pass=0;Pass<2;++Pass)
    {
        OK &= RestoreObjects(P,Changed,true) && S.Vault.Door==.5f && !S.Vault.Claimed &&
            CheckShape(S.Lock.Get(),true) && CheckShape(S.LockGuard.Get(),true,true) && CheckShape(S.Ceiling.Get(),true);
        for(const auto& Obj:S.Props) OK &= CheckProp(Obj,false);
        for(const auto& Grid:S.Plates) OK &= Grid.Pad.T==.75f && Grid.Pad.Phase==FPad::EPhase::Charge;
    }
    // Distinct HP values in the original set must bind by ID after reversal.
    OK &= RestoreObjects(P,Original,true);
    Algo::Reverse(S.Props);
    OK &= LinkCatalog(P,S.Map,RestoredCode,RestoredMask) && InitialCode==RestoredCode && InitialMask==RestoredMask;
    for(const auto& Obj:S.Props) OK &= CheckProp(Obj,true) && Obj.HP==Specs[Obj.Kind].Health;
    OK &= P.PendingSounds.Num()==Sounds && Award==Supplies() && Life==P.PilotGear->Life && S.Vault.Scan==0;
    OK &= !FVault{0,1,0,false}.Valid() && !FVault{1,1,.1f,false}.Valid() &&
        !FPad{FPad::EPhase::Surge,FPad::SurgeTime,true}.Valid();
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_WORLD_RESTORE %s map=%d props=%d plates=%d view=%d"),
        OK?TEXT("PASS"):TEXT("FAIL"),S.Map,S.Props.Num(),S.Plates.Num(),int32(P.HasMissionView()));
    return OK;
}

bool FFrontierWorld::VerifyBlast(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    if(!P.bCheckRun || !P.HasMissionAuthority()) return false;
    // Test both tank types, the same cover in either order, and a delayed
    // second impact. The original state and mission geometry are untouched.
    TGuardValue<TSharedPtr<FFrontierEnvironment>> Local(State,MakeShared<FFrontierEnvironment>());
    TGuardValue<bool> NoPresentation(P.bMissionView,false);
    auto& Items=State->Props;
    const FVector Original=P.GetActorLocation();
    const FVector Centre=Original.GridSnap(1.)+FVector(0,0,30000);
    for (const FVector Offset:{FVector::ZeroVector,FVector(160,0,0),FVector(325,0,0),FVector(-845,0,0),FVector(0,325,0)})
    {
        auto* Hull=NewObject<UBoxComponent>(P.Shared.Get());
        Hull->SetGenerateOverlapEvents(false);
        Hull->SetCollisionResponseToAllChannels(ECR_Ignore);
        Hull->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Hull->InitBoxExtent(FVector(60));
        Hull->SetWorldLocation(Centre+Offset);
        Hull->RegisterComponent();
        Items.AddDefaulted_GetRef().Hull=Hull;
    }
    // Keep an overprovisioned test pilot and target alive to measure the
    // damage itself. The test lane cannot affect saves or grant MVP credit.
    TGuardValue<float> Health(P.PilotGear->Life,1000.f),Hurt(P.Hurt,0.f),Truce(P.Shared->Patrol.Truce,0.f);
    TGuardValue<int32> NoCredit(P.Shared->AttackAccount,INDEX_NONE);
    const auto OffsetToChest=Original-P.Feet()-FVector(0,0,100);
    const float Taken=500.f*(1.f-.01f*P.Campaign.Classes[P.RoleIndex].Armor);
    auto& Guards=P.Shared->Patrol.Guards;
    auto& Agents=P.Shared->Field.Agents;
    const int32 Target=P.Shared->bShip?Guards.AddDefaulted():Agents.AddDefaulted();
    const FVector Location=Centre+FVector(440,-440,-100);
    if(P.Shared->bShip)
    {
        auto& G=Guards[Target];
        G.Post.Id=25;
        G.Post.Sector=P.SectorIndex();
        G.Location=Location;
        G.MaxHP=1000.f;
    }
    else
    {
        auto& A=Agents[Target];
        A.Id=25;
        A.Visible=true;
        A.Feet=Location;
    }
    float& TargetHP=P.Shared->bShip?Guards[Target].HP.Life:Agents[Target].HP;
    bool OK=true;
    for (int32 Kind:{0,1})
    for (int32 Pass:{0,1})
    {
        const double Radius=Kind==0?770.:920.;
        P.SetActorLocation(Centre+OffsetToChest-FVector(0,Radius+Pass,0),false,nullptr,ETeleportType::TeleportPhysics);
        TargetHP=P.PilotGear->Life=1000.f;
        const int32 Wall=Pass?2:1,Behind=Pass?1:2;
        if(Pass) Items.Swap(1,2);
        for(int32 I=0;I<Items.Num();++I)
        {
            auto& Obj=Items[I];
            Obj.Kind=I==0?Kind:I==4?1-Kind:2;
            Obj.SetHealth(float(Specs[Obj.Kind].Health));
        }
        const auto* Barrel=Items[0].Hull.Get();
        Impact(P,Centre,50.f,Barrel,true);
        OK &= Items[0].HP==50.f;
        Impact(P,Centre,50.f,Barrel,false);
        OK &= Items[0].HP==0.f && !Barrel->IsQueryCollisionEnabled() && Items[Wall].HP==0.f &&
              Items[Behind].HP==65.f && Items[3].HP==(Kind==0?65.f:0.f);
        // Removing the cover exposed the rear crate. A second explosion
        // from the already destroyed tank would now destroy this crate.
        Impact(P,Centre,50.f,Barrel,false);
        OK &= Items[Behind].HP==65.f && Items[4].HP==50.f && TargetHP==500.f &&
            FMath::IsNearlyEqual(P.PilotGear->Life,Pass?1000.f:1000.f-Taken,.01f);

        // Repeat on host collision geometry. The fifth item is the other
        // type of barrel, deliberately placed inside the rupture radius.
        for(auto& Obj:Items) Obj.SetHealth(float(Specs[Obj.Kind].Health));
        float Volley[LinkSlots]={50.f};
        int32 Ruptures=0;
        const auto CheckRupture=[&](FVector Point,const FSpec& Spec)
        {
            ++Ruptures;
            OK &= Point.Equals(Centre,.01) && Spec.Radius==Radius && Spec.BlastPower==500.f;
        };
        const uint64 Lost=1u|(1u<<Wall)|(Kind==1?8u:0u);
        OK &= LinkDamage(Volley,CheckRupture)==Lost && LinkDamage(Volley,CheckRupture)==0 &&
            Ruptures==1 && Items[4].HP==50.f && Items[Behind].HP==65.f;
        if(Pass) Items.Swap(1,2);
    }
    if(P.Shared->bShip) Guards.SetNum(Target,EAllowShrinking::No);
    else Agents.SetNum(Target,EAllowShrinking::No);
    P.SetActorLocation(Original,false,nullptr,ETeleportType::TeleportPhysics);
    OK &= P.GetActorLocation().Equals(Original,.01);
    for(auto& Obj:Items) Obj.Hull->DestroyComponent();
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_BLAST %s map=%d cases=4 radius=770/920 damage=500 pilot=1 enemy=1 link=1 chain=0"),
        OK?TEXT("PASS"):TEXT("FAIL"),P.Shared->MapId);
    return OK;
}

bool FFrontierWorld::DamageProbe(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    if(!State || !State->HasVault) return false;
    auto& S=*State;
    const FDamageSample Sample(S);
    if(!Sample.Partial || !Sample.Partial->Hull.IsValid()) return false;
    Impact(P,Sample.Partial->Hull->GetComponentLocation(),.75f,Sample.Partial->Hull.Get(),false);
    for(const auto* Obj:Sample.Destroy)
    {
        if(!Obj->Hull.IsValid()) return false;
        if(Obj->HP>0) Impact(P,Obj->Hull->GetComponentLocation(),Obj->HP,Obj->Hull.Get(),false);
    }
    S.Vault.Tick(1,-333,0,0);
    S.Vault.Tick(.8f,0,0,0);
    if(!S.Vault.Tick(.1f,0,0,0)) return false;
    S.Vault.Tick(.5f,0,0,0);
    S.SyncChamber();
    for(auto& Grid:S.Plates)
        for(int32 SampleStep=0;SampleStep<21;++SampleStep) Grid.Pad.Tick(.0625f,0,0,0);
    return CheckDamageProbe();
}

bool FFrontierWorld::CheckDamageProbe() const
{
    using namespace FrontierWeather;
    if(!State || !State->HasVault) return false;
    const auto& S=*State;
    const FDamageSample Sample(S);
    if(!Sample.Partial || Sample.Partial->HP!=Specs[Sample.Partial->Kind].Health-.75f ||
       !CheckProp(*Sample.Partial,true)) return false;
    for(const auto* Obj:Sample.Destroy) if(!CheckProp(*Obj,false)) return false;
    for(const auto& Grid:S.Plates)
    {
        auto Pad=Grid.Pad;
        if(!Pad.Spent || Pad.Phase!=FPad::EPhase::Surge || Pad.T!=.0625f || Pad.Tick(.025f,0,0,0)) return false;
    }
    auto Vault=S.Vault;
    return Vault.Claimed && Vault.Door==1 && Vault.Loot==.31f && !Vault.Tick(.1f,0,0,0) &&
        Vault.Award(S.Map)==8+2*S.Map && CheckShape(S.Lock.Get(),false) && CheckShape(S.LockGuard.Get(),false,true) &&
        CheckShape(S.Ceiling.Get(),false) && (!S.Cores.IsValid() || S.Cores->IsVisible());
}

void FFrontierWorld::VerifyRescue(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    if(!P.bCheckRun || !P.Career || !P.Preferences) return;
    if(!State) Begin(P);
    auto& S=*State;
    bool OK=P.Preferences->bAutoAim && P.Career->RecordEvacuation(P.RoleIndex,1,0,S.Map);
    for(int32 N=0;N<32 && (P.Career->Kits(0)<1 || P.Career->Kits(1)<1 || P.Career->Kits(2)<1);++N)
        OK &= P.Career->RecordEvacuation(P.RoleIndex,1,0,S.Map);
    const float Max=P.Campaign.Classes[P.RoleIndex].HP;
    {
        TGuardValue<bool> Allow(P.bCheckRun,false),Training(P.bPractice,false),Open(P.Deck.bOpen,false),
            Pause(P.Deck.bPaused,false),Block(P.Deck.bSuppressFire,false);
        for(int I=0;I<3;++I)
        {
            const auto Before=P.Career->Kits(I);
            P.PilotGear->Life=Max;
            P.UseFirstAid(I);
            P.PilotGear->Life=0;
            P.UseFirstAid(I);
            P.PilotGear->Life=.1f*Max;
            P.Deck.bPaused=true; P.UseFirstAid(I); P.Deck.bPaused=false;
            OK &= P.Career->Kits(I)==Before && P.PilotGear->Life==.1f*Max;
            P.UseFirstAid(I);
            OK &= P.Career->Kits(I)==Before-1 && FMath::Abs(P.PilotGear->Life-Max*(I==2?.9f:.6f))<.01f;
        }
    }
    P.PilotGear->Life=Max;
    int32 Seen=0,Removed=0,Types=0;
    // Both variants must have the same gates and hazards. A viewless run
    // must not accidentally build a visual proxy to satisfy a physics test.
    OK &= S.HasVault && S.Lock.IsValid() && S.Ceiling.IsValid() && S.Door.IsValid()==P.HasMissionView();
    OK &= S.Plates.Num()==((S.Map>=6 && S.Map<=10)?2:0);
    for (const auto& Plate:S.Plates) OK &= Plate.Grid.IsValid()==P.HasMissionView();
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierBeltQA),false,&P);
    // Rays must stop at an ordinary bulkhead without consuming a prop slot.
    double Limit=400.;
    bool LinkOK=LinkBlock(P,S.Room.TransformPosition({0,0,168}),S.Room.TransformPosition({340,0,168}),
                          Limit)==INDEX_NONE && Limit>0. && Limit<340.;
    int32 Linked=0,Blasts=0;
    uint64 Tested=0;
    // Trace an actual surface, not the box centre. First try all sides to
    // account for adjacent walls. Break non-explosives before testing blasts.
    for(int Kind=4;Kind>=0;--Kind)
    for(auto& Obj:S.Props)
    {
        if(Obj.Kind!=Kind || !Obj.Hull.IsValid()) continue;
        const auto At=Obj.Hull->GetComponentLocation();
        const auto Radius=Obj.Hull->GetUnscaledBoxExtent();
        bool Found=false;
        FHitResult Hit;
        for(auto Axis:{FVector::ForwardVector,FVector::RightVector,-FVector::ForwardVector,-FVector::RightVector,FVector::UpVector})
        {
            if(TraceSight(*P.GetWorld(),Hit,At+Obj.Hull->GetComponentQuat().RotateVector(Axis*(Radius+FVector(75))),
                At,Params) && Hit.GetComponent()==Obj.Hull.Get() && !Hit.bStartPenetrating) { Found=true; break; }
        }
        if(!Found) continue;
        ++Seen;
        const float Before=Obj.HP;
        // Exercise the real slot, collider, host FX and client mask on every
        // site. As in the solo case the non-explosive neighbours go first.
        const int32 Slot=int32(&Obj-S.Props.GetData());
        const uint64 Bit=uint64(1)<<Slot;
        Limit=FVector::Dist(Hit.TraceStart,At);
        LinkOK &= LinkBlock(P,Hit.TraceStart,At,Limit)==Slot && FMath::Abs(Limit-Hit.Distance)<.1;
        float Volley[LinkSlots]={};
        const int32 PriorBlasts=Blasts;
        const auto Blast=[&](FVector Point,const FSpec& Spec)
        {
            ++Blasts;
            LinkOK &= Point.Equals(At,.1) && Spec.Radius==(Kind==0?770:920) && Spec.BlastPower==500.f;
        };
        Volley[Slot]=1.f;
        LinkOK &= LinkDamage(Volley,Blast)==0 && Obj.HP==Before-1.f && Blasts==PriorBlasts;
        Volley[Slot]=Before;
        LinkOK &= LinkDamage(Volley,Blast)==Bit && CheckProp(Obj,false);
        LinkOK &= LinkDamage(Volley,Blast)==0 && Blasts==PriorBlasts+int32(Specs[Kind].Radius>0);
        LinkBroken(P,Bit); // listen host already has zero HP
        LinkOK &= (S.LinkPresented&Bit)!=0;
        Obj.SetHealth(Before);
        S.LinkPresented&=~Bit;
        LinkBroken(P,Bit); // remote view still has full HP
        LinkOK &= CheckProp(Obj,false) && (S.LinkPresented&Bit)!=0;
        Obj.SetHealth(Before);
        LinkBroken(P,Bit); // duplicate must have no further side effects
        LinkOK &= CheckProp(Obj,true) && Obj.HP==Before;
        Tested|=Bit;
        ++Linked;
        Impact(P,Hit.ImpactPoint,1,nullptr,false);
        Impact(P,Hit.ImpactPoint,1,Hit.GetComponent(),true);
        OK &= Obj.HP==Before;
        Impact(P,Hit.ImpactPoint,1,Hit.GetComponent(),false);
        OK &= Obj.HP==Before-1 && (P.HasMissionView() ? Obj.Skin.IsValid() && Obj.Skin->IsVisible() : !Obj.Skin.IsValid());
        Impact(P,Hit.ImpactPoint,Before,Hit.GetComponent(),false);
        if(Obj.HP<=0 && (!Obj.Skin.IsValid() || !Obj.Skin->IsVisible()) &&
           Obj.Hull->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
           (!Obj.Guard.IsValid() || Obj.Guard->GetCollisionEnabled()==ECollisionEnabled::NoCollision))
        {
            ++Removed; Types|=1<<Kind;
        }
    }
    LinkOK &= Linked==S.Props.Num() && Tested==S.LinkPresented && Blasts>0;
    S.LinkPresented=0;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LINK_PROPS %s map=%d tested=%d blasts=%d view=%d"),
        LinkOK?TEXT("PASS"):TEXT("FAIL"),S.Map,Linked,Blasts,int32(P.HasMissionView()));
    OK &= LinkOK && Removed==S.Props.Num() && Types==31;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_RESCUE %s map=%d role=%d props=%d visible=%d cleared=%d types=%d"),
        OK?TEXT("PASS"):TEXT("FAIL"),S.Map,P.RoleIndex,S.Props.Num(),Seen,Removed,Types);
}
#endif

void FFrontierEnvironment::Atmosphere(FVector Hero,int32 Quality)
{
    using namespace FrontierWeather;
    const auto& Look=Looks[int(Clock.Sky)];
    if(Clock.Dip>0 || LastDip>0)
    {
        const float Pulse=.63f+.37f*FMath::Cos((Clock.Time-Clock.Failure-.86f)*2*PI/1.275f);
        for(const auto& Sun:Suns)if(Sun.Light.IsValid())
            Sun.Light->SetIntensity(Sun.Base*(1-.79f*Clock.Dip));
        if(Alarm.IsValid())
        {
            Alarm->SetWorldLocation(Hero+FVector(130,-68,242));
            Alarm->SetIntensity(Clock.Dip*Pulse*116);
        }
        LastDip=Clock.Dip;
    }
    if(Clock.Fog<=0 && LastFog<=0)return;
    LastFog=Clock.Fog;
    if(Haze.IsValid())Haze->SetFogDensity(Density+.049f*Clock.Fog);
    if(!Particles.IsValid())return;
    if(Clock.Fog<=0)
    {
        Particles->ClearInstances();
#if PLATFORM_ANDROID
        LastGrainUpdate=-1.f;
#endif
        return;
    }
    // A fixed world-space lattice wraps at the edges of a moving volume.
    // Walking, turning, switching cameras or pausing never drags the grains.
#if PLATFORM_ANDROID
    // Only the two reduced tiers sample decorative grains at 30 Hz.
    // Fog, visibility, warning sounds and gameplay continue on every tick.
    const int32 N=Quality>=2?96+FMath::Clamp(Quality,0,3)*96:64+FMath::Clamp(Quality,0,1)*32;
    if(Quality<2 && Clock.Time-LastGrainUpdate<.033f && Particles->GetInstanceCount()==N)return;
    LastGrainUpdate=Clock.Time;
#else
    const int32 N=96+FMath::Clamp(Quality,0,3)*96;
#endif
    Grains.Reset(N);
    const bool Rain=Clock.Sky==EClimate::Rain;
    const FQuat Angle=Look.Velocity.Rotation().Quaternion();
    const auto Wrap=[](double V,double Len){return V-Len*FMath::FloorToDouble(V/Len);};
    for(int32 I=0;I<N;++I)
    {
        const double Scale=(.75+.047*(I%11))*Clock.Fog;
        FVector V=Look.Velocity*(Clock.Time*(.82+.03*(I%13)))+FVector(I*641,I*1237,I*83)-Hero;
        V.X=Wrap(V.X,3300)-1650;
        V.Y=Wrap(V.Y,3300)-1650;
        V.Z=Wrap(V.Z,1060)+10;
        if(!Rain)V.Y+=FMath::Sin(double(Clock.Time)*2+I)*31;
        const FVector Size=Rain?FVector(.54,.022,.022):FVector(.055,.041,.039);
        Grains.Emplace(Angle,Hero+V,Size*Scale);
    }
    if(Particles->GetInstanceCount()!=N)
    {
        Particles->ClearInstances();
        Particles->AddInstances(Grains,false,false,false);
    }
    else Particles->BatchUpdateInstancesTransforms(0,Grains,false,true,true);
}

int32 FFrontierWorld::Supplies() const
{
    return State ? State->Vault.Award(State->Map)+(State->Clock.Won?6:0):0;
}

bool FFrontierWorld::Shielded() const
{
    return State && State->Clock.Shield>0;
}

void FFrontierWorld::AdvanceEffects(AFrontierPilot& P,float Seconds,int32 Before,float Previous)
{
    using namespace FrontierWeather;
    auto& S=*State;
    const auto& C=S.Clock;
    const FVector Here=P.Feet();
    const bool En=P.Preferences->bEnglish;
    S.Notice-=Seconds;
    auto Say=[&](FString Msg){S.Message=MoveTemp(Msg); S.Notice=3.8f; P.PlayCue(TEXT("Uplink"));};
    if(C.Index!=Before)
    {
        if(C.Heal>0)P.PlayCue(TEXT("Medic"));
        else if(C.Shield>0)P.PlayCue(TEXT("Surge"));
        else P.PlayCue(TEXT("Uplink"));
    }
    if(C.Fog>0 && S.LastFog==0)P.PlayCue(TEXT("Vent"));
    if(C.Dip>.6f && C.Time>=S.AlarmAt)
    {
        P.PlayCue(TEXT("Warning"));
        S.AlarmAt=C.Time+2.55f;
    }
    if(S.Map>=2 && FrontierMissions::Playable(S.Map))SetMotor(*P.GetWorld(),C.Motor);
    if(Previous>0 && C.Deadline<=0)
    {
        if(C.Won)Say(En?TEXT("Bounty complete   +6 supplies"):TEXT("Zlecenie wykonane   +6 materiałów"));
        else Say(En?TEXT("Bounty expired"):TEXT("Upłynął czas zlecenia"));
    }
    S.Atmosphere(Here,P.Preferences->Quality);
    if(P.View)S.Fires.Update(P.View->GetComponentLocation(),Seconds,P.Preferences->Quality);
    S.Impacts.Select(P.RoleIndex,P.Shared->Debrief.Shots);
    S.Impacts.Advance(Seconds,P.Preferences->Quality);
    S.Incoming.Advance(Seconds);
    if(S.Marker.Age<1.f)S.Marker.Age+=Seconds;
    S.FadeBurst(Seconds);
    for(int32 I=S.Bursts.Num()-1;I>=0;--I)
    {
        S.Bursts[I].Age+=Seconds;
        if(S.Bursts[I].Age>.67f)S.Bursts.RemoveAtSwap(I);
    }

}

void FFrontierWorld::Tick(AFrontierPilot& P,float Seconds)
{
    using namespace FrontierWeather;
    if(Seconds<=0 || P.Shared->bCleared || (P.PilotGear->Life<=0 && P.CoopSize()<2))return;
    if(!State)Begin(P);
    auto& S=*State;
    auto& C=S.Clock;
    const FVector Here=P.Feet();
    const int32 Before=C.Index;
    const float Previous=C.Deadline;
    const float Aid=C.Tick(Seconds,P.Shared->Defeated.Num());
    if(Aid>0 && P.PilotGear->Life>0)P.PilotGear->Life=FMath::Min(P.PilotGear->Life+Aid,P.Campaign.Classes[P.RoleIndex].HP);
    const bool WithView=P.HasMissionView() && P.Preferences;
    if(WithView)AdvanceEffects(P,Seconds,Before,Previous);
    if(P.PilotGear->Life<=0)return; // The clock continues, a fallen pilot cannot loot.
    if(S.HasVault)
    {
        FVault& V=S.Vault;
        const FVector D=S.Room.InverseTransformPosition(Here);
        const float Last=V.Door;
        const float Loot=V.Loot;
        const bool Claimed=V.Tick(Seconds,D.X,D.Y,D.Z);
        if(V.Door!=Last || V.Loot!=Loot)
        {
            if(WithView && Last==0 && V.Door>0) P.PlayCue(TEXT("Gate"));
            S.SyncChamber();
        }
        if(Claimed && WithView)
        {
            const bool En=P.Preferences->bEnglish;
            S.Message=FString::Printf(TEXT("%s   +%d %s"),En?TEXT("Hidden cache"):TEXT("Ukryty schowek"),V.Award(S.Map),En?TEXT("supplies"):TEXT("materiałów"));
            S.Notice=3.8f;
            P.PlayCue(TEXT("Uplink"));
            P.PlayCue(TEXT("open_box"));
        }
    }

    for(auto& Grid:S.Plates)
    {
        if(P.PilotGear->Life<=0)break;
        const FVector D=Here-Grid.Centre;
        if(FMath::Abs(D.X)>6900){Grid.Pad={};continue;}
        const auto Old=Grid.Pad.Phase;
        if(Grid.Pad.Tick(Seconds,D.X,D.Y,D.Z))
        {
            const float HealthBefore=P.PilotGear->Life;
            P.Shared->Field.Damage(P,S.Map<8?7.f:S.Map<10?8.f:9.f);
            // The whole strip is live. A centred pulse avoids pointing the
            // player towards its middle when the damage came from below.
            if(P.PilotGear->Life<HealthBefore)ArmorHit(P,Here,HealthBefore-P.PilotGear->Life);
        }
        if(Old==FPad::EPhase::Idle && Grid.Pad.Phase==FPad::EPhase::Charge)P.PlayCue(TEXT("Warning"));
        if(Old==FPad::EPhase::Charge && Grid.Pad.Phase==FPad::EPhase::Surge)P.PlayCue(TEXT("Surge"));
    }
}

bool FFrontierWorld::Traces3D() const
{
    return State && State->Impacts.Ready();
}

void FFrontierWorld::Present(AFrontierPilot& P)
{
    if(!P.HasMissionView() || !State || !P.View || !State->Impacts.Ready())return;
    auto& Stage=State->Impacts.Weapon;
    const FVector Feet=P.Feet(), Muzzle=P.VisualMuzzle();
    // Shot traces are resolved before the current animation. Re-read the gun
    // after IK so flash and ejection track the weapon even in first person.
    const int32 Count=Stage.Triggers.Fire(P.Shared->Debrief.Shots);
    if(Count>0)
    {
        FVector Bore=P.FiringDirection();
        FVector Port=Muzzle-Bore*46.+P.GetActorRightVector()*5.;
        Stage.Outlet={};
        for(const auto& Layer:P.SuitRig.Layers)
        {
            if(Layer.Joint!=FrontierRig::Gun || !Layer.Piece.IsValid())continue;
            const auto& T=Layer.Piece->GetComponentTransform();
            Bore=T.GetRotation().GetAxisX();
            if(P.SuitRig.bReplacement)
            {
                const auto* Design=FrontierArsenal::Find(TCHAR_TO_UTF8(*P.Campaign.Classes[P.RoleIndex].Weapon));
                Stage.Outlet=FrontierDischarge::ModelOutlet(Design,T.GetRotation(),P.BarrelAngle);
            }
            Port=T.TransformPosition(FVector(P.RoleIndex==4?16.:9.,6.,P.SuitRig.BarrelTip.Z-1.6));
            break;
        }
        double Ground=Feet.Z;
        if(FrontierDischarge::Gear(P.RoleIndex).Eject)
        {
            // A single downward sample per trigger accounts for jumps, ramps
            // and upper levels. No per-particle traces or rigid body tick.
            FHitResult Landing;
            if(P.GetWorld()->LineTraceSingleByChannel(Landing,Feet+FVector(0,0,9),Feet-FVector(0,0,680),
               ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrontierSpentFloor),false,&P)))
                Ground=Landing.ImpactPoint.Z;
        }
        Stage.Discharge(Count,Muzzle+Stage.Outlet.Offset,Bore,Port,P.GetVelocity(),Ground);
    }
    if(Stage.Triggers.Activate(P.PilotGear->PowerLeft>0.f && P.PilotGear->Life>0.f))
    {
        Stage.Base=P.FieldAnchor;
        Stage.Cast=0.f;
    }
    State->Impacts.Render(FFrontierFrustum(*P.View),Muzzle,Feet,P.GetActorForwardVector(),P.bEyes);
#if WITH_DEV_AUTOMATION_TESTS
    if(P.bCheckRun && Count>0 && FParse::Param(FCommandLine::Get(),TEXT("FrontierFXProbe")))
    {
        const auto& Name=P.Campaign.Classes[P.RoleIndex].Weapon;
        const auto Shape=FrontierDischarge::ForWeapon(TCHAR_TO_UTF8(*Name),P.RoleIndex);
        const auto& Flashes=State->Impacts.Batch[Shape.Cold()?FrontierImpact::Ion:FrontierImpact::Hot].Transforms;
        bool OK=Stage.Role==P.RoleIndex && FrontierDischarge::Gear(Stage.Role).Ammo==Shape.Ammo &&
            Stage.Age==0.f && Stage.Origin.Equals(Muzzle+Stage.Outlet.Offset,.01) && Stage.Brass.IsEmpty()!=Shape.Eject &&
            !Flashes.IsEmpty() && Flashes[0].IsValid() && FVector::Dist(Flashes[0].GetLocation(),Muzzle)<30.;
        int32 Paths=0;
        for(const auto& Trace:State->Impacts.Traces)
        {
            if(Trace.External)continue;
            ++Paths;
            OK &= Shape.VisiblePath() && Trace.Profile.Ammo==Shape.Ammo;
        }
        if(P.RoleIndex==4 && P.SuitRig.bReplacement)OK &= FMath::Abs(Stage.Outlet.Offset.Size()-9.09)<.01;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_AMMO %s role=%d weapon=%s frame=%d triggers=%d paths=%d cases=%d fps=%d rotor_cm=%.2f"),
            OK?TEXT("PASS"):TEXT("FAIL"),P.RoleIndex,*Name,P.FrameIndex+1,Count,Paths,Stage.Brass.Num(),int32(P.bEyes),
            Stage.Outlet.Offset.Size());
    }
    if(P.bCheckRun && (P.FrameIndex==19 || P.FrameIndex==39 || P.FrameIndex==59)
       && FParse::Param(FCommandLine::Get(),TEXT("FrontierFXProbe")))
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_DISCHARGE role=%d frame=%d shots=%d active=%d cases=%d vapor=%d flash=%d"),
            Stage.Role,P.FrameIndex+1,Stage.Triggers.Rounds,int32(Stage.Cast<.6f),Stage.Brass.Num(),
            int32(Stage.Clouds.Sheet.IsValid() && Stage.Clouds.Sheet->IsVisible()),int32(Stage.Age<.05f));
    }
#endif
}

void FFrontierWorld::Contact(AFrontierPilot& P,const FVector& Point,const FVector& Direction,
                             double Floor,float ArmorBefore,float ArmorAfter,bool Defeated,bool Boss)
{
    if(!State)return;
    if(!P.HasMissionView() || !P.View || FFrontierFrustum(*P.View).Outside(Point))return;
    auto& Fx=State->Impacts;
    const bool Broken=ArmorBefore>0 && ArmorAfter<=0;
    const bool Plated=ArmorBefore>0;
    using FrontierCombatFX::EConfirm;
    State->Marker.Register(Point,Defeated?EConfirm::Defeat:Broken?EConfirm::Breach:
        Plated?EConfirm::Plate:EConfirm::Impact);
    if((Defeated && !Boss) || (Broken && !Defeated))
        Fx.Waves.Add(FVector(Point.X,Point.Y,Floor),Defeated?103.f:72.f,
            Defeated?FrontierCombatFX::EWave::Defeat:FrontierCombatFX::EWave::Breach,!Defeated);
    Fx.Spray(Point,Defeated ? Direction : -Direction,Floor+1.5,Plated,Defeated || Broken,
        false,Boss?1.32f:1.f);
    if(Broken && !Defeated)
        Fx.Spray(Point,-Direction,Floor+1.5,false,false,false,.77f);
    if(Defeated && Boss)
        Explosion(P,Point,235.f,true);
}

void FFrontierWorld::BossHit(AFrontierPilot& P,const FVector& Point,const FVector& Direction,
                            float Damage,float ArmorBefore)
{
    if(!P.HasMissionView())return;
    const bool Plated=ArmorBefore>0;
    const bool Broken=Plated && P.Shared->Duel.Armor<=0;
    if(P.Shared->MapId==16)
        P.Commander.RecoilFrom(Direction,Damage,Plated,Broken);
    else if(P.Shared->Field.Agents.IsValidIndex(P.Shared->Field.Leader))
        P.Shared->Field.Agents[P.Shared->Field.Leader].Figure.Recoil(Direction,Damage,Plated,Broken,P.Shared->Field.Timer);
    Contact(P,Point,Direction,P.BossPosition().Z,ArmorBefore,P.Shared->Duel.Armor,P.Shared->Duel.HP<=0,true);
}

void FFrontierWorld::ArmorHit(AFrontierPilot& P,const FVector& From,float Damage)
{
    if(!P.HasMissionView() || Damage<=0)return;
    const FVector Origin=P.Feet()+FVector(0,0,108);
    if(State)State->Incoming.Hit(From-Origin,Damage);
    const FVector Normal=(From-Origin).GetSafeNormal();
    const bool Lethal=P.PilotGear->Life<=0;
    if(Lethal)
    {
        DownSide=float(-FVector::DotProduct(Normal,P.GetActorRightVector()));
        DownImpulse=-Normal;
        DownForce=FrontierReaction::Force(Damage,false,false);
        const auto Feet=P.Feet();
        FHitResult Floor;
        if(P.GetWorld()->LineTraceSingleByChannel(Floor,Feet+FVector(0,0,8),Feet-FVector(0,0,530),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrontierDownFloor),false,&P)))
        {
            DownDistance=FMath::Max(0.,Feet.Z-Floor.ImpactPoint.Z);
            if(Floor.ImpactNormal.Z>.76)DownNormal=Floor.ImpactNormal;
        }
        if(State)State->Impacts.Waves.Add(Feet-FVector(0,0,DownDistance),132.f,FrontierCombatFX::EWave::Defeat,true);
    }
    if(!State)return;
    const FVector Point=Origin+Normal*41.;
    if(!P.View || FFrontierFrustum(*P.View).Outside(Point))return;
    // Debris from a mid-jump death must bounce on the same deck as the rig.
    State->Impacts.Spray(Point,Normal,P.Feet().Z+2.-DownDistance,Lethal || P.IncomingMultiplier()<1.f,
        Lethal,false,Lethal?1.18f:.69f);
}

void FFrontierWorld::Fall(AFrontierPilot& P,float Seconds)
{
    // Damage and the world simulation are frozen. Only the rig and transient
    // effects finish playing, and a retry is accepted from the very first frame.
    if(!P.HasMissionView() || DownAge>=FrontierRagdoll::Duration)return;
    const float Previous=DownAge;
    DownAge+=Seconds;
    P.Hurt=FMath::Max(0.f,P.Hurt-Seconds);
    P.Flash=0;
    P.UpdatePose(Seconds,{});
    if(!State || Previous>=1.35f)return;
    State->Incoming.Advance(Seconds);
    State->Impacts.Advance(Seconds,P.Preferences->Quality);
    State->FadeBurst(Seconds);
    Present(P);
}

void FFrontierWorld::ResetFeedback(AFrontierPilot& P)
{
    DownAge=DownSide=DownForce=0;
    DownImpulse=FVector::ZeroVector;
    DownNormal=FVector::UpVector;
    DownDistance=0;
    if(!State)return;
    if(!P.HasMissionView())return;
    State->Incoming={};
    State->Marker={};
    State->Bursts.Reset();
    State->BurstAge=1.f;
    if(State->Blast.IsValid())State->Blast->SetIntensity(0);
    auto& Fx=State->Impacts;
    Fx.Waves.Active.Reset();
    Fx.Weapon.Reset(P.Shared->Debrief.Shots);
    Fx.Sparks.Reset();
    Fx.Traces.Reset();
    Present(P);
}

void FFrontierWorld::Explosion(AFrontierPilot& P,const FVector& Centre,float Radius,bool Cold)
{
    if(!P.HasMissionView() || !State || !P.View || FFrontierFrustum(*P.View).Outside(Centre,Radius))return;
    auto& S=*State;
    const FLinearColor Hue=Cold?FLinearColor(.07f,.69f,1):FLinearColor(1,.31f,.04f);
    // A volley may resolve nine cells at the same instant. Give the first
    // visible impact the shared flash and fragments, then use sparks only.
    if(S.BurstAge<=0)
    {
        S.Impacts.Spray(Centre,FVector::UpVector,Centre.Z-92.,Cold,false,false,1.22f);
        return;
    }
    S.Impacts.Spray(Centre,FVector::UpVector,Centre.Z-92.,Cold,true,true,
        FMath::Clamp(Radius/340.f,.66f,1.3f));
    if(S.Impacts.Ready())
        S.Impacts.Waves.Add(Centre-FVector(0,0,92),Radius,FrontierCombatFX::EWave::Blast,Cold);
    else if(S.Bursts.Num()<6)S.Bursts.Add(FrontierWeather::FFragment{Centre,0,Radius,Hue});
    S.BurstAge=0;
    if(S.Blast.IsValid())
    {
        S.Blast->SetWorldLocation(Centre);
        S.Blast->SetLightColor(Hue);
        S.Blast->SetIntensity(440);
    }
}

void FFrontierWorld::Impact(AFrontierPilot& P,const FVector& Point,float Damage,const UPrimitiveComponent* First,bool ActorHit)
{
    using namespace FrontierWeather;
    if(!P.HasMissionAuthority() || &P.Shared->WorldFx!=this || !State || Point.ContainsNaN() ||
       !FMath::IsFinite(Damage) || Damage<=0)return;
    auto& S=*State;
    auto& Fx=S.Impacts;
    const bool WithView=P.HasMissionView() && P.View;
    // Both weapon mounts use the role's ammunition family. Skip even the
    // muzzle lookup for individual pellets and conventional hits.
    const auto Shape=FrontierDischarge::Gear(P.RoleIndex);
    if(WithView && !P.Shared->AttackAccount && Shape.VisiblePath())Fx.Shot(P.VisualMuzzle(),Point,Shape);
    if(First && !ActorHit) for(auto& Obj:S.Props)
    {
        // A coincident face or a nearer enemy must not damage the prop behind it.
        if(Obj.HP<=0 || Obj.Hull.Get()!=First)continue;
        Obj.HP-=Damage;
        P.PlayCue(TEXT("Hit"));
        if(Obj.HP>0)
        {
            if(WithView && !FFrontierFrustum(*P.View).Outside(Point))
                Fx.Spray(Point,-P.FiringDirection(),Obj.Hull->GetComponentLocation().Z-Specs[Obj.Kind].Height*.5,Obj.Kind==1,false,false);
            return;
        }
        const FVector Centre=Obj.Hull->GetComponentLocation();
        const FSpec& Spec=Specs[Obj.Kind];
        Obj.SetHealth(0);
        if(!Spec.Radius)
        {
            if(WithView && !FFrontierFrustum(*P.View).Outside(Centre))
                Fx.Spray(Centre,P.FiringDirection(),Centre.Z-Specs[Obj.Kind].Height*.5,Obj.Kind==4,true,false,1.3f);
            return;
        }
        Explosion(P,Centre,float(Spec.Radius),Obj.Kind==1);
        P.PlayCue(Obj.Kind==1?TEXT("OrbBurst"):TEXT("Wave"));
        // Snapshot who is exposed before dismantling any cover. Destruction
        // within this blast must not expose another target in the same blast
        // merely because an array was rebuilt in a different order.
        TArray<FContainer*,TInlineAllocator<8>> Exposed;
        for(auto& Other:S.Props)
        {
            if(Other.HP<=0 || !Other.Hull.IsValid() || Specs[Other.Kind].Radius)continue;
            const FVector At=Other.Hull->GetComponentLocation();
            if(!Spec.Reaches(FVector::DistSquared(Centre,At)))continue;
            FHitResult Cover;
            if(P.GetWorld()->LineTraceSingleByChannel(Cover,Centre,At,ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(FrontierBlastProp),false,&P)) &&
                Cover.GetComponent()!=Other.Hull.Get()) continue;
            Exposed.Add(&Other);
        }
        const FCollisionQueryParams BlastPath(SCENE_QUERY_STAT(FrontierBlastPath),false,&P);
        auto Near=[&](FVector Feet)
        {
            const FVector At=Feet+FVector(0,0,100);
            return Spec.Reaches(FVector::DistSquared(Centre,At)) &&
                !P.GetWorld()->LineTraceTestByChannel(Centre,At,ECC_Visibility,BlastPath);
        };
        const float LifeBefore=P.PilotGear->Life;
        const bool HitLead=Near(P.Feet());
        bool HitCrew[3]={};
        for (int32 I=1;I<P.CoopSize() && I<3;++I)
            HitCrew[I]=P.CoopAllyAlive(I) && Near(P.CoopAllyFeet(I));
        if(P.Shared->bShip)
        {
            TArray<FFrontierPatrol::FGuard*,TInlineAllocator<8>> Guards;
            for(auto& Guard:P.Shared->Patrol.Guards)
                if(Guard.Alive() && Guard.Post.Sector==P.SectorIndex() && Guard.Post.Sector!=4 && Near(Guard.Location))
                    Guards.Add(&Guard);
            for(auto* Target:Guards)
            {
                auto& Guard=*Target;
                const float PlateBefore=Guard.HP.Armor;
                if(WithView) Guard.Figure.Recoil(Guard.Location-Centre,Spec.BlastPower,Guard.HP.Armor>0,
                    Guard.HP.Armor>0 && Guard.HP.Armor<=Spec.BlastPower,P.Shared->Patrol.Time);
                P.Shared->Patrol.HitGuard(P,&Guard,Spec.BlastPower);
                Contact(P,Guard.Location+FVector(0,0,100),Guard.Location-Centre,
                    Guard.Location.Z,PlateBefore,Guard.HP.Armor,!Guard.Alive(),false);
            }
            if(HitLead)P.Shared->Patrol.Damage(P,Spec.BlastPower);
        }
        else
        {
            for(auto& Foe:P.Shared->Field.Agents)
            {
                if(Foe.Boss || !Foe.Visible || Foe.HP<=0 || !Near(Foe.Feet))continue;
                P.Shared->Field.HitAgent(P,Foe,Foe.Feet+FVector(0,0,100),Foe.Feet-Centre,Spec.BlastPower);
            }
            if(HitLead)P.Shared->Field.Damage(P,Spec.BlastPower);
        }
        for (int32 I=1;I<3;++I)
            if (HitCrew[I]) P.CoopAllyDamage(I,Spec.BlastPower);
        for(auto* Other:Exposed)
        {
            Other->SetHealth(Other->HP-Spec.BlastPower);
            if(Other->HP>0 || !WithView)continue;
            const FVector At=Other->Hull->GetComponentLocation();
            if(!FFrontierFrustum(*P.View).Outside(At))
                Fx.Spray(At,At-Centre,At.Z-Specs[Other->Kind].Height*.5,Obj.Kind==1,true,false,1.3f);
        }
        if(P.PilotGear->Life<LifeBefore)ArmorHit(P,Centre,LifeBefore-P.PilotGear->Life);
        return;
    }
    if(ActorHit || !WithView || !Fx.Ready() || FFrontierFrustum(*P.View).Outside(Point))return;
    // Range endpoints are not hits. Probe only the short, already clipped
    // segment at the end of the actual ray for a solid and its surface normal.
    FVector Origin=P.GetActorLocation()+FVector(0,0,25);
    bool Cold=Shape.Cold();
    if(P.Shared->AttackAccount>0)
        for(int32 I=1;I<P.CoopSize();++I)
        {
            const auto& Ally=P.Shared->Crew.Seat[I];
            if(Ally.Id!=P.Shared->AttackAccount)continue;
            Origin=Ally.At+FVector(0,0,120);
            Cold=FrontierDischarge::Gear(Ally.Role).Cold();
            break;
        }
    const FVector Approach=(Point-Origin).GetSafeNormal();
    if(Approach.IsNearlyZero())return;
    FHitResult Hit;
    if(!P.GetWorld()->LineTraceSingleByChannel(Hit,Point-Approach*6.,Point+Approach*1.,
        ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrontierImpactNormal),false,&P)) ||
        Hit.bStartPenetrating || FVector::DistSquared(Hit.ImpactPoint,Point)>.25)return;
    Fx.Scorch(Hit,Damage);
    const FVector N=Hit.ImpactNormal;
    const FVector Reflection=Approach-2.*FVector::DotProduct(N,Approach)*N;
    Fx.Spray(Hit.ImpactPoint+N,N+Reflection*.75,N.Z>.7?Point.Z:Point.Z-128.,Cold,false,false);
}

void FFrontierWorld::Feedback(const AFrontierPilot& P,AFrontierHUD& Hud,float Scale) const
{
    using namespace FrontierCombatFX;
    if(!State || !P.View || !Hud.Canvas || P.Shared->bCleared)return;
    const auto& FeedbackState=State->Incoming;
    const double W=Hud.Canvas->SizeX,H=Hud.Canvas->SizeY;
    const FVector2D Centre(W*.5,H*.5);
    auto Line=[&](FVector2D A,FVector2D B,FLinearColor Color,float Width)
    {
        Hud.DrawLine(A.X,A.Y,B.X,B.Y,Color,Width*Scale);
    };
    const FVector Right=P.View->GetRightVector().GetSafeNormal2D();
    for(const FBearing& B:FeedbackState.Arcs)
    {
        if(!B.Active())continue;
        const auto Axis=B.Screen(Right);
        const FVector2D Tangent(-Axis.Y,Axis.X);
        const float Alpha=B.Alpha();
        const float Flash=1.f-FrontierReaction::Smooth(B.Age/.23f);
        const double Radius=(125.+Flash*13.)*Scale;
        const double Width=.17+.065*B.Force;
        const FLinearColor Shadow(.025f,.003f,.006f,.88f*Alpha);
        const FLinearColor Red(1.f,.055f+.09f*Flash,.015f,Alpha);
        const FLinearColor Peach(1.f,.54f+.34f*Flash,.24f+.35f*Flash,Alpha);
        // Three segments on either side leave a narrow notch at the apex.
        // The tall centre chevron remains readable over hot explosions.
        for(double Sign:{-1.,1.})
        {
            const FVector2D Wing=Tangent*Sign;
            auto Edge=[&](double T)
            {
                const double U=.05+T*Width;
                return Centre+Radius*((1.-.5*U*U)*Axis+Wing*U);
            };
            const FVector2D Side=Centre+Axis*(Radius-3.*Scale)+Wing*(10.*Scale);
            const FVector2D Tip=Centre+Axis*(Radius+8.*Scale);
            Line(Side,Tip,Shadow,7.f);
            Line(Side,Tip,Peach,3.8f);
            for(int32 I=0;I<3;++I)
            {
                const FVector2D A=Edge(I/3.),D=Edge((I+1)/3.);
                const float Weight=6.f-I*1.6f+2.f*B.Force;
                Line(A,D,Shadow,Weight+2.6f);
                Line(A,D,Red,Weight);
            }
        }
    }
    if(FeedbackState.Underfoot<.54f)
    {
        const float T=FeedbackState.Underfoot/.54f;
        const double R=(42.+T*22.)*Scale;
        for(const FVector2D V:{FVector2D(0,-1),FVector2D(1,0),FVector2D(0,1),FVector2D(-1,0)})
        {
            const FVector2D Arm(-V.Y*10.*Scale,V.X*10.*Scale), Mid=Centre+V*R;
            Line(Mid-Arm,Mid+Arm,{.05f,.015f,.002f,1-T},6.f);
            Line(Mid-Arm,Mid+Arm,{1,.22f,.01f,1-T},3.f);
        }
    }
    const auto& M=State->Marker;
    if(P.PilotGear->Life<=0 || M.Age>=M.Duration())return;
        const FVector At=Hud.ProjectScene(M.Point);
    if(At.Z<=0 || At.X<0 || At.X>W || At.Y<0 || At.Y>H)return;
    const float T=M.Age/M.Duration(), Alpha=1.f-FrontierReaction::Smooth(T);
    const bool Strong=M.Kind>=EConfirm::Breach;
    const FLinearColor Ink(.01f,.018f,.035f,.9f*Alpha);
    const FLinearColor Tint=M.Kind==EConfirm::Defeat?FLinearColor(1.f,.09f,.04f,Alpha):
        M.Kind==EConfirm::Breach?FLinearColor(1.f,.7f,.06f,Alpha):
        M.Kind==EConfirm::Plate?FLinearColor(.07f,.86f,1.f,Alpha):FLinearColor(1.f,1.f,1.f,Alpha);
    const FVector2D Pivot(At.X,At.Y);
    const double Gap=4.5+T*(Strong?7.:3.);
    for(double X:{-1.,1.})for(double Y:{-1.,1.})
    {
        const FVector2D V(X*Scale,Y*Scale);
        const auto A=Pivot+V*Gap,D=Pivot+V*(Gap+(Strong?7.:4.));
        Line(A,D,Ink,Strong?5.8f:4.f);
        Line(A,D,Tint,Strong?3.5f:2.f);
        if(Strong)
        {
            const FVector2D End=D-FVector2D(5.*V.X,0);
            Line(D,End,Ink,4.f);
            Line(D,End,Tint,2.f);
        }
    }
}

void FFrontierWorld::Draw(AFrontierPilot& P,AFrontierHUD& Hud) const
{
    using namespace FrontierWeather;
    if(!State || !P.Preferences || !Hud.Canvas || !GEngine)return;
    const auto& S=*State;
    const auto& C=S.Clock;
    const bool En=P.Preferences->bEnglish;
    const auto& Sky=Looks[int(C.Sky)];
    const FVector Here=P.Feet();
    const float W=float(Hud.Canvas->SizeX),H=float(Hud.Canvas->SizeY);
    const FLinearColor Aqua(.14f,.89f,1);
    const FLinearColor Gold(1,.69f,.12f);
    // Expose one destructible under the player's actual sight, without adding
    // objects to enemy acquisition or tracking unrelated containers on the HUD.
    if(P.AimBody==INDEX_NONE && P.PilotGear->Life>0 && !P.Shared->bCleared && !P.PilotGear->PilotMotion.Dodging() && !P.IsRushing())
    {
        const auto* First=P.AimSurface.Get();
        const auto& Point=P.SightPoint();
        if(First && Point.Equals(P.AimEnd,.1)) for(const auto& Box:S.Props)
        {
            if(Box.HP<=0 || Box.Hull.Get()!=First)continue;
            const auto XY=Hud.ProjectScene(Point);
            const float U=FMath::Min(W/1280.f,H/720.f);
            if(XY.Z<=0 || XY.X<78*U || XY.X>W-78*U || XY.Y<165*U || XY.Y>H-135*U)break;
            const auto& Spec=Specs[Box.Kind];
            const bool Tank=Spec.Radius>0;
            const bool Danger=Spec.Reaches(FVector::DistSquared(Box.Hull->GetComponentLocation(),Here+FVector(0,0,100)));
            const auto Tint=Danger?FLinearColor(1.f,.13f,.06f):Tank && Box.Kind==1?Aqua:Gold;
            const float Side=FMath::Clamp(Box.HP/Specs[Box.Kind].Health,0.f,1.f);
            if(Tank)
            {
                const FString Info=FString::Printf(TEXT("%s%s  %.1f m"),Danger?TEXT("!  "):TEXT(""),
                    Box.Kind==1?(En?TEXT("PLASMA"):TEXT("PLAZMA")):(En?TEXT("FUEL"):TEXT("PALIWO")),Spec.Radius*.01);
                Hud.DrawRect(FLinearColor(.006f,.013f,.02f,.88f),XY.X-74*U,XY.Y-64*U,148*U,22*U);
                FrontierDeck::DrawCaption(*Hud.Canvas,Info,FVector2D(XY.X,XY.Y-53*U),140*U,14*U,Tint,.5f);
            }
            Hud.DrawRect(FLinearColor(.006f,.013f,.02f,.9f),XY.X-37*U,XY.Y-39*U,74*U,8*U);
            Hud.DrawRect(Tint,XY.X-35*U,XY.Y-37*U,70*U*Side,4*U);
            for(float Sign:{-1.f,1.f})
            {
                Hud.DrawLine(XY.X+Sign*17*U,XY.Y-7*U,XY.X+Sign*10*U,XY.Y,Tint,2*U);
                Hud.DrawLine(XY.X+Sign*17*U,XY.Y+7*U,XY.X+Sign*10*U,XY.Y,Tint,2*U);
            }
            break;
        }
    }
    if(C.Shield>0)Hud.Arc(Here+FVector(0,0,11),95,0,2*PI,Aqua);
    if(C.Heal>0)Hud.Arc(Here+FVector(0,0,9),66+36*FMath::Frac(C.Time),0,2*PI,{.16f,1,.43f});
    for(const auto& Burst:S.Bursts)
    {
        const float T=Burst.Age/.67f;
        FLinearColor Spark=Burst.Color;
        Spark.A=1-T;
        Hud.Arc(Burst.Centre,Burst.Radius*Ease(T),0,2*PI,Spark);
        for(int32 I=0;I<16;++I)
        {
            const double A=I*(2*PI/16);
            const FVector Offset=FVector(FMath::Cos(A),FMath::Sin(A),0)*Burst.Radius*(.5+.12*(I%5));
            const FVector Tip=Burst.Centre+Offset*T+FVector(0,0,T*(480.+47*(I%4)-675*T));
            Hud.GroundLine(Tip,Tip-Offset*.1,Spark,3.f);
        }
    }

    FString Label;
    FLinearColor Color=Aqua;
    if(S.Notice>0)Label=S.Message;
    else if(C.Deadline>0)
    {
        Label=FString::Printf(TEXT("%s   %d/3   ·   %d s   ·   +6 %s"),En?TEXT("Bounty"):TEXT("Zlecenie"),
            FMath::Clamp(P.Shared->Defeated.Num()-C.Kills,0,3),FMath::CeilToInt(C.Deadline-C.Time),En?TEXT("supplies"):TEXT("materiałów"));
        Color=Gold;
    }
    else if(C.Shield>0)Label=FString::Printf(TEXT("%s   %d s"),En?TEXT("Shield pulse"):TEXT("Impuls osłony"),FMath::CeilToInt(C.Shield));
    else if(C.Heal>0)Label=FString::Printf(TEXT("%s   ·   %d s"),En?TEXT("Medic drone   +4 HP/s"):TEXT("Dron medyczny   +4 PŻ/s"),FMath::CeilToInt(C.Heal));
    else if(C.Dip>.02f){Label=En?TEXT("Emergency power"):TEXT("Zasilanie awaryjne");Color=Gold;}
    else if(C.Fog>.02f){Label=En?Sky.English:Sky.Polish; Color=Sky.Hue;}

    if(S.HasVault && !S.Vault.Claimed)
    {
        const FVector D=S.Room.InverseTransformPosition(Here);
        if(D.SizeSquared()<700*700 && FMath::Abs(D.Z)<155)
        {
            Color=Aqua;
            if(S.Vault.Scan<1)
            {
                const FVector Marker=S.Room.TransformPosition({-333,0,9});
                Hud.Arc(Marker,95,0,2*PI*FMath::Max(.01f,S.Vault.Scan),Aqua);
                Label=S.Vault.Scan>0 ? FString::Printf(TEXT("%s   %d%%"),En?TEXT("Scanning"):TEXT("Skanowanie"),int32(S.Vault.Scan*100))
                    : (En?TEXT("Stand on the scanner"):TEXT("Stań na skanerze"));
            }
            else Label=En?TEXT("Enter the vault and approach the chest"):TEXT("Wejdź do schowka i podejdź do skrzyni");
        }
    }
    for(const auto& Grid:S.Plates)
    {
        const auto& Pad=Grid.Pad;
        const bool Surge=Pad.Phase==FPad::EPhase::Surge;
        if(!Surge && Pad.Phase!=FPad::EPhase::Charge)continue;
        Color=Surge?FLinearColor(1,.09f,.04f):Gold;
        const double Span=Surge?446.:446.*Pad.T/FPad::ChargeTime;
        for(double X:{-88.,0.,88.})
            Hud.GroundLine(Grid.Centre+FVector(X,-Span,12),Grid.Centre+FVector(X,Span,12),Color,Surge?8.f:4.f);
        if(Surge)
        {
            for(int32 K=-5;K<=5;++K)
                Hud.GroundLine(Grid.Centre+FVector(-78,K*77.,12),Grid.Centre+FVector(78,K*77.,110),Color,3);
        }
        if(FVector::Dist2D(Grid.Centre,Here)<1000)
            Label=En?TEXT("Pressure field   ·   Jump or roll"):TEXT("Pole naciskowe   ·   Skocz lub wykonaj unik");
    }
    if(Label.IsEmpty())return;
    UFont* Font=FrontierDeck::CaptionFont();
    const float Scale=FMath::Clamp(FMath::Min(W/1280.f,H/720.f),.65f,1.55f);
    const float TextScale=FrontierDeck::CaptionScale(Font,Scale);
    float TW=0,TH=0;
    Hud.GetTextSize(Label,TW,TH,Font,TextScale);
    const float X=(W-TW)*.5f,Y=H*.70f-TH*.5f;
    Hud.DrawRect(FLinearColor(.008f,.022f,.041f,.87f),X-13*Scale,Y-6*Scale,TW+26*Scale,TH+12*Scale);
    Hud.DrawRect(Color,X-13*Scale,Y-6*Scale,3*Scale,TH+12*Scale);
    Hud.DrawText(Label,Color,X,Y,Font,TextScale);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierAmmoVisualsTest,"Frontier.Data.AmmoVisuals",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierAmmoVisualsTest::RunTest(const FString&)
{
    using namespace FrontierDischarge;
    using FrontierImpact::FTrace;
    TArray<FTransform> Warm,Cool;
    const FJets Jets{Warm,Cool};
    int32 Families[9]={};
    for(const auto& Design:FrontierArsenal::Designs)
    {
        const auto Shape=ForWeapon(Design.Id,-1);
        const bool Beam=Design.Kind==7, Moving=Design.Kind==6 || Design.Kind==8;
        const bool Blue=Beam || Design.Kind==8;
        if(Design.Kind<0 || Design.Kind>=9)return false;
        ++Families[Design.Kind];
        bool OK=Shape.VisiblePath()==(Beam || Moving) && Shape.Cold()==Blue && Shape.Eject==(Design.Kind<=5);
        const auto Part=FrontierArms::PatternFor(Design.Kind,Design.Style);
        const auto Gun=FRotator(-15.,50.,23.).Quaternion();
        for(int32 Angle=0;Angle<360;Angle+=11)
        {
            const auto Outlet=ModelOutlet(&Design,Gun,float(Angle));
            const FVector Offset=Gun.UnrotateVector(Outlet.Offset);
            if(Design.Kind==5)
            {
                const FVector Local=FRotator(0,0,Angle).UnrotateVector(Offset);
                bool Aligned=false;
                for(int32 I=0;I<Part.front;++I)
                {
                    const auto Tube=FrontierArms::RotorPort(I,Part.front);
                    Aligned |= Local.Equals(FVector(0,Tube.y,Tube.z),.001);
                }
                OK &= Aligned && Offset.Z>=9.09*FMath::Cos(UE_DOUBLE_PI/Part.front)-.001;
            }
            else OK &= Offset.IsNearlyZero();
            if(Design.Kind<=4 && Part.brake==2)
            {
                Warm.Reset();
                Cool.Reset();
                MuzzleBurst(Jets,Shape,FVector::ZeroVector,Gun.GetAxisX(),1.f,0.f,true,2,Outlet);
                OK &= Warm.Num()==4 && Cool.IsEmpty() &&
                    Gun.UnrotateVector(Warm[2].GetLocation()).Y<0. && Gun.UnrotateVector(Warm[3].GetLocation()).Y>0.;
            }
            else OK &= Outlet.Side.IsNearlyZero();
            if(Design.Kind!=5)break;
        }
        for(bool External:{false,true})
        {
            const FVector Nozzle(100,50,150);
            const FVector Source=External?Nozzle:Nozzle+FVector(51,0,0);
            const FVector Muzzle=External?Nozzle-FVector(480,0,0):Nozzle;
            const FVector End=Nozzle+FVector(2000,0,0);
            FTrace Event{Source,End,0.f,FTrace::Duration(Shape,2000.,External),Shape,External};
            OK &= (Event.Life>0.f)==(External || Beam || Moving);
            for(float T:{0.f,.5f,1.f})
            {
                Warm.Reset();
                Cool.Reset();
                Event.Age=T*Event.Life;
                Event.Draw(Jets,Muzzle);
                const auto& Active=Blue?Cool:Warm;
                OK &= (Blue?Warm:Cool).IsEmpty();
                if(T==1.f || (!External && !Beam && !Moving))
                {
                    OK &= Active.IsEmpty();
                    continue;
                }
                OK &= !Active.IsEmpty();
                bool Spans=false, InFlight=false;
                for(const auto& Pose:Active)
                {
                    const double Length=Pose.GetScale3D().X*100.;
                    const double Travel=Pose.GetLocation().X-Nozzle.X;
                    OK &= Pose.IsValid() && Length>0.;
                    if(!Beam)OK &= Length<32.;
                    if(!Beam && !Moving)OK &= FMath::Abs(Travel)<32.;
                    Spans |= FMath::Abs(Length-2000.)<.1;
                    InFlight |= FMath::Abs(Travel-1000.)<24.;
                }
                OK &= Spans==Beam;
                if(Moving)OK &= InFlight==(T==.5f);
            }
        }
        TestTrue(FString::Printf(TEXT("Muzzle, path, expiry / %s"),UTF8_TO_TCHAR(Design.Id)),OK);
    }
    for(int32 N:Families)TestTrue(TEXT("Every catalogue family covered"),N>0);
    // At very close range the muzzle must not create invalid transforms.
    for(int32 Role=0;Role<FrontierStash::RoleCount;++Role)
        for(bool Eyes:{false,true})
        {
            Warm.Reset();
            Cool.Reset();
            const auto Shape=Gear(Role);
            MuzzleBurst(Jets,Shape,FVector::ZeroVector,FVector::UpVector,1.f,1.5f,Eyes,2);
            const auto& Active=Shape.Cold()?Cool:Warm;
            TestTrue(TEXT("Compact mobile muzzle"),Active.Num()>=2 && Active.Num()<=4);
            for(const auto& Pose:Active)
                TestTrue(TEXT("Finite gas core"),Pose.IsValid() && Pose.GetLocation().Size()<32.);
            Warm.Reset();
            Cool.Reset();
            FTrace Contact{FVector::ZeroVector,FVector::UpVector,0.f,.05f,Shape,true};
            Contact.Draw(Jets,FVector::ZeroVector);
            TestTrue(TEXT("No reverse path on a blocked muzzle"),Warm.IsEmpty() && Cool.IsEmpty());
        }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCombatFXTest,"Frontier.Data.CombatFX",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierCombatFXTest::RunTest(const FString&)
{
    using namespace FrontierCombatFX;
    FIndicators Ring;
    auto Count=[&]()
    {
        int32 Total=0;
        for(const auto& B:Ring.Arcs)Total+=B.Active()?1:0;
        return Total;
    };
    Ring.Hit(FVector(100,0,0),0.f);
    Ring.Hit(FVector(0,0,-108),5.f);
    TestTrue(TEXT("No false bearing for a dodge or damage from the floor"),Count()==0 && Ring.Underfoot==0.f);
    Ring.Hit(FVector(500,0,50),15.f);
    const auto& B=Ring.Arcs[0];
    for(double Pitch:{-55.,-12.,19.})
    {
        const auto Right=[&](double Yaw){return FRotator(Pitch,Yaw,0).Quaternion().GetAxisY().GetSafeNormal2D();};
        TestTrue(TEXT("Front"),B.Screen(Right(0)).Equals(FVector2D(0,-1),.001));
        TestTrue(TEXT("Rear"),B.Screen(Right(180)).Equals(FVector2D(0,1),.001));
        TestTrue(TEXT("Left"),B.Screen(Right(90)).Equals(FVector2D(-1,0),.001));
        TestTrue(TEXT("Right"),B.Screen(Right(-90)).Equals(FVector2D(1,0),.001));
    }
    Ring.Advance(.4f);
    Ring.Hit(FVector(500,20,0),100.f);
    TestTrue(TEXT("Burst merges, force capped"),Count()==1 && B.Age==0 && B.Force==1.f);
    for(int32 I=1;I<=7;++I)Ring.Hit(FRotator(0,45.*I,0).Vector()*300.,12.f);
    TestEqual(TEXT("Bounded directions"),Count(),4);
    Ring.Advance(.68f);
    TestTrue(TEXT("Flank fades"),B.Active() && B.Alpha()>0 && B.Alpha()<.5f);
    Ring.Advance(.25f);
    TestEqual(TEXT("Old directions expire"),Count(),0);
    FContact Marker;
    Marker.Register(FVector::ZeroVector,EConfirm::Defeat);
    Marker.Register(FVector::UpVector,EConfirm::Impact);
    TestTrue(TEXT("Keep the stronger confirmation"),Marker.Kind==EConfirm::Defeat && Marker.Point.IsZero());
    Marker.Age=.2f;
    Marker.Register(FVector::UpVector,EConfirm::Plate);
    TestTrue(TEXT("Next shot can replace it"),Marker.Kind==EConfirm::Plate && Marker.Age==0);
    FWaves Waves;
    Waves.Advance(0.f,3,true);
    Waves.Add(FVector::ZeroVector,440.f,EWave::Blast,true);
    for(int32 I=0;I<32;++I)Waves.Add(FVector(0,I,0),100.f,EWave::Defeat,false);
    TestEqual(TEXT("Mobile wave budget"),Waves.Active.Num(),2);
    TestTrue(TEXT("Primary survives a volley"),Waves.Active[0].Kind==EWave::Blast);
    Waves.Advance(.46f,3,true);
    TestEqual(TEXT("Only blast remains"),Waves.Active.Num(),1);
    Waves.Advance(.10f,3,true);
    TestTrue(TEXT("No lingering waves"),Waves.Active.IsEmpty());
    FrontierImpact::FPool Pool;
    for(const bool Cold:{true,false})
    {
        const auto Layer=Cold?FrontierImpact::Ion:FrontierImpact::Hot;
        const float WaveRadius=float(FrontierWeather::Specs[Cold?1:0].Radius);
        Pool.DrawWave({FVector(400,-10,5),WaveRadius,.14f,EWave::Blast,Cold});
        const auto& Instances=Pool.Batch[Layer].Transforms;
        TestEqual(TEXT("One rim and six jets"),Instances.Num(),18);
        TestTrue(TEXT("Expanding rim passes the old range"),Instances.Num()>0 &&
            Instances[0].GetLocation().X>400.+.5*WaveRadius);
        for(const auto& Pose:Instances)
            TestTrue(TEXT("Finite effect transforms"),Pose.IsValid() && Pose.GetScale3D().GetMin()>0.);
    }
    FrontierDischarge::FStage Stage;
    TArray<FTransform> Warm,Cool;
    const FrontierDischarge::FJets Beams{Warm,Cool};
    for(const bool Budget:{false,true})for(int32 Pilot=0;Pilot<6;++Pilot)
    {
        Stage.Mobile=Budget;
        Stage.Role=Pilot;
        Stage.Cast=FrontierDischarge::Gear(Pilot).Peak;
        Stage.Activate(Beams,FVector::ZeroVector,FVector::ForwardVector,false);
        TestTrue(TEXT("Class gesture creates geometry"),Warm.Num()+Cool.Num()>0);
        Warm.Reset();
        Cool.Reset();
        Stage.Discharge(1,FVector(100,0,150),FVector::ForwardVector,FVector(40,0,145),FVector::ZeroVector,0.);
        TestEqual(TEXT("One casing except sealed cells"),Stage.Brass.Num(),Pilot==3?0:1);
        Stage.Flash(Beams,false);
        TestTrue(TEXT("Muzzle responds to trigger"),Warm.Num()+Cool.Num()>0);
        Warm.Reset();
        Cool.Reset();
        Stage.Advance(3.f,0);
        TestTrue(TEXT("Spare slots recovered"),Stage.Brass.IsEmpty() && Stage.Clouds.Fumes.IsEmpty());
        Stage.Reset(0);
    }
    return true;
}
#endif
