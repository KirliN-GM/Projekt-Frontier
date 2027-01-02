// Included from FrontierArenas.cpp, inside FrontierArenas.
// Baked metric geometry in local metres. The site actor carries the FloorZ offset.
namespace Art
{
    using namespace FrontierHabitat;
    constexpr int32 Styles[]={17,11,15,18,7,19};
    static_assert(UE_ARRAY_COUNT(Styles)==WeatherCount);
    using FBrush=Studio<FLayer>;
    static Point Local(FVector V){return {V.X*.01,V.Y*.01,(V.Z-FloorZ)*.01};}

    // Broken seams and bevels are geometry. M_Voyage / M_StationWear add
    // normal, alloy and wear detail using the campaign's real-world texel scale.
    static void Floor(FBrush& B,const FLayout& L,FRandomStream& Random)
    {
        const auto C=B.c;
        constexpr Tone Tarmac[]={0x6B7583,0x948171,0x9BAEBC,0x708482,0x7E706D,0x687D96};
        const Tone Base=Tarmac[L.Weather];
        B.Panel(Z*(-.09),X*90.,Y*90.,Shade(C.coat,129));
        B.Panel(Z*(-.035),X*25.,Y*15.,C.dark);
        for(int32 I=0;I<FLayout::Cells;++I)
        {
            if(L.Kind[I]!=FLayout::Deck)continue;
            const Point P=Local(Detail::Node(I));
            const Tone Face=Shade(Base,Random.RandRange(213,255));
            const double Cut=Random.FRand()>.8?.24:.08;
            B.Panel(P,X*(.981-Cut),Y*.981,Face);
            for(double S:{-1.,1.})
            {
                const Point A=X*S*(.981-Cut),D=X*S*.981,V=Y*S;
                B.emit.quad(P+A-V*.981,P+D-V*(.981-Cut),P+D+V*(.981-Cut),P+A+V*.981,Face);
                B.Panel(P+A+V*.79+Z*.005,X*.038,Y*.038,C.dark);
            }
            if(FMath::Abs(P.x)<20. && FMath::Abs(P.y)>12. && I%3==0)
            {
                B.Hatch(P+Z*.006,X*.91,Y*.7,I);
                continue;
            }
            // Oxidised spills, oil and chipped stripes, different in each yard.
            if(Random.FRand()<.19)
            {
                const Point O=P+X*Random.FRandRange(-.3f,.3f)+Y*Random.FRandRange(-.3f,.3f)+Z*.004;
                const Point U=Polar(X,Y,Random.FRand()*Tau),V=Cross(Z,U);
                const Tone Stain=Random.FRand()>.56?Shade(Face,169):Shade(0x986445,194);
                Point Start=O+U*.54,Last=Start;
                for(int32 J=1;J<=9;++J)
                {
                    Point Next=J==9?Start:O+Polar(U,V*.58,Tau*J/9.)*Random.FRandRange(.19f,.60f);
                    B.emit.tri(O,Last,Next,Stain);
                    Last=Next;
                }
                for(int32 J=0;J<3;++J)
                    B.Panel(O+V*(.34+J*.075)+U*Random.FRandRange(-.32f,.32f),U*.14,V*.018,Stain);
            }
            if(FMath::Abs(P.y)==14. || FMath::Abs(P.x)==24.)
            {
                const Point D=FMath::Abs(P.x)==24.?Y:X;
                B.Panel(P+Z*.009,D*.83,Cross(Z,D)*.043,C.mark);
            }
        }
        // Modular edge weirs, distribution pipes, structural outriggers.
        for(int32 Side=0;Side<4;++Side)
        {
            const Point U=Side==0?X:Side==1?Y:Side==2?X*(-1.):Y*(-1.),V=Cross(Z,U);
            const double Len=Side%2?15.:25.,Yaw=Side*Tau*.25;
            const Point O=V*(Side%2?25.:15.);
            B.Box(O+V*.63+Z*.63,{2.*Len+2.,1.26,1.42},C.dark,Yaw);
            B.Pipe(O-U*Len+V*.89+Z*1.41,O+U*Len+V*.89+Z*1.41,.19,.19,C.mark,8);
            for(double I=-Len;I<Len;I+=2.)
            {
                const Point A=O+U*(I+1.);
                B.Box(A+V*.37+Z*1.36,{1.9,.61,.12},C.rim,Yaw);
                B.Box(A+V*.08+Z*.65,{1.86,.18,1.17},C.coat,Yaw);
                if(int32(I+Len)%6==0)
                {
                    B.Box(A+V*1.08+Z*.91,{.82,1.98,2.1},C.coat,Yaw);
                    B.Panel(A+V*.84+Z*1.97,U*.33,V*.48,C.dark);
                    B.Panel(A+V*.58+Z*1.99,U*.24,V*.115,Bulb);
                    B.Beam(A+V*1.97+Z*1.63,A+V*3.62,.21,C.rim);
                }
                else for(double S:{-.45,.45})
                {
                    const Point Start=A+U*S+V*.135+Z*1.43;
                    B.Band(Start,Start+U*.23+V*.46,.22,C.dark);
                }
            }
        }
        for(int32 K=0;K<6;++K)
        {
            const bool Car=K%3==1;
            const FrontierRuins::Site Site{B.map,0,Car?FrontierRuins::Type::Rover:FrontierRuins::Type::Freight,
                ((K%3)-1)*1630,(K<3?-1:1)*2090,-7,Random.RandRange(-33,33),105,L.Number*37+K,0};
            FrontierRuins::Works<FLayer> Wreck(B.emit,Site,false);
            if(Car)Wreck.Rover();else Wreck.Freight();
        }
    }

