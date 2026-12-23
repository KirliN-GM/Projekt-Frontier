#include "FrontierCreature.h"
#include "FrontierReaction.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

namespace FrontierCreature
{
    constexpr int32 Loop=24,Frames=Loop*2+3,Capacity=32,Count=42;
    struct FReader
    {
        TArray<uint8> Bytes;
        int32 Cursor=0;
        bool Fits(int32 Length) const { return Length<=Bytes.Num()-Cursor; }
        template<class T> T Next()
        {
            T Result;
            FMemory::Memcpy(&Result,Bytes.GetData()+Cursor,sizeof(T));
            Cursor+=sizeof(T);
            return Result;
        }
        FVector3f Vector()
        {
            const float X=Next<float>(),Y=Next<float>(),Z=Next<float>();
            return FVector3f(X,Y,Z);
        }
    };
    struct FVertex
    {
        FVector3f Pos,Normal;
        uint8 Bone;
        FColor Paint;
        bool Glow;
    };
    struct FSkin
    {
        TArray<FVertex> Bind;
        TArray<int32> Indices;
        TArray<FTransform3f> Poses;
        int32 Bones=0;
        float Base=0,Height=0;
        float Upper[Capacity]={};

        bool Read(FReader& In)
        {
            if(!In.Fits(12))return false;
            const int32 Vertices=In.Next<int32>(),Triangles=In.Next<int32>();
            Bones=In.Next<int32>();
            if(Vertices<1 || Vertices>65535 || Triangles<=0 || Triangles>393216 || Triangles%3 ||
               Bones<1 || Bones>Capacity || !In.Fits(Vertices*20+Triangles*2+Frames*Bones*40))return false;
            Bind.Reserve(Vertices);
            for(int32 I=0;I<Vertices;++I)
            {
                auto& V=Bind.AddDefaulted_GetRef();
                V.Pos=In.Vector();
                const int32 X=In.Next<uint8>()-127,Y=In.Next<uint8>()-127,Z=In.Next<uint8>()-127;
                V.Normal=FVector3f(float(X),float(Y),float(Z)).GetSafeNormal();
                if(V.Normal.IsNearlyZero())V.Normal=FVector3f::UpVector;
                V.Bone=In.Next<uint8>();
                const uint8 R=In.Next<uint8>(),G=In.Next<uint8>(),B=In.Next<uint8>();
                V.Glow=In.Next<uint8>()>=204;
                V.Paint=FLinearColor::FromSRGBColor(FColor(R,G,B,255)).ToFColor(false);
                if(V.Bone>=Bones || V.Pos.ContainsNaN() || V.Pos.GetAbsMax()>4096)return false;
            }
            Indices.Reserve(Triangles);
            for(int32 I=0;I<Triangles;I+=3)
            {
                const int32 A=In.Next<uint16>(),B=In.Next<uint16>(),C=In.Next<uint16>();
                if(A>=Vertices || B>=Vertices || C>=Vertices)return false;
                Indices.Add(A);Indices.Add(C);Indices.Add(B); // UE clockwise winding
            }
            Poses.Reserve(Frames*Bones);
            for(int32 I=0;I<Frames*Bones;I++)
            {
                const FVector3f Pos=In.Vector(),Axis=In.Vector();
                const FQuat4f Q(Axis.X,Axis.Y,Axis.Z,In.Next<float>());
                const FVector3f Scale=In.Vector();
                if(!Q.IsNormalized() || Pos.ContainsNaN() || Pos.GetAbsMax()>4096 ||
                   Scale.ContainsNaN() || Scale.GetMin()<=0 || Scale.GetMax()>32)return false;
                Poses.Emplace(Q,Pos,Scale);
            }
            float Top=-10000;
            Base=10000;
            int32 Counts[Capacity]={};
            for(const auto& V:Bind)
            {
                const float Z=Poses[V.Bone].TransformPosition(V.Pos).Z;
                Base=FMath::Min(Base,Z);Top=FMath::Max(Top,Z);
                Upper[V.Bone]+=Z;
                ++Counts[V.Bone];
            }
            // Keep the lift of flying species. Some Hangar rigs start at the pelvis.
            Base=FMath::Min(Base,0.f);
            Height=Top-Base;
            if(Height<=10.f)return false;
            // Bone layouts vary between humanoids, drones and beasts. Weight
            // recoil by the rest height of each joint's geometry, keeping feet planted.
            for(int32 I=0;I<Bones;++I) if(Counts[I]>0)
                Upper[I]=FrontierReaction::Smooth(((Upper[I]/Counts[I]-Base)/Height-.12f)/.60f);
            return true;
        }
    };

