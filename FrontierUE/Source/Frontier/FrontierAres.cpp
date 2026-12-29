#include "FrontierAres.h"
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
    Black=0x101C29,Clay=0x9D4930,Brass=0xEFA33D,Red=0xC04022,Orange=0xF57524,
    Glass=0x17617C,Blue=0x287E97,Cyan=0x46ECFF,Amber=0xFFB32A;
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
            else Mesh.CreateMeshSection(I,L.P,L.Indices,L.N,{},L.Ink,{},false);
            Count+=L.Indices.Num()/3;
        }
        return Count;
    }
};

#include "FrontierAresBasin.inl"
#include "FrontierAresSites.inl"
#include "FrontierAresTraffic.inl"


void Sweep(FKit& K,int R,double Time)
{
    if(!R) return;
    K.Frame(Plot(3)+Up*(10.21+R*.125),Time*23.);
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
    Lens->FOVAngle=43;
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
    Post.AutoExposureBias=-.32f;
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1,1,1,1.12);
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.14f;
    const bool Mobile=FrontierMobile::Enabled();
    if(Mobile) FrontierStudioCapture::ConfigureMobile(*Lens);
    const int Width=Mobile?16+2*FrontierStudioCapture::Quality():32;
    auto* Target=NewObject<UTextureRenderTarget2D>(Lens,NAME_None,RF_Transient);
    Target->RenderTargetFormat=RTF_RGBA8_SRGB;
    Target->TargetGamma=2.2f;
    Target->ClearColor=FLinearColor(.033f,.016f,.007f,1);
    Target->InitAutoFormat(45*Width,22*Width);
    Target->UpdateResourceImmediate(true);
    Lens->TextureTarget=Target;
    Lens->RegisterComponent();
    auto* Light=NewObject<UPointLightComponent>(Actor,NAME_None,RF_Transient);
    Light->SetupAttachment(Root);
    Light->SetRelativeLocation(FVector(-4200,-5800,6900));
    Light->SetUseInverseSquaredFalloff(false);
    Light->SetLightColor(FLinearColor(1.f,.82f,.63f));
    Light->SetIntensity(6.6f);
    Light->SetAttenuationRadius(18300.f);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
    auto* Rock=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail"));
    auto* Alloy=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail"));
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    if(!Rock || !Alloy || !Glow)
    {
        Camera.Reset();
        Actor->Destroy();
        return false;
    }
    auto* Lamp=UMaterialInstanceDynamic::Create(Glow,Actor);
    Lamp->SetVectorParameterValue(TEXT("Color"),FLinearColor(.025f,1.3f,1.7f));
    auto* Beacon=UMaterialInstanceDynamic::Create(Glow,Actor);
    Beacon->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.86f,.49f,.048f));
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
    Terrain=Make();
    FrontierAres::FKit Floor;
    FrontierAres::Basin(Floor);
    Floor.Bake(*Terrain.Get());
    for(int I=0;I<6;++I)
    {
        Districts[I]=Make();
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

UTexture* FAres::Render(AActor& Owner,const FrontierBase::FState& State,int32 Site,float Yaw,float Zoom)
{
    using namespace FrontierAres;
    if(!Camera.IsValid() && !Init(Owner)) return nullptr;
    auto* Lens=Camera.Get();
    Clock+=FMath::Clamp(double(FApp::GetDeltaTime()),0.,.12);
    bool Force=Yaw!=LastYaw || Zoom!=LastZoom || Site!=LastFocus;
    int Built=0;
    for(int I=0;I<6;++I)
    {
        const int Level=State.Levels[I];
        if(Level) ++Built;
        if(LastLevels[I]==Level) continue;
        Force=true;
        FKit Block;
        SiteMesh(Block,I,Level);
        Block.Bake(*Districts[I].Get());
        if(LastLevels[I]>=0 && Level>LastLevels[I])
        {
            if(IsBuilding()) Districts[WorkSite]->SetRelativeScale3D(V::OneVector);
            WorkSite=I;
            Started=Clock;
        }
        LastLevels[I]=Level;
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
    const FRotator Rot(-39.+Focus*9.,Yaw,0);
    // Keep the entire front gate in view. For close inspection target the
    // middle of the selected structure, including the dish at maximum height.
    const double Height=LastLevels[Site]?(Site==3?8.3:Site==0?6.6:Site==5?2.45:3.6):1.6;
    const V Eye=Plot(Site)*Focus+Up*FMath::Lerp(-1.45,Height,Focus)-Rot.Vector()*(140./Zoom);
    FKit Motion;
    Motion.Surface=1;
    Traffic(Motion,Clock,State.Levels[0],Built,*Jets,Eye);
    Sweep(Motion,State.Levels[3],Clock);
    Motion.Bake(*Life.Get(),true);
    Lens->SetRelativeLocationAndRotation(Eye*100.,Rot);
    for(int I=0;I<6;++I)
    {
        const double Tops[]={16.9,8.5,9.3,17.,10.,7.7};
        const V Cam=Rot.UnrotateVector(Plot(I)+Up*(LastLevels[I]?Tops[I]+LastLevels[I]*.125:5.85)-Eye);
        double Scale=450./(FMath::Tan(43.*Tau/720.)*FMath::Max(.01,Cam.X));
        Markers[I]={450.+Cam.Y*Scale,220.-Cam.Z*Scale};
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
