#include "FrontierCreature.h"
#include "FrontierRelief.h"
#include "FrontierCreatureDetail.h"
#include "FrontierCreatureMetrics.h"
#include "FrontierEncounterRules.h"
#include "GameFramework/PlayerController.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "FrontierMobile.h"
#include "FrontierReaction.h"
#include "FrontierDeathMotion.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "FrontierPoseMesh.h"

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
        double DecodeMs=0;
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
        const double Started=FrontierCreatureMetrics::Recording()?FPlatformTime::Seconds():0.;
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
        if(FrontierCreatureMetrics::Recording()) Item->DecodeMs=(FPlatformTime::Seconds()-Started)*1000.;
        return Item;
    }

    // Only one disk/decoder task at once. Keep the field mesh animated while waiting.
    // The short hot list never evicts the mesh of a visible actor (shared ownership).
    struct FDetailCache
    {
        struct FHot {int32 Id;FDetail Data;};
        TArray<FHot> Cache;
        TFuture<FDetail> Pending;
        int32 Loading=INDEX_NONE;
        bool Missing[Count]={};
        TWeakPtr<const FSkin> Resident[Count];

        void Complete()
        {
            if(!Pending.IsValid() || !Pending.IsReady()) return;
            FDetail Loaded=Pending.Get();
            Pending=TFuture<FDetail>();
            if(Loaded)
            {
                if(FrontierCreatureMetrics::Recording()) FrontierCreatureMetrics::Current().DecodeMs+=Loaded->DecodeMs;
                Resident[Loading]=Loaded;
                while(Cache.Num()>=(FrontierMobile::ArtDetail()?8:2)) Cache.RemoveAt(0);
                Cache.Add(FHot{Loading,Loaded});
            }
            else Missing[Loading]=true;
        }
        FDetail Near(int32 Index)
        {
            Complete();
            if(FDetail Data=Resident[Index].Pin()) return Data;
            if(!Pending.IsValid() && !Missing[Index])
            {
                Loading=Index;
                const FSkin* Rig=Get(Index);
                Pending=Async(EAsyncExecution::ThreadPool,[Index,Rig]{return ReadDetail(Index,*Rig);});
            }
            return {};
        }
    };
    FDetailCache& Details()
    {
        check(IsInGameThread());
        static FDetailCache State;
        return State;
    }

    bool MobileBudget()
    {
        return !FrontierMobile::ArtDetail() && !FrontierCreatureMetrics::Baseline();
    }

    // Use the previous frame's winners so actor iteration order cannot oscillate
    // the two mobile high-detail slots. Tie breaks favour the current occupant.
    // No actor references survive the frame, just component IDs for arbitration.
    struct FSelection
    {
        struct FCandidate { uint32 Id=MAX_uint32; double Score=DBL_MAX; };
        FCandidate Best[2];
        uint32 Chosen[2]={MAX_uint32,MAX_uint32};
        uint64 Frame=0;
        bool Submit(uint64 Now,uint32 Id,double DistanceRatioSq,bool Boss)
        {
            if(Frame!=Now)
            {
                for(int32 I=0;I<2;++I)
                {
                    // A suspended world can skip an arbitrary number of
                    // render frames. Keep the prior selection across a pause.
                    Chosen[I]=Best[I].Id;
                    Best[I]=FCandidate{};
                }
                Frame=Now;
            }
            const bool Selected=Chosen[0]==Id || Chosen[1]==Id;
            const FCandidate Slot{Id,DistanceRatioSq*(Selected?.64:1.)-(Boss?4.:0.)};
            if(Slot.Score<Best[0].Score)
            {
                if(Best[0].Id!=Id) Best[1]=Best[0];
                Best[0]=Slot;
            }
            else if(Slot.Score<Best[1].Score && Best[0].Id!=Id) Best[1]=Slot;
            return Selected;
        }
    };
    bool InCloseSet(UWorld* World,uint32 Id,double DistanceRatioSq,bool Boss)
    {
        check(IsInGameThread());
        // Keep simultaneous local worlds (including PIE) independent.
        struct FCamera { TWeakObjectPtr<UWorld> Key; FSelection Selection; };
        static TArray<FCamera> Views;
        for(int32 I=Views.Num()-1;I>=0;--I)
        {
            if(Views[I].Key==World)
                return Views[I].Selection.Submit(GFrameCounter,Id,DistanceRatioSq,Boss);
            if(!Views[I].Key.IsValid()) Views.RemoveAtSwap(I);
        }
        auto& View=Views.AddDefaulted_GetRef();
        View.Key=World;
        return View.Selection.Submit(GFrameCounter,Id,DistanceRatioSq,Boss);
    }

    // Spread work across absolute-time slots, not "one every N frames".
    // A 24 Hz pose track must also run at 24 Hz on a 30 Hz display.
    bool Due(float Time,float Last,uint32 Id,int32 Rate)
    {
        if(Time<Last || Time-Last>=1.f/Rate) return true;
        const float Shift=float((Id*2654435761u)>>16)/65536.f;
        return FMath::FloorToInt(Time*Rate+Shift)>FMath::FloorToInt(Last*Rate+Shift);
    }
    // Previous frame's per-world population avoids bias by submission order.
    // Only the cadence of intermediate motion keys changes, never the pose at a
    // cue boundary, creature transform, hit detection or simulation clock.
    bool Dense(UWorld* World)
    {
        struct FLoad
        {
            TWeakObjectPtr<UWorld> Key;
            uint64 Frame=0;
            int32 Current=0;
            bool Crowded=false;
        };
        static TArray<FLoad> Loads;
        for(int32 I=Loads.Num()-1;I>=0;--I)
        {
            auto& L=Loads[I];
            if(L.Key==World)
            {
                if(GFrameCounter!=L.Frame)
                {
                    L.Crowded=L.Frame+1==GFrameCounter && L.Current>=(L.Crowded?13:18);
                    L.Frame=GFrameCounter;
                    L.Current=0;
                }
                ++L.Current;
                return L.Crowded;
            }
            if(!L.Key.IsValid())Loads.RemoveAtSwap(I);
        }
        auto& Fresh=Loads.AddDefaulted_GetRef();
        Fresh.Key=World;Fresh.Frame=GFrameCounter;Fresh.Current=1;
        return false;
    }
    int32 RateFor(float Interval,bool Priority,bool Idle,bool Responding)
    {
        if(Responding) return 24;
        if(Idle) return Priority?12:9;
        if(Priority) return 24;
        return Interval>=.12f?8:Interval>=.09f?10:Interval>=.06f?15:18;
    }

    // Field and close meshes bind to the same root. Share the additions
    // across instances and both LODs, even while the next decode is pending.
    struct FOrnament
    {
        FrontierCreatureDetail::FShape Shape;
        TArray<FColor> Base;
        explicit FOrnament(int32 Index) : Shape(Index)
        {
            Base.Reserve(int32(Shape.Corners.size()));
            for(const auto& V:Shape.Corners)
                Base.Add(FLinearColor::FromSRGBColor(FColor(uint8(V.Rgb>>16),
                    uint8(V.Rgb>>8),uint8(V.Rgb),255)).ToFColor(false));
        }
    };
    const FOrnament& Ornament(int32 Index)
    {
        check(IsInGameThread() && Index>=0 && Index<Count);
        static TUniquePtr<FOrnament> Layers[Count];
        if(!Layers[Index]) Layers[Index]=MakeUnique<FOrnament>(Index);
        return *Layers[Index];
    }

    // Scratch arrays remain single precision, like the bind pose and vertex buffers.
    // Reuse across actors on the game thread. World transforms stay in double precision.
    struct FBuffers
    {
        TArray<FVector3f> P,N;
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
        TArray<int32> Decorated;
        void Dress(const FSkin& Rig,int32 Index,const FTransform3f& Root,float Floor,
                   const FrontierCreatureDetail::FState& State,bool Create,bool Cold)
        {
            const auto& Layer=Ornament(Index);
            const auto& Shape=Layer.Shape;
            const int32 Offset=P.Num(),Total=Offset+int32(Shape.Corners.size());
            P.Reserve(Total);N.Reserve(Total);Colors.Reserve(Total);
            if(Create)
            {
                Decorated=Rig.Indices;
                Decorated.Reserve(Decorated.Num()+int32(Shape.Faces.size())*3);
                for(const auto& Face:Shape.Faces)
                {
                    Decorated.Add(Offset+Face.A);Decorated.Add(Offset+Face.C);Decorated.Add(Offset+Face.B);
                }
                DetailUV.Reserve(Total);
                const double Scale=1./FMath::Clamp(Rig.Height*.27f,28.f,93.f);
                for(const auto& V:Shape.Corners)
                {
                    const auto Rest=Rig.Poses[0].TransformPosition(FVector3f(V.Position.X,V.Position.Y,V.Position.Z));
                    DetailUV.Emplace((Rest.X+.53*Rest.Y)*Scale,(Rest.Z-.65*Rest.Y)*Scale);
                }
            }
            const float Spark=State.Hit*(.2f+.8f*Rig.Upper[0]);
            const auto InverseScale=FVector3f::OneVector/Root.GetScale3D();
            const int32 Hinges=int32(Shape.Joints.size());
            float Depth=0;
            for(int32 J=0;J<Hinges;++J)
            {
                const auto& Hinge=Shape.Joints[J];
                const auto Motion=FrontierCreatureDetail::Motion(Hinge,Index,State);
                const int32 End=J+1<Hinges ? Shape.Joints[J+1].First : int32(Shape.Corners.size());
                for(int32 I=Hinge.First;I<End;++I)
                {
                    const auto& V=Shape.Corners[I];
                    const auto Point=Motion.Pose(V.Position),Axis=Motion.Rotate(V.Normal);
                    FVector3f At=Root.TransformPosition(FVector3f(Point.X,Point.Y,Point.Z));
                    At.Z-=Floor;
                    Depth=FMath::Min(Depth,At.Z);
                    P.Add(At);
                    N.Add(Root.TransformVectorNoScale(FVector3f(Axis.X,Axis.Y,Axis.Z)*InverseScale).GetSafeNormal());
                    const auto Color=Layer.Base[I];
                    const float Heat=V.Luminous?State.Windup:.12f*State.Windup;
                    const float Light=V.Luminous?Motion.Glow:1.f-.34f*State.Fall;
                    Colors.Emplace(
                        uint8(FMath::Lerp(FMath::Lerp(float(Color.R),255.f,Heat),Cold?76.f:255.f,Spark)*Light),
                        uint8(FMath::Lerp(float(Color.G),Cold?215.f:112.f,Spark)*Light),
                        uint8(FMath::Lerp(FMath::Lerp(float(Color.B),52.f,Heat),Cold?255.f:39.f,Spark)*Light),255);
                }
            }
            if(State.Fall>0 && Depth<0)for(auto& At:P)At.Z-=Depth;
        }
        void Skin(UFrontierPoseMesh& Mesh,const FSkin& Rig,int32 Index,float Seconds,float Phase,float Move,
                  float Warn,float Snap,float Hit,float Fall,bool Create,FVector3f Bend,bool Cold,float DownTime=0.f)
        {
            const double Started=FrontierCreatureMetrics::Recording()?FPlatformTime::Seconds():0.;
            FTransform3f Joints[Capacity];
            const float Idle=Seconds*12+Index;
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
                // Idle and full stride need just one of the two animation tracks.
                if(FrontierMobile::Enabled() && Move==0.f) J=Sample(I,0,Idle);
                else if(FrontierMobile::Enabled() && Move==1.f) J=Sample(I,Loop,Phase);
                else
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
            float Floor=0;
            const auto& Paint=Expand(Rig,Joints,Warn,Hit,Fall,Cold,&Floor);
            if(&Paint!=&Colors)Colors=Paint;
            if(Create) MapDetail(Rig);
            Dress(Rig,Index,Joints[0],Floor,{Seconds-FrontierCreatureDetail::Coast(DownTime),
                Phase,Move,Warn,Snap,Hit,Fall},Create,Cold);
            const int64 Payload=Mesh.Pose(P,N,Colors,DetailUV,Decorated,Create);
            if(FrontierCreatureMetrics::Recording())
            {
                auto& Frame=FrontierCreatureMetrics::Current();
                Frame.SkinMs+=(FPlatformTime::Seconds()-Started)*1000.;
                ++Frame.Skinned;
                Frame.Created+=int32(Create);
                Frame.Vertices+=P.Num();
                Frame.Triangles+=Rig.Indices.Num()/3+int32(Ornament(Index).Shape.Faces.size());
                Frame.UploadBytes+=Payload;
            }
        }

        const TArray<FColor>& Expand(const FSkin& Rig,const FTransform3f* Joints,
                                     float Warn,float Hit,float Fall,bool Cold,float* OutFloor=nullptr)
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
            // The high-detail rig is large enough to keep two workers busy.
            // Each writes a disjoint stream. Only the position pass computes Low.
            auto TransformStream=[&](int32 Stream)
            {
                if(Stream==0)
                {
                    for(int32 I=0;I<Rig.Points.Num();++I)
                    {
                        const auto& V=Rig.Points[I];
                        Points[I]=Joints[V.Bone].TransformPosition(V.Value);
                        if(Fall!=0.f) Low=FMath::Min(Low,Points[I].Z);
                    }
                    return;
                }
                for(int32 I=0;I<Rig.Normals.Num();++I)
                {
                    const auto& V=Rig.Normals[I];
                    const auto& Joint=Joints[V.Bone];
                    Normals[I]=Uniform[V.Bone] ? Joint.TransformVectorNoScale(V.Value) :
                        Joint.TransformVectorNoScale(V.Value*Inv[V.Bone]).GetSafeNormal();
                }
            };
            if(Rig.Points.Num()+Rig.Normals.Num()>=48000) ParallelFor(2,TransformStream);
            else { TransformStream(0); TransformStream(1); }
            // Preserve the initial height of hovering species but prevent a
            // tilted arm or leg from passing through the floor on the way down.
            const float Floor=Fall==0.f?Rig.Base:FMath::Min(Low,FMath::Lerp(Rig.Base,Low,Fall));
            if(OutFloor)*OutFloor=Floor;
            const int32 Num=Rig.Bind.Num();
            P.SetNumUninitialized(Num,EAllowShrinking::No);
            N.SetNumUninitialized(Num,EAllowShrinking::No);
            for(int32 I=0;I<Num;++I)
            {
                const auto& V=Rig.Bind[I];
                P[I]=Points[V.Point];
                P[I].Z-=Floor;
                N[I]=Normals[V.Normal];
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

void FrontierCreatureMetrics::CountDetail(FFrame& Result)
{
    const auto& State=FrontierCreature::Details();
    Result.Pending=int32(State.Pending.IsValid());
    Result.Cached=State.Cache.Num();
    // Count each LOD0 once, even when shared between several active actors
    // or when a displayed model has left the short cache.
    for(const auto& Weak:State.Resident)
    {
        if(const auto Rig=Weak.Pin())
            Result.SkinBytes+=int64(sizeof(FrontierCreature::FSkin)+Rig->Bind.GetAllocatedSize()+
                Rig->Points.GetAllocatedSize()+Rig->Normals.GetAllocatedSize()+Rig->Palette.GetAllocatedSize()+
                Rig->BaseColors.GetAllocatedSize()+Rig->Indices.GetAllocatedSize()+Rig->Poses.GetAllocatedSize());
    }
}

bool FFrontierCreature::Available()
{
    return FrontierCreature::Get(0)!=nullptr &&
        LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"))!=nullptr;
}

void FFrontierCreature::Prepare(int32 Index)
{
    if(FrontierEncounters::IsBossPage(Index) && FrontierCreature::Get(Index))
        FrontierCreature::Details().Near(Index);
}
int32 FFrontierCreature::CloseTriangles() const { return Detail ? Detail->Indices.Num()/3 : 0; }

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
    const bool Budget=FrontierCreature::MobileBudget();
    const bool Full=FrontierMobile::ArtDetail();
    const bool Heavy=FrontierEncounters::IsBoss(Index);
    const bool Crowd=Budget && FrontierCreature::Dense(Owner.GetWorld());
    if(NewActor) Detail.Reset();
    if(auto* Controller=Owner.GetWorld()->GetFirstPlayerController())
    {
        FVector Eye;
        FRotator Rotation;
        Controller->GetPlayerViewPoint(Eye,Rotation);
        const float NearPlane=Height*(Full?7.f:2.1f);
        const double DistanceSq=FVector::DistSquared(Eye,Feet+FVector(0,0,Height*.5));
        const double EnterSq=FMath::Square(NearPlane);
        const bool Candidate=Detail?DistanceSq<=FMath::Square(NearPlane*1.28f):DistanceSq<EnterSq;
        if(!Candidate || (Budget && (!Part || !FrontierCreature::InCloseSet(
            Owner.GetWorld(),Part->GetUniqueID(),DistanceSq/EnterSq,FrontierEncounters::IsBossPage(Index)))))
            Detail.Reset();
        else if(!Detail) Detail=FrontierCreature::Details().Near(Index);
    }
    const bool Create=NewActor || (WasDetailed!=Detail.IsValid());
    if(Detail)Rig=Detail.Get();
#if WITH_DEV_AUTOMATION_TESTS
    if(Detail && Create && FParse::Param(FCommandLine::Get(),TEXT("FrontierVitalsQA")))
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_NEAR id=%d tris=%d"),Index,Rig->Indices.Num()/3);
#endif
    if(NewActor)
    {
        const auto* Finish=FrontierCreature::Ornament(Index).Shape.Organic?TEXT("Chitin"):TEXT("Actuator");
        auto* Paint=FrontierRelief::Select(Finish,
            LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_FieldPlate.M_FieldPlate")));
        if(!Paint)Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        if(!Paint)return false;
        if(!Part)
        {
            Part=NewObject<UFrontierPoseMesh>(&Owner,NAME_None,RF_Transient);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Mesh=Part;
        }
        Part->SetMaterial(0,Paint);
    }
    Part->SetCastShadow(Full);
    const float Scale=Height/Rig->Height;
    Part->SetWorldTransform(FTransform(FRotator(0,Yaw,0),Feet,FVector(Scale)));
    const bool Idle=Windup<=0 && Strike<=0 && Hit<=0 && Time-HitAt>.4f && Walk<.01f &&
        Feet.Equals(LastFeet,.01) && Lean.IsNearlyZero(.01);
    const uint8 Cues=uint8((Windup>0?1:0) | (Strike>0?2:0) | (Hit>0?4:0));
    const bool Reuse=!Create && Part->IsVisible() && Death<0 && Time>=Last;
    bool Skip=false;
    if(Reuse && Budget)
    {
        // Every motion, change of facing, hit onset, windup and strike edge
        // is presented immediately; throttle only subsequent bone uploads.
        const bool Priority=Heavy || Detail.IsValid();
        const bool Reacting=Cues!=0 || Time-HitAt<.30f;
        int32 Rate=FrontierCreature::RateFor(Interval,Priority,Idle,Reacting);
        if(Crowd && !Priority && !Cues) Rate=FMath::Min(Rate,Reacting?18:12);
        Skip=Cues==LastCues && HitAt<=Last &&
            !FrontierCreature::Due(Time,Last,Part->GetUniqueID(),Rate);
    }
    else if(Reuse && !Full)
    {
        if(Idle) Interval=FMath::Max(Interval,.079f);
        Skip=Time-Last<Interval && HitAt<Last && LastCues==Cues;
    }
    if(FrontierCreatureMetrics::Recording())
    {
        auto& Frame=FrontierCreatureMetrics::Current();
        ++Frame.Draws;
        Frame.Skipped+=int32(Skip);
        Frame.VisibleDetail+=int32(Detail.IsValid());
        Frame.DetailSkins+=int32(Detail.IsValid() && !Skip);
    }
    if(Skip)return true;
    LastCues=Cues;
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
    FrontierCreature::Scratch().Skin(*Part,*Rig,Index,Time,Step,Walk,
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
            const bool Heavy=FrontierEncounters::IsBoss(Model);
            const float End=Heavy?1.18f:.74f;
            const bool Update=FrontierCreature::MobileBudget()?
                (Start || Age>=End || FrontierCreature::Due(Time,Last,Part->GetUniqueID(),(Heavy||Detail)?24:18)):
                (FrontierMobile::ArtDetail() || Time-Last>=.028f);
            if(Update && Last-Death<End)
            {
                Last=Time;
                const FVector Local=Part->GetComponentQuat().UnrotateVector(Blow);
                if(FrontierCreatureMetrics::Recording())
                {
                    auto& Frame=FrontierCreatureMetrics::Current();
                    ++Frame.DeathSkins;
                    Frame.DetailSkins+=int32(Detail.IsValid());
                }
                FrontierCreature::Scratch().Skin(*Part,*Rig,
                    Model,Time,Step,Walk,0,0,1-FMath::Min(1.f,Age*8),Fall.Drop,false,
                    FVector3f(Local)*Drift.Bend,Cold,Age);
            }
            return;
        }
    }
    Part->SetVisibility(false);
    if(Dead || Time-Last>(Detail && FrontierCreature::MobileBudget()?.30f:2.f))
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
    for(int32 DisplayRate:{30,60,90,120})
    {
        for(int32 Rate:{8,9,10,12,15,18,24})
        {
            for(uint32 Id=0;Id<32;++Id)
            {
                float Latest=0;
                int32 Counted=0;
                bool Late=false;
                for(int32 Tick=1;Tick<=4*DisplayRate;++Tick)
                {
                    const float Current=float(Tick)/float(DisplayRate);
                    Late|=Current-Latest>1.f/Rate+1.f/DisplayRate+.0001f;
                    if(Due(Current,Latest,Id,Rate)) { ++Counted; Latest=Current; }
                }
                if(Late || Counted!=4*Rate)
                {
                    AddError(FString::Printf(TEXT("Pose rate %d Hz display %d Hz got %d late=%d"),Rate,DisplayRate,Counted,int32(Late)));
                    return false;
                }
            }
        }
    }
    FSelection Slots;
    Slots.Submit(1,10,.4,false);
    Slots.Submit(1,20,.5,false);
    Slots.Submit(1,30,.8,true);
    TestTrue(TEXT("Close boss wins a detail slot"),Slots.Submit(2,30,1.1,true));
    TestFalse(TEXT("Crowd cannot take a third slot"),Slots.Submit(2,20,.38,false));
    TestTrue(TEXT("Closest non-boss wins second slot"),Slots.Submit(2,10,.4,false));
    TestTrue(TEXT("Small range change does not cause flicker"),Slots.Submit(3,10,.4,false));
    TestFalse(TEXT("Ordering does not affect the current frame"),Slots.Submit(3,20,.1,false));
    TestTrue(TEXT("Clearly closer model wins after one frame"),Slots.Submit(4,20,.1,false));
    TestTrue(TEXT("No forced re-creation after a pause"),Slots.Submit(400,20,.1,false));
    TestTrue(TEXT("Clock reset immediately refreshes the pose"),Due(0,20,1,24));
    TestTrue(TEXT("Motion between 18 and 24 Hz, urgent cues override distance"),
             RateFor(0,false,false,false)==18 && RateFor(0,true,false,false)==24 &&
             RateFor(.13f,false,false,true)==24 && RateFor(.13f,false,false,false)==8);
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
            !Indexed.P.ContainsByPredicate([](const FVector3f& V){return V.ContainsNaN();})))return false;
        // A detail switch rebuilds all indices and UVs. Subsequent poses
        // only replace the dynamic buffers, including every extra vertex.
        const auto& Trim=Ornament(Model).Shape;
        const int32 FullCount=High->Bind.Num()+int32(Trim.Corners.size());
        for(int32 Pass=0;Pass<2;++Pass)
        {
            const int32 Track=Pass?49:48;
            const auto& Root=High->Poses[Track*High->Bones];
            if(Pass)Indexed.Expand(*High,&Root,0.f,.6f,0.f,true);
            Indexed.Dress(*High,Model,Root,High->Base,{.24f,0.f,0.f,Pass?0.f:.7f,float(Pass),
                          Pass?.6f:0.f,0.f},Pass==0,Pass>0);
            if(!TestTrue(TEXT("Ornament pose buffers"),Indexed.P.Num()==FullCount &&
                Indexed.Colors.Num()==FullCount && Indexed.N.Num()==FullCount && Indexed.DetailUV.Num()==FullCount &&
                Indexed.Decorated.Num()==High->Indices.Num()+int32(Trim.Faces.size())*3 &&
                !Indexed.Decorated.ContainsByPredicate([FullCount](int32 I){return I<0 || I>=FullCount;}) &&
                !Indexed.P.ContainsByPredicate([](const FVector3f& V){return V.ContainsNaN();}) &&
                !Indexed.N.ContainsByPredicate([](const FVector3f& V){return V.ContainsNaN();}) &&
                !Indexed.DetailUV.ContainsByPredicate([](const FVector2D& UV){return UV.ContainsNaN();})))return false;
        }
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
                Reference.P[I]=Pos;
                if(Fall==0.f) Reference.P[I].Z-=Rig->Base;
                else Low=FMath::Min(Low,Pos.Z);
                Reference.N[I]=FVector3f(Uniform[V.Bone]?Joint.TransformVectorNoScale(V.Normal):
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
                if(!Reference.P[I].Equals(Indexed.P[I],.001f) || !Reference.N[I].Equals(Indexed.N[I],.0001f)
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
