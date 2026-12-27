#include "FrontierCreature.h"
#include "FrontierEncounterRules.h"
#include "GameFramework/PlayerController.h"
#include "Async/Async.h"
#include "FrontierMobile.h"
#include "FrontierReaction.h"
#include "FrontierDeathMotion.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

namespace FrontierCreature
{
    constexpr int32 Loop=24,Frames=Loop*2+3,Capacity=32,Count=FrontierEncounters::CatalogCount;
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
    // Keep every original corner and triangle, including hard edges. A corner
    // can share its point with one neighbour, its normal with a different one
    // and its material with many more. Each index includes the owning joint.
    struct FCorner { int32 Point,Normal,Material; };
    struct FBoundVector
    {
        FVector3f Value;
        uint8 Bone;
    };
    struct FPaint
    {
        FColor Paint;
        uint8 Bone;
        bool Glow;
    };
    struct FSkin
    {
        TArray<FCorner> Bind;
        TArray<FBoundVector> Points,Normals;
        TArray<FPaint> Palette;
        TArray<FColor> BaseColors;
        TArray<int32> Indices;
        TArray<FTransform3f> Poses;
        int32 Bones=0;
        float Base=0,Height=0;
        float Upper[Capacity]={};

        bool Read(FReader& In,const FSkin* Animation=nullptr)
        {
            if(!In.Fits(12))return false;
            const int32 Vertices=In.Next<int32>(),Triangles=In.Next<int32>();
            Bones=In.Next<int32>();
            if(Vertices<1 || Vertices>(Animation?360000:65535) || Triangles<=0 || Triangles>(Animation?900000:393216) || Triangles%3 ||
               Bones<1 || Bones>Capacity || (Animation && Bones!=Animation->Bones) ||
               !In.Fits(Vertices*20+Triangles*(Animation?4:2)+(Animation?0:Frames*Bones*40)))return false;
            Bind.Reserve(Vertices);
            BaseColors.Reserve(Vertices);
            // Maps are temporary. Runtime only walks dense arrays, without
            // hashing or allocations in the per-vertex loop.
            TMap<TPair<FVector3f,uint8>,int32> PositionId;
            TMap<uint32,int32> NormalId,PaintId;
            if(!Animation) PositionId.Reserve(Vertices);
            else Points.Reserve(Vertices);
            NormalId.Reserve(Vertices/2);
            PaintId.Reserve(Vertices/8);
            for(int32 I=0;I<Vertices;++I)
            {
                auto& V=Bind.AddDefaulted_GetRef();
                const FVector3f Pos=In.Vector();
                const uint8 X=In.Next<uint8>(),Y=In.Next<uint8>(),Z=In.Next<uint8>(),Bone=In.Next<uint8>();
                const uint8 R=In.Next<uint8>(),G=In.Next<uint8>(),B=In.Next<uint8>();
                const bool Glow=In.Next<uint8>()>=204;
                if(Bone>=Bones || Pos.ContainsNaN() || Pos.GetAbsMax()>4096)return false;
                const TPair<FVector3f,uint8> PositionKey(Pos,Bone);
                V.Point=Animation?Points.Num():PositionId.FindOrAdd(PositionKey,Points.Num());
                if(V.Point==Points.Num()) Points.Add(FBoundVector{Pos,Bone});
                const uint32 NormalKey=uint32(Bone)<<24 | uint32(X)<<16 | uint32(Y)<<8 | Z;
                V.Normal=NormalId.FindOrAdd(NormalKey,Normals.Num());
                if(V.Normal==Normals.Num())
                {
                    FVector3f Normal=FVector3f(float(X-127),float(Y-127),float(Z-127)).GetSafeNormal();
                    if(Normal.IsNearlyZero())Normal=FVector3f::UpVector;
                    Normals.Add(FBoundVector{Normal,Bone});
                }
                const uint32 PaintKey=uint32(Bone)<<24 | uint32(Glow)<<31 | uint32(R)<<16 | uint32(G)<<8 | B;
                V.Material=PaintId.FindOrAdd(PaintKey,Palette.Num());
                if(V.Material==Palette.Num())
                    Palette.Add(FPaint{FLinearColor::FromSRGBColor(FColor(R,G,B,255)).ToFColor(false),Bone,Glow});
                BaseColors.Add(Palette[V.Material].Paint);
            }
            Indices.Reserve(Triangles);
            for(int32 I=0;I<Triangles;I+=3)
            {
                auto NextIndex=[&]()->int32{return Animation?In.Next<int32>():int32(In.Next<uint16>());};
                const int32 A=NextIndex(),B=NextIndex(),C=NextIndex();
                if(!Bind.IsValidIndex(A) || !Bind.IsValidIndex(B) || !Bind.IsValidIndex(C))return false;
                Indices.Add(A);Indices.Add(C);Indices.Add(B); // UE clockwise winding
            }
            Poses.Reserve(Frames*Bones);
            if(Animation) Poses=Animation->Poses;
            else for(int32 I=0;I<Frames*Bones;I++)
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
                const auto& Point=Points[V.Point];
                const float Z=Poses[Point.Bone].TransformPosition(Point.Value).Z;
                Base=FMath::Min(Base,Z);Top=FMath::Max(Top,Z);
                Upper[Point.Bone]+=Z;
                ++Counts[Point.Bone];
            }
            // Keep the lift of flying species. Some Hangar rigs start at the pelvis.
            Base=FMath::Min(Base,0.f);
            Height=Top-Base;
            if(Height<=10.f)return false;
            // Shade downward-facing armour and contact edges in the rest pose
            // once. Keep luminous attack indicators unchanged. A shaded paint
            // is shared by every matching corner, including during hit flashes.
            TArray<int32> Underside;
            Underside.Init(INDEX_NONE,Palette.Num());
            for(int32 I=0;I<Bind.Num();++I)
            {
                auto& Corner=Bind[I];
                if(Palette[Corner.Material].Glow)continue;
                const auto& Point=Points[Corner.Point];
                const auto& Joint=Poses[Point.Bone];
                const auto Axis=(Normals[Corner.Normal].Value/Joint.GetScale3D()).GetSafeNormal();
                if(Joint.TransformVectorNoScale(Axis).Z>=-.35f &&
                   Joint.TransformPosition(Point.Value).Z-Base>=Height*.08f)continue;
                int32& Shadow=Underside[Corner.Material];
                if(Shadow==INDEX_NONE)
                {
                    FPaint Dark=Palette[Corner.Material];
                    Dark.Paint.R=uint8(Dark.Paint.R*74/100);
                    Dark.Paint.G=uint8(Dark.Paint.G*79/100);
                    Dark.Paint.B=uint8(Dark.Paint.B*85/100);
                    Shadow=Palette.Add(Dark);
                }
                Corner.Material=Shadow;
                BaseColors[I]=Palette[Shadow].Paint;
            }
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
            const auto File=FPaths::ProjectContentDir()/TEXT("FrontierData/Fauna/Field.bin");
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

