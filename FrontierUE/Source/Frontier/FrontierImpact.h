#pragma once

#include "FrontierFrustum.h"
#include "FrontierReaction.h"
#include "FrontierCombatFX.h"
#include "FrontierDischargeView.h"
#include "FrontierMobile.h"
#include "FrontierRigMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

// Transient geometry owned by this sortie. The batches never collide, cast
// shadows or influence the navmesh. No components or materials per shot.
namespace FrontierImpact
{
    enum ELayer { Hot, Ion, Plate, Char, Shell, Layers };
    struct FBatch
    {
        TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
        TArray<FTransform> Transforms;
        void Init(AActor& Owner,UStaticMesh* Shape,UMaterialInterface* Material,FLinearColor Hue)
        {
            if(!Shape) return;
            auto* Skin=NewObject<UInstancedStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Skin->SetMobility(EComponentMobility::Movable);
            Skin->SetStaticMesh(Shape);
            Skin->SetCastShadow(false);
            Skin->SetCanEverAffectNavigation(false);
            Skin->SetGenerateOverlapEvents(false);
            Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            if(Material)
            {
                auto* Glow=UMaterialInstanceDynamic::Create(Material,Skin);
                Glow->SetVectorParameterValue(TEXT("Color"),Hue);
                Skin->SetMaterial(0,Glow);
            }
            Skin->SetVisibility(false);
            Skin->RegisterComponent();
            Mesh=Skin;
        }
        void Upload()
        {
            auto* Comp=Mesh.Get();
            if(!Comp)return;
            const int32 Count=Transforms.Num();
            if(Comp->IsVisible()!=(Count>0)) Comp->SetVisibility(Count>0);
            if(!Count)return;
            // Grow to the peak count once. Hidden slots stay inside the current
            // bounds rather than stretching the batch back to the world origin.
            const FVector Pivot=Transforms[0].GetLocation();
            for(int32 I=Count;I<Comp->GetInstanceCount();++I)
                Transforms.Emplace(FQuat::Identity,Pivot,FVector::ZeroVector);
            if(Comp->GetInstanceCount()<Count)
            {
                Comp->ClearInstances();
                Comp->AddInstances(Transforms,false,false,false);
            }
            else Comp->BatchUpdateInstancesTransforms(0,Transforms,false,true,true);
        }
    };

    struct FSpark
    {
        FVector Point,Velocity,Axis;
        float Age,Life,Size,Spin;
        double Floor;
        ELayer Layer;
        bool Bounced;
    };
    struct FTrace
    {
        FVector Start,End;
        float Age,Life;
        FrontierDischarge::FProfile Profile;
        bool External;

        static float Duration(const FrontierDischarge::FProfile& Shape,double Distance,bool Other)
        {
            using FrontierDischarge::EPayload;
            if(Shape.Ammo==EPayload::Laser)return Shape.FlashLife();
            if(Shape.VisiblePath())
                return FMath::Clamp(float(Distance/(Shape.Cold()?14000.:9800.)),.075f,.33f);
            // The local muzzle is driven once per trigger by FStage, never per pellet.
            return Other?Shape.FlashLife():0.f;
        }

        void Draw(const FrontierDischarge::FJets& Jets,const FVector& Muzzle)
        {
            if(Age>=Life)return;
            const bool Laser=Profile.Ammo==FrontierDischarge::EPayload::Laser;
            // Only a local laser tracks the moving barrel. Other pilots have
            // independent origins. A flying payload keeps its launch position.
            if(!External && (Age==0.f || Laser))Start=Muzzle;
            const FVector Axis=End-Start;
            const double Distance=Axis.Size();
            if(Distance<4.)return;
            const FVector Dir=Axis/Distance;
            if(External)
                FrontierDischarge::MuzzleBurst(Jets,Profile,Start,Dir,
                    1.f-FrontierReaction::Smooth(Age/Profile.FlashLife()),0.f,false,1);
            if(!Profile.VisiblePath())return;
            const double T=Age/Life;
            if(Laser)
            {
                const double Width=1.85*(1.-T*T);
                Jets.Line(true,Start,End,Width);
                Jets.Line(true,End,Start,Width);
                return;
            }
            // A compact plasma core or rocket exhaust, bounded in centimetres
            // regardless of range. Neither connects the barrel to the target.
            const bool Blue=Profile.Cold();
            const double Span=FMath::Min(Blue?16.:24.,Distance*.4);
            const FVector Tail=Start+Dir*((Distance-Span)*T);
            const FVector Core=Tail+Dir*(Span*(Blue?.55:.82));
            const double Width=Blue?8.:5.;
            Jets.Line(Blue,Tail,Core,Width);
            Jets.Line(Blue,Tail+Dir*Span,Core,Width);
        }
    };
    struct FMark
    {
        TWeakObjectPtr<UPrimitiveComponent> Surface;
        FVector Point,Normal;
        float Age,Radius,Roll;
    };
    struct FPool
    {
        FBatch Batch[Layers];
        TArray<FSpark> Sparks;
        TArray<FTrace> Traces;
        TArray<FMark> Marks;
        FrontierCombatFX::FWaves Waves;
        FrontierDischarge::FStage Weapon;
        // Never consume the RNG of a mission, AI, reward roll or weapon.
        FRandomStream Stream{0x17ACA42};
        int32 Detail=0;