    static void Mark(FBrush& B,const FLayout& L)
    {
        for(int32 Team=0;Team<2;++Team)
        {
            const Tone Colour=Team?0xFF6047:0x34DDED;
            const Point F=Local(L.Flag(Team))+Z*.018;
            B.Rim(F,X,Y,1.15,.18,B.c.dark,24);
            B.Rim(F+Z*.008,X,Y,1.11,.095,Colour,24);
            B.Stencil(F+Z*.012,Y*(-.39),X*.48,L.Number,Colour);
            for(int32 Slot=0;Slot<5;++Slot)
            {
                const Point S=Local(L.Spawn(Team,Slot))+Z*.017;
                for(double D:{-1.,1.}) B.Band(S+X*(Team?.31:-.31)+Y*(D*.36),S+X*(Team?-.31:.31),.13,Colour);
            }
        }
        // Letters lie in the floor, dynamic ownership and flags belong to the match.
        for(int32 K=0;K<3;++K)
        {
            const Point P=Local(L.Point(K))+Z*.014;
            B.Rim(P,X,Y,1.85,.20,B.c.dark,32);
            for(int32 I=0;I<8;++I)
                B.Rim(P+Z*.007,X,Y,1.79,.075,0xF1D698,4,I*Tau/8.,(I+.74)*Tau/8.);
            const Point U=Y*(-.52),V=X*.68;
            B.Panel(P+Z*.004,U*1.15,V*1.10,B.c.dark);
            const Point O=P+Z*.012;
            constexpr Tone Chalk=0xEEDDB5;
            if(K==0)
            {
                for(double S:{-1.,1.})B.Band(O+U*S-V,O+V,.14,Chalk);
                B.Panel(O-V*.27,U*.65,V*.10,Chalk);
            }
            else
            {
                B.Panel(O+U*.78,U*.135,V,Chalk);
                for(double S:{-1.,1.})B.Panel(O+V*S*.89,U*.83,V*.105,Chalk);
                if(K==1)
                {
                    B.Panel(O,U*.76,V*.1,Chalk);
                    for(double S:{-1.,1.})B.Panel(O-U*.76+V*S*.45,U*.135,V*.36,Chalk);
                }
            }
        }
    }

