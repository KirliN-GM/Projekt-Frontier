// Reuse animated vertex buffers for the whole time the colony is visible.
// The opaque batch has fixed section layout between changes of district levels.
// Alpha layers are ordered far-to-near in a separate batch per material.
struct FActivity
{
    struct FCard
    {
        V C,U,W;
        double Distance;
        int Tile;
    };
    struct FBatch
    {
        TArray<FCard> Cards;
        TArray<V> Pts;
        TArray<FVector2D> UV;
        TArray<int32> Indices;
        void Bake(UProceduralMeshComponent& Mesh,int Index)
        {
            auto* Section=Mesh.GetProcMeshSection(Index);
            if(!Cards.Num())
            {
                if(Section && Section->ProcVertexBuffer.Num()) Mesh.ClearMeshSection(Index);
                return;
            }
            Cards.Sort([](const FCard& A,const FCard& B){return A.Distance>B.Distance;});
            Pts.Reset(); UV.Reset();
            for(const auto& Card:Cards)
            {
                const double Top=(Card.Tile+.005)*.25,Bottom=(Card.Tile+.995)*.25;
                const V P=Card.C*100.,U=Card.U*100.,W=Card.W*100.;
                Pts.Append({P-U+W,P+U+W,P+U-W,P-U-W});
                UV.Append({FVector2D(.005,Top),FVector2D(.995,Top),FVector2D(.995,Bottom),FVector2D(.005,Bottom)});
            }
            if(Section && Section->ProcVertexBuffer.Num()==Pts.Num())
                Mesh.UpdateMeshSection(Index,Pts,{},UV,{},{});
            else
            {
                Indices.Reset();
                for(int N=0;N<Pts.Num();N+=4) Indices.Append({N,N+2,N+1,N,N+3,N+2});
                Mesh.CreateMeshSection(Index,Pts,Indices,{},UV,{},{},false);
            }
        }
    };
    FBatch Layers[3];
    FKit Motion;
    FShadowCache Shadows;
    TUniquePtr<FBake> Pending;
    int32 Faces[7]{};
    bool HasAtlas=false;

    void Stage(UProceduralMeshComponent& Mesh)
    {
        auto* Atlas=FrontierRuinsFX::Atlas();
        if(!Atlas) return;
        const FLinearColor Tints[]={FLinearColor(.211f,.218f,.223f,.48f),FLinearColor(4.75f,2.4f,1.48f,1.f),
            FLinearColor(3.92f,.588f,.055f,.38f)};
        for(int I=0;I<3;++I)
        {
            auto* Material=FrontierJetSurface::PlumeMaterial(&Mesh,Atlas);
            if(!Material) return;
            Material->SetVectorParameterValue(TEXT("TintColorAndOpacity"),Tints[I]);
            Mesh.SetMaterial(I,Material);
        }
        HasAtlas=true;
    }
    void Plumes(UProceduralMeshComponent& Mesh,double Time,const V& Eye,const FrontierBase::FState& State,double Done)
    {
        for(auto& L:Layers) L.Cards.Reset();
        for(int Site=0;Site<6;++Site)
        {
            if(State.Levels[Site]!=0) continue;
            const double Power=State.Site==Site ? 1.-Convoy::Smooth(Done*2.35) : 1.;
            if(Power<=.002) continue;
            const V Centre=Site==5?V::ZeroVector:Plot(Site);
            const V Origin=Centre+Recovery::Vent(Site);
            const V Ray=(Origin-Eye).GetSafeNormal();
            const V Across=V::CrossProduct(Up,Ray).GetSafeNormal();
            const V Vertical=V::CrossProduct(Ray,Across);
            const double Phase=Time+Site*2.18;
            const double Size=(Site==0?1.31:Site==5?.65:1.)*Power;
            auto Add=[&](int Layer,int Tile,V Point,V U,V W)
            {
                Layers[Layer].Cards.Add({Point,U,W,(Point-Eye).SizeSquared(),Tile});
            };
            for(int J=0;J<6;++J)
            {
                const double T=FMath::Fmod(Phase*.189+J/6.,1.);
                const double R=Size*(.72+T*3.54)*Convoy::Smooth(T*7.)*(1.-Convoy::Smooth((T-.71)*3.45));
                const double Angle=.77*FMath::Sin(T*2.5+J*2.2);
                const V A=Across*FMath::Cos(Angle)+Vertical*FMath::Sin(Angle);
                const V B=Vertical*FMath::Cos(Angle)-Across*FMath::Sin(Angle);
                const V Wind(4.16*T*T+.41*FrontierJet::Pulse(Phase*.57,J+Site),
                    1.87*T*T+.64*FMath::Sin(T*5.3+Site),1.46+8.3*T);
                Add(0,0,Origin+Wind*Size,A*R,B*R);
            }
            if(Site==0 || Site==2 || Site==4)
            {
                // Luminous clinker and hot throat inside the actual breach.
                // Remain visible while the translucent shader warms up.
                for(int J=0;J<9;++J)
                {
                    const double Radius=Size*(.49+.17*(J%3));
                    const V P=Origin+Polar(Radius,J*40.,.28*Size);
                    const V End=P+Up*(Size*(.59+.42*FrontierJet::Pulse(Time*6.8+J,Site*9+J)));
                    Motion.Beam(P-Up*(Size*.49),End,.21*Size,.21*Size,Amber);
                }
                for(int J=0;J<5;++J)
                {
                    const double Pulse=FrontierJet::Pulse(Time*6.4+J,Site*5+J);
                    const double Height=Size*(2.5+.65*Pulse-.175*J);
                    const double Width=Size*(1.09+.18*FMath::Sin(Phase*9.+J));
                    const V Tip=Vertical*Height+Across*(.277*Size*Pulse)+V(.3,.18,0.)*Size;
                    const V Q=Origin+Polar(Size*.85,72.*J+Site)-Ray*((.47+.086*J)*Size)+Up*(Size*.47);
                    Add(1,1,Q+Tip*.79,Across*Width,Tip);
                }
                const double Glow=Size*(2.84+.51*FrontierJet::Pulse(Time*5.63,Site));
                Add(2,3,Origin+Vertical*Size*1.10-Ray*.95,Across*Glow,Vertical*Glow);
            }
            // Each exposed cable emits short intermittent showers under gravity.
            const double Beat=FMath::Fmod(Phase,2.38);
            const double SparkSize=Size*(1.-Convoy::Smooth((Beat-.62)*4.));
            const V Lead=Centre+Recovery::Rupture(Site)-Ray*.089;
            Motion.Box(Lead,V(.21,.21,.21)*SparkSize,Cyan);
            for(int N=0;N<9;++N)
            {
                const double T=FMath::Fmod(Beat+.432*N,.654);
                const V Velocity=Polar(1.93+.47*(N%3),79.*N,.73+.36*(N%4));
                const V P=Lead+SparkSize*(Velocity*T-Up*(4.905*T*T));
                const V Tail=(Velocity-Up*(9.81*T)).GetSafeNormal();
                const V Axis=V::CrossProduct(Tail,Ray).GetSafeNormal();
                const V Width=Axis*(.047*SparkSize),Length=Tail*(.198*SparkSize);
                Motion.Quad(P-Length-Width,P+Length-Width,P+Length+Width,P-Length+Width,N%3?Amber:Cyan);
            }
        }
        if(HasAtlas)
            for(int I=0;I<3;++I) Layers[I].Bake(Mesh,I);
    }
};