        void Init(AActor& Owner,UMaterialInterface* Metal,UMaterialInterface* Glow,int32 Role,int32 Shots)
        {
            if(!Metal || !Glow)return;
            FrontierRigMesh::FBuilder Streak,Chip,Mark;
            Streak.Tube({-50,0,0},{50,0,0},4,50,0xFFFFFF,5);
            Chip.Box({0,0,0},{100,73,24},0x495A6C);
            Chip.Box({-12,0,14},{76,73,5},0x9BAABE);
            Mark.Tube({-.1,0,0},{.1,0,0},50,48,0x11151C,8);
            Mark.Tube({.1,0,0},{.18,0,0},28,24,0x040505,6);
            Chip.FitEquipmentUVs();
            Mark.FitEquipmentUVs();
            auto* Tail=Streak.Bake(Glow);
            Batch[Hot].Init(Owner,Tail,Glow,{5.5f,1.58f,.27f});
            Batch[Ion].Init(Owner,Tail,Glow,{.13f,2.38f,5.1f});
            Batch[Plate].Init(Owner,Chip.Bake(Metal),nullptr,FLinearColor::White);
            Batch[Char].Init(Owner,Mark.Bake(Metal),nullptr,FLinearColor::White);
            Batch[Shell].Init(Owner,Weapon.Init(Owner,Role,Shots,Metal,!FrontierMobile::ArtDetail()),nullptr,FLinearColor::White);
            Sparks.Reserve(FrontierReaction::SparkBudget(3));
            Traces.Reserve(FrontierReaction::TraceBudget(3));
            Marks.Reserve(FrontierReaction::MarkBudget(3));
        }
        bool Ready() const { return Batch[Hot].Mesh.IsValid() && Batch[Ion].Mesh.IsValid(); }

        void Select(int32 Role,int32 Shots)
        {
            if(Weapon.Role!=Role)ConfigureWeapon(Role,Shots,!FrontierMobile::ArtDetail());
        }

        void ConfigureWeapon(int32 Role,int32 Shots,bool Reduced)
        {
            if(!Batch[Plate].Mesh.IsValid())return;
            auto* Owner=Batch[Plate].Mesh->GetOwner();
            if(!Owner)return;
            // A quality change keeps the trigger edge, cast, in-flight brass
            // and traces. Only a different weapon role starts a new sequence.
            if(Weapon.Role!=Role)
            {
                Weapon.Reset(Shots);
                Traces.Reset();
            }
            auto* NewCase=Weapon.Init(*Owner,Role,Shots,Batch[Plate].Mesh->GetMaterial(0),Reduced);
            if(auto* Part=Batch[Shell].Mesh.Get())
            {
                Part->ClearInstances();
                if(NewCase)Part->SetStaticMesh(NewCase);
            }
            else if(NewCase)Batch[Shell].Init(*Owner,NewCase,nullptr,FLinearColor::White);
        }