    static void Turbine(FBrush& B,Point O,Point U,Point V,Tone Paint)
    {
        B.Pipe(O,O+Z*.089,.78,.70,B.c.dark,16);
        B.Rim(O+Z*.092,U,V,.71,.075,Paint,16);
        B.Rim(O+Z*.094,U,V,.61,.018,Bulb,16);
        for(int32 I=0;I<9;++I)
        {
            const Point P=Polar(U,V,Tau*I/9.),Q=Cross(Z,P);
            const Point Hub=O+P*.17+Z*.10,Edge=O+P*.54+Q*.12+Z*.10;
            B.emit.quad(Hub-Q*.028,Edge-Q*.075,Edge+Q*.075+Z*.028,Hub+Q*.028+Z*.028,B.c.rim);
        }
        B.Pipe(O+Z*.09,O+Z*.16,.21,.17,B.c.mark,8);
        B.Panel(O+Z*.17,U*.064,V*.064,B.c.dark);
    }
    static void Block(FBrush& B,const FLayout::FBlock& Body,int32 Index,int32 Weather)
    {
        const Point A=Local(Body.Min),D=Local(Body.Max);
        const double H=D.z,Len=Body.AlongY?D.y-A.y:D.x-A.x,Yaw=Body.AlongY?Tau*.25:0.;
        const Point U=Body.AlongY?Y:X,V=Cross(Z,U),M=(A+D)*.5,Top=M+Z*(H*.5),Base=Top-Z*H;
        const Enamel C=B.c;
        const Tone Trim=Body.Raised?0xF5B845:C.mark;
        // Chamfered armour with gasket, inner rib, raised shoulder, and contact shade.
        B.Panel(Base+Z*.010,U*(Len*.5+.15),V*1.14,Shade(C.dark,209));
        B.Box(M,{Len-.035,1.94,H-.025},C.coat,Yaw);
        B.Box(Top-Z*.21,{Len-.012,1.99,.22},C.dark,Yaw);
        for(double S:{-1.,1.})
        {
            const Point Foot=Base+V*(S*.994);
            for(double K=-Len*.5+1.;K<Len*.5;K+=2.)
            {
                const Point Bay=Foot+U*K+Z*(H*.48);
                B.Panel(Bay,U*(-S*.91),Z*(H*.36),Shade(C.coat,189+(Index%3)*16));
                B.Beam(Bay-U*.92-Z*(H*.46),Bay-U*.92+Z*(H*.40),.058,C.rim);
                B.Beam(Bay+U*.81-Z*(H*.29),Bay-U*.82+Z*(H*.32),.054,C.coat);
                B.Panel(Bay+V*(S*.006)+Z*(H*.25),U*(-S*.72),Z*.054,Trim);
            }
            const Point Lip=Top+V*(S*.90);
            B.Box(Lip-Z*.013,{Len-.08,.15,.106},C.rim,Yaw);
            B.Panel(Lip+Z*.047,U*(Len*.5-.20),V*.04,Trim);
            B.Panel(Lip+Z*.052,U*.23,V*.034,Bulb);
            if(!Body.Raised)
            {
                const Point End=Base+U*(S*Len*.5);
                B.Panel(End+Z*(H*.49),V*(S*.785),Z*(H*.35),C.dark);
                B.Panel(End+Z*(H*.49)+U*(S*.012),V*(S*.71),Z*(H*.31),C.coat);
                B.Panel(End+Z*(H*.70)+U*(S*.022),V*(S*.48),Z*.052,Bulb);
            }
        }
        if(Body.Raised)
        {
            // Access rungs follow exactly the same one-metre slope as Move().
            B.Panel(Top,U*2.965,V*.82,C.dark);
            for(int32 I=-7;I<=7;++I)
            {
                const Point P=Top+U*(I*.39)+Z*.008;
                B.Panel(P,U*.17,V*.77,Shade(C.rim,196));
                for(double S:{-.51,0.,.51})B.Panel(P+V*S+Z*.006,U*.045,V*.17,C.dark);
            }
            for(double S:{-1.,1.})
            {
                const Point End=Base+U*(S*3.),Outer=End+U*S+Z*.025,Inner=End+Z*H;
                for(double J:{-1.,1.})
                {
                    const Point Lane=V*(J*.52);
                    B.Beam(Outer+Lane,Inner+Lane,.062,Trim);
                    B.Box(Inner+Lane+Z*.135,{.14,.14,.31},C.dark);
                    B.Panel(Inner+Lane+Z*.30,X*.068,Y*.068,Bulb);
                    const Point Arrow=Outer+U*(S*.51)+Z*.008;
                    B.Band(Arrow+V*(J*.40),Arrow-U*(S*.34),.117,Trim);
                }
                for(int32 J=0;J<9;++J)
                {
                    const Point P=Outer+(Inner-Outer)*((J+.5)/9.);
                    B.Beam(P-V*.52,P+V*.52,.052,(J%4==0)?Trim:0xD5DBD7);
                }
            }
            return;
        }
        for(double K=-Len*.5+1.;K<Len*.5;K+=2.)
        {
            const Point P=Top+U*K;
            B.Panel(P,U*.96,V*.79,Shade(C.rim,206));
            B.Panel(P+Z*.01,U*.83,V*.70,C.coat);
            const int32 Pattern=(Index+int32(K+Len)+Weather)%6;
            if(Pattern==Weather || Pattern==4) Turbine(B,P+Z*.018,U,V,C.rim);
            else if(Pattern==1 || Pattern==3)
            {
                B.Panel(P+Z*.02,U*.81,V*.60,C.dark);
                for(double S:{-.36,0.,.36})
                {
                    const Point Joint=P+V*S+Z*.145;
                    B.Pipe(Joint-U*.79,Joint+U*.79,.135,.135,S==0.?Trim:C.rim,6);
                }
                for(double S:{-.66,.66}) B.Box(P+U*S+Z*.16,{.098,1.25,.285},C.dark,Yaw);
            }
            else
            {
                B.Hatch(P+Z*.015,U*.84,V*.54,Index);
                for(int32 I=-2;I<=2;++I)
                {
                    const Point Stripe=P+V*.41+U*(I*.26)+Z*.015;
                    B.Band(Stripe,Stripe+V*.241+U*.13,.12,Trim);
                }
            }
        }
    }