    using FDetail=TSharedPtr<const FSkin>;
    FDetail ReadDetail(int32 Index,const FSkin& Rig)
    {
        FReader Data;
        const auto Path=FPaths::ProjectContentDir()/FString::Printf(TEXT("FrontierData/Fauna/%02d.bin"),Index);
        const int64 Length=IFileManager::Get().FileSize(*Path);
        auto Item=MakeShared<FSkin>();
        const int32 Minimum=FrontierEncounters::IsBoss(Index)?120000:80000;
        if(Length<12 || Length>12*1024*1024 || !FFileHelper::LoadFileToArray(Data.Bytes,*Path) ||
           !Item->Read(Data,&Rig) || Data.Cursor!=Data.Bytes.Num() || Item->Indices.Num()/3<Minimum)
        {
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_CREATURE invalid close model %d, using field mesh"),Index);
            return {};
        }
        return Item;
    }

    // Only one disk/decoder task at once. Keep the field mesh animated while waiting.
    // The short hot list never evicts the mesh of a visible actor (shared ownership).
    FDetail Near(int32 Index)
    {
        check(IsInGameThread());
        struct FHot {int32 Id;FDetail Data;};
        static TArray<FHot> Cache;
        static TFuture<FDetail> Pending;
        static int32 Loading=INDEX_NONE;
        static bool Missing[Count]={};
        static TWeakPtr<const FSkin> Resident[Count];
        if(Pending.IsValid() && Pending.IsReady())
        {
            FDetail Loaded=Pending.Get();
            Pending=TFuture<FDetail>();
            if(Loaded)
            {
                Resident[Loading]=Loaded;
                if(Cache.Num()>=(FrontierMobile::Enabled()?2:4)) Cache.RemoveAt(0);
                Cache.Add(FHot{Loading,Loaded});
            }
            else Missing[Loading]=true;
        }
        if(FDetail Data=Resident[Index].Pin()) return Data;
        if(!Pending.IsValid() && !Missing[Index])
        {
            Loading=Index;
            const FSkin* Rig=Get(Index);
            Pending=Async(EAsyncExecution::ThreadPool,[Index,Rig]{return ReadDetail(Index,*Rig);});
        }
        return {};
    }