        void Advance(float Dt,int32 Quality)
        {
            Detail=FrontierReaction::Quality(Quality);
            const bool Reduced=FrontierDischarge::ReducedEffects(Detail,FrontierMobile::Enabled());
            if(Weapon.Mobile!=Reduced)ConfigureWeapon(Weapon.Role,Weapon.Triggers.Rounds,Reduced);
            Waves.Advance(Dt,Detail,Reduced);
            Weapon.Advance(Dt,Detail);
            for(int32 I=Sparks.Num()-1;I>=0;--I)
            {
                auto& S=Sparks[I];
                S.Age+=Dt;
                if(S.Age>=S.Life || I>=FrontierReaction::SparkBudget(Detail))
                {
                    Sparks.RemoveAtSwap(I,1,EAllowShrinking::No);
                    continue;
                }
                S.Point+=S.Velocity*Dt;
                S.Point.Z-=.5*FrontierReaction::Gravity*Dt*Dt;
                S.Velocity.Z-=FrontierReaction::Gravity*Dt;
                if(S.Point.Z<S.Floor && S.Velocity.Z<0)
                {
                    if(S.Bounced || S.Layer!=Plate) { Sparks.RemoveAtSwap(I,1,EAllowShrinking::No); continue; }
                    S.Point.Z=S.Floor;
                    S.Velocity*=.55;
                    S.Velocity.Z*=-.63;
                    S.Bounced=true;
                }
            }
            for(int32 I=Marks.Num()-1;I>=0;--I)
            {
                auto& M=Marks[I];
                M.Age+=Dt;
                // Colony meshes use separate invisible collision hulls.
                if(M.Age>9 || !M.Surface.IsValid() ||
                   M.Surface->GetCollisionEnabled()==ECollisionEnabled::NoCollision || I>=FrontierReaction::MarkBudget(Detail))
                    Marks.RemoveAtSwap(I,1,EAllowShrinking::No);
            }
            for(int32 I=Traces.Num()-1;I>=0;--I)
            {
                auto& T=Traces[I];
                T.Age+=Dt;
                if(T.Age>=T.Life || I>=FrontierReaction::TraceBudget(Detail))
                    Traces.RemoveAt(I,1,EAllowShrinking::No);
            }
        }
        void Shot(FVector Start,FVector End,const FrontierDischarge::FProfile& Shape,bool Other=false)
        {
            if((!Other && !Shape.VisiblePath()) || !Ready() || Start.ContainsNaN() || End.ContainsNaN())return;
            const double Distance=FVector::Dist(Start,End);
            if(Distance<4.)return;
            const float Life=FTrace::Duration(Shape,Distance,Other);
            if(Traces.Num()>=FrontierReaction::TraceBudget(Detail))
                Traces.RemoveAt(0,1,EAllowShrinking::No);
            Traces.Add(FTrace{Start,End,0.f,Life,Shape,Other});
        }
        void Scorch(const FHitResult& Hit,float Power)
        {
            auto* Skin=Hit.GetComponent();
            if(!Ready() || !Skin || Hit.ImpactNormal.IsNearlyZero())return;
            if(Marks.Num()>=FrontierReaction::MarkBudget(Detail))
            {
                int32 Oldest=0;
                for(int32 I=1;I<Marks.Num();++I) if(Marks[I].Age>Marks[Oldest].Age)Oldest=I;
                Marks.RemoveAtSwap(Oldest,1,EAllowShrinking::No);
            }
            const auto& T=Skin->GetComponentTransform();
            Marks.Add(FMark{Skin,T.InverseTransformPosition(Hit.ImpactPoint),
                T.InverseTransformVectorNoScale(Hit.ImpactNormal),0.f,
                3.f+3.4f*FrontierReaction::Unit(Power/70.f),float(Stream.FRandRange(0.f,6.28f))});
        }

