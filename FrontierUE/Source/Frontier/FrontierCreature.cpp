#include "FrontierCreature.h"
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
            for(const auto& V:Bind)
            {
                const float Z=Poses[V.Bone].TransformPosition(V.Pos).Z;
                Base=FMath::Min(Base,Z);Top=FMath::Max(Top,Z);
            }
            // Keep the lift of flying species. Some Hangar rigs start at the pelvis.
            Base=FMath::Min(Base,0.f);
            Height=Top-Base;
            return Height>10.f;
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
                  float Warn,float Snap,float Hit,float Fall,bool Create)
        {
            FTransform3f Joints[Capacity];
            FVector3f Inv[Capacity];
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
                J.Blend(Sample(I,0,Idle),Sample(I,Loop,Phase),Move);
                if(Warn>0)J.BlendWith(Rig.Poses[(Frames-3)*Rig.Bones+I],Warn);
                if(Snap>0)J.BlendWith(Rig.Poses[(Frames-2)*Rig.Bones+I],Snap);
                if(Fall>0)J.BlendWith(Rig.Poses[(Frames-1)*Rig.Bones+I],Fall);
                Inv[I]=FVector3f::OneVector/J.GetScale3D();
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
                Low=FMath::Min(Low,Pos.Z);
                P[I]=FVector(Pos);
                N[I]=FVector(Joint.TransformVectorNoScale(V.Normal*Inv[V.Bone]).GetSafeNormal());
                const auto Tint=V.Paint;
                const float Heat=V.Glow?Warn:.12f*Warn;
                Colors[I]=FColor(uint8(FMath::Lerp(float(Tint.R),255.f,FMath::Max(Hit,Heat))),
                                 uint8(FMath::Lerp(float(Tint.G),90.f,.68f*Hit)),
                                 uint8(FMath::Lerp(float(Tint.B),52.f,FMath::Max(Hit,Heat))),255);
            }
            const double Floor=FMath::Lerp(Rig.Base,Low,Fall);
            for(auto& V:P)V.Z-=Floor;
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
        Part->SetCastShadow(true);
        Part->SetMaterial(0,Paint);
        Mesh=Part;
    }
    const float Scale=Height/Rig->Height;
    Part->SetWorldTransform(FTransform(FRotator(0,Yaw,0),Feet,FVector(Scale)));
    if(!Create && Part->IsVisible() && Death<0 && Time-Last<Interval)return true;
    if(Create || !Part->IsVisible() || Death>=0)
    {
        LastFeet=Feet;
        Walk=0;Step=FMath::Fmod(FMath::Abs(float(Feet.X+Feet.Y))*.041f,24.f);
    }
    const float Dt=FMath::Clamp(Time-Last,.001f,.14f);
    const float Distance=FMath::Min(60.f,float(FVector::Dist2D(Feet,LastFeet)));
    Walk=FMath::FInterpTo(Walk,FMath::Clamp(Distance/(245.f*Dt),0.f,1.f),Dt,11.f);
    Step=FMath::Fmod(Step+Distance*21.f/FMath::Max(80.f,Height),24.f);
    Model=Index;Last=Time;LastFeet=Feet;Death=-1;
    FrontierCreature::Scratch().Skin(*Part,*Rig,Time*12+Index,Step,Walk,
        FMath::Clamp(Windup,0.f,1.f),FMath::Clamp(Strike,0.f,1.f),FMath::Clamp(Hit,0.f,1.f),0,Create);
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
        const float Fold=FMath::SmoothStep(0.f,Model>=26?1.f:.64f,Age);
        if(Fold<1)
        {
            if(Time-Last>=.028f)
            {
                Last=Time;
                FrontierCreature::Scratch().Skin(*Part,*FrontierCreature::Get(Model),
                    Time*12+Model,Step,Walk,0,0,1-FMath::Min(1.f,Age*8),Fold,false);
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