    const FSkin* Get(int32 Index)
    {
        static const TArray<FSkin> Skins=[]{
            TArray<FSkin> Data;
            FReader In;
            const auto File=FPaths::ProjectContentDir()/TEXT("FrontierData/Creatures.bin");
            if(FFileHelper::LoadFileToArray(In.Bytes,*File) && In.Fits(8) &&
               In.Next<int32>()==0x31465243 && In.Next<int32>()==Count)
            {
                Data.SetNum(Count);
                for(auto& Skin:Data)if(!Skin.Read(In)){ Data.Reset();break; }
                if(In.Cursor!=In.Bytes.Num())Data.Reset();
            }
            if(Data.IsEmpty()){ UE_LOG(LogTemp,Warning,TEXT("FRONTIER_CREATURE missing or invalid rig data. Using emergency meshes.")); }
            else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREATURE rigs=%d frames=%d"),Data.Num(),Frames); }
            return Data;
        }();
        return Skins.IsValidIndex(Index)?&Skins[Index]:nullptr;
    }

    // Only on the game thread. The procedural component copies its dynamic
    // buffers on update. Reuse scratch space across a whole pack of enemies.
    struct FBuffers
    {
        TArray<FVector> P,N;
        TArray<FColor> Colors;
        void Skin(UProceduralMeshComponent& Mesh,const FSkin& Rig,float Idle,float Phase,float Move,
                  float Warn,float Snap,float Hit,float Fall,bool Create,FVector3f Bend,bool Cold)
        {
            FTransform3f Joints[Capacity];
            FVector3f Inv[Capacity];
#if PLATFORM_ANDROID
            bool Uniform[Capacity];
#endif
            const float Angle=Bend.Size();
            const FVector3f Axis=FVector3f::CrossProduct(FVector3f::UpVector,Bend).GetSafeNormal();
            const FVector3f Hips(0,0,Rig.Base+Rig.Height*.34f);
            float Flash[Capacity];
            auto Sample=[&](int32 Joint,int32 Start,float Clock)
            {
                int32 I=FMath::FloorToInt(Clock);
                const float Alpha=Clock-I;
                I%=Loop;
                FTransform3f Out;
                Out.Blend(Rig.Poses[(Start+I)*Rig.Bones+Joint],
                          Rig.Poses[(Start+(I+1)%Loop)*Rig.Bones+Joint],Alpha);
                return Out;
            };
            for(int32 I=0;I<Rig.Bones;++I)
            {
                auto& J=Joints[I];
#if PLATFORM_ANDROID
                // Idle and full stride need just one of the two animation tracks.
                if(Move==0.f) J=Sample(I,0,Idle);
                else if(Move==1.f) J=Sample(I,Loop,Phase);
                else
#endif
                {
                    J.Blend(Sample(I,0,Idle),Sample(I,Loop,Phase),Move);
                }
                if(Warn>0)J.BlendWith(Rig.Poses[(Frames-3)*Rig.Bones+I],Warn);
                if(Snap>0)J.BlendWith(Rig.Poses[(Frames-2)*Rig.Bones+I],Snap);
                // The knees give way before the shoulders. The final pose is
                // exactly the baked death pose, including its ground contact.
                const float Delay=Rig.Upper[I]-.5f;
                if(Fall>0)J.BlendWith(Rig.Poses[(Frames-1)*Rig.Bones+I],Fall-.61f*Delay*Fall*(1.f-Fall));
                if(Angle>.0005f && Rig.Upper[I]>0)
                {
                    const FQuat4f Tilt(Axis,Angle*Rig.Upper[I]);
                    J.SetTranslation(Hips+Tilt.RotateVector(J.GetTranslation()-Hips));
                    J.SetRotation(Tilt*J.GetRotation());
                }
                Flash[I]=Hit*(.2f+.8f*Rig.Upper[I]);
                Inv[I]=FVector3f::OneVector/J.GetScale3D();
#if PLATFORM_ANDROID
                const FVector3f Scale=J.GetScale3D();
                Uniform[I]=Scale.X==Scale.Y && Scale.Y==Scale.Z;
#endif
            }
            const int32 Num=Rig.Bind.Num();
            P.SetNumUninitialized(Num,EAllowShrinking::No);
            N.SetNumUninitialized(Num,EAllowShrinking::No);
            Colors.SetNumUninitialized(Num,EAllowShrinking::No);
            float Low=10000;
            for(int32 I=0;I<Num;++I)
            {
                const auto& V=Rig.Bind[I];
                const auto& Joint=Joints[V.Bone];
                const FVector3f Pos=Joint.TransformPosition(V.Pos);
                P[I]=FVector(Pos);
#if PLATFORM_ANDROID
                // Bind normals are normalized and every scale is positive. Only
                // nonuniformly scaled joints need inverse scaling and normalization.
                if(Fall==0.f) P[I].Z-=Rig.Base;
                else Low=FMath::Min(Low,Pos.Z);
                N[I]=FVector(Uniform[V.Bone] ? Joint.TransformVectorNoScale(V.Normal) :
                    Joint.TransformVectorNoScale(V.Normal*Inv[V.Bone]).GetSafeNormal());
                if(Warn==0.f && Hit==0.f && Fall==0.f)
                {
                    Colors[I]=V.Paint;
                    continue;
                }
#else
                Low=FMath::Min(Low,Pos.Z);
                N[I]=FVector(Joint.TransformVectorNoScale(V.Normal*Inv[V.Bone]).GetSafeNormal());
#endif
                const auto Tint=V.Paint;
                const float Heat=V.Glow?Warn:.12f*Warn;
                const float Spark=Flash[V.Bone];
                const float Light=V.Glow ? 1.f-Fall : 1.f-.34f*Fall;
                Colors[I]=FColor(uint8(FMath::Lerp(FMath::Lerp(float(Tint.R),255.f,Heat),Cold?76.f:255.f,Spark)*Light),
                                 uint8(FMath::Lerp(float(Tint.G),Cold?215.f:112.f,Spark)*Light),
                                 uint8(FMath::Lerp(FMath::Lerp(float(Tint.B),52.f,Heat),Cold?255.f:39.f,Spark)*Light),255);
            }
            if(!PLATFORM_ANDROID || Fall!=0.f)
            {
                const double Floor=FMath::Lerp(Rig.Base,Low,Fall);
                for(auto& V:P)V.Z-=Floor;
            }
            if(Create)Mesh.CreateMeshSection(0,P,Rig.Indices,N,{},Colors,{},false);
            else Mesh.UpdateMeshSection(0,P,N,{},Colors,{});
        }
    };
    FBuffers& Scratch()
    {
        check(IsInGameThread());
        static FBuffers Buffers;
        return Buffers;
    }
}