        // Contact normals point out of the struck surface. At a rupture, hot
        // fragments break away in all directions with a bias along the blow.
        void Spray(FVector Point,FVector Normal,double Floor,bool Cold,bool Rupture,bool Blast,float Strength=1.f)
        {
            if(!Ready())return;
            const int32 Count=Blast ? 18+9*Detail : Rupture ? 9+4*Detail : 3+Detail;
            const int32 Limit=FrontierReaction::SparkBudget(Detail);
            Normal=Normal.GetSafeNormal();
            for(int32 I=0;I<Count;++I)
            {
                if(Sparks.Num()>=Limit)
                {
                    if(!Blast && !Rupture) break;
                    Sparks.RemoveAtSwap(Stream.RandRange(0,Sparks.Num()-1),1,EAllowShrinking::No);
                }
                const bool Shard=(Rupture || Blast) && I%3==0;
                const FVector Scatter=Stream.VRand();
                const FVector Bias=Blast ? FVector::UpVector*.54 : Normal*(Rupture?.4:1.28);
                FVector Motion=(Scatter+Bias).GetSafeNormal();
                if(Shard || Blast) Motion.Z=FMath::Abs(Motion.Z)*.82+.13;
                const float Speed=Strength*Stream.FRandRange(Blast?300.f:165.f,Blast?880.f:560.f);
                const float Duration=Shard ? 1.16f : Stream.FRandRange(.13f,.29f)*(Blast?2.16f:1.f);
                const float Size=Strength*Stream.FRandRange(Shard?6.f:1.5f,Shard?15.f:3.2f)*(Blast?1.64f:1.f);
                const auto Tint=Shard ? Plate : Cold && (!Rupture || I%4!=0) ? Ion : Hot;
                Sparks.Add(FSpark{Point+Motion*(Blast?22.:5.),Motion*(Shard?.67*Speed:Speed),Stream.VRand(),
                    0.f,Duration,Size,float(Stream.FRandRange(-17.f,17.f)),Floor,Tint,false});
            }
        }
        // The same emissive mesh used by the weapon tracers makes a broken
        // shock front. Unlike a projected HUD circle this respects walls and
        // depth. Local transforms are immutable and shared across all waves.
        void DrawWave(const FrontierCombatFX::FWave& Wave)
        {
            using FrontierCombatFX::EWave;
            struct FWheel
            {
                FVector Radial[12];
                FQuat Tangent[12];
                FQuat Jet[12];
                FWheel()
                {
                    for(int32 I=0;I<12;++I)
                    {
                        Radial[I]=FRotator(0,I*30.,0).Vector();
                        Tangent[I]=FRotator(0,I*30.+90.,0).Quaternion();
                        Jet[I]=FRotator(29.+(I%5)*10.,I*30.,0).Quaternion();
                    }
                }
            };
            static const FWheel Wheel;
            const double T=Wave.Age/Wave.Duration();
            const double Left=1.-T;
            const bool Blast=Wave.Kind==EWave::Blast;
            const double R=Wave.Radius*(1.-.91*Left*Left);
            const double Width=(Blast?10.:6.)*Left;
            const double Z=(Blast?9.:5.)+19.*T*Left;
            auto& Rim=Batch[Wave.Cold?Ion:Hot].Transforms;
            for(int32 I=0;I<12;++I)
            {
                Rim.Emplace(Wheel.Tangent[I],Wave.Base+Wheel.Radial[I]*R+FVector(0,0,Z),
                    FVector(.0047*R*Left,.01*Width,.012*Width));
                if(I%2 || T>.47)continue;
                const double Pulse=1.-T/.47;
                const double Reach=FMath::Min(160.,Wave.Radius)*(.19+.58*Pulse)*(I%3==0?1.:.77);
                const FVector Centre=Wave.Base+Wheel.Jet[I].GetAxisX()*(Reach*.5+T*164.);
                Rim.Emplace(Wheel.Jet[I],Centre,FVector(.01*Reach*Pulse,.024*Width*Pulse,.024*Width*Pulse));
            }
        }
        void Render(const FFrontierFrustum& Camera,const FVector& Muzzle,const FVector& Feet,const FVector& Forward,
                    bool FirstPerson)
        {
            if(!Ready())return;
            for(auto& Layer:Batch)Layer.Transforms.Reset();
            const FrontierDischarge::FJets Jets{Batch[Hot].Transforms,Batch[Ion].Transforms};
            Weapon.Flash(Jets,FirstPerson);
            Weapon.Activate(Jets,Feet,Forward,FirstPerson);
            Weapon.Ejected(Batch[Shell].Transforms,Camera);
            Weapon.Clouds.Draw(Camera);
            for(const auto& Wave:Waves.Active)
                if(!Camera.Outside(Wave.Base,Wave.Radius))DrawWave(Wave);
            for(auto& T:Traces)T.Draw(Jets,Muzzle);
            for(const auto& S:Sparks)
            {
                if(Camera.Outside(S.Point)) continue;
                const double T=S.Age/S.Life;
                const double Size=.01*S.Size*(1.-T*T);
                if(S.Layer==Plate)
                    Batch[Plate].Transforms.Emplace(FQuat(S.Axis,S.Spin*S.Age),S.Point,FVector(Size));
                else
                {
                    const double Stretch=FMath::Clamp(.00019*S.Velocity.Size(),.035,.21)*(1.-T*T);
                    Batch[S.Layer].Transforms.Emplace(S.Velocity.Rotation().Quaternion(),S.Point,FVector(Stretch,Size,Size));
                }
            }
            for(const auto& M:Marks)
            {
                if(!M.Surface.IsValid())continue;
                const auto& Parent=M.Surface->GetComponentTransform();
                const FVector At=Parent.TransformPosition(M.Point);
                if(Camera.Outside(At))continue;
                const auto N=Parent.TransformVectorNoScale(M.Normal).GetSafeNormal();
                const double Size=M.Radius*.02*(1.-FrontierReaction::Smooth((M.Age-7.f)*.5f));
                const FQuat Angle=FQuat(N,M.Roll)*N.Rotation().Quaternion();
                Batch[Char].Transforms.Emplace(Angle,At+N*.42,FVector(1.,Size,Size*.81));
            }
            for(auto& Layer:Batch)Layer.Upload();
        }
    };
}