    static void Barrel(FBrush& B,Point O,int32 K)
    {
        const Point Lower=O-Z*.6,Cap=O+Z*.6;
        constexpr Tone Iron=0x252A35;
        const Tone Paint=K<2?0xEB4D25:0xFFA72E;
        B.Rim(Lower+Z*.013,X,Y,.54,.24,Iron,12);
        B.Pipe(Lower,Cap,.373,.373,Paint,14);
        for(double H:{-.55,-.30,.30,.55}) B.Pipe(O+Z*(H-.036),O+Z*(H+.036),.40,.40,Iron,14);
        for(int32 I=0;I<8;++I)
        {
            const Point R=Polar(X,Y,I*Tau/8.),T=Cross(Z,R),Centre=O+R*.38;
            B.Panel(Centre,T*.134,Z*.173,Iron);
            B.emit.tri(Centre-T*.105-Z*.092+R*.004,Centre+T*.105-Z*.092+R*.004,Centre+Z*.108+R*.004,Paint);
        }
        B.Rim(Cap+Z*.006,X,Y,.32,.073,Iron,14);
        B.Rim(Cap+Z*.008,X,Y,.206,.039,Bulb,12);
        B.Box(Cap+Z*.063,{.40,.086,.093},Iron);
        B.Panel(Cap+Z*.112,X*.132,Y*.028,Paint);
    }

