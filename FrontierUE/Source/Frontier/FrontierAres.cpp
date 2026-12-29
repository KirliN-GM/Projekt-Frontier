#include "FrontierAres.h"
#include "Async/ParallelFor.h"
#include "FrontierJetSurface.inl"
#include "FrontierStudioCapture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Misc/App.h"

namespace FrontierAres
{
using V=FVector;
constexpr double Tau=6.283185307179586;
constexpr uint32 Bone=0xE2DFCE,White=0xFCF4E2,Steel=0x768089,Dark=0x263344,Iron=0x45535E,
    Black=0x101C29,Clay=0x9D4930,Brass=0xB28750,Red=0x8B3924,Orange=0xB56931,
    Glass=0x17617C,Blue=0x4D656D,Cyan=0x46ECFF,Amber=0xFFB32A;
const V Up(0,0,1);
V Polar(double R,double A,double Z=0.)
{
    const double T=A*Tau/360.;
    return V(R*FMath::Cos(T),R*FMath::Sin(T),Z);
}
uint32 Value(uint32 Code,double Scale)
{
    auto Ch=[&](int Shift){return uint32(FMath::Clamp(double((Code>>Shift)&255)*Scale,0.,255.))<<Shift;};
    return Ch(16)|Ch(8)|Ch(0);
}
V Plot(int Site){return Site?Polar(Site==5?35.:25.,Site==5?225.:Site*90.+180.):V::ZeroVector;}

// Metric geometry in a rotating local frame. Materials are batched by finish,
// not by building part. Dynamic sections reuse the same topology on every tick.
struct FKit
{
    struct FStream
    {
        TArray<FVector2D> UV;
        TArray<FProcMeshTangent> T;
        TArray<V> P,N;
        TArray<int32> Indices;
        TArray<FColor> Ink;
    };
    FStream S[4];
    V Origin=V::ZeroVector,X=V::ForwardVector,Y=V::RightVector;
    int32 Surface=0;
    void Frame(V P,double Yaw=0) { Origin=P; X=Polar(1,Yaw); Y=V(-X.Y,X.X,0); }
    V Axis(V P) const {return X*P.X+Y*P.Y+Up*P.Z;}
    void Face(V A,V B,V C,V D,uint32 Color,bool Four)
    {
        const int32 Slot=Color==Cyan?2:Color==Amber?3:Surface;
        auto& Out=S[Slot];
        const V Normal=Axis(V::CrossProduct(B-A,C-A).GetSafeNormal());
        const int Base=Out.P.Num();
        FColor Paint=FLinearColor::FromSRGBColor(FColor(uint8(Color>>16),uint8(Color>>8),uint8(Color))).ToFColor(false);
        auto Put=[&](V P){Out.P.Add((Origin+Axis(P))*100.); Out.N.Add(Normal); Out.Ink.Add(Paint);};
        Put(A);Put(B);Put(C);
        Out.Indices.Append({Base,Base+2,Base+1});
        if(Four){Put(D);Out.Indices.Append({Base,Base+3,Base+2});}
    }
    void Tri(V A,V B,V C,uint32 Color){Face(A,B,C,C,Color,false);}
    void Quad(V A,V B,V C,V D,uint32 Color){Face(A,B,C,D,Color,true);}
    void Block(V P,V U,V W,V H,uint32 Color)
    {
        const V A=P-U-W-H,B=P+U-W-H,C=P+U+W-H,D=P-U+W-H,L=H*2;
        Quad(D,C,B,A,Color); Quad(A+L,B+L,C+L,D+L,Color);
        Quad(A,B,B+L,A+L,Color);Quad(B,C,C+L,B+L,Color);
        Quad(C,D,D+L,C+L,Color);Quad(D,A,A+L,D+L,Color);
    }
    void Box(V P,V Full,uint32 Color,double Yaw=0)
    {
        Block(P,Polar(Full.X*.5,Yaw),Polar(Full.Y*.5,Yaw+90),Up*(Full.Z*.5),Color);
    }
    void Beam(V A,V B,double Width,double Height,uint32 Color)
    {
        const V D=(B-A).GetSafeNormal();
        V Right=V::CrossProduct(Up,D).GetSafeNormal();
        if(Right.IsNearlyZero()) Right=V::RightVector;
        Block((B+A)*.5,(B-A)*.5,Right*(Width*.5),V::CrossProduct(D,Right)*(Height*.5),Color);
    }
    void Drum(V P,double R,double Top,double Height,uint32 Color,int Count=12)
    {
        const V End=P+Up*Height;
        for(int I=0;I<Count;++I)
        {
            const V A=Polar(1,360.*I/Count),B=Polar(1,360.*(I+1)/Count);
            Quad(P+A*R,P+B*R,End+B*Top,End+A*Top,Color);
            Tri(End,End+A*Top,End+B*Top,Color);
            Tri(P,P+B*R,P+A*R,Color);
        }
    }
    void Band(V P,double Inner,double Outer,uint32 Color,int Count=64,double Start=0.,double Span=360.)
    {
        for(int I=0;I<Count;++I)
        {
            const V A=Polar(1,Start+Span*I/Count),B=Polar(1,Start+Span*(I+1)/Count);
            Quad(P+A*Inner,P+A*Outer,P+B*Outer,P+B*Inner,Color);
        }
    }
    void Shadow(V P,double RX,double RY)
    {
        for(int I=0;I<12;++I)
        {
            auto Pt=[&](int J){return P+Polar(1,J*30)*V(RX,RY,1.);};
            Tri(P,Pt(I),Pt(I+1),0x293038);
        }
    }
    int32 Bake(UProceduralMeshComponent& Mesh,bool Update=false)
    {
        int32 Count=0;
        for(int I=0;I<4;++I)
        {
            auto& L=S[I];
            const auto* Old=Mesh.GetProcMeshSection(I);
            if(L.P.IsEmpty()) {if(Old && !Old->ProcVertexBuffer.IsEmpty()) Mesh.ClearMeshSection(I); continue;}
            if(Update && Old && Old->ProcVertexBuffer.Num()==L.P.Num() && Old->ProcIndexBuffer.Num()==L.Indices.Num())
                Mesh.UpdateMeshSection(I,L.P,L.N,{},L.Ink,{});
            else Mesh.CreateMeshSection(I,L.P,L.Indices,L.N,L.UV,L.Ink,L.T,false);
            Count+=L.Indices.Num()/3;
        }
        return Count;
    }
};

#include "FrontierAresLight.inl"
#include "FrontierAresBasin.inl"
#include "FrontierAresSites.inl"
#include "FrontierAresTraffic.inl"


void Sweep(FKit& K,int R,double Time)
{
    if(!R) return;
    K.Frame(Plot(3)+Up*(12.60+R*.125),Time*23.);
    K.Drum(V::ZeroVector,.8,.67,.91,Steel);
    const V Pivot(0,0,.91),Aim(.707,0,.707),Across(0,1,0),Vertical(-.707,0,.707);
    for(int I=0;I<16;++I)
    {
        auto Rim=[&](int J){return Pivot+Aim*.96+2.55*(Across*FMath::Cos(Tau*J/16)+Vertical*FMath::Sin(Tau*J/16));};
        K.Tri(Pivot,Rim(I),Rim(I+1),Bone);
        K.Tri(Pivot,Rim(I+1),Rim(I),Steel);
        K.Beam(Pivot,Rim(I),.094,.12,Iron);
        K.Beam(Rim(I),Rim(I+1),.115,.115,Orange);
        if(I%4==0) K.Beam(Rim(I),Pivot+Aim*2.35,.067,.067,Dark);
    }
    K.Box(Pivot+Aim*2.4,V(.32,.33,.32),Cyan);
}
} // namespace FrontierAres