bool FFrontierCreature::Available()
{
    return FrontierCreature::Get(0)!=nullptr &&
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"))!=nullptr;
}

void FFrontierCreature::Recoil(const FVector& Shot,float Damage,bool Plated,bool Broken,float Time)
{
    Blow=Shot.GetSafeNormal2D();
    Force=FrontierReaction::Force(Damage,Plated,Broken);
    HitAt=Time;
    Cold=Plated;
}

bool FFrontierCreature::Draw(AActor& Owner,int32 Index,const FVector& Feet,float Yaw,float Time,
                             float Height,float Windup,float Strike,float Hit,float Interval)
{
    const auto* Rig=FrontierCreature::Get(Index);
    if(!Rig)return false;
    auto* Part=Mesh.Get();
    const bool Create=!Part || Model!=Index;
    if(!Part)
    {
        auto* Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        if(!Paint)return false;
        Part=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(!PLATFORM_ANDROID);
        Part->SetMaterial(0,Paint);
        Mesh=Part;
    }
    const float Scale=Height/Rig->Height;
    Part->SetWorldTransform(FTransform(FRotator(0,Yaw,0),Feet,FVector(Scale)));
#if PLATFORM_ANDROID
    // Keep root motion, attack tells, damage and stagger at their original cadence.
    // Only the breathing loop of an already stationary creature can wait.
    if(Windup<=0 && Strike<=0 && Hit<=0 && Time-HitAt>.4f && Walk<.01f &&
       Feet.Equals(LastFeet,.01) && Lean.IsNearlyZero(.01))
        Interval=FMath::Max(Interval,.079f);
#endif
    if(!Create && Part->IsVisible() && Death<0 && Time-Last<Interval && HitAt<Last)return true;
    if(Create || !Part->IsVisible() || Death>=0)
    {
        LastFeet=Feet;
        Lean=FVector::ZeroVector;
        Walk=0;Step=FMath::Fmod(FMath::Abs(float(Feet.X+Feet.Y))*.041f,24.f);
    }
    const float Dt=FMath::Clamp(Time-Last,.001f,.14f);
    const float Distance=FMath::Min(60.f,float(FVector::Dist2D(Feet,LastFeet)));
    Walk=FMath::FInterpTo(Walk,FMath::Clamp(Distance/(245.f*Dt),0.f,1.f),Dt,11.f);
    Step=FMath::Fmod(Step+Distance*21.f/FMath::Max(80.f,Height),24.f);
    const FVector Travel=(Feet-LastFeet).GetSafeNormal2D()*Walk;
    Lean=FMath::VInterpTo(Lean,Travel,Dt,7.f);
    const float Age=Time-HitAt;
    const float Impact=Force*FrontierReaction::Kick(Age)*(Index>=26?.072f:.185f);
    const FVector Sway=Lean*((Index==21 || Index==22)?.145:.068)+Blow*Impact;
    const FVector Local=Part->GetComponentQuat().UnrotateVector(Sway);
    const float Spark=FMath::Max(Hit,.9f*(1.f-FrontierReaction::Smooth(Age/.13f)));
    Model=Index;Last=Time;LastFeet=Feet;Death=-1;
    FrontierCreature::Scratch().Skin(*Part,*Rig,Time*12+Index,Step,Walk,
        FMath::Clamp(Windup,0.f,1.f),FMath::Clamp(Strike,0.f,1.f),FMath::Clamp(Spark,0.f,1.f),0,Create,
        FVector3f(Local),Cold && Age<.2f);
    if(!Part->IsRegistered())Part->RegisterComponent();
    Part->SetVisibility(true);
    return true;
}