    static UProceduralMeshComponent* Shell(AActor* Site)
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(Site,NAME_None,RF_Transient);
        Mesh->SetupAttachment(Site->GetRootComponent());
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        return Mesh;
    }

    static UProceduralMeshComponent* Flush(AActor* Site,FLayer& Layer,UMaterialInterface* Hull,UMaterialInterface* Light,int32& Triangles)
    {
        auto* Mesh=Shell(Site);
        Mesh->SetCastShadow(FrontierMobile::ArtDetail());
        for(int32 I=0;I<2;++I)
        {
            FProcMeshSection& Section=Layer.Sections[I];
            if(Section.ProcIndexBuffer.IsEmpty())continue;
            Mesh->SetMaterial(I,I?Light:Hull);
            Mesh->SetProcMeshSection(I,Section);
            Triangles+=Section.ProcIndexBuffer.Num()/3;
        }
        Mesh->RegisterComponent();
        return Mesh;
    }
    static void RunwayLights(AActor* Site,UMaterialInterface* Signal)
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(!Shape)return;
        auto* Lamps=NewObject<UInstancedStaticMeshComponent>(Site,NAME_None,RF_Transient);
        Lamps->SetupAttachment(Site->GetRootComponent());
        Lamps->SetCanEverAffectNavigation(false);
        Lamps->SetCastShadow(false);
        Lamps->SetGenerateOverlapEvents(false);
        Lamps->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Lamps->SetStaticMesh(Shape);
        Lamps->SetMaterial(0,Signal);
        TArray<FTransform> Frames;
        for(double S:{-1.,1.})
        {
            for(int32 I=-11;I<=11;++I)
                Frames.Emplace(FQuat::Identity,FVector(I*200.,S*1496.,106.),FVector(.54,.054,.084));
            for(int32 I=-6;I<=6;++I)
                Frames.Emplace(FQuat::Identity,FVector(S*2496.,I*200.,106.),FVector(.054,.54,.084));
        }
        Lamps->AddInstances(Frames,false,false,false);
        Lamps->RegisterComponent();
    }

    constexpr Tone Key[]={0xD5EDFF,0xFFE0AE,0xECF6FF,0xCDF0EB,0xFFD8B2,0xC9DFFF};
    constexpr Tone Fill[]={0xABC9FB,0xC3D0F2,0xAACFE6,0xCCD6FA,0xF5C4B7,0xC8B3FF};
    constexpr float Exposure[]={2.18f,2.38f,1.93f,2.04f,2.37f,2.18f};
    constexpr int32 Drops[]={248,50,239,32,158,138};

    // One dynamic, depth-tested pass. UV selection is fixed for the duration
    // of a match. Fade each card by shrinking near the limits of its lifetime.
    static void Precipitation(int32 Sky,float Time,TArray<FVector>& Positions)
    {
        const double T=Time;
        const double Speed[]={1.21,.124,.297,.056,.205,.48};
        const double Wind[]={264.,805.,92.,293.,-150.,450.};
        const double Length[]={23.,176.,6.,382.,8.,33.};
        const double Width[]={3.,74.,5.,197.,5.,7.};
        const bool Reverse=Sky==4 || Sky==5;
        auto Wrap=[](double A,double Span){return A-Span*std::floor(A/Span)-Span*.5;};
        for(int32 I=0;I<Drops[Sky];++I)
        {
            const double R=std::fmod((I+7)*.618033988,1.);
            const double Life=std::fmod(T*Speed[Sky]*(.74+.44*R)+I*.3977,1.);
            const double Fade=FMath::Min(1.,FMath::Min(Life,1.-Life)*7.);
            const double G=Sky==0?0.:std::sin(T*1.35+I)*47.;
            const FVector O(Wrap(I*1348.11+T*Wind[Sky]*(.92+.19*R),5380.),
                            Wrap(I*953.31+T*Wind[Sky]*.34+G,3400.),
                            34.+(Reverse?Life:1.-Life)*472.);
            const double Size=(R*.72+.66)*Fade;
            const FVector Right=FVector(-.32,1.,0.)*(Width[Sky]*Size);
            const FVector Up=FVector(1.,.32,Sky==0?-1.57:Sky==5?.66:0.)*(Length[Sky]*Size);
            Positions[I*4]=O-Right+Up;
            Positions[I*4+1]=O+Right+Up;
            Positions[I*4+2]=O-Right-Up;
            Positions[I*4+3]=O+Right-Up;
        }
    }
}

