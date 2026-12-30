// Deterministic data and geometry test. Does not require a viewport, a
// connected phone or a local save. Exercise actual agent movement on every path.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierArenasTest,"Frontier.Data.Arenas",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierArenasTest::RunTest(const FString& Parameters)
{
    using FrontierArenas::FLayout;
    using FrontierArenas::FloorZ;
    namespace Grid=FrontierArenas::Detail;
    namespace Shape=FrontierArenas::Art;
    TSet<FString> Titles,Patterns,Weather;
    int32 Trips=0,Climbs=0,Highest=0,Walls=0;
    for(int32 N=1;N<=FrontierArenas::Count;++N)
    {
        FLayout L;
        L.Build(N);
        const FString Id=FString::Printf(TEXT("Arena %02d "),N);
        Titles.Add(L.Name(false));Weather.Add(L.WeatherName(true));
        FString Signature;
        bool Mirrored=true,Complete=true;
        for(int32 I=0;I<FLayout::Cells;++I)
        {
            Signature.AppendChar(TCHAR('0'+L.Kind[I]));
            Mirrored &= L.Kind[I]==L.Kind[FLayout::Cells-1-I];
            if(L.Kind[I]!=FLayout::Wall) Complete &= L.Paths[Grid::Cell(0,0)*FLayout::Cells+I]>=0;
        }
        // Test each side facing walkable floor, with a burst long enough to
        // cross the entire wall in a single frame if substepping regresses.
        for(int32 I=0;I<FLayout::Cells;++I)
        {
            if(L.Kind[I]!=FLayout::Deck)continue;
            Grid::Adjacent(I,[&](int32 J){
                if(L.Kind[J]!=FLayout::Wall)return;
                const FVector Start=Grid::Node(I),Hop=Grid::Node(J)-Start;
                const FVector Run=L.Move(Start,Hop*2.5);
                const FVector Eyes=Start+FVector(0,0,125);
                ++Walls;
                if(FVector::Dist2D(Start,Run)>61.01 || L.Clear(Eyes,Eyes+Hop*2.5))
                    AddError(Id+FString::Printf(TEXT("wall leak at cell %d to %d"),I,J));
            });
        }
        Patterns.Add(Signature);
        TestTrue(Id+TEXT("rotational symmetry"),Mirrored);
        TestTrue(Id+TEXT("every cell joins the main sector"),Complete);
        TestTrue(Id+TEXT("ground accessible without climbing"),Grid::Connected(L.Kind));
        TestEqual(Id+TEXT("barrel count"),L.Supply.Num(),4);
        for(int32 K=0;K<4;++K)
        {
            const FVector Barrel=L.Barrel(K);
            TestTrue(Id+TEXT("drum on open floor"),L.Kind[Grid::Cell(Barrel)]==FLayout::Deck);
            for(int32 J=0;J<K;++J)
                TestTrue(Id+TEXT("separate drums"),FVector::Dist2D(Barrel,L.Barrel(J))>=390.);
        }
        int32 Platforms=0;
        for(const auto& B:L.Blocks)
        {
            const FVector Axis=B.AlongY?FVector(0,1,0):FVector(1,0,0);
            const FVector Mid=(B.Min+B.Max)*.5;
            TestFalse(Id+TEXT("opaque structure"),L.Clear(Mid-Axis*900.,Mid+Axis*900.));
            if(!B.Raised) continue;
            ++Platforms;
            for(double S:{-1.,1.})
            {
                const FVector Start=FVector(Mid.X,Mid.Y,FloorZ)-Axis*(400.*S);
                const FVector Half=L.Move(Start,Axis*(50.*S));
                const FVector Top=L.Move(Half,Axis*(350.*S));
                const FVector Exit=L.Move(Top,Axis*(400.*S));
                TestTrue(Id+TEXT("progressive climb"),FMath::Abs(Half.Z-Mid.Z)<.1);
                TestTrue(Id+TEXT("elevated floor"),Top.Equals(FVector(Mid.X,Mid.Y,B.Max.Z),.1));
                TestTrue(Id+TEXT("descent"),Exit.Equals(Start+Axis*(S*800.),.1));
                ++Climbs;
            }
        }
        TestEqual(Id+TEXT("raised platforms"),Platforms,4);
        TestTrue(Id+TEXT("clear above all roofs"),L.Clear(FVector(-2450.,0.,FloorZ+440.),FVector(2450.,0.,FloorZ+440.)));
        const FVector Edge=L.Move(L.Spawn(0,0),FVector(-6000.,0.,0.));
        TestTrue(Id+TEXT("no tunneling outside"),FMath::Abs(Edge.X+2461.)<.1);
        for(int32 Team=0;Team<2;++Team)
        for(int32 Slot=0;Slot<5;++Slot)
        for(int32 K=0;K<5;++K)
        {
            const FVector Target=K<3?L.Point(K):L.Flag(K-3);
            FVector Feet=L.Spawn(Team,Slot);
            for(int32 Step=0;Step<520 && FVector::Dist2D(Feet,Target)>12.;++Step)
            {
                const FVector End=L.Waypoint(Feet,Target);
                Feet=L.Move(Feet,(End-Feet).GetSafeNormal2D()*20.);
            }
            if(FVector::Dist2D(Feet,Target)>12. || FMath::Abs(Feet.Z-FloorZ)>.01)
            {
                AddError(Id+FString::Printf(TEXT("route team %d slot %d target %d stuck at %s"),Team,Slot,K,*Feet.ToString()));
                return false;
            }
            ++Trips;
        }
        const int32 Style=Shape::Styles[L.Weather];
        FrontierHabitat::FLayer Hull(Style,true);
        Shape::FBrush Brush(Hull,Style,true);
        FRandomStream Stream(11603+N*7919);
        Shape::Floor(Brush,L,Stream);
        Shape::Mark(Brush,L);
        for(int32 I=0;I<L.Blocks.Num();++I)Shape::Block(Brush,L.Blocks[I],I,L.Weather);
        for(int32 I=0;I<4;++I)Shape::Barrel(Brush,Shape::Local(L.Barrel(I)),I);
        int32 Triangles=0;
        for(const auto& Section:Hull.Sections)
        {
            TestTrue(Id+TEXT("active material"),!Section.ProcIndexBuffer.IsEmpty());
            Triangles+=Section.ProcIndexBuffer.Num()/3;
            for(const auto& V:Section.ProcVertexBuffer)
                if(V.Position.ContainsNaN() || V.Normal.ContainsNaN() || V.UV0.ContainsNaN())
                {
                    AddError(Id+TEXT("invalid geometry"));
                    return false;
                }
        }
        Highest=FMath::Max(Highest,Triangles);
        TestTrue(Id+TEXT("mobile geometry budget"),Triangles<70000);
        TArray<FVector> T0,T1;
        T0.SetNumUninitialized(4*Shape::Drops[L.Weather]);T1.SetNumUninitialized(T0.Num());
        Shape::Precipitation(L.Weather,0.f,T0);
        Shape::Precipitation(L.Weather,1.f,T1);
        TestTrue(Id+TEXT("weather moves"),!T0[9].Equals(T1[9],1.));
    }
    TestEqual(TEXT("unique grids"),Patterns.Num(),30);
    TestEqual(TEXT("unique names"),Titles.Num(),30);
    TestEqual(TEXT("distinct weather"),Weather.Num(),6);
    AddInfo(FString::Printf(TEXT("FRONTIER_ARENA_QA yards=%d routes=%d ladder_crossings=%d wall_checks=%d max_main_triangles=%d"),
        Patterns.Num(),Trips,Climbs,Walls,Highest));
    return true;
}
