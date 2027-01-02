#include "FrontierInspection.h"
#include "FrontierRelief.h"
#include "FrontierArsenal.h"
#include "FrontierCareer.h"
#include "FrontierRig.h"
#include "FrontierRigMesh.h"
#include "FrontierStudioCapture.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/Scene.h"
#include "GameFramework/Actor.h"

namespace FrontierDeck
{
namespace ArmoryStudio
{
    constexpr double Aspect=2.5,Distance=260.;
    const FVector Origin(0,0,124000);

    template<class T> T* Part(AActor& Owner,FVector At=FVector::ZeroVector)
    {
        auto* Component=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetupAttachment(Owner.GetRootComponent());
        Component->SetRelativeLocation(At);
        return Component;
    }

    void Light(AActor& Owner,FVector At,FColor Tint,float Intensity)
    {
        auto* Lamp=Part<UPointLightComponent>(Owner,At);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetLightColor(FLinearColor::FromSRGBColor(Tint));
        Lamp->SetIntensity(Intensity);
        if (At.Y<0.) Lamp->SetSpecularScale(.09f);
        Lamp->SetAttenuationRadius(290.f);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }

    UStaticMeshComponent* Display(AActor& Owner,USceneCaptureComponent2D& Lens)
    {
        auto* Surface=Part<UStaticMeshComponent>(Owner);
        Surface->SetVisibleInSceneCaptureOnly(true);
        Surface->SetCanEverAffectNavigation(false);
        Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Surface->SetGenerateOverlapEvents(false);
        Surface->SetCastShadow(FrontierMobile::ArtDetail());
        Surface->RegisterComponent();
        Lens.ShowOnlyComponent(Surface);
        return Surface;
    }