void FFrontierCreature::Hide(float Time,bool Dead)
{
    auto* Part=Mesh.Get();
    if(!Part)return;
    if(Dead && Part->IsVisible())
    {
        if(Death<0)Death=Time;
        const float Age=Time-Death;
        const FrontierReaction::FDown Fall(Age,Model>=26);
        if(Fall.Sink<1)
        {
            const auto* Rig=FrontierCreature::Get(Model);
            const double Height=Part->GetComponentScale().Z*Rig->Height;
            const FVector Away=Death-HitAt<.31f?Blow:-Part->GetForwardVector();
            const float Slide=FrontierReaction::Smooth(Fall.T/.77f);
            const double Drift=.115*Slide+.024*Fall.Settle;
            Part->SetWorldLocation(LastFeet+Away*(Height*Drift)+FVector(0,0,Height*(.032*Fall.Settle-1.08*Fall.Sink)));
            // Leave a static wreck for a moment, then sink it out of the scene
            // without re-skinning the entire mesh during the hold or cleanup.
            if(Time-Last>=.028f && Last-Death<=(Model>=26?1.18f:.74f))
            {
                Last=Time;
                const FVector Local=Part->GetComponentQuat().UnrotateVector(Away);
                const float Bend=.24f*(1.f-Fall.Drop)-.078f*Fall.Settle;
                FrontierCreature::Scratch().Skin(*Part,*FrontierCreature::Get(Model),
                    Time*12+Model,Step,Walk,0,0,1-FMath::Min(1.f,Age*8),Fall.Drop,false,
                    FVector3f(Local)*Bend,Cold);
            }
            return;
        }
    }
    Part->SetVisibility(false);
    if(Dead || Time-Last>2.f)
    {
        Part->DestroyComponent();
        Mesh.Reset();
    }
}