namespace FrontierDeck
{
FAres::~FAres()
{
    if(auto* Actor=Studio.Get())
        if(const auto* World=Actor->GetWorld(); World && !World->bIsTearingDown) Actor->Destroy();
}

bool FAres::Init(AActor& Owner)
{
    const FVector Origin(0,0,226000);
    FActorSpawnParameters Options;
    Options.Owner=&Owner;
    Options.ObjectFlags|=RF_Transient;
    Options.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=Owner.GetWorld()->SpawnActor<AActor>(AActor::StaticClass(),Origin,FRotator::ZeroRotator,Options);
    if(!Actor) return false;
    Studio=Actor;
    Actor->SetActorEnableCollision(false);
    Actor->SetActorTickEnabled(false);
    auto* Root=NewObject<USceneComponent>(Actor,NAME_None,RF_Transient);
    Actor->SetRootComponent(Root);
    Root->SetWorldLocation(Origin);
    Root->RegisterComponent();
    auto* Lens=NewObject<USceneCaptureComponent2D>(Actor,NAME_None,RF_Transient);
    Lens->SetupAttachment(Root);
    Camera=Lens;
    Lens->bCaptureEveryFrame=false;
    Lens->bCaptureOnMovement=false;
    Lens->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Lens->ShowFlags.SetAtmosphere(false);
    Lens->ShowFlags.SetFog(false);
    Lens->ShowFlags.SetMotionBlur(false);
    Lens->ShowFlags.SetDynamicShadows(false);
    Lens->ShowFlags.SetTemporalAA(false);
    auto& Post=Lens->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;
    Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=-.23f;
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1,1,1,1.025);
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.14f;
    const bool Mobile=FrontierMobile::Enabled();
    if(Mobile) FrontierStudioCapture::ConfigureMobile(*Lens);
    const int Scale=Mobile?6+FrontierStudioCapture::Quality():11;
    Lens->FOVAngle=float(FMath::RadiansToDegrees(2.*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(21.6))*ViewWidth/Width)));
    auto* Target=NewObject<UTextureRenderTarget2D>(Lens,NAME_None,RF_Transient);
    Target->RenderTargetFormat=RTF_RGBA8_SRGB;
    Target->TargetGamma=2.2f;
    Target->ClearColor=FLinearColor(.033f,.016f,.007f,1);
    Target->InitAutoFormat(FMath::CeilToInt(ViewWidth*Scale/6),Height*Scale/6);
    Target->UpdateResourceImmediate(true);
    Lens->TextureTarget=Target;
    Lens->RegisterComponent();
    auto* Light=NewObject<UPointLightComponent>(Actor,NAME_None,RF_Transient);
    Light->SetupAttachment(Root);
    Light->SetRelativeLocation(FVector(-4200,6500,6100));
    Light->SetUseInverseSquaredFalloff(false);
    Light->SetLightColor(FLinearColor(1.f,.70f,.42f));
    Light->SetIntensity(7.f);
    Light->SetAttenuationRadius(18300.f);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
    auto* Fill=NewObject<UPointLightComponent>(Actor,NAME_None,RF_Transient);
    Fill->SetupAttachment(Root);
    Fill->SetRelativeLocation(FVector(-2900,-7100,4700));
    Fill->SetUseInverseSquaredFalloff(false);
    Fill->SetLightColor(FLinearColor(.71f,.81f,1.f));
    Fill->SetIntensity(1.42f);
    Fill->SetAttenuationRadius(19600.f);
    Fill->SetCastShadows(false);
    Fill->RegisterComponent();
    auto* Rock=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail"));
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail"));
    auto* Enamel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy"));
    if(!Enamel) Enamel=Alloy;
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    if(!Rock || !Alloy || !Glow)
    {
        Camera.Reset();
        Actor->Destroy();
        return false;
    }
    auto* Lamp=UMaterialInstanceDynamic::Create(Glow,Actor);
    Lamp->SetVectorParameterValue(TEXT("Color"),FLinearColor(.092f,.64f,.82f));
    auto* Beacon=UMaterialInstanceDynamic::Create(Glow,Actor);
    Beacon->SetVectorParameterValue(TEXT("Color"),FLinearColor(2.2f,.74f,.154f));
    auto Make=[&]()
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(Actor,NAME_None,RF_Transient);
        Mesh->SetupAttachment(Root);
        Mesh->SetVisibleInSceneCaptureOnly(true);
        Mesh->SetCastShadow(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetMaterial(0,Rock);
        Mesh->SetMaterial(1,Alloy);
        Mesh->SetMaterial(2,Lamp);
        Mesh->SetMaterial(3,Beacon);
        Mesh->RegisterComponent();
        Lens->ShowOnlyComponent(Mesh);
        return Mesh;
    };
    Receiver=Make();
    Terrain=Make();
    Terrain->SetMaterial(1,Enamel);

    for(int I=0;I<6;++I)
    {
        Districts[I]=Make();
        Districts[I]->SetMaterial(1,Enamel);
        if(I!=5) Districts[I]->SetRelativeLocation(FrontierAres::Plot(I)*100.);
        LastLevels[I]=-1;
    }
    Works=Make();
    Life=Make();
    Jets=MakeShared<FrontierJetSurface::FColumns>();
    if(!Jets->Stage(Make(),FrontierJet::Distant))
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_ARES exhaust material unavailable"));
    return true;
}