    // Soft blue-grey falloff behind the silhouette. Even the darkest receivers
    // and the aperture in a hollow stock should read on a dim mobile screen.
    void Backdrop(AActor& Owner,USceneCaptureComponent2D& Lens)
    {
        auto* Paint=FrontierRelief::Select(TEXT("Armour"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
        if (!Paint) return;
        FrontierRigMesh::FBuilder Panel;
        FVertexInstanceID Points[21][11];
        for (int32 I=0;I<=20;++I)
        for (int32 J=0;J<=10;++J)
        {
            const double U=(I-10)*.1,V=(J-5)*.2;
            const double Strength=FMath::Exp(-21.*U*U-16.*V*V);
            const uint32 Ink=0x111921+0x010101*uint32(Strength*19.);
            Points[I][J]=Panel.V(FVector(U*610.,-95.,V*292.),FVector::RightVector,Ink);
            if (I && J)
            {
                Panel.Face(Points[I-1][J-1],Points[I-1][J],Points[I][J]);
                Panel.Face(Points[I-1][J-1],Points[I][J],Points[I][J-1]);
            }
        }
        Display(Owner,Lens)->SetStaticMesh(Panel.Bake(Paint));
    }
}

FInspection::~FInspection()
{
    if (IsInGameThread() && !IsGarbageCollecting())
        if (auto* Actor=Studio.Get())
            if (const auto* World=Actor->GetWorld(); World && !World->bIsTearingDown)
                Actor->Destroy();
}

bool FInspection::Open(const UFrontierCareer& Career,bool Stash,bool Collection,int32 Item,int32 CatalogGrade,const FString& Preferred)
{
    bFromStash=Stash;
    bCatalog=!Stash || Collection;
    const auto& Source=bCatalog?UFrontierCareer::Library(CatalogGrade):Career.GetItems();
    for (int32 N=0;N<Source.Num();++N)
    {
        const auto& Copy=Source[N];
        if (Copy.bPending || Copy.Slot()!=0) continue;
        if (const auto* Design=FrontierArsenal::Find(TCHAR_TO_UTF8(*Copy.Id)))
            Entries.Add(FEntry{Copy.Id,Design->Kind,Copy.Grade,Copy.Livery,Copy.Stars,N,Design->Style,Design->IsNew});
    }
    if (Entries.IsEmpty()) return false;
    Entries.Sort([](const FEntry& A,const FEntry& B)
    {
        if (A.Kind!=B.Kind) return A.Kind<B.Kind;
        if (A.Style!=B.Style) return A.Style<B.Style;
        return A.Source<B.Source;
    });
    const int32 Match=Entries.IndexOfByPredicate([&](const FEntry& E)
    {
        return Stash ? E.Source==Item : E.Id==Preferred;
    });
    if (Stash && Match==INDEX_NONE) return false;
    Grade=CatalogGrade;
    Select(FMath::Max(0,Match));
    return true;
}

int32 FInspection::FirstOfKind(int32 Kind) const
{
    return Entries.IndexOfByPredicate([Kind](const FEntry& E){return E.Kind==Kind;});
}

void FInspection::Select(int32 NewIndex)
{
    if (!Entries.IsValidIndex(NewIndex)) return;
    Index=NewIndex;
    if (!bCatalog) Grade=Entries[Index].Grade;
    ResetView();
}

void FInspection::ResetView()
{
    Yaw=24.f;
    Pitch=-14.f;
    Zoom=1.f;
    Offset=FVector2D::ZeroVector;
    bPan=false;
}

void FInspection::Drag(FVector2D Pos)
{
    const FVector2D Delta=Pos-Previous;
    Previous=Pos;
    if (bPan)
    {
        Offset.X=FMath::Clamp(Offset.X+Delta.X,-490.*Zoom,490.*Zoom);
        Offset.Y=FMath::Clamp(Offset.Y+Delta.Y,-200.*Zoom,200.*Zoom);
    }
    else
    {
        Yaw=FMath::UnwindDegrees(Yaw-float(Delta.X)*.36f);
        Pitch=FMath::Clamp(Pitch-float(Delta.Y)*.32f,-89.f,89.f);
    }
}

bool FInspection::CreateStudio(AActor& Owner)
{
    using namespace ArmoryStudio;
    FActorSpawnParameters Options;
    Options.Owner=&Owner;
    Options.ObjectFlags|=RF_Transient;
    Options.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=Owner.GetWorld()->SpawnActor<AActor>(AActor::StaticClass(),Origin,FRotator::ZeroRotator,Options);
    if (!Actor) return false;
    Studio=Actor;
    Actor->SetActorEnableCollision(false);
    Actor->SetActorTickEnabled(false);
    auto* Anchor=NewObject<USceneComponent>(Actor,NAME_None,RF_Transient);
    Actor->SetRootComponent(Anchor);
    Anchor->SetWorldLocation(Origin);
    Anchor->RegisterComponent();
    auto* Lens=Part<USceneCaptureComponent2D>(*Actor,FVector(0,Distance,0));
    Camera=Lens;
    Lens->SetRelativeRotation(FRotator(0,-90,0));
    Lens->bCaptureEveryFrame=false;
    Lens->bCaptureOnMovement=false;
    Lens->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Lens->ShowFlags.SetAtmosphere(false);
    Lens->ShowFlags.SetFog(false);
    Lens->ShowFlags.SetMotionBlur(false);
    Lens->ShowFlags.SetDynamicShadows(FrontierMobile::ArtDetail());
    Lens->ShowFlags.SetTemporalAA(false);
    auto& Post=Lens->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;
    Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=-.52f;
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1,1,1,1.09);
    Post.bOverride_ColorSaturation=true;
    Post.ColorSaturation=FVector4(1,1,1,1.055);
    Post.bOverride_AmbientOcclusionIntensity=true;
    Post.AmbientOcclusionIntensity=.6f;
    Post.bOverride_AmbientOcclusionRadius=true;
    Post.AmbientOcclusionRadius=4.5f;
    Post.bOverride_AmbientOcclusionRadiusInWS=true;
    Post.AmbientOcclusionRadiusInWS=true;
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.1f;
    auto* Frame=NewObject<UTextureRenderTarget2D>(Lens,NAME_None,RF_Transient);
    Frame->RenderTargetFormat=RTF_RGBA8_SRGB;
    Frame->TargetGamma=2.2f;
    Frame->ClearColor=FLinearColor(.006f,.018f,.033f,1.f);
    if (!FrontierMobile::ArtDetail())
    {
        // Keep the 5:2 projection identical for zoom, orbit and pan.
        static constexpr int32 Units[]={128,160,192,240};
        const int32 Unit=Units[FrontierStudioCapture::Quality()];
        FrontierStudioCapture::ConfigureMobile(*Lens);
        Frame->InitAutoFormat(5*Unit,2*Unit);
    }
#if PLATFORM_IOS
    else Frame->InitAutoFormat(1250,500);
#else
    else Frame->InitAutoFormat(2400,960);
#endif
    Frame->UpdateResourceImmediate(true);
    Lens->TextureTarget=Frame;
    Lens->RegisterComponent();
    Light(*Actor,FVector(-84,85,110),FColor(255,244,227),5.4f);
    Light(*Actor,FVector(115,86,-8),FColor(164,210,255),2.1f);
    Light(*Actor,FVector(26,-38,95),FColor(177,208,248),5.4f);
    Light(*Actor,FVector(-55,42,-70),FColor(240,185,155),.76f);
    Backdrop(*Actor,*Lens);
    Model=Display(*Actor,*Lens);
    LastIndex=INDEX_NONE;
    return true;
}

UTexture* FInspection::Render(AActor& Owner)
{
    using namespace ArmoryStudio;
    if (!FApp::CanEverRender() || !Owner.GetWorld() || !Entries.IsValidIndex(Index)) return nullptr;
    if (!Studio.IsValid() && !CreateStudio(Owner)) return nullptr;
    auto* Lens=Camera.Get();
    auto* Weapon=Model.Get();
    if (!Lens || !Weapon) return nullptr;
    if (Index!=LastIndex || Grade!=LastGrade)
    {
        const auto& Item=Entries[Index];
        auto* Mesh=FrontierRig::InspectionMesh(Item.Id,Item.Kind,Grade,Item.Livery,Item.Stars);
        if (!Mesh) return nullptr;
        Weapon->SetStaticMesh(Mesh);
        LastIndex=Index;
        LastGrade=Grade;
        Frames=0;
    }
    const bool ReducedCapture=!FrontierMobile::ArtDetail();
    if (Frames<(ReducedCapture?2:3) || Yaw!=LastYaw || Pitch!=LastPitch || Zoom!=LastZoom || Offset!=LastOffset)
    {
        // Keep the pending input until a capture actually runs. A new item or
        // rarity bypasses the cadence limit so its label and mesh always agree.
        const double Now=FPlatformTime::Seconds();
        if (ReducedCapture && Frames>0 && !FrontierStudioCapture::Ready(Now-LastCapture,FrontierStudioCapture::MotionInterval))
            return Lens->TextureTarget.Get();
        const auto Bounds=Weapon->GetStaticMesh()->GetBounds();
        const double Scale=55./FMath::Max(1.,Bounds.BoxExtent.X);
        const FQuat Rotation=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(double(Pitch)))*
            FQuat(FVector::UpVector,FMath::DegreesToRadians(double(Yaw)));
        // Fit all 8 corners including the front lip, optic and grip. Perspective
        // depth matters when orbiting a very long rifle toward the viewer.
        double HalfWidth=50.;
        for (int32 Corner=0;Corner<8;++Corner)
        {
            const FVector Signs(Corner&1?1:-1,Corner&2?1:-1,Corner&4?1:-1);
            const FVector Point=Rotation.RotateVector(Bounds.BoxExtent*Signs*Scale);
            const double Radius=FMath::Max(FMath::Abs(Point.X),Aspect*FMath::Abs(Point.Z));
            HalfWidth=FMath::Max(HalfWidth,Radius*Distance/(Distance-Point.Y)/.88);
        }
        HalfWidth/=Zoom;
        Lens->FOVAngle=float(2.*FMath::RadiansToDegrees(FMath::Atan(HalfWidth/Distance)));
        const FVector Center=FVector(Offset.X,0,-Offset.Y)*(HalfWidth/625.);
        Weapon->SetRelativeTransform(FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),FVector(Scale)));
        FrontierStudioCapture::Submit(*Lens,!ReducedCapture || Frames==0);
        LastCapture=Now;
        LastYaw=Yaw; LastPitch=Pitch; LastZoom=Zoom; LastOffset=Offset;
        ++Frames;
    }
    return Lens->TextureTarget.Get();
}
}
