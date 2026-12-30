#include "FrontierPoseMesh.h"
#include "Async/ParallelFor.h"
#include "PrimitiveViewRelevance.h"
#include "PrimitiveSceneProxy.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "PrimitiveDrawingUtils.h"
#include "PrimitiveUniformShaderParametersBuilder.h"
#include "DynamicMeshBuilder.h"
#include "SceneInterface.h"
#include "SceneView.h"
#include "StaticMeshResources.h"

struct FFrontierPoseFrame
{
    struct FAxes { FPackedNormal X,Z; };
    static_assert(sizeof(FAxes)==8 && sizeof(FVector3f)==12);
    TArray<FVector3f> Points;
    TArray<FAxes> Axes;
    TArray<FColor> Colors;
};

namespace
{
    class FFrontierPoseProxy final : public FPrimitiveSceneProxy
    {
        FStaticMeshVertexBuffers Buffers;
        FDynamicMeshIndexBuffer32 Index;
        FLocalVertexFactory Factory;
        FMaterialRelevance Relevance;
        UMaterialInterface* Surface;
        template<class T>
        static void Send(FRHICommandListImmediate& Cmd,FRHIBuffer* Buffer,const TArray<T>& Data)
        {
            const uint32 Bytes=Data.Num()*sizeof(T);
            if(!Buffer || !ensure(Bytes<=Buffer->GetSize())) return;
            void* Destination=Cmd.LockBuffer(Buffer,0,Bytes,RLM_WriteOnly);
            FMemory::Memcpy(Destination,Data.GetData(),Bytes);
            Cmd.UnlockBuffer(Buffer);
        }
    public:
        FFrontierPoseProxy(const UFrontierPoseMesh* C,const FFrontierPoseFrame& Frame,
                           const TArray<FVector2f>& UV,const TArray<uint32>& Indices)
            :FPrimitiveSceneProxy(C),Factory(GetScene().GetFeatureLevel(),"FrontierPose"),
            Relevance(C->GetMaterialRelevance(GetScene().GetShaderPlatform())),Surface(C->GetMaterial(0))
        {
            TArray<FDynamicMeshVertex> Initial;
            Initial.SetNum(Frame.Points.Num());
            for(int32 I=0;I<Initial.Num();++I)
            {
                auto& V=Initial[I];
                V.Position=Frame.Points[I];
                V.Color=Frame.Colors[I];
                V.TextureCoordinate[0]=UV[I];
                V.TangentX=Frame.Axes[I].X;
                V.TangentZ=Frame.Axes[I].Z;
            }
            Index.Indices=Indices;
            Buffers.InitFromDynamicVertex(&Factory,Initial,1);
            BeginInitResource(&Buffers.PositionVertexBuffer);
            BeginInitResource(&Buffers.StaticMeshVertexBuffer);
            BeginInitResource(&Buffers.ColorVertexBuffer);
            BeginInitResource(&Index);
            BeginInitResource(&Factory);
        }
        ~FFrontierPoseProxy()
        {
            Factory.ReleaseResource();
            Index.ReleaseResource();
            Buffers.ColorVertexBuffer.ReleaseResource();
            Buffers.StaticMeshVertexBuffer.ReleaseResource();
            Buffers.PositionVertexBuffer.ReleaseResource();
        }
        void Upload(FRHICommandListImmediate& Cmd,const FFrontierPoseFrame& F)
        {
            if(uint32(F.Points.Num())!=Buffers.PositionVertexBuffer.GetNumVertices()) return;
            Send(Cmd,Buffers.PositionVertexBuffer.VertexBufferRHI,F.Points);
            Send(Cmd,Buffers.StaticMeshVertexBuffer.TangentsVertexBuffer.VertexBufferRHI,F.Axes);
            Send(Cmd,Buffers.ColorVertexBuffer.VertexBufferRHI,F.Colors);
        }
        SIZE_T GetTypeHash() const override
        {
            static size_t Id;
            return reinterpret_cast<size_t>(&Id);
        }
        uint32 GetMemoryFootprint() const override
        {
            return sizeof(*this)+GetAllocatedSize()+Index.Indices.GetAllocatedSize()+
                   Buffers.PositionVertexBuffer.GetNumVertices()*28;
        }
        FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
        {
            FPrimitiveViewRelevance R;
            R.bDrawRelevance=IsShown(View);
            R.bDynamicRelevance=true;
            R.bShadowRelevance=IsShadowCast(View);
            R.bRenderInMainPass=ShouldRenderInMainPass();
            R.bRenderCustomDepth=ShouldRenderCustomDepth();
            Relevance.SetPrimitiveViewRelevance(R);
            R.bVelocityRelevance=DrawsVelocity() && R.bOpaque && R.bRenderInMainPass;
            return R;
        }
        void GetDynamicMeshElements(const TArray<const FSceneView*>& Views,const FSceneViewFamily& Family,
                                    uint32 Visible,FMeshElementCollector& Collector) const override
        {
            for(int32 I=0;I<Views.Num();++I)
            {
                if(!(Visible&(1u<<I)))continue;
                auto& Batch=Collector.AllocateMesh();
                auto& E=Batch.Elements[0];
                E.IndexBuffer=&Index;
                Batch.VertexFactory=&Factory;
                Batch.MaterialRenderProxy=Surface->GetRenderProxy();
                auto& Uniform=Collector.AllocateOneFrameResource<FDynamicPrimitiveUniformBuffer>();
                FPrimitiveUniformShaderParametersBuilder Builder;
                BuildUniformShaderParameters(Builder);
                Uniform.Set(Collector.GetRHICommandList(),Builder);
                E.PrimitiveUniformBufferResource=&Uniform.UniformBuffer;
                E.FirstIndex=0;
                E.NumPrimitives=Index.Indices.Num()/3;
                E.MinVertexIndex=0;
                E.MaxVertexIndex=Buffers.PositionVertexBuffer.GetNumVertices()-1;
                Batch.ReverseCulling=IsLocalToWorldDeterminantNegative();
                Batch.Type=PT_TriangleList;
                Batch.DepthPriorityGroup=SDPG_World;
                Batch.bCanApplyViewModeOverrides=false;
                Collector.AddMesh(I,Batch);
            }
        }
    };
}