    // Only on the game thread. The procedural component copies its dynamic
    // buffers on update. Reuse scratch space across a whole pack of enemies.
    struct FBuffers
    {
        TArray<FVector> P,N;
        TArray<FColor> Colors,Tints;
        TArray<FVector3f> Points,Normals;
        // Bake one continuous wear projection at bind time. Shared corners
        // agree across joints and the surface does not slide as they move.
        TArray<FVector2D> DetailUV;
        void MapDetail(const FSkin& Rig)
        {
            DetailUV.Reset(Rig.Bind.Num());
            const double Scale=1./FMath::Clamp(Rig.Height*.27f,28.f,93.f);
            for(const auto& Corner:Rig.Bind)
            {
                const auto& Point=Rig.Points[Corner.Point];
                const auto Rest=Rig.Poses[Point.Bone].TransformPosition(Point.Value);
                DetailUV.Emplace((Rest.X+.53*Rest.Y)*Scale,(Rest.Z-.65*Rest.Y)*Scale);
            }
        }
        void Skin(UProceduralMeshComponent& Mesh,const FSkin& Rig,float Idle,float Phase,float Move,
                  float Warn,float Snap,float Hit,float Fall,bool Create,FVector3f Bend,bool Cold)
        {
            FTransform3f Joints[Capacity];
            const float Angle=Bend.Size();
            const FVector3f Axis=FVector3f::CrossProduct(FVector3f::UpVector,Bend).GetSafeNormal();
            const FVector3f Hips(0,0,Rig.Base+Rig.Height*.34f);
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
            }
            const auto& Paint=Expand(Rig,Joints,Warn,Hit,Fall,Cold);
            if(Create)
            {
                MapDetail(Rig);
                Mesh.CreateMeshSection(0,P,Rig.Indices,N,DetailUV,Paint,{},false);
            }
            else Mesh.UpdateMeshSection(0,P,N,{},Paint,{});
        }

