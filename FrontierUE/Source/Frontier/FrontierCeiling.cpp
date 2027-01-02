#include "FrontierGame.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "FrontierHabitatView.h"
#include "FrontierOrbits.inl"
#include "FrontierBridge.inl"
#include "FrontierMenuSave.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Materials/MaterialInstanceDynamic.h"

// Only the viewing pilot owns these transient components. The sky uses
// rigid transforms. The bridge updates only its small live sections.
struct FFrontierCanopy
{
    FrontierCanopy::Bridge Forward;
    double Motion=0.;
    uint64 MotionFrame=MAX_uint64;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Parts;
    int32 Triangles=0;
    bool Indoor=false,Visible=true;
#if WITH_DEV_AUTOMATION_TESTS
    TArray<FTransform> Initial;
    FVector Sweep=FVector::ZeroVector;
    FVector2D Drift=FVector2D::ZeroVector;
#endif

    UProceduralMeshComponent* Piece(AFrontierPilot& Pilot)
    {
        auto* Part=NewObject<UProceduralMeshComponent>(&Pilot,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Parts.Add(Part);
        return Part;
    }

    void Finish(AFrontierPilot& Pilot,const FProcMeshSection& Surface,UMaterialInterface* Material,
        const FTransform& Pose,const FProcMeshSection* Lights=nullptr,UMaterialInterface* Signal=nullptr,float Cull=0)
    {
        auto* Part=Piece(Pilot);
        Part->SetWorldTransform(Pose);
        Part->SetCullDistance(Cull);
        Part->SetMaterial(0,Material);
        Part->SetProcMeshSection(0,Surface);
        Triangles+=Surface.ProcIndexBuffer.Num()/3;
        if(Lights && !Lights->ProcIndexBuffer.IsEmpty())
        {
            Part->SetMaterial(1,Signal?Signal:Material);
            Part->SetProcMeshSection(1,*Lights);
            Triangles+=Lights->ProcIndexBuffer.Num()/3;
        }
        Part->RegisterComponent();
    }

    void Build(AFrontierPilot& Pilot,const FFrontierMap& Site,bool Orbital)
    {
        using namespace FrontierCanopy;
        Indoor=Site.bIndoor && !Orbital;
        const int32 Map=Site.Id;
        const bool Fine=FrontierMobile::ArtDetail();
        auto* Armor=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        UMaterialInstanceDynamic* Lamps=nullptr;
        if(Signal)
        {
            Lamps=UMaterialInstanceDynamic::Create(Signal,&Pilot);
            Lamps->SetVectorParameterValue(TEXT("Color"),Hue(Indoor?FrontierLanding::Profiles[Map-1].Lamp:0x73D7FF)*.75f);
        }
        if(Indoor)
        {
            const Roof Design(Map,Site.Sectors.Num());
            const FTransform Frame=Map==1?FTransform(FRotator(0,90,0),FVector(850,0,0)):FTransform::Identity;
            auto* Metal=FrontierHabitat::Coating(Armor,Map);
            FrontierHabitat::FLayer Shell(Design.style,Metal!=Armor);
            Design.Shell(Shell);
            Finish(Pilot,Shell.Sections[0],Metal,Frame);
            for(int32 I=-1;I*50.<Design.end;++I)
            {
                FrontierHabitat::FLayer Cell(Design.style,Metal!=Armor);
                Design.Cell(Cell,I,Fine);
                Finish(Pilot,Cell.Sections[0],Metal,FTransform(FVector(5000.*I,0,0))*Frame,
                    &Cell.Sections[1],Lamps,Fine?14300.f:9900.f);
            }
            return;
        }

        auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/MapOne/M_Dock.M_Dock"));
        if(!Glow) Glow=Armor;
        for(int32 I=0;I<Layers;++I)
        {
            const auto Item=Layer(I);
            if(Item==Ark)
            {
                FrontierHabitat::FLayer Hull(Map,false);
                Carrier(Hull,Map);
                Finish(Pilot,Hull.Sections[0],Glow,FTransform::Identity,&Hull.Sections[1],Lamps);
                continue;
            }
            Mesh Surface(Item==Stars?(Fine?12800:8100):Item==Dusk || Item==Giant?(Fine?8064:5120):1580);
            UMaterialInstanceDynamic* PlateShader=nullptr;
            switch(Item)
            {
                case Dusk:
                    PlateShader=PlateMaterial(Pilot,Plate::Nebula,FLinearColor(.71f,.79f,.96f));
                    Surface.Skydome(Map,Fine);
                    break;
                case Stars: Surface.Starfield(Map,Fine); break;
                case Giant: case Moon: case FarWorld:
                    if(Item==Moon)PlateShader=PlateMaterial(Pilot,Plate::Ocean,FLinearColor(1.2f,1.2f,1.2f));
                    Surface.World(Map,Item,Fine);
                    break;
                case Ice: case Ember:
                    PlateShader=PlateMaterial(Pilot,Plate::Tail,
                        Item==Ice?FLinearColor(3.35f,3.8f,4.7f):FLinearColor(4.8f,2.1f,.84f));
                    if(PlateShader)TrailMesh(Surface);
                    else Surface.Comet(Item==Ember);
                    break;
                default: break;
            }
            Finish(Pilot,Surface.section,PlateShader?PlateShader:Glow,FTransform::Identity);
        }
    }

    void Present(bool Enabled,int32 Map,const FVector& Eye,bool Orbital)
    {
        using namespace FrontierCanopy;
        const double Seconds=Motion;
        // Check the components as well as the cached mode. A restored
        // viewport can be in the same mode with some layers still hidden.
        for(const auto& Part:Parts) if(Part.IsValid() && Part->IsVisible()!=Enabled)Part->SetVisibility(Enabled);
        Visible=Enabled;
        if(!Enabled || Indoor) return;
        for(int32 I=0;I<Parts.Num();++I)
        {
            auto* Part=Parts[I].Get();
            if(!Part)continue;
            const auto Body=Resolve(Layer(I),Map,Seconds);
            FRotator Sky(Body.pitch,Body.yaw,Body.roll);
            if(Orbital)
            {
                // The dock is in a much lower orbit than the ground levels.
                // Leave clear space around the Kestrel's flight path.
                if(I==Moon)Sky=FRotator(-5.,(Map==8?13.:-13.)+.24*Seconds,0.);
                if(I==Giant || I==Ark)Sky.Yaw+=116.;
            }
            const auto At=Eye+Sky.Vector()*(100.*Body.radius);
            FQuat Attitude=Sky.Quaternion();
            if(I==Ark) Attitude*=FRotator(3.,68.,2.*FMath::Sin(Seconds*.32)).Quaternion();
            const FVector Scale=I==Ark?FVector(1.,1.16,1.36):Orbital && I==Moon?FVector(2.42):FVector::OneVector;
            Part->SetWorldTransform(FTransform(Attitude,At,Scale));
        }
    }
};

void AFrontierPilot::UpdateCeiling(bool Enabled)
{
    if(!HasMissionView() || !Shared || !Campaign.Maps.IsValidIndex(Shared->MapId-1))return;
    const int32 Map=Shared->MapId;
    const auto& Site=Campaign.Maps[Map-1];
    const bool Orbital=Shared->Shuttle && (Map==1 || Map==8);
    if(HiddenBackdrop.IsValid() && !Deck.bOpen && !Range.Active())SetMenuBackdropHidden(false);
    // A standalone editor game can start with an empty shader cache. Stage
    // the hidden sky alongside the terrain so switching from Top to Shoulder
    // does not expose a black dome while its material is being built.
#if WITH_EDITOR
    const bool StageScene=!Canopy && !GIsEditor && GetNetMode()==NM_Standalone && FrontierMissions::Playable(Map);
#else
    constexpr bool StageScene=false;
#endif
    if(!Canopy && !Enabled && !Orbital && Map!=1 && !StageScene)return;
    if(!Canopy)Canopy=MakeShared<FFrontierCanopy>();
    auto& C=*Canopy;
    if(C.MotionFrame!=GFrameCounter)
    {
        C.MotionFrame=GFrameCounter;
        // No real-time catch-up after backgrounding on a paused mission.
        if(!Deck.bPaused && !Deck.bOpen)C.Motion+=FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.1f);
    }
    if(C.Parts.IsEmpty() || C.Indoor!=(Site.bIndoor && !Orbital))
    {
        for(const auto& Part:C.Parts)if(Part.IsValid())Part->DestroyComponent();
        C.Parts.Reset();
        C.Triangles=0;
        C.Build(*this,Site,Orbital);
    }
    const FVector Eye=View->GetComponentLocation();
    C.Present(Enabled || Orbital,Map,Eye,Orbital);
    if(Map==1)C.Forward.Present(*this,C.Motion,Eye,!Orbital);
#if WITH_EDITOR
    if(StageScene)
    {
        auto& Compiler=FAssetCompilingManager::Get();
        const int32 Pending=Compiler.GetNumRemainingAssets();
        Compiler.FinishAllCompilation();
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_SCENE_READY map=%d pending=%d remaining=%d"),Map,Pending,Compiler.GetNumRemainingAssets());
    }
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
void AFrontierPilot::InspectCanopy()
{
    if(FrameIndex==1) Preferences->ViewMode=0;
    if(FrameIndex==9) Preferences->ViewMode=1;
    if(FrameIndex==20) Preferences->ViewMode=2;
    if(FrameIndex==24 && Canopy)
    {
        // Simulate layers hidden by a stale viewport without forcing a
        // camera mode change. The normal gameplay path must recover them.
        if(Canopy->Parts.Num() && Canopy->Parts[0].IsValid())Canopy->Parts[0]->SetVisibility(false);
        if(auto* Bridge=Canopy->Forward.deck.Get())Bridge->SetVisibility(false);
        SetMenuBackdropHidden(true);
    }
    if(FrameIndex==31) AimPitch=30.f;
    if(Shared->MapId==1 && FrameIndex>=31 && FrameIndex<=43)
    {
        View->SetWorldLocationAndRotation(FVector(2460,0,215),FRotator(8,0,0));
        View->SetFieldOfView(100.f);
    }
    if(FrameIndex==48) Preferences->ViewMode=0;
    if(FrameIndex==7 || FrameIndex==18 || FrameIndex==29 || FrameIndex==46 || FrameIndex==54)
    {
        const bool Enabled=FrameIndex!=7 && FrameIndex!=54;
        const bool Inside=Campaign.Maps[Shared->MapId-1].bIndoor;
        bool OK=Canopy.IsValid() || FrameIndex==7;
        if(Canopy)
        {
            auto& C=*Canopy;
            OK &= Inside==C.Indoor && Enabled==C.Visible && C.Triangles>2000;
            OK &= Inside?C.Parts.Num()>=6:C.Parts.Num()==FrontierCanopy::Layers;
            if(FrameIndex==29)OK &= !HiddenBackdrop.IsValid();
            if(Shared->MapId==1)
            {
                using Bridge=FrontierCanopy::Bridge;
                auto* B=C.Forward.deck.Get();
                OK &= B && B->IsRegistered() && B->IsVisible() && C.Forward.textured &&
                    B->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !B->CanEverAffectNavigation();
                for(int S=0;B && S<Bridge::Count;++S)
                {
                    const auto* Patch=B->GetProcMeshSection(S);
                    if(!Patch || Patch->ProcVertexBuffer.IsEmpty() || !B->GetMaterial(S)){OK=false;continue;}
                    const auto& V=Patch->ProcVertexBuffer[0];
                    if(S==Bridge::Live)
                    {
                        if(FrameIndex==18)C.Sweep=V.Position;
                        if(FrameIndex==46)OK &= !V.Position.Equals(C.Sweep,.01);
                    }
                    if(S==Bridge::Field)
                    {
                        if(FrameIndex==18)C.Drift=V.UV0;
                        if(FrameIndex==46)OK &= !V.UV0.Equals(C.Drift,.00001);
                    }
                }
            }
            for(int32 I=0;I<C.Parts.Num();++I)
            {
                const auto* Part=C.Parts[I].Get();
                if(!Part) {OK=false;continue;}
                const FTransform Pose=Part->GetComponentTransform();
                OK &= !Pose.ContainsNaN() && Part->IsRegistered() && Part->IsVisible()==Enabled &&
                    Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    !Part->CanEverAffectNavigation() && Part->GetMaterial(0)!=nullptr;
                if(!Inside && (I==FrontierCanopy::Dusk || I==FrontierCanopy::Moon ||
                    I==FrontierCanopy::Ice || I==FrontierCanopy::Ember))
                    OK &= Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0))!=nullptr;
                if(FrameIndex==18) C.Initial.Add(Pose);
                if(FrameIndex==46 && !Inside)
                {
                    if(I==FrontierCanopy::Dusk)
                        OK &= Pose.GetLocation().Equals(View->GetComponentLocation(),1.);
                    OK &= C.Initial.IsValidIndex(I) && !C.Initial[I].GetRotation().Equals(Pose.GetRotation(),1.e-7);
                }
            }
        }
        if(!OK) UE_LOG(LogTemp,Error,TEXT("FRONTIER_SKY FAIL map=%d frame=%d"),Shared->MapId,FrameIndex);
        if(FrameIndex==54 && OK) UE_LOG(LogTemp,Display,TEXT("FRONTIER_SKY PASS map=%d indoor=%d components=%d triangles=%d"),
            Shared->MapId,int32(Inside),Canopy->Parts.Num(),Canopy->Triangles);
    }
}
#endif