// Intersect the actual district meshes. This respects occlusion between buildings,
// the rotating camera, the zoom focus and the construction animation. No physics
// bodies or per-frame CPU picking are needed, even for the outer fortifications.
int32 FAres::Pick(FVector2D Pos) const
{
    const auto* Lens=Camera.Get();
    if(!Lens || !Frames || Pos.X<0 || Pos.Y<0 || Pos.X>=ViewWidth || Pos.Y>=Height) return INDEX_NONE;
    using V=FVector;
    const double Focal=ViewWidth*.5/FMath::Tan(FMath::DegreesToRadians(double(Lens->FOVAngle)*.5));
    const V Origin=Lens->GetRelativeLocation();
    const V Aim=Lens->GetRelativeRotation().RotateVector(V(Focal,Pos.X-ViewWidth*.5,Height*.5-Pos.Y)).GetSafeNormal();
    double Nearest=28000.;
    int32 Hit=INDEX_NONE;
    for(int32 I=0;I<6;++I)
    {
        auto* Mesh=Districts[I].Get();
        if(!Mesh) continue;
        const FTransform Local=Mesh->GetRelativeTransform();
        const V From=Local.InverseTransformPosition(Origin),To=Local.InverseTransformPosition(Origin+Aim*Nearest);
        for(int32 Part=0;Part<Mesh->GetNumSections();++Part)
        {
            const auto* Section=Mesh->GetProcMeshSection(Part);
            if(!Section || Section->ProcIndexBuffer.IsEmpty() ||
                !FMath::LineBoxIntersection(Section->SectionLocalBox,From,To,To-From)) continue;
            const auto& Order=Section->ProcIndexBuffer;
            const auto& Points=Section->ProcVertexBuffer;
            for(int32 N=0;N+2<Order.Num();N+=3)
            {
                V Contact,Normal;
                if(!FMath::SegmentTriangleIntersection(From,To,Points[Order[N]].Position,Points[Order[N+1]].Position,
                    Points[Order[N+2]].Position,Contact,Normal)) continue;
                const double Along=V::DotProduct(Local.TransformPosition(Contact)-Origin,Aim);
                if(Along>=0 && Along<Nearest) {Nearest=Along; Hit=I;}
            }
        }
    }
    return Hit;
}

