#pragma once
#include "CoreMinimal.h"

class AActor;
namespace FrontierCreature {struct FSkin;}
class UFrontierPoseMesh;

// One render component per visible actor. Skeletons and immutable bind data are shared.
// Index 0..25 is FoeCatalog, 26..41 is the boss of map Index-25 (same as the atlas), 42..47 are variants.
struct FFrontierCreature
{
    static bool Available();
    static void Prepare(int32 Index);
    int32 CloseTriangles() const;
    void Recoil(const FVector& Shot,float Damage,bool Plated,bool Broken,float Time);
    bool Draw(AActor& Owner,int32 Index,const FVector& Feet,float Yaw,float Time,
              float Height,float Windup,float Strike,float Hit,float Interval=.025f);
    void Hide(float Time,bool Dead);

private:
    TWeakObjectPtr<UFrontierPoseMesh> Mesh;
    TSharedPtr<const FrontierCreature::FSkin> Detail;
    FVector LastFeet=FVector::ZeroVector,Blow=FVector::ZeroVector,Lean=FVector::ZeroVector;
    int32 Model=INDEX_NONE;
    float Last=-1,Death=-1,Step=0,Walk=0,HitAt=-1,Force=0;
    double SlideLimit=0;
    uint8 LastCues=0;
    bool Cold=false;
};
