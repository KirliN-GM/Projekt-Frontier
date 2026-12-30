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
    V Project(V P) const
    {
        return V((P.X+P.Z*Shift.X)*Step+Side*.5,(P.Y+P.Z*Shift.Y)*Step+Side*.5,P.Z);
    }
    void Face(V A,V B,V C)
    {
        const V E=B-A,F=C-A;
        const double Det=E.X*F.Y-E.Y*F.X;
        if(FMath::Abs(Det)<.01) return;
        const int X0=FMath::Max(0,FMath::CeilToInt(FMath::Min3(A.X,B.X,C.X)));
        const int X1=FMath::Min(Side-1,FMath::FloorToInt(FMath::Max3(A.X,B.X,C.X)));
        const int Y0=FMath::Max(0,FMath::CeilToInt(FMath::Min3(A.Y,B.Y,C.Y)));
        const int Y1=FMath::Min(Side-1,FMath::FloorToInt(FMath::Max3(A.Y,B.Y,C.Y)));
        if(X0>X1 || Y0>Y1) return;
        Bounds.Min.X=FMath::Min(Bounds.Min.X,X0);
        Bounds.Min.Y=FMath::Min(Bounds.Min.Y,Y0);
        Bounds.Max.X=FMath::Max(Bounds.Max.X,X1+1);
        Bounds.Max.Y=FMath::Max(Bounds.Max.Y,Y1+1);
        const V DU(F.Y/Det,-E.Y/Det,0),DV(-F.X/Det,E.X/Det,0);
        for(int Y=Y0;Y<=Y1;++Y)
        {
            V Weights=DU*(X0-A.X)+DV*(Y-A.Y);
            for(int X=X0;X<=X1;++X,Weights+=DU)
            {
                if(Weights.X<0 || Weights.Y<0 || Weights.X+Weights.Y>1.) continue;
                float& Old=Height[Y*Side+X];
                Old=FMath::Max(Old,float(A.Z+Weights.X*E.Z+Weights.Y*F.Z));
            }
        }
    }
    // Reuse a single scratch raster. Clearing the extracted footprint avoids
    // six full-sized layer allocations and preserves smaller overlapping casts.
    void Extract(FShadowStamp& Out)
    {
        Out.Bounds=Bounds;
        Out.Cells.Reset();
        for(int Y=Bounds.Min.Y;Y<Bounds.Max.Y;++Y)
        for(int I=Y*Side+Bounds.Min.X;I<Y*Side+Bounds.Max.X;++I)
        {
            if(Height[I]<=-128.f) continue;
            Out.Cells.Add({I,Height[I]});
            Height[I]=-128.f;
        }
        Bounds=FIntRect(Side,Side,0,0);
    }
    double Cover(V P,double Bias,int Radius) const
    {
        const V Q=Project(P);
        const int X=FMath::RoundToInt(Q.X),Y=FMath::RoundToInt(Q.Y);
        if(X<Radius || Y<Radius || X>=Side-Radius || Y>=Side-Radius) return 0.;
        const float Z=float(P.Z+Bias);
        const float* Centre=&Height[Y*Side+X];
        const int D=Radius*Side;
        return .25*((Centre[-Radius]>Z)+(Centre[Radius]>Z)+(Centre[-D]>Z)+(Centre[D]>Z));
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
    auto Band=[&](int32 Stripe)
    {
        const int Last=FMath::Min(Y1,Y0+Stripe*16+16);
        for(int Y=Y0+Stripe*16;Y<Last;++Y)
        for(int X=X0;X<X1;++X)
        {
            const V P(((X+.5)/Resolution-.5)*2.*Radius,((Y+.5)/Resolution-.5)*2.*Radius,.14);
            const double R=P.SizeSquared2D();
            if(R>Radius*Radius) continue;
            const double Umbra=Light.Cover(P,.20,1)*.61+Light.Cover(P,.28,2)*.23;
            const double AO=Sky.Cover(P,.19,3)*.25+Sky.Cover(P,.63,9)*.13;
            const double Fade=FMath::Clamp((Radius*Radius-R)*.0018,0.,1.);
            const double Opacity=FMath::Min(.88,Umbra*(1.-AO)+AO)*Fade;
            uint8* Pixel=Bytes.GetData()+4*(Y*Resolution+X);
            Pixel[0]=4;Pixel[1]=2;Pixel[2]=1;Pixel[3]=uint8(Opacity*255.);
        }
    };
    const int Stripes=(Y1-Y0+15)/16;
    if(First) ParallelFor(Stripes,Band);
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

static void LightColony(FKit (&Parts)[7],const bool (&Dirty)[7],FShadowCache& Cache,UProceduralMeshComponent& Sheet)
{
    const V Sun(-.69,1.065,1.);
    // Resolution changes with a new studio, never midway through a bake.
    if(Dirty[6])
    {
        Cache.Size=FrontierMobile::Enabled()?512+128*FrontierStudioCapture::Quality():1024;
        Cache.Floor.Reset();
    }
    const int Size=Cache.Size;
    FColonyDepth Light(-Sun,Size),Sky(V::ZeroVector,Size);
    FIntRect Regions[2];
    auto Project=[&](int32 Pass)
    {
        auto& Field=Pass?Light:Sky;
        auto& Terrain=Cache.Terrain[Pass];
        auto& Region=Regions[Pass];
        Region=Dirty[6]?FIntRect(0,0,Size,Size):FIntRect(Size,Size,0,0);
        auto Include=[&](const FIntRect& Box)
        {
            Region.Min.X=FMath::Min(Region.Min.X,Box.Min.X);
            Region.Min.Y=FMath::Min(Region.Min.Y,Box.Min.Y);
            Region.Max.X=FMath::Max(Region.Max.X,Box.Max.X);
            Region.Max.Y=FMath::Max(Region.Max.Y,Box.Max.Y);
        };
        Field.Height.Init(-128.f,Size*Size);
        for(int I=6;I>=0;--I)
        {
            if(!Dirty[I]) continue;
            const V Offset=I<5?Plot(I):V::ZeroVector;
            const auto Place=[&](V P){return Field.Project(Offset+P*.01);};
            for(int S=0;S<2;++S)
            {
                const auto& L=Parts[I].S[S];
                for(int J=0;J<L.Indices.Num();J+=3)
                    Field.Face(Place(L.P[L.Indices[J]]),Place(L.P[L.Indices[J+1]]),Place(L.P[L.Indices[J+2]]));
            }
            if(I==6)
            {
                Terrain=MoveTemp(Field.Height);
                Field.Height.Init(-128.f,Size*Size);
                Field.Bounds=FIntRect(Size,Size,0,0);
            }
            else
            {
                FShadowStamp& Stamp=Cache.Sites[Pass][I];
                Include(Stamp.Bounds);
                Field.Extract(Stamp);
                Include(Stamp.Bounds);
            }
        }
        Field.Height=Terrain;
        for(const auto& Stamp:Cache.Sites[Pass])
            for(const auto& Cell:Stamp.Cells)
                Field.Height[Cell.Index]=FMath::Max(Field.Height[Cell.Index],Cell.Z);
    };
    if(Dirty[6]) ParallelFor(2,Project);
    else { Project(0); Project(1); }
    const FIntRect Cast(FMath::Min(Regions[0].Min.X,Regions[1].Min.X),FMath::Min(Regions[0].Min.Y,Regions[1].Min.Y),
        FMath::Max(Regions[0].Max.X,Regions[1].Max.X),FMath::Max(Regions[0].Max.Y,Regions[1].Max.Y));
    const bool Receiver=FloorShadows(Sheet,Light,Sky,Cache.Floor,Cast);
    const V Key=Sun.GetSafeNormal();
    // Disjoint streams. Finish before touching the first engine object.
    auto Illuminate=[&](int32 I)
    {
        if(!Dirty[I]) return;
        const V Offset=I<5?Plot(I):V::ZeroVector;
        for(int S=0;S<2;++S)
        {
            auto& L=Parts[I].S[S];
            if(S) { L.UV.Reserve(L.P.Num()); L.T.Reserve(L.P.Num()); }
            for(int J=0;J<L.P.Num();++J)
            {
                const V N=L.N[J],P=Offset+L.P[J]*.01;
                const double Face=V::DotProduct(N,Key);
                const V Sample=P+N*.16;
                const bool Road=Receiver && I==6 && P.Z<.142 && N.Z>.72 && P.SizeSquared2D()<42.*42.;
                const double Shade=Road?0.:Face<-.03?1.:Light.Cover(Sample,.21,1);
                const double Occlusion=Road?0.:Sky.Cover(Sample,.25,4)*.26+Sky.Cover(Sample,.8,11)*.19;
                const double Sunlight=FMath::Clamp(.43+Face*.9,0.,1.)*(1.-Shade);
                const double Ambient=(.325+.095*N.Z)*(1.-Occlusion);
                FColor& C=L.Ink[J];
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
                    L.T.Emplace(T,false);
                    if(AxisTag==9) L.UV.Emplace(P.X*.28,P.Z*.28);
                    else if(AxisTag==10) L.UV.Emplace(P.Y*.28,P.Z*.28);
                    else if(Rock) L.UV.Emplace((P.X+.35*P.Z)*.27,(P.Y-.40*P.Z)*.27);
                    else L.UV.Emplace(V::DotProduct(T,P)*.34,V::DotProduct(B,P)*.34);
                }
            }
        }
    };
    if(Dirty[6]) ParallelFor(7,Illuminate);
    else for(int32 I=0;I<6;++I) Illuminate(I);
}
