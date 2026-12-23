#include "FrontierWorld.h"
#include "FrontierWorldRules.h"
#include "FrontierGame.h"
#include "FrontierGlyphs.h"
#include "FrontierColony.h"
#include "FrontierMenuSave.h"
#include "FrontierRigMesh.h"
#include "FrontierImpact.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierWeather
{
    struct FSite { int32 Map,Kind,X,Y,Z,Yaw; };
    static constexpr FSite Sites[]={
#include "FrontierWorldSites.inl"
    };
    struct FLook { FVector Velocity; FLinearColor Hue; const TCHAR* Polish; const TCHAR* English; };
    const FLook Looks[]={
        {{83,170,-35},{.79f,.84f,.67f},TEXT("Awaria filtrów"),TEXT("Filter failure")},
        {{130,500,-300},{.76f,.91f,1.f},TEXT("Śnieżyca"),TEXT("Blizzard")},
        {{-170,300,-1600},{.43f,.73f,1.f},TEXT("Ulewa"),TEXT("Downpour")},
        {{58,60,46},{.58f,1.f,.24f},TEXT("Chmura zarodników"),TEXT("Spore cloud")},
        {{240,750,-42},{1.f,.57f,.23f},TEXT("Burza piaskowa"),TEXT("Sandstorm")}
    };
    struct FContainer
    {
        TWeakObjectPtr<UStaticMeshComponent> Skin;
        TWeakObjectPtr<UBoxComponent> Hull;
        int32 Kind=0;
        float HP=0;
    };
    struct FSurge
    {
        FPad Pad;
        FVector Centre;
        TWeakObjectPtr<UStaticMeshComponent> Grid;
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
        if(Kind==EProp::Fuel || Kind==EProp::Plasma)
        {
            const uint32 Body=Index?0x225498:0xA72A20;
            const uint32 Band=Index?Ice:Amber;
            Art.Tube({0,0,1},{0,0,204},54,54,Body,16);
            Art.Tube({0,0,204},{0,0,219},54,29,Rim,16);
            Art.Tube({0,0,219},{0,0,225},21,21,Frame);
            for(double H:{3.,45.,152.,196.})
            {
                Art.Tube({0,0,H},{0,0,H+9},59,59,Frame,16);
                Art.Tube({0,0,H+8},{0,0,H+12},59,59,Band,16);
            }
            for(int32 I=0;I<4;++I)
            {
                const FRotator Rot(0,90*I,0);
                Art.Box(Rot.RotateVector({55,0,105}),{4,41,57},Trim,Rot);
                Art.Box(Rot.RotateVector({58,0,113}),{3,9,24},Frame,Rot);
                Art.Box(Rot.RotateVector({58,0,90}),{3,9,8},Frame,Rot);
            }
        }
        else if(Kind==EProp::Barricade)
        {
            Art.Box({0,0,74},{47,307,98},Frame);
            for(double Side:{-132.,132.}) Art.Box({0,Side,67},{75,28,134},Rim);
            for(double H:{35.,114.}) Art.Box({0,0,H},{56,319,11},Trim);
            for(int32 J=-3;J<=3;++J) Art.Box({0,35.*J,75},{51,15,67},Amber,{0,0,22});
        }
        else
        {
            const double Height=Specs[Index].Height;
            Art.Box({0,0,Height*.5},{152,152,Height-6},Kind==EProp::Module?0x364757:0x795644);
            for(double S:{-1.,1.}) for(double T:{-1.,1.})
                Art.Box({S*73,T*73,Height*.5},{18,18,Height},Frame);
            for(double H:{10.,Height-10.}) Art.Box({0,0,H},{164,164,17},Rim);
            for(int32 I=0;I<4;++I)
            {
                const FRotator Rot(0,90*I,0);
                for(double Y:{-48.,48.}) Art.Box(Rot.RotateVector({77,Y,Height*.5}),{8,12,Height-20},Frame,Rot);
                for(int32 J=0;J<6;++J) Art.Box(Rot.RotateVector({77,0,34.+J*(Height-84.)/6}),{7,69,6},Frame,Rot);
                Art.Box(Rot.RotateVector({78,0,Height-42.}),{6,51,10},Kind==EProp::Module?Ice:Amber,Rot);
            }
        }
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
            Skin->SetCastShadow(false);
#endif
            Skin->SetWorldLocationAndRotation(At,Yaw);
            Skin->SetCullDistance(9900);
            Skin->RegisterComponent();
            return Skin;
        }
        UBoxComponent* Solid(FVector At,FVector Size,FRotator Yaw)
        {
            auto* Box=NewObject<UBoxComponent>(Site);
            Box->SetCanEverAffectNavigation(false);
            Box->SetGenerateOverlapEvents(false);
            Box->SetBoxExtent(Size*.5);
            Box->SetWorldLocationAndRotation(At,Yaw);
            Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Box->RegisterComponent();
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
    FrontierImpact::FPool Impacts;
    FrontierWeather::FClock Clock;
    FrontierWeather::FVault Vault;
    TArray<FrontierWeather::FContainer> Props;
    TArray<FrontierWeather::FSun> Suns;
    TArray<FrontierWeather::FSurge> Plates;
    TArray<FrontierWeather::FFragment> Bursts;
    TWeakObjectPtr<UPointLightComponent> Alarm, Blast;
    TWeakObjectPtr<UStaticMeshComponent> Door,Lid,Cores,Roof;
    TWeakObjectPtr<UBoxComponent> Lock,Ceiling;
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
    void Chamber(FrontierWeather::FWorkshop& W);
    void Atmosphere(FVector Hero,int32 Quality);
};

void FFrontierEnvironment::Chamber(FrontierWeather::FWorkshop& W)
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
    const auto Yaw=Room.Rotator();
    auto At=[&](FVector V){return Room.TransformPosition(V);};
    Roof=W.Model(Canopy.Bake(W.Metal),At({0,0,301}),Yaw);
    Door=W.Model(Panel.Bake(W.Metal),At({-222,0,143}),Yaw);
    Lid=W.Model(Cover.Bake(W.Metal),At({165,0,79}),Yaw);
    Cores=W.Model(Cargo.Bake(W.Metal),At({115,0,69}),Yaw);
    if(Cores.IsValid()) Cores->SetVisibility(false);
    if(!W.Model(Body.Bake(W.Metal),Room.GetLocation(),Yaw) || !Door.IsValid())return;
    W.Solid(At({235,0,148}),{22,488,296},Yaw);
    for(double S:{-1.,1.})
    {
        W.Solid(At({0,S*236,148}),{470,24,296},Yaw);
        W.Solid(At({-222,S*193,148}),{20,86,296},Yaw);
    }
    W.Solid(At({116,0,45}),{88,150,90},Yaw);
    Lock=W.Solid(At({-222,0,143}),{17,300,286},Yaw);
    if(Roof.IsValid())Ceiling=W.Solid(At({0,0,301}),{480,489,12},Yaw);
    HasVault=true;
}

