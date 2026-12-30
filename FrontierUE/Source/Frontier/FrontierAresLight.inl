// Bake sunlight in colony space, so rotating the diorama never rotates its
// shadows. Retain the static terrain and sparse district stamps only for the
// lifetime of this studio. A level change replaces a single stamp in each view.
// All units are metres, except the engine's procedural vertex buffers (cm).
struct FShadowStamp
{
    struct FSample { int Index; float Z; };
    TArray<FSample> Cells;
    FIntRect Bounds{0,0,0,0};
};
struct FShadowCache
{
    TArray<float> Terrain[2];
    FShadowStamp Sites[2][6];
    TArray64<uint8> Floor;
    int Size=0;
};
struct FColonyDepth
{
    const int Side;
    const double Step;
    TArray<float> Height;
    V Shift;
    FIntRect Bounds;
    FColonyDepth(V Offset,int Size):Side(Size),Step(Size/112.),Shift(Offset)
    {
        Bounds=FIntRect(Side,Side,0,0);
    }
    // Only the three projected coordinates take part in the rasterizer.
    // Keep the original double precision, without constructing temporary
    // world vectors for each indexed corner of every triangle.
    struct FPoint { double X,Y,Z; };
    FORCEINLINE FPoint Project(const V& P,const V& Offset) const
    {
        const double Z=P.Z*.01+Offset.Z;
        return {((P.X*.01+Offset.X)+Z*Shift.X)*Step+Side*.5,((P.Y*.01+Offset.Y)+Z*Shift.Y)*Step+Side*.5,Z};
    }
    void Face(const FPoint& A,const FPoint& B,const FPoint& C)
    {
        const FPoint E{B.X-A.X,B.Y-A.Y,B.Z-A.Z},F{C.X-A.X,C.Y-A.Y,C.Z-A.Z};
        const double Det=E.X*F.Y-E.Y*F.X;
        if(FMath::Abs(Det)<.01) return;
        // After clipping to the atlas, floor on non-negative coordinates
        // is exactly integer truncation. Apply the corresponding ceiling
        // to the lower bound, skipping subpixel faces without any samples.
        const double Left=FMath::Max(0.,FMath::Min3(A.X,B.X,C.X));
        const int X0=int(Left)+int(Left>int(Left));
        const double Right=FMath::Min(double(Side-1),FMath::Max3(A.X,B.X,C.X));
        if(X0>Right) return;
        const double Top=FMath::Max(0.,FMath::Min3(A.Y,B.Y,C.Y));
        const int Y0=int(Top)+int(Top>int(Top));
        const double Bottom=FMath::Min(double(Side-1),FMath::Max3(A.Y,B.Y,C.Y));
        if(Y0>Bottom) return;
        const int X1=int(Right),Y1=int(Bottom);
        Bounds.Min.X=FMath::Min(Bounds.Min.X,X0);
        Bounds.Min.Y=FMath::Min(Bounds.Min.Y,Y0);
        Bounds.Max.X=FMath::Max(Bounds.Max.X,X1+1);
        Bounds.Max.Y=FMath::Max(Bounds.Max.Y,Y1+1);
        const double Inverse=1./Det;
        const double Ux=F.Y*Inverse,Vx=-E.Y*Inverse,Uy=-F.X*Inverse,Vy=E.X*Inverse;
        // The large fan under the apron and the radial strips along the
        // rim can be hundreds of pixels long and only a few pixels wide.
        // Intersect a row with u,v,1-u-v >= 0 before visiting those pixels.
        // Keep a guard pixel, and still apply the original inside test.
        const bool Clip=X1-X0>14;
        const double Wx=-Ux-Vx;
        const double InvU=Clip && Ux!=0.?1./Ux:0.;
        const double InvV=Clip && Vx!=0.?1./Vx:0.;
        const double InvW=Clip && Wx!=0.?1./Wx:0.;
        float* Depth=Height.GetData();
        for(int Y=Y0;Y<=Y1;++Y)
        {
            int First=X0,Last=X1;
            const double RowU=Uy*(Y-A.Y),RowV=Vy*(Y-A.Y);
            if(Clip)
            {
                double Start=X0,End=X1;
                auto Intersect=[&](double Inv,double AtA)
                {
                    if(Inv>0.) Start=FMath::Max(Start,A.X-AtA*Inv);
                    else if(Inv<0.) End=FMath::Min(End,A.X-AtA*Inv);
                };
                Intersect(InvU,RowU);
                Intersect(InvV,RowV);
                Intersect(InvW,1.-RowU-RowV);
                if(Start>End+1.) continue;
                First=FMath::Max(X0,int(Start)-1);
                Last=FMath::Min(X1,int(End)+2);
            }
            double U=Ux*(First-A.X)+RowU,W=Vx*(First-A.X)+RowV;
            float* Row=Depth+Y*Side;
            for(int X=First;X<=Last;++X,U+=Ux,W+=Vx)
            {
                if(U<0 || W<0 || U+W>1.) continue;
                float& Old=Row[X];
                Old=FMath::Max(Old,float(A.Z+U*E.Z+W*F.Z));
            }
        }
    }
    // Reuse a single scratch raster. Clearing the extracted footprint avoids
    // six full-sized layer allocations and preserves smaller overlapping casts.
    void Extract(FShadowStamp& Out)
    {
        Out.Bounds=Bounds;
        const int Area=FMath::Max(0,Bounds.Max.X-Bounds.Min.X)*FMath::Max(0,Bounds.Max.Y-Bounds.Min.Y);
        Out.Cells.Reset(Area/3);
        float* Depth=Height.GetData();
        for(int Y=Bounds.Min.Y;Y<Bounds.Max.Y;++Y)
        for(int I=Y*Side+Bounds.Min.X;I<Y*Side+Bounds.Max.X;++I)
        {
            if(Depth[I]<=-128.f) continue;
            Out.Cells.Add({I,Depth[I]});
            Depth[I]=-128.f;
        }
        Bounds=FIntRect(Side,Side,0,0);
    }
    // Both radius taps use the same integer centre. Projection and clipping
    // are intentionally separate, since the larger tap can straddle the edge.
    FORCEINLINE double Cover(int X,int Y,float Z,int Radius) const
    {
        if(X<Radius || Y<Radius || X>=Side-Radius || Y>=Side-Radius) return 0.;
        const float* Centre=Height.GetData()+Y*Side+X;
        const int D=Radius*Side;
        return .25*((Centre[-Radius]>Z)+(Centre[Radius]>Z)+(Centre[-D]>Z)+(Centre[D]>Z));
    }
    FORCEINLINE int XAt(double X,double Z) const {return FMath::RoundToInt((X+Z*Shift.X)*Step+Side*.5);}
    FORCEINLINE int YAt(double Y,double Z) const {return FMath::RoundToInt((Y+Z*Shift.Y)*Step+Side*.5);}
    FORCEINLINE double Cover(V P,double Bias,int Radius) const
    {
        return Cover(XAt(P.X,P.Z),YAt(P.Y,P.Z),float(P.Z+Bias),Radius);
    }
    FORCEINLINE double Occlusion(V P) const
    {
        const int X=XAt(P.X,P.Z),Y=YAt(P.Y,P.Z);
        return Cover(X,Y,float(P.Z+.25),4)*.26+Cover(X,Y,float(P.Z+.8),11)*.19;
    }
};

