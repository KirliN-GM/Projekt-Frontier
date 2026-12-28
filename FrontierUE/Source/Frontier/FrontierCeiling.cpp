#include "FrontierGame.h"
#include "FrontierHabitatView.h"
#include "FrontierOrbits.inl"
#include "FrontierMenuSave.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

// Only the viewing pilot owns these transient components. Sections are
// uploaded once. Animation changes rigid transforms, never vertex buffers.
struct FFrontierCanopy
{
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Parts;
    int32 Triangles=0;
    bool Indoor=false,Visible=true;
#if WITH_DEV_AUTOMATION_TESTS
    TArray<FTransform> Initial;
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

    void Build(AFrontierPilot& Pilot,const FFrontierMap& Site)
    {
        using namespace FrontierCanopy;
        Indoor=Site.bIndoor;
        const int32 Map=Site.Id;
        const bool Fine=!FrontierMobile::Enabled();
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
            auto* Metal=FrontierHabitat::Coating(Armor);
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
            switch(Item)
            {
                case Dusk: Surface.Skydome(Map,Fine); break;
                case Stars: Surface.Starfield(Map,Fine); break;
                case Giant: case Moon: case FarWorld: Surface.World(Map,Item,Fine); break;
                case Ice: case Ember: Surface.Comet(Item==Ember); break;
                default: break;
            }
            Finish(Pilot,Surface.section,Glow,FTransform::Identity);
        }
    }

    void Present(bool Enabled,int32 Map,const FVector& Eye,double Seconds)
    {
        using namespace FrontierCanopy;
        if(Visible!=Enabled)
        {
            for(const auto& Part:Parts) if(Part.IsValid()) Part->SetVisibility(Enabled);
            Visible=Enabled;
        }
        if(!Enabled || Indoor) return;
        for(int32 I=0;I<Parts.Num();++I)
        {
            auto* Part=Parts[I].Get();
            if(!Part)continue;
            const auto Body=Resolve(Layer(I),Map,Seconds);
            const FRotator Sky(Body.pitch,Body.yaw,Body.roll);
            const auto At=Eye+Sky.Vector()*(100.*Body.radius);
            FQuat Attitude=Sky.Quaternion();
            if(I==Ark) Attitude*=FRotator(3.,68.,2.*FMath::Sin(Seconds*.32)).Quaternion();
            const FVector Scale=I==Ark?FVector(1.,1.16,1.36):FVector::OneVector;
            Part->SetWorldTransform(FTransform(Attitude,At,Scale));
        }
    }
};

void AFrontierPilot::UpdateCeiling(bool Enabled)
{
    if(!Canopy)
    {
        if(!Enabled || !HasMissionView() || !Campaign.Maps.IsValidIndex(Shared->MapId-1))return;
        Canopy=MakeShared<FFrontierCanopy>();
        Canopy->Build(*this,Campaign.Maps[Shared->MapId-1]);
    }
    Canopy->Present(Enabled,Shared->MapId,View->GetComponentLocation(),GetWorld()->GetTimeSeconds());
}

#if WITH_DEV_AUTOMATION_TESTS
void AFrontierPilot::InspectCanopy()
{
    if(FrameIndex==1) Preferences->ViewMode=0;
    if(FrameIndex==9) Preferences->ViewMode=1;
    if(FrameIndex==20) Preferences->ViewMode=2;
    if(FrameIndex==31) AimPitch=Campaign.Maps[Shared->MapId-1].bIndoor?43.f:Shared->MapId==9?46.f:32.f;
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
            for(int32 I=0;I<C.Parts.Num();++I)
            {
                const auto* Part=C.Parts[I].Get();
                if(!Part) {OK=false;continue;}
                const FTransform Pose=Part->GetComponentTransform();
                OK &= !Pose.ContainsNaN() && Part->IsRegistered() && Part->IsVisible()==Enabled &&
                    Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    !Part->CanEverAffectNavigation() && Part->GetMaterial(0)!=nullptr;
                if(FrameIndex==18) C.Initial.Add(Pose);
                if(FrameIndex==46 && !Inside)
                {
                    if(I==FrontierCanopy::Dusk)
                        OK &= Pose.GetLocation().Equals(View->GetComponentLocation(),1.);
                    else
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
