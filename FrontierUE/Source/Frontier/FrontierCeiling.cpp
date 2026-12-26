#include "FrontierGame.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// Both source levels have open tops for the orbit camera. Only close views need a
// roof. Four instanced batches, no collision, nav mesh contributions or shadow maps.
void AFrontierPilot::UpdateCeiling(bool Enabled)
{
    if (!Ceiling.IsEmpty())
    {
        if (Ceiling[0]->IsVisible()!=Enabled)
            for (auto& Batch:Ceiling) Batch->SetVisibility(Enabled);
        return;
    }
    if (!Enabled) return;
    auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    const FColor Colors[]={{55,74,89},{27,34,44},{91,117,127},{124,219,248}};
    for (int32 I=0;I<4;++I)
    {
        auto* Batch=NewObject<UInstancedStaticMeshComponent>(this);
        Batch->SetStaticMesh(Cube);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetGenerateOverlapEvents(false);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetCastShadow(false);
        if (Signal)
        {
            auto* Mat=UMaterialInstanceDynamic::Create(Signal,Batch);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Colors[I])*(I==3?.62f:.115f));
            Batch->SetMaterial(0,Mat);
        }
        else Tint(Batch,Colors[I]);
        Ceiling.Add(Batch);
    }
    auto Panel=[&](int32 Batch,float U,float V,float Z,float Length,float Width,float Height)
    {
        FVector Pos(U,V,Z), Size(Length,Width,Height);
        if (Shared->bShip)
        {
            Swap(Pos.X,Pos.Y);
            Swap(Size.X,Size.Y);
            Pos.X+=850.f;
        }
        Ceiling[Batch]->AddInstance(FTransform(FQuat::Identity,Pos,Size*.01f),false);
    };
    const float Center=Shared->bShip?10700:30100, Span=Shared->bShip?28600:66200;
    const float Z=Shared->bShip?1430:Shared->MapId==16?1070:1700, Width=Shared->bShip?12000:8600;
    Panel(0,Center,0,Z+18,Span,Width,36);
    // Outer bulkheads also close the horizon seen from high walkways.
    for (int32 Sign:{-1,1})
    {
        Panel(0,Center,Sign*Width*.5f,Z*.5f,Span,24,Z+24);
        Panel(0,Center+Sign*Span*.5f,0,Z*.5f,24,Width,Z+24);
    }
    for (float U=Center-Span*.5f;U<Center+Span*.5f;U+=860)
    {
        Panel(1,U,0,Z-42,48,Width,84);
        Panel(2,U,0,Z-86,62,Width,8);
        for (float V=-Width*.5f+600;V<Width*.5f;V+=1200)
        {
            Panel(1,U+430,V,Z-35,860,108,66);
            Panel(2,U+430,V,Z-73,536,72,16);
            Panel(3,U+430,V,Z-85,480,34,10);
        }
    }
    for (auto& Batch:Ceiling) Batch->RegisterComponent();
}