// The road markings, dust and bridge footings share a datum. One translucent
// receiver at that datum keeps narrow pipe and gantry shadows legible without
// a screen-space filter or a highly subdivided apron. The depth test cuts it
// off at tanks, walls and passing traffic.
static bool FloorShadows(UProceduralMeshComponent& Sheet,const FColonyDepth& Light,const FColonyDepth& Sky,
    TArray64<uint8>& Bytes,const FIntRect& Cast)
{
    const int Resolution=Light.Side;
    constexpr double Radius=46.;
    // The projected depth field spans 112 m while the floor spans 92 m.
    // Include a guard for the largest AO tap and the floor height offset.
    auto Texel=[&](int I)
    {
        return FMath::Clamp(FMath::RoundToInt((I-Resolution*.5)*(56./Radius)+Resolution*.5),0,Resolution);
    };
    const int X0=Texel(Cast.Min.X-14),Y0=Texel(Cast.Min.Y-14);
    const int X1=Texel(Cast.Max.X+14),Y1=Texel(Cast.Max.Y+14);
    const bool First=Bytes.IsEmpty();
    if(First) Bytes.SetNumZeroed(Resolution*Resolution*4);
    // The receiver is horizontal. Project each coordinate once, rather than
    // running four 3D projections for each texel of the receiver.
    struct FCoord {double R2; int LX,LY,Top;};
    TArray<FCoord> Grid;
    Grid.SetNumUninitialized(Resolution);
    for(int I=0;I<Resolution;++I)
    {
        const double Coord=((I+.5)/Resolution-.5)*2.*Radius;
        Grid[I]={Coord*Coord,Light.XAt(Coord,.14),Light.YAt(Coord,.14),Sky.XAt(Coord,.14)};
    }
    const FCoord* Axes=Grid.GetData();
    uint8* Base=Bytes.GetData();
    auto Band=[&](int32 Stripe)
    {
        const int Last=FMath::Min(Y1,Y0+Stripe*16+16);
        for(int Y=Y0+Stripe*16;Y<Last;++Y)
        {
            const auto& Row=Axes[Y];
            for(int X=X0;X<X1;++X)
            {
                const auto& Col=Axes[X];
                const double R=Col.R2+Row.R2;
                if(R>Radius*Radius) continue;
                const double Umbra=Light.Cover(Col.LX,Row.LY,.34f,1)*.61+Light.Cover(Col.LX,Row.LY,.42f,2)*.23;
                const double AO=Sky.Cover(Col.Top,Row.Top,.33f,3)*.25+Sky.Cover(Col.Top,Row.Top,.77f,9)*.13;
                const double Fade=FMath::Clamp((Radius*Radius-R)*.0018,0.,1.);
                const double Opacity=FMath::Min(.88,Umbra*(1.-AO)+AO)*Fade;
                uint8* Pixel=Base+4*(Y*Resolution+X);
                Pixel[0]=4;Pixel[1]=2;Pixel[2]=1;Pixel[3]=uint8(Opacity*255.);
            }
        }
    };
    const int Stripes=(Y1-Y0+15)/16;
    if(First || (Y1-Y0)*(X1-X0)>65536) ParallelFor(Stripes,Band);
    else for(int32 I=0;I<Stripes;++I) Band(I);
    auto* Texture=UTexture2D::CreateTransient(Resolution,Resolution,PF_B8G8R8A8,NAME_None,Bytes);
    if(!Texture) return false;
    Texture->SRGB=false;
    Texture->Filter=TF_Bilinear;
    Texture->AddressX=TA_Clamp;
    Texture->AddressY=TA_Clamp;
    Texture->UpdateResource();
    auto* Material=::Cast<UMaterialInstanceDynamic>(Sheet.GetMaterial(0));
    if(!Material)
    {
        Material=FrontierJetSurface::PlumeMaterial(&Sheet,Texture);
        if(!Material) return false;
        Sheet.SetMaterial(0,Material);
        constexpr double R=Radius*100.;
        // Upward winding avoids horizontal mirroring in the two-sided widget shader.
        Sheet.CreateMeshSection(0,{V(-R,-R,14),V(-R,R,14),V(R,R,14),V(R,-R,14)},
            {0,1,2,0,2,3},{Up,Up,Up,Up},{{0,0},{0,1},{1,1},{1,0}},{},{},false);
    }
    else Material->SetTextureParameterValue(TEXT("SlateUI"),Texture);
    return true;
}

