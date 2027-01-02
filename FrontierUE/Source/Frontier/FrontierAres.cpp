#include "FrontierAres.h"
#include "FrontierRelief.h"
#include "Async/ParallelFor.h"
#include "FrontierJetSurface.inl"
#include "FrontierRuinsFX.h"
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
    bool Blackout=false,Overview=false,Street=false;
    void Reset()
    {
        Frame(V::ZeroVector);
        for(auto& L:S)
        {
            L.UV.Reset(); L.T.Reset(); L.P.Reset(); L.N.Reset();
            L.Indices.Reset(); L.Ink.Reset();
        }
    }
    void Frame(V P,double Yaw=0) { Origin=P; X=Polar(1,Yaw); Y=V(-X.Y,X.X,0); }
    V Axis(V P) const {return X*P.X+Y*P.Y+Up*P.Z;}
    void Face(V A,V B,V C,V D,uint32 Color,bool Four)
    {
        if(Blackout && (Color==Cyan || Color==Amber)) Color=Black;
        const int32 Slot=Color==Cyan?2:Color==Amber?3:Surface;
        auto& Out=S[Slot];
        const V Normal=Axis(V::CrossProduct(B-A,C-A).GetSafeNormal());
        const int Base=Out.P.Num();
        // All six faces of a brace use the same paint. Quantize each sRGB
        // value once and avoid repeating the conversion in every traffic pose.
        static const auto Linear=[]()
        {
            TStaticArray<uint8,256> Table;
            for(int32 I=0;I<256;++I)
                Table[I]=FLinearColor::FromSRGBColor(FColor(uint8(I),0,0)).ToFColor(false).R;
            return Table;
        }();
        const FColor Paint(Linear[uint8(Color>>16)],Linear[uint8(Color>>8)],Linear[uint8(Color)]);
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
        // The overview lens is above all street traffic. Cull only horizontal
        // undersides, never the oblique beams, shuttle, or inspection view.
        if(!Street || H.X!=0. || H.Y!=0. || H.Z<=0.) Quad(D,C,B,A,Color);
        Quad(A+L,B+L,C+L,D+L,Color);
        Quad(A,B,B+L,A+L,Color);Quad(B,C,C+L,B+L,Color);
        Quad(C,D,D+L,C+L,Color);Quad(D,A,A+L,D+L,Color);
    }
    void Box(V P,V Full,uint32 Color,double Yaw=0)
    {
        const V Forward=Yaw==0.?V::ForwardVector:Polar(1.,Yaw);
        Block(P,Forward*(Full.X*.5),V(-Forward.Y,Forward.X,0.)*(Full.Y*.5),Up*(Full.Z*.5),Color);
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
            if(!Street) Tri(P,P+B*R,P+A*R,Color);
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
        const int Count=Overview?7:12;
        for(int I=0;I<Count;++I)
        {
            auto Pt=[&](int J){return P+Polar(1,J*360./Count)*V(RX,RY,1.);};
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
#include "FrontierAresRecovery.inl"
#include "FrontierAresActivity.inl"


void Sweep(FKit& K,int R,double Time)
{
    if(!R) return;
    K.Frame(Plot(3)+Up*Recovery::Fracture(Up*(12.60+R*.125),3,R).Z,Time*23.);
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
    Lens->ShowFlags.SetDynamicShadows(FrontierMobile::ArtDetail());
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
    // Only the offscreen target uses the sampling cap. Picking and projection
    // stay in logical units across all screen sizes and quality settings.
    const double Scale=Samples/100.;
    Lens->FOVAngle=float(FMath::RadiansToDegrees(2.*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(21.6))*ViewWidth/Width)));
    auto* Target=NewObject<UTextureRenderTarget2D>(Lens,NAME_None,RF_Transient);
    Target->RenderTargetFormat=RTF_RGBA8_SRGB;
    Target->TargetGamma=2.2f;
    Target->ClearColor=FLinearColor(.033f,.016f,.007f,1);
    Target->InitAutoFormat(FMath::CeilToInt(ViewWidth*Scale),FMath::CeilToInt(Height*Scale));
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
    Light->SetCastShadows(FrontierMobile::ArtDetail());
    Light->SetSourceRadius(126.f);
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
    auto* Rock=FrontierRelief::Select(TEXT("Ground"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail")));
    auto* Alloy=FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")));
    auto* Enamel=FrontierRelief::Select(TEXT("Alloy"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy")));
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
    Terrain->SetCastShadow(FrontierMobile::ArtDetail());
    Terrain->SetMaterial(1,Enamel);

    for(int I=0;I<6;++I)
    {
        Districts[I]=Make();
        Districts[I]->SetCastShadow(FrontierMobile::ArtDetail());
        Districts[I]->SetMaterial(1,Enamel);
        if(I!=5) Districts[I]->SetRelativeLocation(FrontierAres::Plot(I)*100.);
        LastLevels[I]=-1;
    }
    Works=Make();
    Life=Make();
    Life->SetCastShadow(FrontierMobile::ArtDetail());
    Atmosphere=Make();
    Frames=BuildPhase=0;
    Activity=MakeShared<FrontierAres::FActivity>();
    Activity->Stage(*Atmosphere.Get());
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

UTexture* FAres::Render(AActor& Owner,const FrontierBase::FState& State,int32 Site,float Yaw,float Zoom,float ExtraWidth,float PixelScale)
{
    using namespace FrontierAres;
    const double Span=Width+2.*ExtraWidth;
    // Avoid rendering unused pixels on a small HUD. Preserve the previous
    // quality cap on larger displays. A one-percent step avoids resize jitter.
    const int32 Q=FMath::Clamp(FrontierStudioCapture::Quality(),0,3);
    const int32 Cap=FMath::CeilToInt(100.*FMath::Max(6,5+Q)/6.);
    const int32 PixelBudget=FMath::CeilToInt(100.*PixelScale*(Q>=3?1.18:1.04));
    const int32 Needed=FrontierMobile::ArtDetail()?184:FMath::Clamp(PixelBudget,80,Cap);
    if(!FMath::IsNearlyEqual(ViewWidth,Span,.5) || Needed!=Samples)
    {
        Samples=Needed;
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
    bool Dirty[7]={};
    Dirty[6]=LastLevels[0]<0;
    int Built=0;
    for(int I=0;I<6;++I)
    {
        const int Level=State.Levels[I];
        if(Level) ++Built;
        if(LastLevels[I]==Level) continue;
        Force=true;
        Changed=true;
        Dirty[I]=true;
        LastLevels[I]=Level;
    }
    const int Active=State.Site>=0 && State.Site<6 ? State.Site : INDEX_NONE;
    const double Progress=Active>=0 && State.Duration>0?
        FMath::Clamp(1.-double(State.Remaining)/State.Duration,0.,1.):0.;
    const FPopulation People(State);
    if(WorkSite!=Active || Changed)
    {
        WorkSite=Active;
        Force=true;
        if(IsBuilding())
        {
            FKit Framework;
            Recovery::Scaffold(Framework,WorkSite,LastLevels[WorkSite]);
            Framework.Bake(*Works.Get());
        }
        else Works->ClearAllMeshSections();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARES_LIFE hq=%d population=%d vehicles=%d drones=%d work=%d ruins=%d atlas=%d"),
            LastLevels[0],People.Walkers,People.Trucks+People.Tugs,People.Couriers,WorkSite,6-Built,int(Activity->HasAtlas));
    }
    auto& Pending=Activity->Pending;
    if(Changed || Pending)
    {
        auto& Cache=Activity->Shadows;
        // First open can be expensive even with an otherwise smooth frame
        // rate. Split the real geometry, projection and submission. A level
        // change invalidates pending work before any stale mesh can be shown.
        if(Changed)
        {
            if(Dirty[6] || Pending)
            {
                Dirty[6]=true;
                Cache.Size=FrontierMobile::ArtDetail()?1536:512+128*FrontierStudioCapture::Quality();
                Cache.Floor.Reset();
            }
            Pending=MakeUnique<FBake>(Cache.Size);
        }
        auto& Job=*Pending;
        auto& Geometry=Job.Geometry;
        const bool Opening=Dirty[6] || Job.Phase>0;
        if(Opening) for(bool& Part:Dirty) Part=true;
        if(!Job.Phase)
        {
            const double MeshStart=FPlatformTime::Seconds();
            auto Construct=[&](int32 I)
            {
                if(!Dirty[I]) return;
                // Reserve only the main opaque stream, in its owning worker.
                // The basin has shared rock vertices and the districts use
                // mostly separate quads. These are capacity hints, never caps.
                auto& Surface=Geometry[I].S[1];
                constexpr int32 Faces[]={20000,6400,7600,8200,6800,15000,88000};
                const int32 Vertices=I==6?148000:Faces[I]*2;
                Surface.P.Reserve(Vertices);
                Surface.N.Reserve(Vertices);
                Surface.Ink.Reserve(Vertices);
                Surface.Indices.Reserve(Faces[I]*3);
                if(I==6) Basin(Geometry[I]);
                else SiteMesh(Geometry[I],I,LastLevels[I]);
            };
            // Start the large, independent terrain job before smaller structures.
            if(Dirty[6]) ParallelFor(7,[&](int32 N){Construct(N?N-1:6);},EParallelForFlags::Unbalanced);
            else for(int32 I=0;I<6;++I) Construct(I);
            Job.MeshMs=1000.*(FPlatformTime::Seconds()-MeshStart);
            Job.Phase=1;
            if(Opening) { BuildPhase=1; return nullptr; }
        }
        if(Job.Phase==1)
        {
            ProjectColony(Job,Dirty,Cache);
            Job.Phase=2;
            if(Opening) { BuildPhase=2; return nullptr; }
        }
        const double SubmitStart=FPlatformTime::Seconds();
        LightColony(Job,Dirty,Cache,*Receiver.Get());
        const double LightReady=FPlatformTime::Seconds();
        if(Dirty[6]) Activity->Faces[6]=Geometry[6].Bake(*Terrain.Get());
        const int Ground=Activity->Faces[6];
        int Structure=0;
        for(int I=0;I<6;++I)
        {
            if(Dirty[I]) Activity->Faces[I]=Geometry[I].Bake(*Districts[I].Get());
            Structure+=Activity->Faces[I];
        }
        const double Uploaded=FPlatformTime::Seconds();
        const double UploadMs=1000.*(Uploaded-LightReady);
        const double VertexMs=1000.*(LightReady-SubmitStart);
        const double Total=Job.MeshMs+Job.ProjectionMs+VertexMs+UploadMs;
        const double Longest=Opening?FMath::Max3(Job.MeshMs,Job.ProjectionMs,VertexMs+UploadMs):Total;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARES ground=%d structures=%d districts=%d render=%dx%d prepare=%.1fms mesh=%.1fms light=%.1fms upload=%.1fms longest=%.1fms phases=%d"),
            Ground,Structure,Built,Lens->TextureTarget->SizeX,Lens->TextureTarget->SizeY,Total,
            Job.MeshMs,Job.ProjectionMs+VertexMs,UploadMs,Longest,Opening?3:1);
        BuildPhase=0;
        Force=true;
        Changed=true;
        Pending.Reset();
    }
    if(!Force && Frames>=4 && !FrontierStudioCapture::Ready(Clock-LastCapture,FrontierMobile::ArtDetail()?1./30.:1./15.))
        return Lens->TextureTarget;
    const double Focus=FMath::SmoothStep(1.,2.05,double(Zoom));
    const FRotator Rot(-26.+Focus*3.,Yaw,0);
    // Keep the entire front gate in view. For close inspection target the
    // middle of the selected structure, including the dish at maximum height.
    const double TargetZ=LastLevels[Site]?(Site==3?9.5:Site==0?9.1:Site==5?2.45:5.8):
        Site==0?6.73:Site==5?1.79:4.29;
    const double Range=FMath::Lerp(121.5,Site==0?163.:Site==3?151.:125.,Focus);
    const V Eye=Plot(Site)*Focus+Up*FMath::Lerp(-.2,TargetZ,Focus)-Rot.Vector()*(Range/Zoom);
    FKit& Motion=Activity->Motion;
    const bool Overview=Zoom<1.55f && !FrontierMobile::ArtDetail();
    const bool SameTraffic=Motion.Overview==Overview && !Changed;
    Motion.Reset();
    Motion.Overview=Overview;
    Motion.Surface=1;
    Traffic(Motion,Clock,People,State.Levels[0],Built,*Jets,Eye);
    Sweep(Motion,State.Levels[3],Clock);
    if(IsBuilding()) Recovery::Assemble(Motion,WorkSite,LastLevels[WorkSite],Clock,Progress);
    Motion.Frame(V::ZeroVector);
    Activity->Plumes(*Atmosphere.Get(),Clock,Eye,State,Progress);
    Motion.Bake(*Life.Get(),SameTraffic);
    Lens->SetRelativeLocationAndRotation(Eye*100.,Rot);
    for(int I=0;I<6;++I)
    {
        const double Tops[]={19.4,11.3,12.5,17.4,12.9,6.6};
        const double RuinTops[]={12.74,8.85,9.12,7.94,7.66,3.54};
        const V Cam=Rot.UnrotateVector(Plot(I)+Up*(LastLevels[I]?Tops[I]+LastLevels[I]*.125:RuinTops[I])-Eye);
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