void FFrontierWorld::Begin(AFrontierPilot& P)
{
    using namespace FrontierWeather;
    State=MakeShared<FFrontierEnvironment>();
    auto& S=*State;
    S.Map=P.bShip?1:P.MapId;
    S.Clock.Init(S.Map,FPlatformTime::Cycles());
    UWorld* World=P.GetWorld();
    AActor* Site=World->SpawnActor<AActor>();
    if(!Site) return;
    auto* Root=NewObject<USceneComponent>(Site);
    Site->SetRootComponent(Root);
    Root->RegisterComponent();
    FWorkshop W{Site,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail"))};
    if(!W.Metal)return;
    UStaticMesh* Library[5]={};
    for(const FSite& Entry:Sites)
    {
        if(Entry.Map!=S.Map)continue;
        const FVector Base(Entry.X,Entry.Y,Entry.Z);
        const FRotator Yaw(0,Entry.Yaw,0);
        const int32 Kind=Entry.Kind;
        if(Kind<0)
        {
            S.Room=FTransform(Yaw,Base);
            S.Chamber(W);
            continue;
        }
        if(!Library[Kind])Library[Kind]=ContainerMesh(W.Metal,Kind);
        auto* Skin=W.Model(Library[Kind],Base,Yaw);
        if(!Skin)continue;
        const auto& Spec=Specs[Kind];
        auto* Hull=W.Solid(Base+FVector(0,0,Spec.Height*.5),FVector(Spec.Length,Spec.Width,Spec.Height),Yaw);
        S.Props.Add(FContainer{Skin,Hull,Kind,float(Spec.Health)});
    }
    if(S.Map>=6 && S.Map<=10)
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
        UStaticMesh* Mesh=Art.Bake(W.Metal);
        const int32 A=S.Map==7?3:S.Map==9?5:4;
        const int32 B=S.Map==6?7:S.Map==7?6:S.Map;
        for(int32 Sector:{A,B})
        {
            const FVector At=FFrontierColony::Route(S.Map,(Sector-1)*50+6,((S.Map%2)==0)==(Sector==A)?-.44:.44);
            if(auto* Grid=W.Model(Mesh,At))S.Plates.Add(FSurge{{},At,Grid});
        }
    }
    for(TActorIterator<AActor> It(World);It;++It)
    {
        if(auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
            S.Suns.Add(FSun{Sun,Sun->Intensity});
        if(auto* Fog=It->FindComponentByClass<UExponentialHeightFogComponent>())
        {
            S.Haze=Fog;
            S.Density=Fog->FogDensity;
        }
    }
    S.Alarm=W.Flash(P.Feet(),{1.f,.047f,.012f},920);
    S.Blast=W.Flash(P.Feet(),FLinearColor::White,770);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    S.Impacts.Init(*Site,W.Metal,Glow);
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
}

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
    // Sample the absolute clock at up to 30 Hz for the decorative grains.
    // Fog, visibility, warning sounds and gameplay continue on every tick.
    const int32 N=64+FMath::Clamp(Quality,0,3)*32;
    if(Clock.Time-LastGrainUpdate<.033f && Particles->GetInstanceCount()==N)return;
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

void FFrontierWorld::Tick(AFrontierPilot& P,float Seconds)
{
    using namespace FrontierWeather;
    if(Seconds<=0 || P.Life<=0 || P.bCleared || !P.Preferences)return;
    if(!State)Begin(P);
    auto& S=*State;
    auto& C=S.Clock;
    const FVector Here=P.Feet();
    const bool En=P.Preferences->bEnglish;
    S.Notice-=Seconds;
    auto Say=[&](FString Msg){S.Message=MoveTemp(Msg); S.Notice=3.8f; P.PlayCue(TEXT("Uplink"));};
    const int Before=C.Index;
    const float Previous=C.Deadline;
    const float Aid=C.Tick(Seconds,P.Defeated.Num());
    if(Aid>0)P.Life=FMath::Min(P.Life+Aid,P.Campaign.Classes[P.RoleIndex].HP);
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
    if(S.Map>=2 && S.Map<=15)SetMotor(*P.GetWorld(),C.Motor);
    if(Previous>0 && C.Deadline<=0)
    {
        if(C.Won)Say(En?TEXT("Bounty complete   +6 supplies"):TEXT("Zlecenie wykonane   +6 materiałów"));
        else Say(En?TEXT("Bounty expired"):TEXT("Upłynął czas zlecenia"));
    }
    S.Atmosphere(Here,P.Preferences->Quality);
    S.Impacts.Advance(Seconds,P.Preferences->Quality);
    if(S.BurstAge<.42f && S.Blast.IsValid())
    {
        S.BurstAge+=Seconds;
        S.Blast->SetIntensity(440*Ease(1-S.BurstAge/.42f));
    }
    for(int32 I=S.Bursts.Num()-1;I>=0;--I)
    {
        S.Bursts[I].Age+=Seconds;
        if(S.Bursts[I].Age>.67f)S.Bursts.RemoveAtSwap(I);
    }

    if(S.HasVault)
    {
        FVault& V=S.Vault;
        const FVector D=S.Room.InverseTransformPosition(Here);
        const float Last=V.Door;
        const float Loot=V.Loot;
        if(V.Tick(Seconds,D.X,D.Y,D.Z))
        {
            Say(FString::Printf(TEXT("%s   +%d %s"),En?TEXT("Hidden cache"):TEXT("Ukryty schowek"),V.Award(S.Map),En?TEXT("supplies"):TEXT("materiałów")));
            P.PlayCue(TEXT("open_box"));
        }
        if(V.Door>Last && S.Door.IsValid())
        {
            if(Last==0)P.PlayCue(TEXT("Gate"));
            const double Progress=Ease(V.Door);
            S.Door->SetWorldScale3D({1,1,1-.963*Progress});
            S.Door->SetWorldLocation(S.Room.TransformPosition({-222,0,143.+143*.963*Progress}));
            if(S.Roof.IsValid())
            {
                S.Roof->SetWorldScale3D({1-.938*Progress,1,1});
                S.Roof->SetWorldLocation(S.Room.TransformPosition({240*.938*Progress,0,301}));
            }
            if(V.Door>=1)
            {
                if(S.Lock.IsValid())S.Lock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                if(S.Ceiling.IsValid())S.Ceiling->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
        }
        if(V.Loot>Loot)
        {
            if(S.Lid.IsValid())S.Lid->SetWorldRotation(S.Room.GetRotation()*FRotator(-106*Ease(V.Loot*2.35f),0,0).Quaternion());
            if(S.Cores.IsValid())
            {
                S.Cores->SetVisibility(V.Loot>.27f && V.Loot<1);
                S.Cores->SetWorldLocation(S.Room.TransformPosition({115,0,71.+136*V.Loot}));
            }
        }
    }

    for(auto& Grid:S.Plates)
    {
        if(!Grid.Grid.IsValid() || P.Life<=0)continue;
        const FVector D=Here-Grid.Centre;
        if(FMath::Abs(D.X)>6900){Grid.Pad={};continue;}
        const auto Old=Grid.Pad.Phase;
        if(Grid.Pad.Tick(Seconds,D.X,D.Y,D.Z))P.Field.Damage(P,S.Map<8?7.f:S.Map<10?8.f:9.f);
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
    if(State && P.View)State->Impacts.Render(FFrontierFrustum(*P.View),P.VisualMuzzle());
}

void FFrontierWorld::Contact(AFrontierPilot& P,const FVector& Point,const FVector& Direction,
                             double Floor,float ArmorBefore,float ArmorAfter,bool Defeated,bool Boss,bool Bullet)
{
    if(!State)return;
    auto& Fx=State->Impacts;
    if(Bullet)Fx.Contact=true;
    if(!P.View || FFrontierFrustum(*P.View).Outside(Point))return;
    const bool Broken=ArmorBefore>0 && ArmorAfter<=0;
    const bool Plated=ArmorBefore>0;
    Fx.Spray(Point,Defeated ? Direction : -Direction,Floor+1.5,Plated,Defeated || Broken,
        false,Boss?1.32f:1.f);
    if(Broken && !Defeated)
        Fx.Spray(Point,-Direction,Floor+1.5,false,false,false,.77f);
    if(Defeated && Boss)
        Explosion(P,Point,235.f,true);
}

void FFrontierWorld::BossHit(AFrontierPilot& P,const FVector& Point,const FVector& Direction,
                            float Damage,float ArmorBefore,bool Bullet)
{
    const bool Plated=ArmorBefore>0;
    const bool Broken=Plated && P.Duel.Armor<=0;
    if(P.MapId==16)
        P.Commander.RecoilFrom(Direction,Damage,Plated,Broken);
    else if(P.Field.Agents.IsValidIndex(P.Field.Leader))
        P.Field.Agents[P.Field.Leader].Figure.Recoil(Direction,Damage,Plated,Broken,P.Field.Timer);
    Contact(P,Point,Direction,P.BossPosition().Z,ArmorBefore,P.Duel.Armor,P.Duel.HP<=0,true,Bullet);
}

void FFrontierWorld::ArmorHit(AFrontierPilot& P,const FVector& From)
{
    if(!State || !P.View)return;
    const FVector Origin=P.Feet()+FVector(0,0,108);
    const FVector Normal=(From-Origin).GetSafeNormal();
    const FVector Point=Origin+Normal*41.;
    if(FFrontierFrustum(*P.View).Outside(Point))return;
    State->Impacts.Spray(Point,Normal,P.Feet().Z+2.,P.IncomingMultiplier()<1.f,false,false,.69f);
}

void FFrontierWorld::Explosion(AFrontierPilot& P,const FVector& Centre,float Radius,bool Cold)
{
    if(!State || !P.View || FFrontierFrustum(*P.View).Outside(Centre))return;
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
    if(S.Bursts.Num()<6)S.Bursts.Add(FrontierWeather::FFragment{Centre,0,Radius,Hue});
    if(S.Blast.IsValid())
    {
        S.Blast->SetWorldLocation(Centre);
        S.Blast->SetLightColor(Hue);
        S.Blast->SetIntensity(440);
        S.BurstAge=0;
    }
}

void FFrontierWorld::Impact(AFrontierPilot& P,const FVector& Point,float Damage)
{
    using namespace FrontierWeather;
    if(!State || Damage<=0)return;
    auto& S=*State;
    auto& Fx=S.Impacts;
    const bool ActorHit=Fx.Contact;
    Fx.Contact=false;
    const FVector Muzzle=P.VisualMuzzle();
    const FVector Ray=P.FiringDirection();
    Fx.Shot(Muzzle,Point,P.RoleIndex);
    for(auto& Obj:S.Props)
    {
        if(Obj.HP<=0 || !Obj.Hull.IsValid())continue;
        const FVector D=Obj.Hull->GetComponentTransform().InverseTransformPosition(Point);
        const FVector Gap=D.GetAbs()-Obj.Hull->GetUnscaledBoxExtent();
        if(FMath::Abs(Gap.GetMax())>2)continue;
        Obj.HP-=Damage;
        P.PlayCue(TEXT("Hit"));
        if(Obj.HP>0)
        {
            if(P.View && !FFrontierFrustum(*P.View).Outside(Point))
                Fx.Spray(Point,-Ray,Obj.Hull->GetComponentLocation().Z-Specs[Obj.Kind].Height*.5,Obj.Kind==1,false,false);
            return;
        }
        const FVector Centre=Obj.Hull->GetComponentLocation();
        const int32 Radius=Specs[Obj.Kind].Radius;
        Obj.Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(Obj.Skin.IsValid())Obj.Skin->SetVisibility(false);
        if(!Radius)
        {
            if(P.View && !FFrontierFrustum(*P.View).Outside(Centre))
                Fx.Spray(Centre,Ray,Centre.Z-Specs[Obj.Kind].Height*.5,Obj.Kind==4,true,false,1.3f);
            return;
        }
        Explosion(P,Centre,float(Radius),Obj.Kind==1);
        P.PlayCue(Obj.Kind==1?TEXT("OrbBurst"):TEXT("Wave"));
        // Eight metres separate tanks. Other scenery takes exactly one hit.
        for(auto& Other:S.Props)
        {
            if(Other.HP<=0 || !Other.Hull.IsValid() || Specs[Other.Kind].Radius)continue;
            const FVector At=Other.Hull->GetComponentLocation();
            if(FVector::Dist(Centre,At)>Radius)continue;
            Other.HP-=250;
            if(Other.HP<=0)
            {
                Other.Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                if(Other.Skin.IsValid()) Other.Skin->SetVisibility(false);
                if(P.View && !FFrontierFrustum(*P.View).Outside(At))
                    Fx.Spray(At,At-Centre,At.Z-Specs[Other.Kind].Height*.5,Obj.Kind==1,true,false,1.3f);
            }
        }
        auto Near=[&](FVector Feet){return FVector::Dist(Centre,Feet+FVector(0,0,100))<=Radius;};
        if(P.bShip)
        {
            for(auto& Guard:P.Patrol.Guards)
                if(Guard.Alive() && Guard.Post.Sector==P.SectorIndex() && Guard.Post.Sector!=4 && Near(Guard.Location))
                {
                    Guard.Figure.Recoil(Guard.Location-Centre,250,Guard.HP.Armor>0,
                        Guard.HP.Armor>0 && Guard.HP.Armor<=250,P.Patrol.Time);
                    P.Patrol.HitGuard(P,&Guard,250);
                }
            if(Near(P.Feet()))P.Patrol.Damage(P,250);
        }
        else
        {
            for(auto& Foe:P.Field.Agents)
            {
                if(Foe.Boss || Foe.HP<=0 || !Near(Foe.Feet))continue;
                Foe.HP-=250;
                Foe.Figure.Recoil(Foe.Feet-Centre,250,false,false,P.Field.Timer);
                Foe.Notice=5;
                Foe.Flash=.1f;
                if(Foe.HP<=0){P.NoteKill(Foe.Id); P.Field.Refresh=0;}
            }
            if(Near(P.Feet()))P.Field.Damage(P,250);
        }
        return;
    }
    if(ActorHit || !P.View || !Fx.Ready() || FFrontierFrustum(*P.View).Outside(Point))return;
    // Range endpoints are not hits. Probe only the short, already clipped
    // segment at the end of the actual ray for a solid and its surface normal.
    const FVector Origin=P.GetActorLocation()+FVector(0,0,25);
    const FVector Approach=(Point-Origin).GetSafeNormal();
    if(Approach.IsNearlyZero())return;
    FHitResult Hit;
    if(!P.GetWorld()->LineTraceSingleByChannel(Hit,Point-Approach*6.,Point+Approach*1.,
        ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FrontierImpactNormal),false,&P)) ||
        Hit.bStartPenetrating || FVector::DistSquared(Hit.ImpactPoint,Point)>.25)return;
    Fx.Scorch(Hit,Damage);
    const FVector N=Hit.ImpactNormal;
    const FVector Reflection=Approach-2.*FVector::DotProduct(N,Approach)*N;
    Fx.Spray(Hit.ImpactPoint+N,N+Reflection*.75,N.Z>.7?Point.Z:Point.Z-128.,P.RoleIndex==3,false,false);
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
    if(C.Shield>0)Hud.Arc(Here+FVector(0,0,11),95,0,2*PI,Aqua);
    if(C.Heal>0)Hud.Arc(Here+FVector(0,0,9),66+36*FMath::Frac(C.Time),0,2*PI,{.16f,1,.43f});
    for(const auto& Burst:S.Bursts)
    {
        const float T=Burst.Age/.67f;
        FLinearColor Spark=Burst.Color;
        Spark.A=1-T;
        Hud.Arc(Burst.Centre,Burst.Radius*Ease(T),0,2*PI,Spark);
        if(Traces3D())continue;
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
            FMath::Clamp(P.Defeated.Num()-C.Kills,0,3),FMath::CeilToInt(C.Deadline-C.Time),En?TEXT("supplies"):TEXT("materiałów"));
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
        const double Span=Surge?446.:446.*Pad.T/1.25;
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
    const float X=(W-TW)*.5f,Y=H*.75f-TH*.5f;
    Hud.DrawRect(FLinearColor(.008f,.022f,.041f,.87f),X-13*Scale,Y-6*Scale,TW+26*Scale,TH+12*Scale);
    Hud.DrawRect(Color,X-13*Scale,Y-6*Scale,3*Scale,TH+12*Scale);
    Hud.DrawText(Label,Color,X,Y,Font,TextScale);
}