// Keep the initial projection between frames without retaining any scene objects.
struct FBake
{
    FKit Geometry[7];
    FColonyDepth Light,Sky;
    FIntRect Cast{0,0,0,0};
    double MeshMs=0,ProjectionMs=0;
    int32 Phase=0;
    explicit FBake(int32 Size):Light(V(.69,-1.065,-1.),Size),Sky(V::ZeroVector,Size){}
};

static void ProjectColony(FBake& Job,const bool (&Dirty)[7],FShadowCache& Cache)
{
    const double Start=FPlatformTime::Seconds();
    auto& Parts=Job.Geometry;
    auto& Light=Job.Light;
    auto& Sky=Job.Sky;
    const int Size=Cache.Size;
    FIntRect Regions[2];
    // Use the two existing scratch fields for district stamps while another
    // pair of workers fills the two persistent terrain arrays. Peak raster
    // storage is unchanged. No two jobs write the same field.
    auto Project=[&](int32 Task)
    {
        const int Pass=Task&1;
        const bool Ground=Task<2 && Dirty[6];
        auto& Scratch=Pass?Light:Sky;
        FColonyDepth Terrain(Scratch.Shift,Size);
        auto& Field=Ground?Terrain:Scratch;
        if(Ground) Terrain.Height=MoveTemp(Cache.Terrain[Pass]);
        auto& Region=Regions[Pass];
        if(!Ground) Region=Dirty[6]?FIntRect(0,0,Size,Size):FIntRect(Size,Size,0,0);
        auto Include=[&](const FIntRect& Box)
        {
            Region.Min.X=FMath::Min(Region.Min.X,Box.Min.X);
            Region.Min.Y=FMath::Min(Region.Min.Y,Box.Min.Y);
            Region.Max.X=FMath::Max(Region.Max.X,Box.Max.X);
            Region.Max.Y=FMath::Max(Region.Max.Y,Box.Max.Y);
        };
        Field.Height.Init(-128.f,Size*Size);
        for(int I=Ground?6:5;I>=(Ground?6:0);--I)
        {
            if(!Dirty[I]) continue;
            const V Offset=I<5?Plot(I):V::ZeroVector;
            for(int S=0;S<2;++S)
            {
                const auto& L=Parts[I].S[S];
                const V* Points=L.P.GetData();
                const int32* Order=L.Indices.GetData();
                for(int J=0;J<L.Indices.Num();J+=3)
                    Field.Face(Field.Project(Points[Order[J]],Offset),Field.Project(Points[Order[J+1]],Offset),
                        Field.Project(Points[Order[J+2]],Offset));
            }
            if(!Ground)
            {
                FShadowStamp& Stamp=Cache.Sites[Pass][I];
                Include(Stamp.Bounds);
                Field.Extract(Stamp);
                Include(Stamp.Bounds);
            }
        }
        if(Ground) Cache.Terrain[Pass]=MoveTemp(Terrain.Height);
    };
    ParallelFor(Dirty[6]?4:2,Project,EParallelForFlags::Unbalanced);
    auto Composite=[&](int32 Pass)
    {
        auto& Field=Pass?Light:Sky;
        Field.Height=Cache.Terrain[Pass];
        float* Depth=Field.Height.GetData();
        for(const auto& Stamp:Cache.Sites[Pass])
            for(const auto& Cell:Stamp.Cells)
                Depth[Cell.Index]=FMath::Max(Depth[Cell.Index],Cell.Z);
    };
    ParallelFor(2,Composite);
    Job.Cast=FIntRect(FMath::Min(Regions[0].Min.X,Regions[1].Min.X),FMath::Min(Regions[0].Min.Y,Regions[1].Min.Y),
        FMath::Max(Regions[0].Max.X,Regions[1].Max.X),FMath::Max(Regions[0].Max.Y,Regions[1].Max.Y));
    Job.ProjectionMs=(FPlatformTime::Seconds()-Start)*1000.;
}