void FScene::Create(AFrontierPilot& P,const FLayout& Layout)
{
    Clear();
    UWorld* World=P.GetWorld();
    if(!World || !FApp::CanEverRender() || Layout.Kind.Num()!=FLayout::Cells)return;
    Climate=Layout.Weather;
    const int32 Style=Art::Styles[Climate];
    auto* Basic=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail"));
    auto* Bulbs=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    auto* Finish=FrontierHabitat::Coating(Basic,Style);
    if(!Finish)Finish=Basic;
    AActor* Site=World->SpawnActor<AActor>();
    if(!Site)return;
    Stage=Site;
    auto* Root=NewObject<USceneComponent>(Site,NAME_None,RF_Transient);
    Site->SetRootComponent(Root);
    Root->RegisterComponent();
    Site->SetActorLocation(FVector(0,0,FloorZ));
    auto* Signal=Bulbs?UMaterialInstanceDynamic::Create(Bulbs,Site):nullptr;
    if(Signal) Signal->SetVectorParameterValue(TEXT("Color"),FrontierHabitat::Tint(FrontierHabitat::Scheme[Style-1].lamp)*.98f);
    if(!Signal || !Finish) UE_LOG(LogTemp,Warning,TEXT("FRONTIER_ARENA missing surface for yard %d"),Layout.Number);

    // Reuse the mission rig if present. Restore its values on return to a menu.
    bool HaveKey=false;
    for(TActorIterator<AActor> It(World);It;++It)
    {
        auto* Sun=It->FindComponentByClass<UDirectionalLightComponent>();
        if(!Sun || !Sun->IsVisible())continue;
        const bool IsKey=Sun->ForwardShadingPriority>0;
        HaveKey|=IsKey;
        Original.Add(FOriginalLight{Sun,Sun->GetLightColor(),Sun->Intensity});
        Sun->SetLightColor(FrontierHabitat::Tint(IsKey?Art::Key[Climate]:Art::Fill[Climate]));
        Sun->SetIntensity(IsKey?Art::Exposure[Climate]:.74f);
    }
    if(!HaveKey)
    {
        auto* Sun=NewObject<UDirectionalLightComponent>(Site,NAME_None,RF_Transient);
        Sun->SetupAttachment(Root);
        Sun->SetMobility(EComponentMobility::Movable);
        Sun->SetCastShadows(FrontierMobile::ArtDetail());
        Sun->SetRelativeRotation(FRotator(-61.,-33.,0.));
        Sun->SetLightColor(FrontierHabitat::Tint(Art::Key[Climate]));
        Sun->SetIntensity(Art::Exposure[Climate]);
        Sun->RegisterComponent();
    }

    int32 Triangles=0;
    {
        FrontierHabitat::FLayer Hull(Style,true);
        Art::FBrush Brush(Hull,Style,true);
        FRandomStream Random(11603+Layout.Number*7919);
        Art::Floor(Brush,Layout,Random);
        Art::Mark(Brush,Layout);
        for(int32 I=0;I<Layout.Blocks.Num();++I)Art::Block(Brush,Layout.Blocks[I],I,Climate);
        Art::Flush(Site,Hull,Finish,Signal,Triangles);
    }
    if(Signal) Art::RunwayLights(Site,Signal);
    for(int32 I=0;I<4;++I)
    {
        FrontierHabitat::FLayer Can(Style,true);
        Art::FBrush Brush(Can,Style,true);
        Art::Barrel(Brush,Art::Local(Layout.Barrel(I)),I);
        Drums[I]=Art::Flush(Site,Can,Finish,Signal,Triangles);
    }
    auto* Haze=FrontierJetSurface::PlumeMaterial(Site,FrontierRuinsFX::Atlas());
    if(Haze)
    {
        const FLinearColor Hue[]={
            {.71f,.88f,1.f,.63f},{.93f,.58f,.33f,.34f},{.95f,.97f,1.f,.80f},
            {.66f,.84f,.86f,.29f},{2.5f,.62f,.15f,.93f},{.52f,.87f,2.14f,.81f}
        };
        Haze->SetVectorParameterValue(TEXT("TintColorAndOpacity"),Hue[Climate]);
        auto* Air=Art::Shell(Site);
        Air->SetMaterial(0,Haze);
        TArray<int32> Faces;
        const int32 N=Art::Drops[Climate];
        Rain.SetNumUninitialized(N*4);
        Art::Precipitation(Climate,0.f,Rain);
        for(int32 I=0;I<N;++I)
        {
            const int32 Tile=Climate==3 || Climate==1?0:Climate==2?3:2;
            const double A=(Tile+.005)*.25,D=(Tile+.995)*.25;
            UV.Emplace(.005,A);UV.Emplace(.995,A);UV.Emplace(.005,D);UV.Emplace(.995,D);
            for(int32 K:{0,2,1,1,2,3}) Faces.Add(I*4+K);
        }
        Air->CreateMeshSection(0,Rain,Faces,{},UV,{},{},false);
        Air->RegisterComponent();
        Flecks=Air;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA id=%d weather=%d blocks=%d tris=%d drops=%d"),
        Layout.Number,Climate,Layout.Blocks.Num(),Triangles,Rain.Num()/4);
}

void FScene::Tick(float Time,uint8 ExplodedBarrelMask)
{
    if(LastMask!=ExplodedBarrelMask)
    {
        for(int32 I=0;I<4;++I)
            if(auto* C=Drums[I].Get())C->SetVisibility((ExplodedBarrelMask&(1<<I))==0);
        LastMask=ExplodedBarrelMask;
    }
    if(!FMath::IsFinite(Time) || Time<0.f || (Time>=Updated && Time-Updated<.040f))return;
    if(auto* Air=Flecks.Get())
    {
        Art::Precipitation(Climate,Time,Rain);
        Air->UpdateMeshSection(0,Rain,{},UV,{},{});
        Updated=Time;
    }
}

void FScene::Clear()
{
    for(const auto& Saved:Original)
    {
        if(auto* Sun=Saved.Light.Get())
        {
            Sun->SetIntensity(Saved.Power);
            Sun->SetLightColor(Saved.Tint);
        }
    }
    Original.Reset();
    if(auto* Site=Stage.Get())Site->Destroy();
    Stage.Reset();
    Flecks.Reset();
    for(auto& C:Drums)C.Reset();
    LastMask=0;Updated=-1.f;
    UV.Reset();Rain.Reset();
}