UTexture* FAres::Render(AActor& Owner,const FrontierBase::FState& State,int32 Site,float Yaw,float Zoom,float ExtraWidth)
{
    using namespace FrontierAres;
    const double Span=Width+2.*ExtraWidth;
    if(!FMath::IsNearlyEqual(ViewWidth,Span,.5))
    {
        ViewWidth=Span;
        if(Studio.IsValid()) Studio->Destroy();
        Camera.Reset();
        WorkSite=INDEX_NONE;
    }
    if(!Camera.IsValid() && !Init(Owner)) return nullptr;
    auto* Lens=Camera.Get();
    Clock+=FMath::Clamp(double(FApp::GetDeltaTime()),0.,.12);
    bool Force=Yaw!=LastYaw || Zoom!=LastZoom || Site!=LastFocus;
    bool Changed=false;
    int Built=0;
    for(int I=0;I<6;++I)
    {
        const int Level=State.Levels[I];
        if(Level) ++Built;
        if(LastLevels[I]==Level) continue;
        Force=true;
        Changed=true;
        if(LastLevels[I]>=0 && Level>LastLevels[I])
        {
            if(IsBuilding()) Districts[WorkSite]->SetRelativeScale3D(V::OneVector);
            WorkSite=I;
            Started=Clock;
        }
        LastLevels[I]=Level;
    }
    if(Changed)
    {
        const double BakeStart=FPlatformTime::Seconds();
        FKit Geometry[7];
        ParallelFor(7,[&](int32 I)
        {
            if(I==6) Basin(Geometry[I]);
            else SiteMesh(Geometry[I],I,LastLevels[I]);
        });
        LightColony(Geometry,*Receiver.Get());
        const int Ground=Geometry[6].Bake(*Terrain.Get());
        int Structure=0;
        for(int I=0;I<6;++I) Structure+=Geometry[I].Bake(*Districts[I].Get());
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARES ground=%d structures=%d districts=%d render=%dx%d prepare=%.1fms"),
            Ground,Structure,Built,Lens->TextureTarget->SizeX,Lens->TextureTarget->SizeY,1000.*(FPlatformTime::Seconds()-BakeStart));
    }
    if(!Force && !FrontierStudioCapture::Ready(Clock-LastCapture,FrontierMobile::Enabled()?1./15.:1./30.))
        return Lens->TextureTarget;
    if(IsBuilding())
    {
        const double T=FMath::Min(1.,(Clock-Started)/1.52);
        const double E=T*T*(3.-2.*T);
        const double Base=State.Levels[WorkSite]==1?.05:.87;
        Districts[WorkSite]->SetRelativeScale3D(V(1,1,Base+(1.-Base)*E));
        if(T>=1.)
        {
            Works->ClearAllMeshSections();
            WorkSite=INDEX_NONE;
        }
        else
        {
            FKit Scaffold;
            const double R=WorkSite==5?34.:WorkSite?6.6:9.83;
            Scaffold.Frame(WorkSite==5?V::ZeroVector:Plot(WorkSite),T*96.);
            for(int J=0;J<10;++J)
            {
                V P=Polar(R,J*36.);
                Scaffold.Beam(P,P+Up*(1.+E*7.),.14,.14,Amber);
                Scaffold.Band(Up*(1.+E*7.),R-.18,R+.18,Cyan,7,J*36.,31.);
            }
            Scaffold.Bake(*Works.Get(),true);
        }
    }
    const double Focus=FMath::SmoothStep(1.,2.05,double(Zoom));
    const FRotator Rot(-26.+Focus*3.,Yaw,0);
    // Keep the entire front gate in view. For close inspection target the
    // middle of the selected structure, including the dish at maximum height.
    const double TargetZ=LastLevels[Site]?(Site==3?9.5:Site==0?9.1:Site==5?2.45:5.8):3.1;
    const double Range=FMath::Lerp(121.5,Site==0?163.:Site==3?151.:125.,Focus);
    const V Eye=Plot(Site)*Focus+Up*FMath::Lerp(-.2,TargetZ,Focus)-Rot.Vector()*(Range/Zoom);
    FKit Motion;
    Motion.Surface=1;
    Traffic(Motion,Clock,State.Levels[0],Built,*Jets,Eye);
    Sweep(Motion,State.Levels[3],Clock);
    Motion.Bake(*Life.Get(),true);
    Lens->SetRelativeLocationAndRotation(Eye*100.,Rot);
    for(int I=0;I<6;++I)
    {
        const double Tops[]={19.4,11.3,12.5,17.4,12.9,6.6};
        const V Cam=Rot.UnrotateVector(Plot(I)+Up*(LastLevels[I]?Tops[I]+LastLevels[I]*.125:10.2)-Eye);
        double Scale=(.5*ViewWidth)/(FMath::Tan(Lens->FOVAngle*Tau/720.)*FMath::Max(.01,Cam.X));
        Markers[I]={ViewWidth*.5+Cam.Y*Scale,Height*.5-Cam.Z*Scale};
    }
    LastCapture=Clock;
    LastFocus=Site;
    LastYaw=Yaw;
    LastZoom=Zoom;
    FrontierStudioCapture::Submit(*Lens,true);
    ++Frames;
    return Lens->TextureTarget;
}
}