static void LightColony(FBake& Job,const bool (&Dirty)[7],FShadowCache& Cache,UProceduralMeshComponent& Sheet)
{
    const double Projected=FPlatformTime::Seconds();
    auto& Parts=Job.Geometry;
    auto& Light=Job.Light;
    auto& Sky=Job.Sky;
    const V Sun=-Light.Shift;
    const bool Receiver=FloorShadows(Sheet,Light,Sky,Cache.Floor,Job.Cast);
    const double FloorReady=FPlatformTime::Seconds();
    const V Key=Sun.GetSafeNormal();
    // Each work item owns a non-overlapping vertex range. Allocate and fix
    // both output streams before launch so workers never resize shared arrays.
    struct FChunk { FKit::FStream* Stream; V Origin; int First,End,Part,Finish; };
    TArray<FChunk,TInlineAllocator<128>> Chunks;
    constexpr int Batch=4096;
    for(int I=6;I>=0;--I)
    {
        if(!Dirty[I]) continue;
        const V Offset=I<5?Plot(I):V::ZeroVector;
        for(int S=0;S<2;++S)
        {
            auto& L=Parts[I].S[S];
            check(L.P.Num()==L.N.Num() && L.P.Num()==L.Ink.Num());
            if(S) { L.UV.SetNum(L.P.Num()); L.T.SetNum(L.P.Num()); }
            for(int J=0;J<L.P.Num();J+=Batch)
                Chunks.Add(FChunk{&L,Offset,J,FMath::Min(J+Batch,L.P.Num()),I,S});
        }
    }
    auto Illuminate=[&](int32 Index)
    {
        const auto& Chunk=Chunks[Index];
        auto& L=*Chunk.Stream;
        const V Offset=Chunk.Origin;
        const int I=Chunk.Part,S=Chunk.Finish;
        const V* Normals=L.N.GetData();
        const V* Positions=L.P.GetData();
        FColor* Colours=L.Ink.GetData();
        FProcMeshTangent* Tangents=L.T.GetData();
        FVector2D* UV=L.UV.GetData();
        for(int J=Chunk.First;J<Chunk.End;++J)
        {
            const V N=Normals[J],P=Offset+Positions[J]*.01;
            const double Face=V::DotProduct(N,Key);
            const V Sample=P+N*.16;
            const bool Road=Receiver && I==6 && P.Z<.142 && N.Z>.72 && P.SizeSquared2D()<42.*42.;
            const double Shade=Road?0.:Face<-.03?1.:Light.Cover(Sample,.21,1);
            const double Occlusion=Road?0.:Sky.Occlusion(Sample);
            const double Sunlight=FMath::Clamp(.43+Face*.9,0.,1.)*(1.-Shade);
            const double Ambient=(.325+.095*N.Z)*(1.-Occlusion);
            FColor& C=Colours[J];
            auto Channel=[&](uint8 Value,double SkyGain,double WarmGain)
            {
                return uint8(FMath::Clamp(FMath::RoundToInt(Value*(SkyGain*Ambient+WarmGain*Sunlight*(1.-Occlusion*.6))),0,255));
            };
            C.R=Channel(C.R,.96,1.50);
            C.G=Channel(C.G,.95,.90);
            C.B=Channel(C.B,1.11,.54);
            if(S)
            {
                const V T=FMath::Abs(N.Z)>.90?V::CrossProduct(V::RightVector,N).GetSafeNormal():V::CrossProduct(Up,N).GetSafeNormal();
                const V B=V::CrossProduct(N,T);
                const uint8 AxisTag=C.A;
                const bool Rock=AxisTag>=8 && AxisTag<=10;
                C.A=Rock?28:uint8(113+FMath::Min(48,int(C.R)/3));
                Tangents[J]=FProcMeshTangent(T,false);
                if(AxisTag==9) UV[J]=FVector2D(P.X*.28,P.Z*.28);
                else if(AxisTag==10) UV[J]=FVector2D(P.Y*.28,P.Z*.28);
                else if(Rock) UV[J]=FVector2D((P.X+.35*P.Z)*.27,(P.Y-.40*P.Z)*.27);
                else UV[J]=FVector2D(V::DotProduct(T,P)*.34,V::DotProduct(B,P)*.34);
            }
        }
    };
    ParallelFor(Chunks.Num(),Illuminate);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARES_LIGHT size=%d full=%d projection=%.2fms receiver=%.2fms vertices=%.2fms"),
        Cache.Size,int(Dirty[6]),Job.ProjectionMs,1000.*(FloorReady-Projected),1000.*(FPlatformTime::Seconds()-FloorReady));
}