int64 UFrontierPoseMesh::Pose(const TArray<FVector3f>& P,const TArray<FVector3f>& N,
    const TArray<FColor>& Paint,const TArray<FVector2D>& UV,const TArray<int32>& Indices,bool Rebuild)
{
    check(IsInGameThread());
    const int32 Count=P.Num();
    check(Count && Count==N.Num() && Count==Paint.Num());
    auto F=MakeShared<FFrontierPoseFrame,ESPMode::ThreadSafe>();
    F->Points=P;
    F->Axes.SetNumUninitialized(Count);
    F->Colors=Paint;
    const FPackedNormal X(FVector3f(1,0,0));
    // Pack the normals and measure the exact animated bounds in one pass.
    // Large rigs use fixed contiguous spans without allocations per vertex.
    const int32 Parts=Count>=48000?4:1;
    FBox3f Boxes[4];
    auto Pack=[&](int32 Part)
    {
        const int32 Start=Part*Count/Parts;
        const int32 End=(Part+1)*Count/Parts;
        FBox3f Box(ForceInit);
        auto* Axes=F->Axes.GetData();
        for(int32 I=Start;I<End;++I)
        {
            Axes[I].X=X;
            Axes[I].Z=FPackedNormal(FVector4f(N[I],1.f));
            Box+=P[I];
        }
        Boxes[Part]=Box;
    };
    if(Parts==1) Pack(0);
    else ParallelFor(Parts,Pack);
    for(int32 I=1;I<Parts;++I) Boxes[0]+=Boxes[I];
    LocalBox=FBoxSphereBounds(FBox(Boxes[0]));
    UpdateBounds();
    MarkRenderTransformDirty();
    Current=F;
    int64 Bytes=Count*24LL;
    if(Rebuild)
    {
        check(UV.Num()==Count);
        Coordinates.SetNumUninitialized(Count);
        for(int32 I=0;I<Count;++I) Coordinates[I]=FVector2f(UV[I]);
        Triangles.SetNumUninitialized(Indices.Num());
        FMemory::Memcpy(Triangles.GetData(),Indices.GetData(),Indices.Num()*sizeof(uint32));
        Bytes+=Count*8LL+Indices.Num()*4LL;
        MarkRenderStateDirty();
    }
    else if(auto* Proxy=static_cast<FFrontierPoseProxy*>(SceneProxy))
    {
        // Like PMC, queue from the game thread before proxy retirement. The
        // immutable payload also remains available for component re-registration.
        ENQUEUE_RENDER_COMMAND(FrontierUploadPose)(
            [Proxy,Payload=Current](FRHICommandListImmediate& Cmd){ Proxy->Upload(Cmd,*Payload); });
    }
    return Bytes;
}

FPrimitiveSceneProxy* UFrontierPoseMesh::CreateSceneProxy()
{
    if(!Current || Triangles.IsEmpty() || !GetMaterial(0))return nullptr;
    return new FFrontierPoseProxy(this,*Current,Coordinates,Triangles);
}
FBoxSphereBounds UFrontierPoseMesh::CalcBounds(const FTransform& X) const
{
    return LocalBox.TransformBy(X);
}
