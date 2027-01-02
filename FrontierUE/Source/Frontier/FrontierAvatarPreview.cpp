#include "FrontierRig.h"
#include "FrontierGame.h"
#include "FrontierRigMesh.h"
#include "FrontierRelief.h"
#include "FrontierAvatarMotion.h"
#include "FrontierStudioCapture.h"
#include "ContentStreaming.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/Scene.h"

// One temporary, render-only studio per local viewer. The ship, AI, career,
// active pawn, controls, health and ammo are never repurposed for portraits.
struct FFrontierAvatarPreview
{
    FFrontierRig Dress;
    TWeakObjectPtr<AActor> Actor;
    TWeakObjectPtr<USceneCaptureComponent2D> Camera;
    double Born=0., LastCapture=-1.;
    double NextSuitRequest=0.;
    uint64 LastFrame=0;
    double IdleInterval=1./30.;
    float PreviousYaw=0.f;
    int32 Role=INDEX_NONE;
    bool Cutout=false;
    bool CloseUp=false;
    bool bInvalid=false;
};

namespace FrontierAvatar
{
    const FVector Origin(0,0,120000);

    // Independent of the rotation of the operator. Restrict every primitive to
    // scene captures and isolate the studio from gameplay and all traces.
    template<class T> T* Fixed(AActor& Actor,const FVector& Location)
    {
        auto* Part=NewObject<T>(&Actor,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetupAttachment(Actor.GetRootComponent());
        Part->SetAbsolute(true,true,true);
        Part->SetRelativeLocation(Actor.GetActorLocation()+Location);
        return Part;
    }

    void Light(AActor& Actor,FVector At,FColor Tint,float Intensity)
    {
        auto* Lamp=Fixed<UPointLightComponent>(Actor,At);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetLightColor(FLinearColor::FromSRGBColor(Tint));
        Lamp->SetIntensity(Intensity);
        Lamp->SetSpecularScale(.63f);
        Lamp->SetAttenuationRadius(395.f);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }

    void Booth(AActor& Actor)
    {
        auto* Surface=FrontierRelief::Select(TEXT("Receiver"),
            LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
        if (!Surface) return;
        FrontierRigMesh::FBuilder B;
        B.Box(FVector(-180,0,120),FVector(6,520,490),0x071827);
        B.Box(FVector(-175,0,124),FVector(6,194,327),0x102B3D);
        B.Box(FVector(-170,0,138),FVector(5,160,262),0x0B2031);
        for (int32 S:{-1,1})
        {
            B.Box(FVector(-171,S*95,142),FVector(5,5,331),0x0C161F);
            B.Box(FVector(-167,S*95,143),FVector(3,1.3,178),0x298598);
            for (int32 I=0;I<19;++I)
            {
                const double Width=I%3?2.3:5.7;
                B.Box(FVector(-165,S*(89-Width*.5),46+I*10),FVector(1,Width,.66),0x507889);
            }
        }
        // Low plinth and contact rings under the boots. All faces batched.
        B.Box(FVector(0,0,-13),FVector(900,600,4),0x06121F);
        auto Disk=[&](double R,double Z,uint32 Tint)
        {
            B.Tube(FVector(0,0,Z-2.7),FVector(0,0,Z),R,R,Tint,32);
        };
        Disk(89,-8.7,0x0C2833);
        Disk(87,-6.5,0x248694);
        Disk(87,-4.7,0x173749);
        Disk(82,-3.1,0x0D1D28);
        Disk(72,-1.7,0x153144);
        Disk(66,-1.,0x102533);
        Disk(54,-.58,0x0C1C29);
        for(int32 I=0;I<32;++I)
        {
            const FRotator Rotation(0,I*11.25,0);
            B.Box(Rotation.RotateVector(FVector(78,0,-2.8)),FVector(I%4?2:6,1,.4),
                I%4?0x355868:0x5DD2D5,Rotation);
        }
        B.FitEquipmentUVs();
        auto* Mesh=B.Bake(Surface);
        if (!Mesh) return;
        auto* Part=Fixed<UStaticMeshComponent>(Actor,FVector::ZeroVector);
        Part->SetStaticMesh(Mesh);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->RegisterComponent();
    }

    USceneCaptureComponent2D* StudioCamera(AActor& Actor,int32 Role,bool Cutout,double& IdleInterval)
    {
        if (!Cutout) Booth(Actor);
        const bool Detailed=FrontierStudioCapture::Quality()>=2;
        if (Detailed)
        {
            // A single shadow map for the studio key, isolated from the mission.
            const FVector Key(182.,-148.,239.);
            auto* Lamp=Fixed<USpotLightComponent>(Actor,Key);
            Lamp->SetRelativeRotation((FVector(0,0,115)-Key).Rotation());
            Lamp->SetUseInverseSquaredFalloff(false);
            Lamp->SetLightColor(FLinearColor::FromSRGBColor(FColor(255,224,190)));
            Lamp->SetIntensity(7.65f);
            Lamp->SetSpecularScale(Role==1?.25f:.84f);
            Lamp->SetInnerConeAngle(21.f);
            Lamp->SetOuterConeAngle(33.f);
            Lamp->SetAttenuationRadius(414.f);
            Lamp->SetCastShadows(true);
            Lamp->SetShadowBias(.28f);
            Lamp->RegisterComponent();
        }
        else Light(Actor,FVector(195,-136,265),FColor(255,235,215),5.2f);
        Light(Actor,FVector(163,154,100),FColor(151,205,238),Detailed?2.28f:3.7f);
        Light(Actor,FVector(-110,38,235),Role==1 || Role==4 || Role==5?FColor(255,154,65):FColor(56,224,255),Detailed?10.3f:7.3f);
        if (Detailed)
            Light(Actor,FVector(-85,-157,185),FColor(140,207,230),4.8f);
        const auto Lens=FrontierAvatarMotion::PortraitLens(Role);
        auto* Capture=Fixed<USceneCaptureComponent2D>(Actor,FVector(Lens.Distance,0,Lens.Height));
        Capture->SetRelativeRotation(FRotator(Lens.Pitch,180,0));
        Capture->FOVAngle=float(Lens.HorizontalDegrees);
        Capture->bCaptureEveryFrame=false;
        Capture->bCaptureOnMovement=false;
        Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->CaptureSource=Cutout ? ESceneCaptureSource::SCS_SceneColorHDR:ESceneCaptureSource::SCS_FinalColorLDR;
        Capture->ShowFlags.SetAtmosphere(false);
        Capture->ShowFlags.SetFog(false);
        Capture->ShowFlags.SetMotionBlur(false);
        Capture->ShowFlags.SetDynamicShadows(Detailed);
        Capture->ShowFlags.SetTemporalAA(false);
        auto& Post=Capture->PostProcessSettings;
        Post.bOverride_AutoExposureMethod=true;
        Post.AutoExposureMethod=AEM_Manual;
        Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Post.AutoExposureApplyPhysicalCameraExposure=false;
        Post.bOverride_AutoExposureBias=true;
        Post.AutoExposureBias=0.f;
        Post.bOverride_BloomIntensity=true;
        Post.BloomIntensity=.14f;
        TInlineComponentArray<UPrimitiveComponent*> Parts(&Actor);
        for(auto* Part:Parts)
        {
            Part->SetVisibleInSceneCaptureOnly(true);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCastShadow(Detailed);
            Capture->ShowOnlyComponent(Part);
        }
        auto* Frame=NewObject<UTextureRenderTarget2D>(Capture,NAME_None,RF_Transient);
        Frame->RenderTargetFormat=Cutout?RTF_RGBA16f:RTF_RGBA8_SRGB;
        Frame->TargetGamma=Cutout?1.f:2.2f;
        Frame->ClearColor=Cutout?FLinearColor(0,0,0,1):FLinearColor(.006f,.018f,.033f,1.f);
        if (FrontierMobile::Enabled() && !Detailed)
        {
            // Retain the 3:4 projection and inverse alpha of the HDR cutout.
            // Only the offscreen buffer changes, not the HUD or its hit areas.
            static constexpr int32 Units[]={80,96,120,144};
            static constexpr double Rates[]={15.,15.,20.,30.};
            const int32 Tier=FrontierStudioCapture::Quality();
            IdleInterval=1./Rates[Tier];
            FrontierStudioCapture::ConfigureMobile(*Capture);
            Frame->InitAutoFormat(3*Units[Tier],4*Units[Tier]);
        }
        else if (Detailed)
        {
            const int32 Size=FrontierStudioCapture::Quality()>=3?360:288;
            Frame->InitAutoFormat(Size*3,Size*4);
        }
        else Frame->InitAutoFormat(Lens.Width,Lens.PixelsHigh);
        Frame->UpdateResourceImmediate(true);
        Capture->TextureTarget=Frame;
        Capture->RegisterComponent();
        return Capture;
    }
}

UTexture* FFrontierRig::Preview(AFrontierPilot& Pilot,int32 Role,float YawDegrees)
{
    if (!FApp::CanEverRender() || !Pilot.Career || !Pilot.Campaign.Classes.IsValidIndex(Role)
        || !Pilot.BaseClasses.IsValidIndex(Role) || !Pilot.GetWorld()) return nullptr;
    using Page=FrontierDeck::EPage;
    const bool Cutout=Pilot.Deck.Page==Page::Classes || Pilot.Deck.Page==Page::Weapons || Pilot.Deck.Page==Page::Home;
    if (Studio && (Studio->Role!=Role || Studio->Cutout!=Cutout || (!Studio->bInvalid && (!Studio->Actor.IsValid() || !Studio->Camera.IsValid()))))
        ClosePreview();
    const double Now=FPlatformTime::Seconds();
    if (!Studio)
    {
        Studio=MakeShared<FFrontierAvatarPreview>();
        Studio->Role=Role;
        Studio->Cutout=Cutout;
        Studio->Born=Now;
        Studio->bInvalid=true;
        UClass* Class=ModelClass(Role);
        if (!Class) return nullptr;
        FActorSpawnParameters Opt;
        Opt.ObjectFlags|=RF_Transient;
        Opt.Owner=&Pilot;
        Opt.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Actor=Pilot.GetWorld()->SpawnActor<AActor>(Class,FrontierAvatar::Origin+FVector(0,0,StudioOffset),FRotator::ZeroRotator,Opt);
        if (!Actor) return nullptr;
        Studio->Actor=Actor;
        Actor->SetActorEnableCollision(false);
        Actor->SetActorTickEnabled(false);
        TInlineComponentArray<UStaticMeshComponent*> PiecesInActor(Actor);
        auto* const* Match=PiecesInActor.FindByPredicate([](UStaticMeshComponent* Piece)
            { return Piece->ComponentHasTag(TEXT("weapon")); });
        if (!Match) return nullptr;
        Studio->Dress.BindModel(Pilot,*Actor,Role,(*Match)->GetRelativeLocation());
        Studio->Camera=FrontierAvatar::StudioCamera(*Actor,Role,Cutout,Studio->IdleInterval);
        Studio->bInvalid=false;
    }
    if (Studio->bInvalid) return nullptr;
    auto* Capture=Studio->Camera.Get();
    const bool Dragging=!FMath::IsNearlyEqual(YawDegrees,Studio->PreviousYaw,.02f);
    const bool First=Studio->LastCapture<0.;
    const bool CloseUp=Pilot.Deck.Page==Page::Coop ||
        (Pilot.Deck.Page==Page::Classes && Pilot.Deck.bSuitZoom && !Pilot.Deck.bDossier);
    const bool Reframe=Studio->CloseUp!=CloseUp;
    if (Reframe)
    {
        const auto Lens=FrontierAvatarMotion::PortraitLens(Role);
        Studio->CloseUp=CloseUp;
        // Give the raised elbow clearance even at the crest of the salute.
        Capture->FOVAngle=CloseUp ? (Role==5 ? 12.35f : 11.05f) : float(Lens.HorizontalDegrees);
        Capture->SetRelativeRotation(FRotator(CloseUp ? (Role==5 ? -4.74 : -4.04) : Lens.Pitch,180,0));
    }
    const double Elapsed=Now-Studio->LastCapture;
    const bool Mobile=!FrontierMobile::ArtDetail();
    // At low frame rates leave at least one frame between idle captures for UI
    // work. A drag remains responsive and the first pose is always immediate.
    const bool Refresh=Mobile ?
        (First || ((Dragging || GFrameCounter>Studio->LastFrame+1) &&
            FrontierStudioCapture::Ready(Elapsed,Dragging?FrontierStudioCapture::MotionInterval:Studio->IdleInterval))) :
        (Dragging || Now-Studio->Born<.12 || Elapsed>=1./30.);
    if (Refresh || Reframe)
    {
        if (First || Dragging)
        {
            const FRotator Rotation(0,YawDegrees-32.f,0);
            const auto Lens=FrontierAvatarMotion::PortraitLens(Role);
            const FVector Centre=Rotation.RotateVector(FVector(Lens.CentreX,Lens.CentreY,0));
            Studio->Actor->SetActorLocationAndRotation(FrontierAvatar::Origin+FVector(0,0,StudioOffset)-Centre,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
            Studio->PreviousYaw=YawDegrees;
        }
        double Clock=Now-Studio->Born+StudioOffset*.001;
#if WITH_DEV_AUTOMATION_TESTS
        if (Pilot.bMenuProbe && Cutout)
        {
            Clock=Role==2?1.86:Role==3?5.95:Role==4?5.68:Role==5?(CloseUp?9.25:1.34):0.;
            float At=0.f;
            if(Role==5 && FParse::Value(FCommandLine::Get(),TEXT("FrontierPoseTime="),At))
                Clock=FMath::Clamp(At,0.f,18.f);
        }
#endif
        Studio->Dress.Solve(Pilot,FFrontierGait{},0,Clock,0,0,0,0,false,true);
        // The studio is 1.2 km above the gameplay camera. The deck can stop
        // world rendering, so report the real portrait lens to mip streaming.
        // Use the target's resolution as the desired view size.
        const float Width=float(Capture->TextureTarget->SizeX);
        const float LensWidth=Width/FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle*.5f));
        IStreamingManager::Get().AddViewInformation(Capture->GetComponentLocation(),Width,LensWidth,
            1.f,false,.12f,Studio->Actor,Pilot.GetWorld());
        // A scene-capture-only mesh can lose its visible-mip priority as the
        // main view is hidden. Lease only this suit's device-allowed levels.
        // Don't suspend streaming for world assets or change any global flag.
        if(First || Reframe || Now>=Studio->NextSuitRequest)
        {
            if(auto* Suit=Studio->Dress.Skin.Get()) Suit->PrestreamTextures(2.f,false);
            Studio->NextSuitRequest=Now+1.5;
        }
        // The automated roster changes class every two frames. Capture the first
        // pose immediately so there is no stale silhouette from the previous class.
        FrontierStudioCapture::Submit(*Capture,First || Reframe);
        Studio->LastCapture=Now;
        Studio->LastFrame=GFrameCounter;
    }
    return Capture->TextureTarget.Get();
}

void FFrontierRig::ClosePreview()
{
    if (!Studio) return;
    if (auto* Actor=Studio->Actor.Get())
        if (const UWorld* World=Actor->GetWorld(); World && !World->bIsTearingDown) Actor->Destroy();
    Studio.Reset();
}