        const TArray<FColor>& Expand(const FSkin& Rig,const FTransform3f* Joints,
                                     float Warn,float Hit,float Fall,bool Cold)
        {
            FVector3f Inv[Capacity];
            bool Uniform[Capacity];
            for(int32 I=0;I<Rig.Bones;++I)
            {
                const auto& J=Joints[I];
                Inv[I]=FVector3f::OneVector/J.GetScale3D();
                const FVector3f Scale=J.GetScale3D();
                Uniform[I]=Scale.X==Scale.Y && Scale.Y==Scale.Z;
            }
            Points.SetNumUninitialized(Rig.Points.Num(),EAllowShrinking::No);
            Normals.SetNumUninitialized(Rig.Normals.Num(),EAllowShrinking::No);
            float Low=10000;
            for(int32 I=0;I<Rig.Points.Num();++I)
            {
                const auto& V=Rig.Points[I];
                Points[I]=Joints[V.Bone].TransformPosition(V.Value);
                if(Fall!=0.f) Low=FMath::Min(Low,Points[I].Z);
            }
            for(int32 I=0;I<Rig.Normals.Num();++I)
            {
                const auto& V=Rig.Normals[I];
                const auto& Joint=Joints[V.Bone];
                // Bind normals are normalized and every scale is positive. Only
                // nonuniformly scaled joints need inverse scaling and normalization.
                Normals[I]=Uniform[V.Bone] ? Joint.TransformVectorNoScale(V.Value) :
                    Joint.TransformVectorNoScale(V.Value*Inv[V.Bone]).GetSafeNormal();
            }
            // Preserve the initial height of hovering species but prevent a
            // tilted arm or leg from passing through the floor on the way down.
            const double Floor=Fall==0.f?Rig.Base:FMath::Min(Low,FMath::Lerp(Rig.Base,Low,Fall));
            const int32 Num=Rig.Bind.Num();
            P.SetNumUninitialized(Num,EAllowShrinking::No);
            N.SetNumUninitialized(Num,EAllowShrinking::No);
            for(int32 I=0;I<Num;++I)
            {
                const auto& V=Rig.Bind[I];
                P[I]=FVector(Points[V.Point]);
                P[I].Z-=Floor;
                N[I]=FVector(Normals[V.Normal]);
            }
            if(Warn==0.f && Hit==0.f && Fall==0.f) return Rig.BaseColors;
            Tints.SetNumUninitialized(Rig.Palette.Num(),EAllowShrinking::No);
            for(int32 I=0;I<Rig.Palette.Num();++I)
            {
                const auto& V=Rig.Palette[I];
                const auto Tint=V.Paint;
                const float Heat=V.Glow?Warn:.12f*Warn;
                const float Spark=Hit*(.2f+.8f*Rig.Upper[V.Bone]);
                const float Light=V.Glow ? 1.f-Fall : 1.f-.34f*Fall;
                Tints[I]=FColor(uint8(FMath::Lerp(FMath::Lerp(float(Tint.R),255.f,Heat),Cold?76.f:255.f,Spark)*Light),
                                 uint8(FMath::Lerp(float(Tint.G),Cold?215.f:112.f,Spark)*Light),
                                 uint8(FMath::Lerp(FMath::Lerp(float(Tint.B),52.f,Heat),Cold?255.f:39.f,Spark)*Light),255);
            }
            Colors.SetNumUninitialized(Num,EAllowShrinking::No);
            for(int32 I=0;I<Num;++I) Colors[I]=Tints[Rig.Bind[I].Material];
            return Colors;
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
    const bool NewActor=!Part || Model!=Index;
    const bool WasDetailed=Detail.IsValid();
    if(NewActor) Detail.Reset();
    if(auto* Controller=Owner.GetWorld()->GetFirstPlayerController())
    {
        FVector Eye;
        FRotator Rotation;
        Controller->GetPlayerViewPoint(Eye,Rotation);
        const float NearPlane=Height*(FrontierMobile::Enabled()?2.1f:3.5f);
        const double DistanceSq=FVector::DistSquared(Eye,Feet+FVector(0,0,Height*.5));
        if(DistanceSq>FMath::Square(NearPlane*1.28f)) Detail.Reset();
        else if(!Detail && DistanceSq<FMath::Square(NearPlane)) Detail=FrontierCreature::Near(Index);
    }
    const bool Create=NewActor || (WasDetailed!=Detail.IsValid());
    if(Detail)Rig=Detail.Get();
#if WITH_DEV_AUTOMATION_TESTS
    if(Detail && Create && FParse::Param(FCommandLine::Get(),TEXT("FrontierVitalsQA")))
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_NEAR id=%d tris=%d"),Index,Rig->Indices.Num()/3);
#endif
    if(!Part)
    {
        UMaterialInterface* Paint=nullptr;
        Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_FieldPlate.M_FieldPlate"));
        if(!Paint)Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        if(!Paint)return false;
        Part=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(!FrontierMobile::Enabled());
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
    if(NewActor || !Part->IsVisible() || Death>=0)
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
    const float Impact=Force*FrontierReaction::Kick(Age)*(FrontierEncounters::IsBoss(Index)?.072f:.185f);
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
        const bool Start=Death<0;
        if(Start)Death=Time;
        const float Age=Time-Death;
        const FrontierReaction::FDown Fall(Age,FrontierEncounters::IsBoss(Model));
        if(Fall.Sink<1)
        {
            const auto* Rig=Detail?Detail.Get():FrontierCreature::Get(Model);
            const double Height=Part->GetComponentScale().Z*Rig->Height;
            if(Start)
            {
                LastFeet=Part->GetComponentLocation();
                if(Death-HitAt>=.31f || Blow.IsNearlyZero())
                {
                    Blow=-Part->GetForwardVector();
                    Force=.4f;
                }
                Blow=(Blow+Lean*.28).GetSafeNormal2D();
                SlideLimit=FrontierDeathMotion::FThrow(1.,Height,Force,FrontierEncounters::IsBoss(Model)).Slide;
                const FVector From=LastFeet+FVector(0,0,Height*.28);
                FHitResult Hit;
                if(Part->GetWorld()->SweepSingleByChannel(Hit,From,From+Blow*SlideLimit,FQuat::Identity,
                   ECC_Visibility,FCollisionShape::MakeSphere(float(Height*.15)),
                   FCollisionQueryParams(SCENE_QUERY_STAT(FrontierWreck),false,Part->GetOwner())))
                    SlideLimit=FMath::Max(0.,Hit.Distance-1.);
            }
            const FrontierDeathMotion::FThrow Drift(Age,Height,Force,FrontierEncounters::IsBoss(Model));
            Part->SetWorldLocation(LastFeet+Blow*FMath::Min(SlideLimit,Drift.Slide)+
                FVector(0,0,Drift.Height-Height*1.08*Fall.Sink));
            // Leave a static wreck for a moment, then sink it out of the scene
            // without re-skinning the entire mesh during the hold or cleanup.
            if(Time-Last>=.028f && Last-Death<=(FrontierEncounters::IsBoss(Model)?1.18f:.74f))
            {
                Last=Time;
                const FVector Local=Part->GetComponentQuat().UnrotateVector(Blow);
                FrontierCreature::Scratch().Skin(*Part,*Rig,
                    Time*12+Model,Step,Walk,0,0,1-FMath::Min(1.f,Age*8),Fall.Drop,false,
                    FVector3f(Local)*Drift.Bend,Cold);
            }
            return;
        }
    }
    Part->SetVisibility(false);
    if(Dead || Time-Last>2.f)
    {
        Part->DestroyComponent();
        Mesh.Reset();
        Detail.Reset();
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierEnemyBudget,"Frontier.Data.EnemyBudget",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierEnemyBudget::RunTest(const FString&)
{
    using namespace FrontierCreature;
    // Independent flat reference from the original asset. Exercise the old
    // mobile fast path as well, so plain walking isn't charged for tinting.
    struct FFlat
    {
        FVector3f Pos,Normal;
        uint8 Bone;
        FColor Paint;
        bool Glow;
    };
    TArray<FFlat> Flat;
    FBuffers Indexed,Reference;
    FReader Source;
    if(!TestTrue(TEXT("Creature source"),FFileHelper::LoadFileToArray(Source.Bytes,
        *(FPaths::ProjectContentDir()/TEXT("FrontierData/Fauna/Field.bin"))) && Source.Fits(8)))return false;
    Source.Cursor=8;
    int32 TotalTriangles=0,TotalDetail=0;
    int32 Corners=0,PointCount=0,NormalCount=0,PaintCount=0;
    double FlatMs=0,IndexedMs=0;
    for(int32 Model=0;Model<FrontierCreature::Count;++Model)
    {
        const auto* Rig=FrontierCreature::Get(Model);
        if(!TestNotNull(TEXT("Valid skeleton"),Rig) || !Source.Fits(12))return false;
        const auto High=ReadDetail(Model,*Rig);
        if(!TestTrue(TEXT("Detail geometry and rig"),High.IsValid() && High->Poses.Num()==Frames*Rig->Bones))return false;
        TotalTriangles+=Rig->Indices.Num()/3;
        TotalDetail+=High->Indices.Num()/3;
        Indexed.MapDetail(*High);
        if(!TestTrue(TEXT("Finite detail UVs"),Indexed.DetailUV.Num()==High->Bind.Num() &&
            !Indexed.DetailUV.ContainsByPredicate([](const FVector2D& UV){return UV.ContainsNaN();})))return false;
        Indexed.Expand(*High,High->Poses.GetData()+48*High->Bones,.7f,0.f,0.f,false);
        if(!TestTrue(TEXT("Posed high model"),Indexed.P.Num()==High->Bind.Num() &&
            !Indexed.P.ContainsByPredicate([](const FVector& V){return V.ContainsNaN();})))return false;
        const int32 Num=Source.Next<int32>(),Indices=Source.Next<int32>(),Bones=Source.Next<int32>();
        if(!TestTrue(TEXT("Same asset"),Num==Rig->Bind.Num() && Indices==Rig->Indices.Num() &&
            Bones==Rig->Bones && Source.Fits(Num*20+Indices*2+Frames*Bones*40)))return false;
        Flat.SetNumUninitialized(Num);
        Indexed.MapDetail(*Rig);
        if(!TestTrue(TEXT("Finite bind coordinates"),Indexed.DetailUV.Num()==Num &&
            !Indexed.DetailUV.ContainsByPredicate([](const FVector2D& UV){return UV.ContainsNaN();})))return false;
        for(auto& V:Flat)
        {
            V.Pos=Source.Vector();
            const int32 X=Source.Next<uint8>()-127,Y=Source.Next<uint8>()-127,Z=Source.Next<uint8>()-127;
            V.Normal=FVector3f(float(X),float(Y),float(Z)).GetSafeNormal();
            if(V.Normal.IsNearlyZero())V.Normal=FVector3f::UpVector;
            V.Bone=Source.Next<uint8>();
            if(V.Bone>=Bones)return false;
            const uint8 R=Source.Next<uint8>(),G=Source.Next<uint8>(),B=Source.Next<uint8>();
            V.Glow=Source.Next<uint8>()>=204;
            V.Paint=FLinearColor::FromSRGBColor(FColor(R,G,B,255)).ToFColor(false);
            const auto& Rest=Rig->Poses[V.Bone];
            const auto Axis=(V.Normal/Rest.GetScale3D()).GetSafeNormal();
            if(!V.Glow && (Rest.TransformVectorNoScale(Axis).Z<-.35f ||
               Rest.TransformPosition(V.Pos).Z-Rig->Base<Rig->Height*.08f))
                V.Paint=FColor(uint8(V.Paint.R*74/100),uint8(V.Paint.G*79/100),uint8(V.Paint.B*85/100),255);
        }
        Source.Cursor+=Indices*2+Frames*Bones*40;
        Corners+=Num;
        PointCount+=Rig->Points.Num();
        NormalCount+=Rig->Normals.Num();
        PaintCount+=Rig->Palette.Num();
        Reference.P.SetNumUninitialized(Num);
        Reference.N.SetNumUninitialized(Num);
        Reference.Colors.SetNumUninitialized(Num);
        // Warm both buffers before timing the vertex deformation only. The
        // timings are diagnostics, never a pass condition under system load.
        Indexed.Expand(*Rig,Rig->Poses.GetData(),1.f,1.f,0.f,false);
        for(int32 Frame:{0,17,30,48,49,50})
        {
            const auto* Joints=Rig->Poses.GetData()+Frame*Bones;
            const float Warn=Frame==48?.75f:0.f,Hit=Frame==49?.6f:0.f,Fall=Frame==50?1.f:0.f;
            const bool Cold=(Model&1)!=0;
            const double T0=FPlatformTime::Seconds();
            FVector3f Inv[Capacity];
            bool Uniform[Capacity];
            float Flash[Capacity];
            for(int32 I=0;I<Bones;++I)
            {
                const FVector3f Scale=Joints[I].GetScale3D();
                Inv[I]=FVector3f::OneVector/Scale;
                Uniform[I]=Scale.X==Scale.Y && Scale.Y==Scale.Z;
                Flash[I]=Hit*(.2f+.8f*Rig->Upper[I]);
            }
            float Low=10000;
            for(int32 I=0;I<Num;++I)
            {
                const auto& V=Flat[I];
                const auto& Joint=Joints[V.Bone];
                const auto Pos=Joint.TransformPosition(V.Pos);
                Reference.P[I]=FVector(Pos);
                if(Fall==0.f) Reference.P[I].Z-=Rig->Base;
                else Low=FMath::Min(Low,Pos.Z);
                Reference.N[I]=FVector(Uniform[V.Bone]?Joint.TransformVectorNoScale(V.Normal):
                    Joint.TransformVectorNoScale(V.Normal*Inv[V.Bone]).GetSafeNormal());
                if(Warn==0.f && Hit==0.f && Fall==0.f){Reference.Colors[I]=V.Paint;continue;}
                const float Heat=V.Glow?Warn:.12f*Warn,Spark=Flash[V.Bone];
                const float Light=V.Glow?1.f-Fall:1.f-.34f*Fall;
                Reference.Colors[I]=FColor(
                    uint8(FMath::Lerp(FMath::Lerp(float(V.Paint.R),255.f,Heat),Cold?76.f:255.f,Spark)*Light),
                    uint8(FMath::Lerp(float(V.Paint.G),Cold?215.f:112.f,Spark)*Light),
                    uint8(FMath::Lerp(FMath::Lerp(float(V.Paint.B),52.f,Heat),Cold?255.f:39.f,Spark)*Light),255);
            }
            if(Fall!=0.f)for(auto& V:Reference.P)V.Z-=FMath::Lerp(Rig->Base,Low,Fall);
            const double T1=FPlatformTime::Seconds();
            const auto& Colors=Indexed.Expand(*Rig,Joints,Warn,Hit,Fall,Cold);
            const double T2=FPlatformTime::Seconds();
            FlatMs+=(T1-T0)*1000.;
            IndexedMs+=(T2-T1)*1000.;
            for(int32 I=0;I<Num;++I)
                if(!Reference.P[I].Equals(Indexed.P[I],.001) || !Reference.N[I].Equals(Indexed.N[I],.0001)
                    || Reference.Colors[I]!=Colors[I])
                {
                    AddError(FString::Printf(TEXT("Enemy %d pose %d corner %d differs"),Model,Frame,I));
                    return false;
                }
        }
    }
    // Authored smooth indexed rings now share adjacent vertices before export.
    TestTrue(TEXT("Indexed skinning within two transforms per corner"),PointCount+NormalCount<=Corners*2);
    TestTrue(TEXT("Bounded total field geometry"),Corners<=400000 && TotalTriangles<=700000);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_LOD0 high=%d field=%d"),TotalDetail,TotalTriangles);
    TestTrue(TEXT("At least 70 percent fewer tint operations"),PaintCount<=Corners*.3);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_ENEMY_BUDGET rigs=%d poses=6 vertices=%d points=%d normals=%d paints=%d flat_ms=%.3f indexed_ms=%.3f"),
        FrontierCreature::Count,Corners,PointCount,NormalCount,PaintCount,FlatMs,IndexedMs);
    return true;
}
#endif
