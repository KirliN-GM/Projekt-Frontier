#include "FrontierField.h"
#include "FrontierVitals.h"
#include "FrontierIdentity.h"
#include "FrontierMissionPropsView.h"
#include "FrontierFreighterView.h"
#include "FrontierBalance.h"
#include "FrontierGame.h"
#include "FrontierColony.h"
#include "FrontierCareer.h"
#include "FrontierMenuSave.h"
#include "FrontierFlight.h"
#include "FrontierTactics.h"
#include "FrontierFrustum.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace FrontierArena
{
    // Fraction of this segment at which a projectile enters the existing
    // 67 cm hit sphere. Centre distance alone favours glancing contacts.
    static double Entry(const FVector& Start,const FVector& Step,const FVector& Centre)
    {
        const auto Gap=Centre-Start;
        const double C=Gap.SizeSquared()-67.*67.;
        if (C<=0.) return 0.;
        const double Along=FVector::DotProduct(Gap,Step);
        const double A=Step.SizeSquared();
        if (Along<=0. || A<=1.e-12) return -1.;
        const double D=Along*Along-A*C;
        if (D<0.) return -1.;
        const double Fraction=C/(Along+FMath::Sqrt(D));
        return Fraction<=1.?Fraction:-1.;
    }

    static bool Blocked(AFrontierPilot& P,const FVector& A,const FVector& B)
    {
        return P.GetWorld()->LineTraceTestByChannel(A,B,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(Encounter),false,&P));
    }
    static bool Place(AFrontierPilot& P,FVector& Out,const FVector& Candidate)
    {
        FHitResult Hit;
        if (!P.GetWorld()->LineTraceSingleByChannel(Hit,Candidate+FVector(0,0,50),Candidate-FVector(0,0,84),
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(Footing),false,&P)) || Hit.ImpactNormal.Z<.67) return false;
        Out=Hit.ImpactPoint;
        return true;
    }
    // The lower deck is walkable under a raised walkway, but the last
    // metres under its ramp are too low for a standing guard. A horizontal
    // trace at waist height alone lets an enemy's head enter the ramp.
    static bool Headroom(AFrontierPilot& P,const FVector& Feet,int32 Id)
    {
        const double Height=Id==12?82.:Id==23?115.:134.+30.*FrontierEncounters::Species[Id].Rank;
        return !Blocked(P,Feet+FVector(0,0,45),Feet+FVector(0,0,Height));
    }
}

namespace FrontierArena
{
    static FVector Road(double Depth)
    {
        const double Side=FMath::Lerp(-5.3,4.2,FMath::SmoothStep(47.,64.,Depth))-8.2*FMath::SmoothStep(79.,95.,Depth);
        auto Pos=FFrontierColony::Route(2,Depth);
        Pos.Y=Side*100.;
        return Pos+FVector(0,0,5);
    }
    static const FrontierFreighter::FDrive& CargoRoute()
    {
        static const FrontierFreighter::FDrive Drive(Road);
        return Drive;
    }
}

FString FFrontierField::SideLabel(bool English) const
{
    if (Progress==1) return English?TEXT("Repair the drive"):TEXT("Napraw napęd");
    if (Progress==3) return English?TEXT("Clear both ambushers"):TEXT("Odeprzyj zasadzkę");
    if (Progress>=5) return English?TEXT("Station 07 reached"):TEXT("Konwój na stacji 07");
    if (Waiting) return English?TEXT("Clear the hauler's path"):TEXT("Zejdź z drogi pojazdu");
    if (Progress==2) return English?TEXT("Cover the descent"):TEXT("Osłoń zjazd do kanionu");
    return English?TEXT("Escort the convoy"):TEXT("Eskortuj transportowiec");
}

void FFrontierField::Escort(AFrontierPilot& P,float Dt)
{
    using namespace FrontierArena;
    const int32 Old=Progress;
    Waiting=false;
    if (Progress==1)
    {
        if (P.Shared->Patrol.Solved(101)) ++Progress;
    }
    else if (Progress==3)
    {
        if (Ambush>=0 && Agents[Ambush].HP<=0 && Agents[Ambush+1].HP<=0) ++Progress;
    }
    else if (Progress<5)
    {
        const FVector Delta=P.Feet()-Road(Depth);
        const auto Forward=(Road(Depth+1.44)-Road(Depth-.81)).GetSafeNormal();
        const double Front=FVector::DotProduct(Delta,Forward);
        const double Reach=Depth>=61 && Depth<82?1500:900;
        Waiting=Front>=-85. && Front<300. && FMath::Abs(FVector::DotProduct(Delta,FVector::CrossProduct(Forward,FVector::UpVector)))<145;
        if (Delta.Size()>Reach || Waiting) ConvoySpeed=0;
        else
        {
            const float End=Progress==0?58.f:Progress==2?82.f:107.f;
            const float Limit=FMath::Min(Depth>=62 && Depth<80?6.75f:3.85f,FMath::Sqrt((End-Depth)*14.f)+.35f);
            ConvoySpeed=FMath::FInterpConstantTo(ConvoySpeed,Limit,Dt,7.f);
            const float Grade=FMath::Max(1.f,float((Road(Depth+.25)-Road(Depth-.25)).Size()*.02));
            Depth=FMath::Min(End,Depth+ConvoySpeed*Dt/Grade);
            if (Depth>=End)
            {
                ++Progress; ConvoySpeed=0;
                if (Progress==3 && Ambush==INDEX_NONE) SpawnAmbush(P);
            }
        }
    }
    if (Progress!=Old) P.PlayCue(TEXT("Uplink"));
    RefreshEscortTarget();
}

FString FFrontierField::AmbushId(int32 Side)
{
    return FrontierIdentity::Key(2,TEXT("ambush"),FrontierArena::Road(88),Side);
}

void FFrontierField::SpawnAmbush(AFrontierPilot& P)
{
    Ambush=Agents.Num();
    for (int32 Side:{-1,1})
    {
        FAgent& A=Agents.AddDefaulted_GetRef();
        A.Id=Side<0?5:25;
        A.ObjectId=AmbushId(Side);
        A.Home=FrontierArena::Road(88)+FVector(0,Side*315.,0);
        FrontierArena::Place(P,A.Home,A.Home);
        A.Feet=A.Home;
        A.HP=FrontierEncounters::Levels[A.Id][1].Integrity*FrontierCoopStages::Scale(P.CoopSize());
        A.Delay=.8f;
        A.Notice=8;
        Weight+=FrontierEncounters::Species[A.Id].XP;
    }
}

void FFrontierField::RefreshEscortTarget()
{
    if (Optional.IsValidIndex(Progress))
    {
        Optional[Progress]=FrontierArena::Road(Depth);
        if (Progress==3 && Ambush>=0)
            Optional[Progress]=Agents[Ambush].HP>0?Agents[Ambush].Feet:Agents[Ambush+1].Feet;
    }
}

void FFrontierField::PresentObjective(AFrontierPilot& P,const FVector& Site,bool bExtraction)
{
    if(!P.HasMissionView() || !P.Objective)return;
    const int32 Stage=bExtraction?MAX_int32:P.Shared->JobIndex;
    if(MainEquipment==Stage)return;
    MainEquipment=Stage;
    const auto Item=bExtraction?FrontierMissionProps::K::Evac:FrontierMissionProps::Resolve(P.Shared->MapId,Stage,false);
    FrontierMissionProps::Install(*P.Objective.Get(),P.Shared->MapId,Item,false);
    P.Objective->SetWorldLocation(Site);
}

void FFrontierField::PresentSide(AFrontierPilot& P)
{
    if(!Cache.IsValid())return;
    if(P.Shared->bCheckpoint||!Optional.IsValidIndex(Progress))
    {
        Cache->SetVisibility(false);
        return;
    }
    const auto Item=FrontierMissionProps::Resolve(P.Shared->MapId,Progress,true);
    if(SideEquipment!=Progress)
    {
        SideEquipment=Progress;
        Cache->SetVisibility(Item!=FrontierMissionProps::K::Empty);
        FrontierMissionProps::Install(*Cache.Get(),P.Shared->MapId,Item,true);
        Cache->SetWorldLocationAndRotation(Optional[Progress],FRotator::ZeroRotator);
        if(P.Shared->MapId==2 && Progress==1)
        {
            const FRotator Heading=(FrontierArena::Road(Depth+1.44)-FrontierArena::Road(Depth-.81)).Rotation();
            if(Freight && Freight->Installed)
            {
                const auto Pose=FrontierArena::CargoRoute().At(Depth);
                Cache->SetWorldLocationAndRotation(FrontierFreighter::Vec(Pose.Attached({-83,0,219})),
                    FRotator(Pose.Pitch,Pose.Yaw,Pose.Roll));
            }
            else Cache->SetWorldLocationAndRotation(Optional[Progress]+Heading.RotateVector(FVector(-75,0,180.5)),Heading);
        }
    }
    // The Khepri truck already has its own mesh. A disconnected engine
    // needs a repair case; the ambush uses only a pin above the living foe.
    if(P.Shared->MapId==2 && Progress==3)Cache->SetWorldLocation(Optional[Progress]+FVector(0,0,215+9*FMath::Sin(Timer*3)));
}

bool FFrontierField::PrepareCoop(AFrontierPilot& P)
{
    using namespace FrontierCoopStages;
    auto* Signal=P.HasMissionView()?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal")):nullptr;
    for (int32 Stage=1; Stage<=Count; ++Stage)
    {
        auto& Line=Lines[Stage-1];
        const int32 Limit=Boundary(P.Shared->MapId,Stage),StartX=Boundary(P.Shared->MapId,Stage-1);
        for (int32 I=0; I<Agents.Num(); ++I)
            if (Agents[I].Home.X>StartX) Line.Squad.Include(I,Agents[I].Home.X,Limit);
        if (!Line.Squad.Complete()) return false;
        Line.Centre=FFrontierColony::Route(P.Shared->MapId,Limit*.01);
        for (int32 Slot=0; Slot<Members; ++Slot)
        {
            auto& A=Agents[Line.Squad.Post[Slot]];
            const int32 Id=SpeciesFor(P.Shared->MapId,Stage,Slot);
            Weight+=FrontierEncounters::Species[Id].XP-FrontierEncounters::Species[A.Id].XP;
            A.Id=Id;
            A.Captain=Slot==0;
            A.HP=FrontierEncounters::Levels[Id][P.Shared->MapId-1].Integrity*Scale(P.CoopSize(),A.Captain);
        }
        // Movement, dashes and line-of-sight queries must agree, including on
        // the raised lanes. The ordinary final gate still enforces the jobs.
        auto* Door=P.GetWorld()->SpawnActor<AStaticMeshActor>(Line.Centre+FVector(0,0,500),FRotator::ZeroRotator);
        if (!Door) return false;
        auto* Wall=Door->GetStaticMeshComponent();
        Wall->SetMobility(EComponentMobility::Movable);
        Wall->SetStaticMesh(P.Cube.Get());
        Wall->SetWorldScale3D(FVector(.16,110,24));
        Wall->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Wall->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
        Wall->SetCastShadow(false);
        Wall->SetVisibility(false);
        Line.Wall=Wall;
#if WITH_DEV_AUTOMATION_TESTS
        if (P.bCheckRun)
        {
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierCoopGate),false,&P);
            const FVector Offset(130,0,0);
            bool Closed=Wall->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
                Wall->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block;
            for (double Height : {100.,100.+FFrontierMotion::JumpHeightCm,770.})
            {
                FHitResult Hit;
                const auto Centre=Line.Centre+FVector(0,0,Height);
                Closed &= Wall->LineTraceComponent(Hit,Centre-Offset,Centre+Offset,Query);
            }
            if (!Closed) return false;
        }
#endif
        if (!P.HasMissionView()) continue;
        // One instanced draw per gate. These strips participate in depth tests
        // so the barrier disappears behind walls and never covers HUD text.
        auto* Beams=NewObject<UInstancedStaticMeshComponent>(Door,NAME_None,RF_Transient);
        Beams->SetStaticMesh(P.Cube.Get());
        Beams->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Beams->SetCanEverAffectNavigation(false);
        Beams->SetGenerateOverlapEvents(false);
        Beams->SetCastShadow(false);
        Beams->SetWorldLocation(Line.Centre-FVector(30,0,0));
        auto* Light=UMaterialInstanceDynamic::Create(Signal?Signal:P.Surface.Get(),Beams);
        Light->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.75f,.093f,.021f));
        Beams->SetMaterial(0,Light);
        Beams->RegisterComponent();
        TArray<FTransform> Strips;
        for (double Height : {-115.,-35.,45.,125.,205.,285.})
            Strips.Emplace(FQuat::Identity,FVector(0,0,Height),FVector(.045,54,.034));
        for (int32 I=-7; I<=7; ++I)
        {
            Strips.Emplace(FQuat::Identity,FVector(0,I*360,85),FVector(.063,.063,4.35));
            for (double Side : {-1.,1.})
                Strips.Emplace(FRotator(0,0,Side*45.).Quaternion(),FVector(0,I*360+Side*16,165),FVector(.065,.48,.06));
        }
        Beams->AddInstances(Strips,false,false,false);
    }
    return true;
}

int32 FFrontierField::CoopRemaining(const AFrontierPilot& P) const
{
    if (!P.CoopSize() || P.CoopStage()>=FrontierCoopStages::Count) return 0;
    int32 Live=0;
    for (int32 Id:Lines[P.CoopStage()].Squad.Post)
        if (Agents.IsValidIndex(Id) && Agents[Id].HP>0) ++Live;
    return Live;
}

bool FFrontierField::CoopTarget(const AFrontierPilot& P,FVector& Out) const
{
    if (!P.CoopSize() || P.CoopStage()>=FrontierCoopStages::Count) return false;
    const auto& Line=Lines[P.CoopStage()];
    if (P.Campaign.Jobs.IsValidIndex(P.Shared->JobIndex) && P.Campaign.Jobs[P.Shared->JobIndex].Point.X<Line.Centre.X-100.) return false;
    double Closest=TNumericLimits<double>::Max();
    bool Found=false;
    for (int32 Id:Line.Squad.Post)
    {
        if (!Agents.IsValidIndex(Id) || Agents[Id].HP<=0) continue;
        const auto& Point=Agents[Id].Feet;
        const double D=FVector::DistSquared(P.Feet(),Point);
        if (D>=Closest) continue;
        Out=Point;
        Closest=D;
        Found=true;
    }
    return Found;
}

void FFrontierField::UnlockCoop(AFrontierPilot& P)
{
    if (!P.CoopSize() || P.CoopStage()>=FrontierCoopStages::Count) return;
    auto& Line=Lines[P.CoopStage()];
    if (!Line.Wall.IsValid() || CoopRemaining(P)>0) return;
    const int32 Stage=P.CoopStage()+1;
    // Test the actual collision after world dressing. Never respawn inside
    // a prop, on the roof of a container or above a gap between platforms.
    const auto Shape=P.GetCapsuleComponent()->GetCollisionShape();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(Checkpoint),false,&P);
    auto Safe=[&](const FVector& Candidate,FVector& Out)
    {
        FHitResult Hit;
        if (!P.GetWorld()->LineTraceSingleByChannel(Hit,Candidate+FVector(0,0,65),Candidate-FVector(0,0,100),
            ECC_Pawn,Query) || Hit.bStartPenetrating || Hit.ImpactNormal.Z<.72) return false;
        // A 48 cm capsule touching an inclined plane needs slightly more
        // vertical clearance than its bottom point. Retry places its centre
        // 100 cm above this point, then CharacterMovement settles it.
        const double Lift=P.GetCapsuleComponent()->GetScaledCapsuleRadius()*(1./Hit.ImpactNormal.Z-1.);
        Out=Hit.ImpactPoint+FVector(0,0,Lift);
        return !P.GetWorld()->OverlapBlockingTestByChannel(Out+FVector(0,0,100),FQuat::Identity,ECC_Pawn,Shape,Query);
    };
    FVector Feet;
    bool Found=false;
    for (int32 D : {340,560,800,1020})
    {
        const auto Base=FFrontierColony::Route(P.Shared->MapId,(Line.Centre.X-D)*.01);
        for (int32 Side : {0,-150,150,-300,300})
            if (Safe(Base+FVector(0,Side,0),Feet)) { Found=true; break; }
        if (Found) break;
    }
    if (!Found)
        for (int32 Id:Line.Squad.Post)
            if (Safe(Agents[Id].Home,Feet)) { Found=true; break; }
    if (!Found) Feet=P.Feet();
    P.OnCoopCheckpoint(Stage,Feet);
#if WITH_DEV_AUTOMATION_TESTS
    if (P.bCheckRun && (!Found || P.CoopStage()!=Stage))
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_COOP_STAGE unsafe map=%d stage=%d validGround=%d"),P.Shared->MapId,Stage,int32(Found));
#endif
    // Keep the passage sealed unless the shared mission accepted this stage.
    if (P.CoopStage()!=Stage) return;
    Line.Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Line.Wall->GetOwner()->SetActorHiddenInGame(true);
    // Keep the disabled component addressable for object-state verification.
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_COOP_STAGE map=%d stage=%d"),P.Shared->MapId,Stage);
}

void FFrontierField::Start(AFrontierPilot& P)
{
    using namespace FrontierEncounters;
    const auto& Map=Finals[P.Shared->MapId-1];
    if(Freight){Freight->Clear();Freight.Reset();}
    if (P.Shared->Survival.Active) StartSurvival(P);
    else
    {
    FPopulation Roster(P.Shared->MapId);
    int32 CanyonIndex=0;
    for (int32 Sector=0;Sector<Map.Sectors-1;++Sector)
    {
        const auto Posts=FFrontierColony::Posts(P.Shared->MapId,Sector);
        for (int32 I=0;I<Posts.Num();++I)
        {
            const int32 Pick=P.Shared->MapId==2?Canyon[FMath::Min(CanyonIndex++,27)][0]:Preferred(P.Shared->MapId,Sector+1,I,Posts.Num());
            const int32 Id=Roster.Select(Pick,P.Shared->MapId>=12 && Posts[I].Z>220);
            auto& A=Agents.AddDefaulted_GetRef();
            A.Id=Id; A.Sector=Sector;
            A.Lane=FrontierTactics::Lane(I,Sector);
            A.Home=A.Feet=Posts[I];
            // Generated Integrity folds the species' life and armour into one pool.
            A.HP=Levels[Id][P.Shared->MapId-1].Integrity*FrontierCoopStages::Scale(P.CoopSize());
            Weight+=Species[Id].XP;
        }
    }
    if (P.CoopSize()>0 && !PrepareCoop(P))
    {
        P.LoadError=TEXT("Cannot initialise the three co-op checkpoints.");
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_COOP_STAGE failed on map=%d"),P.Shared->MapId);
        return;
    }
    if (P.Shared->MapId!=16)
    {
        Leader=Agents.AddDefaulted();
        auto& A=Agents[Leader];
        A.Home=A.Feet=P.Campaign.Boss;
        A.Sector=Map.Sectors-1;
        A.Boss=true;
        A.Id=Map.Boss;
    }
    int32 Spawned[26]={};
    for (auto& A:Agents)
    {
        // Stable in replays and restore. Combat rules and persistent world keys use the original archetype.
        if (!A.Boss) A.Skin=FrontierEncounters::VariantId(A.Id,Spawned[A.Id]++);
        A.ObjectId=FrontierIdentity::Key(P.Shared->MapId,A.Boss?TEXT("boss"):TEXT("guard"),A.Home,A.Id);
        if (A.Boss) P.Shared->BossId=A.ObjectId;
    }
    Optional=FFrontierColony::Side(P.Shared->MapId);
    if (P.Shared->MapId==2)
    {
        // The two convoy ambushers are the only agents appended during play.
        // Preallocate their two slots to avoid a reallocation during combat.
        Agents.Reserve(Agents.Num()+2);
        Optional.Init(FrontierArena::Road(47),5);
    }
    if (P.Shared->MapId<=3) Breakable=P.Shared->MapId==2?390.f:840.f;
    }
    if (!P.HasMissionView()) return;
    if(P.Shared->MapId==2 && !P.Shared->Survival.Active && !Optional.IsEmpty())
    {
        Freight=MakeShared<FrontierFreighter::FView>();
        Freight->Install(P);
    }
    if (!Optional.IsEmpty())
    {
        Cache=P.Marker(TEXT("SideSignal"),FColor(255,174,42),FVector(.52,.52,.9));
        PresentSide(P);
    }
#if PLATFORM_ANDROID
    // Outside the convoy mission these components are only a fallback for
    // missing creature data. Avoid ten empty registered render batches.
    if(P.Shared->MapId!=2 && FFrontierCreature::Available())return;
#endif
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Lamp=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    const FColor Ink[]={FColor(37,49,65),FColor(135,145,150),FColor(220,72,29),FColor(255,63,12),
        FColor(46,27,42),FColor(106,45,68),FColor(191,137,86),FColor(57,252,235),
        FColor(Map.Tint[0],Map.Tint[1],Map.Tint[2]),FColor(249,231,173)};
    for (int32 I=0;I<10;++I)
    {
        auto* Part=NewObject<UInstancedStaticMeshComponent>(&P);
        Part->SetStaticMesh(I>=4 && I<=7 && Sphere?Sphere:P.Cube.Get());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(!PLATFORM_ANDROID && I!=3 && I!=7);
        auto* M=UMaterialInstanceDynamic::Create((I==3 || I==7) && Lamp?Lamp:P.Surface.Get(),Part);
        M->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(Ink[I]));
        Part->SetMaterial(0,M);
        Part->RegisterComponent();
        Batches.Add(Part);
    }
}

void FFrontierField::Retry(AFrontierPilot& P)
{
    UnlockCoop(P);
    Shots.Reset();
    for (auto& A:Agents)
    {
        if (A.Boss) A.HP=P.Shared->Duel.HP+P.Shared->Duel.Armor;
        A.Feet=A.Home;
        A.Delay=.75f+float(A.Id%5)*.24f;
        A.Step=A.Repeat=0;
        A.Phase=1;
        A.Action=A.Visible=false;
        A.Disengage={};
        A.HitAt=-100.f;
        A.Wind=A.Flash=A.Notice=A.Kick=0;
        A.Memory=A.CoverTime=A.Radio=A.ThinkDebt=A.CoverCooldown=0;
        A.Pattern.Reset();
    }
    Refresh=0;
    if (P.Shared->bCheckpoint && Cache.IsValid()) Cache->SetVisibility(false);
}

#if WITH_DEV_AUTOMATION_TESTS
// Sweep the real capsule through Stratos' first wall, the adjacent lower
// section and a container. Also check the open path around the west end.
static bool VerifyStratosTraversal(AFrontierPilot& Pilot)
{
    const auto* Capsule=Pilot.GetCapsuleComponent();
    const auto Shape=Capsule->GetCollisionShape();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierWallTest),false,&Pilot);
    const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
    const double Half=Capsule->GetScaledCapsuleHalfHeight();
    UWorld* World=Pilot.GetWorld();
    auto Stopped=[&](double X,double Y,double FeetZ)
    {
        FHitResult Hit;
        const FVector Centre(X,Y,FeetZ+Half);
        const FVector Extent(310.,0.,0.);
        return World->SweepSingleByChannel(Hit,Centre-Extent,Centre+Extent,FQuat::Identity,
                 Capsule->GetCollisionObjectType(),Shape,Query,Response) && Hit.IsValidBlockingHit();
    };
    bool Walls=true,Passage=true;
    for (double FeetZ : {3.,FFrontierMotion::JumpHeightCm+3.,FFrontierMotion::JumpHeightCm+153.})
    {
        Walls &= Stopped(2500,0,FeetZ) && Stopped(2500,900,FeetZ) && Stopped(1900,-500,FeetZ);
        Passage &= !Stopped(2500,-850,FeetZ);
    }
    const FVector A(2190,0,420),B(2810,0,420);
    const bool Sight=!World->LineTraceTestByChannel(A,B,ECC_Visibility,Query) &&
                     !World->LineTraceTestByChannel(A,B,ECC_Camera,Query) &&
                     World->LineTraceTestByChannel(A-FVector(0,0,250),B-FVector(0,0,250),ECC_Visibility,Query);
    if (Walls && Passage && Sight)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_TRAVERSAL PASS map=4 blocked=9 passage=3 sight=3"));
        return true;
    }
    UE_LOG(LogTemp,Error,TEXT("FRONTIER_TRAVERSAL FAIL map=4 walls=%d passage=%d sight=%d"),
           int32(Walls),int32(Passage),int32(Sight));
    return false;
}

// Opt-in: -FrontierVerify -FrontierAutoAimTest on a field map. Use the actual
// pawn, weapon, collision scene and aim ray, before any AI has started ticking.
void FFrontierField::VerifyAutoAim(AFrontierPilot& P)
{
    if (!P.bCheckRun || P.Shared->bShip || P.Shared->bCheckpoint) return;
    TGuardValue<bool> Practice(P.bPractice,true);
    TGuardValue<bool> Verification(P.bCheckRun,false);
    TGuardValue<bool> Enabled(P.Preferences->bAutoAim,true);
    TGuardValue<int32> Camera(P.Preferences->ViewMode,0);
    TGuardValue<int32> PreviousTarget(P.AutoTarget,INDEX_NONE);
    TGuardValue<float> Pitch(P.AimPitch,0.f);
    TGuardValue<FVector> End(P.AimEnd,FVector::ZeroVector);
    TGuardValue<float> ObjectiveHP(Breakable,0.f);
    const FRotator Original=P.GetActorRotation();
    const int32 Index=Agents.AddDefaulted();
    auto& Dummy=Agents[Index];
    Dummy.Id=25;
    Dummy.Visible=true;
    Dummy.HP=100;
    const int32 AmmoBefore=P.PilotGear->Ammo;
    bool Found=false;
    for (int32 I=0;I<16 && !Found;++I)
    {
        Dummy.Feet=P.Feet()+FRotator(0.,22.5*I,0.).Vector()*380.;
        P.SetActorRotation(FRotator(0.,22.5*I-4.,0.));
        P.AutoAim(.016f,false);
        Found=P.AutoTarget==Index;
    }
    bool OK=Found;
    if (!P.Shared->Survival.Active && FrontierMilestone::IsMap(P.Shared->MapId))
    {
        const int32 Map=P.Shared->MapId;
        const bool Spawn=Agents.IsValidIndex(Leader) && Agents[Leader].Boss &&
            BossLane(P,Map,Agents[Leader].Home,Agents[Leader].Home);
        const auto& Site=P.Campaign.Maps[Map-1];
        const float Expected=(Site.HP+Site.Armor)*FrontierCoopStages::Scale(P.CoopSize());
        const float Actual=P.Shared->Duel.MaxHP+P.Shared->Duel.MaxArmor;
        OK &= Spawn && FMath::IsNearlyEqual(Actual,Expected,.02f);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_COLOSSUS map=%d spawn=%d height=%.0f radius=%.0f actual=%.0f expected=%.0f"),
            Map,int32(Spawn),FrontierBalance::BossHeight(Map),FrontierBalance::BossRadius(Map),Actual,Expected);
    }
    if (P.Shared->MapId==4) OK &= VerifyStratosTraversal(P);
    const FRotator Facing=P.GetActorRotation();
    P.SetActorRotation(Facing+FRotator(0.,180.,0.));
    OK &= !P.AutoAim(.016f,false) && P.AutoTarget==INDEX_NONE;
    P.SetActorRotation(Facing);
    for (int32 Mode=0;Mode<3 && OK;++Mode)
    {
        P.Preferences->ViewMode=Mode;
        const bool Aligned=P.AutoAim(1.f/60.f,false);
        OK &= P.GetActorRotation().Equals(Facing) && P.AimPitch==0.f;
        P.RefreshAim();
        OK &= Aligned && P.AutoTarget==Index && P.AutoShotClear();
        if (OK)
        {
            TGuardValue<int32> Rounds(P.PilotGear->Ammo,3);
            TGuardValue<float> Delay(P.PilotGear->GunDelay,0.f);
            TGuardValue<float> Loading(P.PilotGear->Reload,0.f);
            Dummy.HP=100000.f;
            const FVector Predicted=P.AimEnd;
            OK &= P.AimBody==Index && !P.AimSurface.IsValid();
            P.Shoot(1.f/60.f,Aligned,true);
            OK &= P.PilotGear->Ammo==2 && Dummy.HP<100000.f &&
                P.ShotEnd.Equals(Predicted,.01) && P.SightPoint().Equals(Predicted,.01);
            Dummy.HP=0;
            P.PilotGear->GunDelay=0;
            P.Shoot(1.f/60.f,true,true);
            OK &= P.PilotGear->Ammo==2;
        }
        Dummy.HP=0;
        OK &= !P.AutoShotClear() && !P.AutoAim(.016f,false);
        Dummy.HP=100;
        OK &= P.AutoAim(.016f,true) && P.GetActorRotation().Equals(Facing) && P.AimPitch==0.f;
        P.SetActorRotation(Facing-FRotator(0.,6.,0.)); // At 10 degrees, only a released stick assists.
        OK &= !P.AutoAim(.016f,true);
        OK &= P.AutoAim(.016f,false);
        P.SetActorRotation(Facing);
        P.Preferences->bAutoAim=false;
        OK &= !P.AutoAim(.016f,false);
        P.Preferences->bAutoAim=true;
        TGuardValue<bool> Pause(P.Deck.bPaused,true);
        OK &= !P.AutoAim(.016f,false);
    }
    Dummy.Feet+=FVector(100000.,0.,0.);
    OK &= !P.AutoAim(.016f,false) && P.PilotGear->Ammo==AmmoBefore;
    Agents.Pop(EAllowShrinking::No);
    P.SetActorRotation(Original);
    if (OK)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUTO_AIM PASS map=%d role=%d"),P.Shared->MapId,P.RoleIndex);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUTO_AIM FAIL map=%d role=%d visible=%d"),P.Shared->MapId,P.RoleIndex,int32(Found));
    }
}
#endif

FrontierAim::TTarget<FVector> FFrontierField::AimTarget(const AFrontierPilot& P,int32 Index) const
{
    if (P.Shared->bCheckpoint)
    {
        if (Index==FrontierAim::Boss && P.Shared->Duel.bActive && P.Shared->Duel.HP>0)
            return {P.BossPosition(),FrontierBalance::BossRadius(P.Shared->MapId),FrontierBalance::BossTargetHeight(P.Shared->MapId)};
        return {};
    }
    // On maps 2 and 3 the first objective requires gunfire to advance.
    if (Index==FrontierAim::Device && Breakable>0 && P.Shared->JobIndex==0 && !P.Campaign.Jobs.IsEmpty())
        return {P.Campaign.Jobs[0].Point,130.*.56,380.*.56};
    if (!Agents.IsValidIndex(Index)) return {};
    const auto& A=Agents[Index];
    if (A.Boss || A.HP<=0 || !A.Visible) return {};
    const auto& Kind=FrontierEncounters::Species[A.Id];
    const double Scale=.46+.045*Kind.Rank;
    const float MaxHP=FrontierEncounters::Levels[A.Id][P.Shared->MapId-1].Integrity*
        (A.SurvivalScale>0?A.SurvivalScale:FrontierCoopStages::Scale(P.CoopSize(),A.Captain));
    return {A.Feet,130.*Scale,380.*Scale,A.HP/FMath::Max(1.f,MaxHP),
            FrontierAim::ThreatScore(Kind.Threat,A.Action && A.Wind>0)};
}

void FFrontierField::HitAgent(AFrontierPilot& P,FAgent& Target,const FVector& End,const FVector& Ray,float DamageValue)
{
    if (!P.HasMissionAuthority() || &P.Shared->Field!=this || Target.Boss || !(Target.HP>0) ||
        !FMath::IsFinite(DamageValue) || DamageValue<=0 || End.ContainsNaN() || Ray.ContainsNaN()) return;
    const float PreviousPool=Target.HP;
    Target.HP=FMath::Max(0.f,PreviousPool-DamageValue);
    if (!P.Shared->Survival.Active) P.CreditDamage(PreviousPool,Target.HP,Target.ObjectId);
    Target.Disengage.Contact();
    Target.HitAt=Timer;
    const auto Before=FFrontierVitals::Field(Target.RecordId(),P.Shared->MapId,
        Target.SurvivalScale>0?Target.SurvivalScale:FrontierCoopStages::Scale(P.CoopSize(),Target.Captain),PreviousPool);
    const float Left=FMath::Max(0.f,Before.Armor-DamageValue);
    if (P.HasMissionView()) Target.Figure.Recoil(Ray,DamageValue,Before.Armor>0,Before.Armor>0 && Left==0,Timer);
    P.Shared->WorldFx.Contact(P,End,Ray,Target.Feet.Z,Before.Armor,Left,Target.HP<=0,false);
    Target.Notice=5;
    Target.LastContact=P.Feet();
    Target.Memory=2.2f;
    Target.Flash=.1f;
    if (Target.HP<=0)
    {
        if (P.Shared->Survival.Active)
        {
            ++P.Shared->Survival.Kills;
            ++P.Shared->Survival.WaveKills;
            Target.RecycleAt=Timer+.65f;
            Target.Action=false;
        }
        else P.NoteKill(Target.RecordId());
        P.PlayCue(TEXT("Hit"));
        Refresh=0;
    }
}

void FFrontierField::Damage(AFrontierPilot& P,float Amount)
{
    if (!P.HasMissionAuthority() || !P.IsMissionRoleValid() || &P.Shared->Field!=this || !FMath::IsFinite(Amount)) return;
    if (P.PilotGear->Life<=0 || P.Shared->WorldFx.Shielded() || P.PilotGear->PilotMotion.Dodging() || P.IsRushing() || Amount<=0) return;
    const float Incoming=Amount*(1.f-.01f*P.Campaign.Classes[P.RoleIndex].Armor);
    const float Defence=P.IncomingMultiplier(Incoming);
    P.PilotGear->Life-=Incoming*Defence;
    P.Hurt=.26f;
    P.PlayCue(TEXT("Hurt"));
    if (P.PilotGear->Life<=0)
    {
        ++P.Shared->Deaths;
        if (P.HasMissionView()) P.Pads.Clear();
        if (P.CanRecordCareer()) P.bCareerWriteError|=!P.Career->RecordDeath(P.RoleIndex);
        P.ClearPower();
        P.PilotGear->PilotMotion.Stop();
        P.GetCharacterMovement()->DisableMovement();
    }
}

// A point trace down a thin corridor is not enough for a seven-metre boss.
// Validate the full path, even when a dash or a shove resolves in one tick.
bool FFrontierField::BossLane(const AFrontierPilot& Pilot,int32 Map,const FVector& From,const FVector& To)
{
    const float Radius=FrontierBalance::BossRadius(Map);
    const float Half=FrontierBalance::BossHeight(Map)*.5f;
    const FVector Offset(0,0,Half+8.);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierColossusLane),false,&Pilot);
    const auto Shape=FCollisionShape::MakeCapsule(Radius,Half);
    if (From.Equals(To,.01))
        return !Pilot.GetWorld()->OverlapBlockingTestByChannel(To+Offset,FQuat::Identity,ECC_Visibility,Shape,Query);
    return !Pilot.GetWorld()->SweepTestByChannel(From+Offset,To+Offset,FQuat::Identity,ECC_Visibility,Shape,Query);
}

bool FFrontierField::FitsBoss(const AFrontierPilot& P,const FVector& From,const FVector& To) const
{
    const double Clearance=FrontierBalance::BossRadius(P.Shared->MapId)+48.;
    if (To.X<P.Campaign.Gate.X+Clearance) return false;
    for (int32 Slot=0;Slot<FMath::Max(1,P.CoopSize());++Slot)
    {
        if (Slot?!P.CoopAllyAlive(Slot):P.PilotGear->Life<=0) continue;
        const auto PilotAt=Slot?P.CoopAllyFeet(Slot):P.Feet();
        if (FVector::Dist2D(PilotAt,To)<FMath::Min(Clearance,FVector::Dist2D(PilotAt,From))) return false;
    }
    return BossLane(P,P.Shared->MapId,From,To);
}

void FFrontierField::Strike(AFrontierPilot& P,FAgent& A)
{
    A.Kick=.265f;
    using namespace FrontierEncounters;
    const auto& M=A.Move;
    const FVector Player=P.Feet(), Axis=(A.Lock-A.Start).GetSafeNormal2D();
    const float Radius=FMath::Max(85.f,M.Width*100.f)*(!M.Cells && A.Repeat>0 && (A.Boss?P.Shared->MapId==6:A.Id==17)?1.77f:1.f);
    if (M.Kind==Shot)
    {
        const FVector From=A.Feet+FVector(0,0,A.Boss?185.*FrontierBalance::BossScale(P.Shared->MapId):108.);
        const uint32 Salvo=A.Boss && FrontierMilestone::IsMap(P.Shared->MapId)?++NextSalvo:0;
        const auto Aim=(A.Lock+FVector(0,0,107)-From).Rotation();
        const int32 Number=FMath::Clamp(M.Count,1,16);
        const float Speed=FMath::Max(8.f,M.Speed)*100.f;
        for (int32 N=0;N<Number;++N)
        {
            FRotator Rotation=Aim;
            Rotation.Yaw+=(N-(Number-1)*.5)*M.Width;
            Shots.Add(FProjectile{From,Rotation.Vector()*Speed,M.Reach*100.f/Speed,M.Power,Salvo,0,
                int32(&A-Agents.GetData())});
        }
    }
    else if (M.Kind==Blast && P.HasMissionView())
    {
        const FFrontierFrustum Camera(*P.View);
        for (const FVector& Mark:A.Pattern)
        {
            FVector Ground;
            if(!Camera.Outside(Mark) && FrontierArena::Place(P,Ground,Mark))
                P.Shared->WorldFx.Explosion(P,Ground+FVector(0,0,92),Radius,false);
        }
    }
    else if (M.Kind==Dash)
    {
        FVector Landing;
        if (FrontierArena::Place(P,Landing,A.Lock) && !FrontierArena::Blocked(P,A.Start+FVector(0,0,80),Landing+FVector(0,0,80)) &&
            (!P.CoopSize() || A.Boss || FrontierArena::Headroom(P,Landing,A.Id)) &&
            (!A.Boss || !FrontierMilestone::IsMap(P.Shared->MapId) || FitsBoss(P,A.Start,Landing)))
            A.Feet=Landing;
    }
    else if (M.Kind==Bomb && !A.Boss)
    {
        P.Shared->WorldFx.Explosion(P,A.Feet+FVector(0,0,84),float(M.Reach*100.),false);
        A.HP=0;
        P.NoteKill(A.RecordId());
    }
    // Windups stay locked to the original telegraph. Each member can dodge,
    // intercept a projectile or be caught in the same area attack.
    auto Connected=[&](const FVector& Feet)
    {
        if (M.Kind==Shot) return false;
        if (M.Kind==Blast)
        {
            const FVector Offset(0,0,100);
            for (const FVector& Mark:A.Pattern)
                if (FVector::Dist2D(Mark,Feet)<Radius+36 && FMath::Abs(Feet.Z-Mark.Z)<145 &&
                    !FrontierArena::Blocked(P,Mark+Offset,Feet+Offset)) return true;
            return false;
        }
        if (M.Kind==Dash)
        {
            const auto Foot=FMath::ClosestPointOnSegment(Feet,A.Start,A.Lock);
            if (FVector::Dist2D(Foot,Feet)>Radius+32 || FMath::Abs(Foot.Z-Feet.Z)>=160) return false;
        }
        else
        {
            const FVector Delta=Feet-A.Start;
            if (Delta.Size2D()>M.Reach*100.+40 || FMath::Abs(Delta.Z)>=160) return false;
            if (M.Kind==Cut && FVector::DotProduct(Delta.GetSafeNormal2D(),Axis)<FMath::Cos(FMath::DegreesToRadians(M.Width))) return false;
        }
        return !FrontierArena::Blocked(P,A.Start+FVector(0,0,112),Feet+FVector(0,0,112));
    };
    for (int32 Slot=1; Slot<P.CoopSize(); ++Slot)
        if (P.CoopAllyAlive(Slot) && Connected(P.CoopAllyFeet(Slot))) P.CoopAllyDamage(Slot,M.Power);
    if (Connected(Player))
    {
        const float Before=P.PilotGear->Life;
        Damage(P,M.Power);
        if(P.PilotGear->Life<Before)P.Shared->WorldFx.ArmorHit(P,A.Start+FVector(0,0,112),Before-P.PilotGear->Life);
    }
    if (A.Boss || FVector::Dist2D(Player,A.Feet)<900) P.PlayCue(TEXT("OrbCast"));
    if (M.Echo && A.Repeat==0)
    {
        A.Pattern.Reset();
        Zones(P.Shared->MapId,M.Echo,[&](double Forward,double Right)
        {
            A.Pattern.Add(A.Lock+(Axis*Forward+FVector(-Axis.Y,Axis.X,0)*Right)*M.Width*100.);
        });
    }
    if (++A.Repeat<M.Count && M.Kind!=Shot && M.Kind!=Dash && M.Interval>0)
    {
        A.Wind=M.Interval;
        return;
    }
    A.Delay=Pressure.Recovery*(A.Boss?(1.15f-.17f*A.Phase):1.55f+float(A.Id%4)*.21f);
    A.Action=false;
    ++A.Step;
}
void FFrontierField::Think(AFrontierPilot& P,FAgent& A,float Dt,TArrayView<FAgent*> Neighbours)
{
    using namespace FrontierEncounters;
    A.Flash-=Dt;
    A.Kick=FMath::Max(0.f,A.Kick-Dt);
    A.Notice-=Dt;
    if (A.Action)
    {
        A.Wind-=Dt;
        if (A.Wind<=0) Strike(P,A);
        return;
    }
    const int32 Slot=P.CoopSize()>1?P.CoopTargetSlot(A.Feet):0;
    const FVector Player=Slot?P.CoopAllyFeet(Slot):P.Feet(),Delta=Player-A.Feet;
    const double Range=Delta.Size2D();
    const bool Hidden=!Slot && P.PilotGear->PowerLeft>0 && P.RoleIndex==0;
    const bool Seen=!Hidden && (Slot || P.PilotGear->Life>0) &&
        Range<(A.Boss?FrontierDisengage::BossCm:(A.Notice>0?FrontierDisengage::AlertCm:Pressure.AlertCm)) &&
        !FrontierArena::Blocked(P,A.Feet+FVector(0,0,120),Player+FVector(0,0,120));
    A.Memory-=Dt;
    A.Radio-=Dt;
    A.CoverTime-=Dt;
    A.CoverCooldown-=Dt;
    if (Seen && !A.Boss)
    {
        P.Spot(A.RecordId());
        A.LastContact=Player;
        A.Memory=2.15f;
        if (A.Radio<=0.f)
        {
            A.Radio=1.6f;
            for (FAgent* Candidate:Neighbours)
            {
                auto& Friend=*Candidate;
                if (&Friend==&A || Friend.Memory>.2f || !Friend.Visible ||
                    !FrontierTactics::CanRelay(A.Sector,Friend.Sector,Friend.HP>0,Friend.Boss,
                        FVector::DistSquared2D(A.Feet,Friend.Feet),Friend.Feet.Z-A.Feet.Z)) continue;
                Friend.LastContact=Player;
                Friend.Memory=1.75f;
            }
        }
    }
    if (A.Boss)
    {
        const int32 Current=PhaseFor((P.Shared->Duel.HP+P.Shared->Duel.Armor)/FMath::Max(1.f,P.Shared->Duel.MaxHP+P.Shared->Duel.MaxArmor));
        if (Current!=A.Phase)
        {
            A.Phase=Current;
            A.Step=0;
            A.Delay=1.05f;
            P.Shared->Duel.Phase=Current;
            P.PlayCue(TEXT("Gate"));
        }
    }
    const auto& R=Species[A.Id];
    const auto& Config=Finals[P.Shared->MapId-1];
    FAttack M=A.Boss?Config.Actions[Technique(A.Phase,A.Step)]:R.Attacks[A.Step%2];
    if (A.Boss)
    {
        M.Power=FrontierBalance::BossDamage(P.Shared->MapId,M.Power);
        M.Delay=FrontierBalance::BossWindup(P.Shared->MapId,M.Delay,M.Reach);
    }
    if (!A.Boss && (A.Home.Z>220 || FMath::Abs(Delta.Z)>140 || Range>M.Reach*100.) &&
        (R.Attacks[(A.Step+1)%2].Kind==Shot || R.Attacks[(A.Step+1)%2].Kind==Blast)) M=R.Attacks[(A.Step+1)%2];
    A.Delay-=Dt;
    const bool Ranged=M.Kind==Shot || M.Kind==Blast;
    // A slow giant must not be baited into endlessly chasing a melee
    // target. Move on to the next telegraphed technique if out of reach.
    if (A.Boss && FrontierMilestone::IsMap(P.Shared->MapId) && Seen && !Ranged &&
        A.Delay< -2.f && (Range>M.Reach*100. || FMath::Abs(Delta.Z)>=145.))
    {
        ++A.Step;
        A.Delay=.15f;
        return;
    }
    const FVector Offset(0,0,81);
    const FVector Axis=Delta.GetSafeNormal2D(), Side(-Axis.Y*A.Lane,Axis.X*A.Lane,0);
    if (A.CoverCooldown<=0 && FrontierTactics::Cover(Ranged,A.Boss,A.Flash,A.Delay,Seen))
    {
        // Only commit to reachable hard cover. Never warp or move through geometry.
        A.CoverCooldown=3.5f;
        for (double Angle:{1.,-1.})
        {
            const FVector Candidate=A.Feet+Side*(Angle*195.)-Axis*86.;
            FVector Safe;
            if (Candidate.X>=P.Campaign.Gate.X-65 || !FrontierArena::Place(P,Safe,Candidate) ||
                FrontierArena::Blocked(P,A.Feet+Offset,Safe+Offset)) continue;
            if (FrontierArena::Blocked(P,Safe+Offset,Player+Offset))
            { A.Shelter=Safe; A.CoverTime=1.15f; break; }
        }
    }
    if (Seen && A.Delay<=0 && Range<=M.Reach*100. && (Ranged || FMath::Abs(Delta.Z)<145))
    {
        if (!A.Boss)
        {
            int32 Busy=0;
            const int32 Limit=FrontierTactics::Limit(P.Shared->MapId);
            for(const FAgent* Other:Neighbours)
                if(Other->Visible && Other->Action && Other->HP>0 && ++Busy>=Limit) { A.Delay=.22f; return; }
        }
        A.Action=true;
        // Seal the adjusted impact once. Projectiles and echoes carry it unchanged.
        M.Power=Pressure.Impact(M.Power);
        A.Move=M;
        A.Start=A.Feet;
        A.Lock=Player;
        A.Heading=Delta.Rotation().Yaw;
        A.Repeat=0;
        A.Wind=FMath::Max(.36f,M.Delay);
        A.Pattern.Reset();
        if (M.Kind==Dash)
        {
            const bool Giant=A.Boss && FrontierMilestone::IsMap(P.Shared->MapId);
            A.Lock=A.Start+Delta.GetSafeNormal2D()*FMath::Min(M.Reach*100.,Range+(Giant?330.:245.));
            if (A.Boss)
            {
                A.Lock.X=FMath::Clamp(A.Lock.X,P.Campaign.Gate.X+(Giant?310.:150.),P.Campaign.Exit.X+(Giant?145.:200.));
                const double Width=Giant && FrontierMissions::Voyage(P.Shared->MapId)?1300.:1800.;
                A.Lock.Y=FMath::Clamp(A.Lock.Y,-Width,Width);
            }
        }
        else if (M.Kind==Blast)
        {
            const FVector Basis=Delta.GetSafeNormal2D();
            Zones(A.Boss?P.Shared->MapId:FrontierEncounters::Shape(A.Id),M.Cells,[&](double Forward,double Right)
            {
                A.Pattern.Add(Player+(Basis*Forward+FVector(-Basis.Y,Basis.X,0)*Right)*M.Width*100.);
            });
        }
        return;
    }
    const bool Investigate=!Seen && !A.Boss && A.Memory>0;
    if (!Seen && A.Boss) return;
    FVector Toward=Delta;
    if (!Seen)
    {
        const FVector Goal=Investigate?A.LastContact:
            A.Home+FVector(170.*FMath::Sin(Timer*.69+A.Id),93.5*FMath::Cos(Timer+A.Sector),0);
        Toward=Goal-A.Feet;
    }
    double Stride=Seen?1.:Investigate?.73:.34;
    if (A.CoverTime>0 && A.Delay>0) Toward=A.Shelter-A.Feet;
    else if (Seen && Range<FMath::Max(94.,M.Reach*(Ranged?48.:70.)))
    {
        A.Heading=FMath::FixedTurn(A.Heading,float(Delta.Rotation().Yaw),Dt*330.f);
        if (!Ranged || A.Boss || A.Delay<.24) return;
        // Alternate flanks after each shot and back off if the player closes in.
        Toward=Side*((A.Step&1)?190.:-190.)-Axis*(Range<410.?245.:0.);
        Stride=.52;
    }
    const double Length=Toward.Size2D();
    if (Length<26) return;
    const double Speed=A.Boss?330.:Levels[A.Id][P.Shared->MapId-1].Speed*100.;
    const auto Direction=Toward.GetSafeNormal2D();
    A.Heading=FMath::FixedTurn(A.Heading,float((Seen?Delta:Direction).Rotation().Yaw),Dt*300.f);
    const double Step=FMath::Min(Length,Speed*Dt*Stride);
    for(double Angle:{0.,55.*A.Lane,-55.*A.Lane,92.*A.Lane})
    {
        const auto Along=Angle==0?Direction:FRotator(0,Angle,0).RotateVector(Direction);
        FVector Next=A.Feet+Along*Step;
        if (A.Boss) Next.X=FMath::Max(P.Campaign.Gate.X+160.,Next.X);
        else if (Next.X>=P.Campaign.Gate.X-65) continue;
        bool Crowded=false;
        if (!A.Boss && (Seen || Investigate))
            for(const FAgent* Candidate:Neighbours)
            {
                const auto& Other=*Candidate;
                if (&A==&Other || !Other.Visible || Other.HP<=0 || FMath::Abs(Other.Feet.Z-Next.Z)>125.) continue;
                const double Gap=FVector::DistSquared2D(Next,Other.Feet);
                if (Gap<99.*99. && Gap<FVector::DistSquared2D(A.Feet,Other.Feet)) {Crowded=true;break;}
            }
        if (Crowded || FrontierArena::Blocked(P,A.Feet+Offset,Next+Offset+Along*38.)) continue;
        if (FrontierArena::Place(P,Next,Next) &&
            (!A.Boss || !FrontierMilestone::IsMap(P.Shared->MapId) || FitsBoss(P,A.Feet,Next)) &&
            (!P.CoopSize() || A.Boss || FrontierArena::Headroom(P,Next,A.Id))) { A.Feet=Next; break; }
    }
}

void FFrontierField::Tick(AFrontierPilot& P,float Seconds)
{
    if (P.Shared->Survival.Active) { TickSurvival(P,FMath::Clamp(Seconds,0.f,.1f)); return; }
    UnlockCoop(P);
    const FVector Here=P.Feet();
    const float Dt=FMath::Min(.1f,Seconds);
    Timer+=Dt;
    Refresh-=Dt;
    const int32 PreviousGoal=Progress;
    if (P.PilotGear->Life>0 && !P.Shared->bCheckpoint && Optional.IsValidIndex(Progress))
    {
        if (P.Shared->MapId==2) Escort(P,Dt);
        const auto Point=Optional.IsValidIndex(Progress)?Optional[Progress]:FVector::ZeroVector;
        const int32 SideCode=Progress<8?FrontierEncounters::SideCodes[P.Shared->MapId-1][Progress]:0;
        if (P.Shared->MapId!=2 && FVector::Dist2D(Here,Point)<250 && FMath::Abs(Here.Z-Point.Z)<115 && (!SideCode || P.Shared->Patrol.Solved(100+Progress)))
        {
            ++Progress;
            P.PlayCue(TEXT("Uplink"));
        }
    }
    if (Progress>PreviousGoal) P.Shared->CompleteGoal(P.ActiveAccount(),100+PreviousGoal);
    // Keep references only for this tick, after Escort can add the ambush.
    // Preserve sequential visibility changes: later agents retain last tick's
    // state until their own turn. Never use the camera to filter attackers.
    TArray<FAgent*,TInlineAllocator<32>> Neighbours;
    const double ReachSq=FMath::Square(FMath::Max(4650.,P.Campaign.Classes[P.RoleIndex].Range*100.+150.));
    for (auto& A:Agents) if (A.Visible) Neighbours.Add(&A);
    for (auto& A:Agents)
    {
        if (A.Boss) A.HP=P.Shared->Duel.HP+P.Shared->Duel.Armor;
        const double DistanceSq=A.HP>0 && !P.Shared->bCheckpoint ? FVector::DistSquared2D(A.Feet,Here):0.;
        const bool Beyond=P.CoopSize() && P.CoopStage()<FrontierCoopStages::Count && A.Home.X>=Lines[P.CoopStage()].Centre.X;
        const bool Show=!Beyond && A.HP>0 && (A.Boss?P.Shared->bCheckpoint:!P.Shared->bCheckpoint && DistanceSq<ReachSq);
        if (Show && !A.Visible) Neighbours.Add(&A);
        if (Show!=A.Visible) Refresh=0;
        A.Visible=Show;
        if (!Show) { A.ThinkDebt=0; continue; }
        A.ThinkDebt+=Dt;
        if (A.ThinkDebt<FrontierTactics::Sleep(DistanceSq,
            A.Action || A.Boss || A.Notice>0 || A.Flash>0 || A.Memory>0)) continue;
        Think(P,A,FMath::Min(A.ThinkDebt,.14f),MakeArrayView(Neighbours));
        A.ThinkDebt=0;
        if (A.Boss)
        {
            const double Width=P.Shared->MapId==2?1020.:1980.;
            A.Feet.X=FMath::Clamp(A.Feet.X,P.Campaign.Gate.X+170.,P.Campaign.Exit.X+145.);
            A.Feet.Y=FMath::Clamp(A.Feet.Y,-Width,Width);
            P.Shared->Duel.X=A.Feet.Y*.01;
            P.Shared->Duel.Z=A.Feet.X*.01;
        }
        if (P.PilotGear->Life<=0 && P.CoopSize()<2) return;
    }
    if (P.Shared->bCheckpoint && P.Shared->Duel.HP<=0) Shots.Reset();
    for (int32 I=Shots.Num()-1;I>=0;--I)
    {
        auto& S=Shots[I];
        // Check the final partial step before expiry. Even if a backstop is
        // crossed on the same frame, an earlier victim intercepts the bolt.
        const float Travel=FMath::Min(Dt,S.Left);
        const FVector Step=S.Velocity*Travel;
        const FVector End=S.Position+Step;
        S.Left-=Travel;
        FHitResult Cover;
        const bool Wall=P.GetWorld()->LineTraceSingleByChannel(Cover,S.Position,End,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(EncounterProjectile),false,&P));
        int32 Victim=INDEX_NONE;
        double First=Wall?Cover.Time:2.;
        for (int32 Slot=0; Slot<FMath::Max(1,P.CoopSize()); ++Slot)
        {
            if (Slot ? !P.CoopAllyAlive(Slot) : P.PilotGear->Life<=0) continue;
            const FVector Centre=(Slot?P.CoopAllyFeet(Slot):Here)+FVector(0,0,106);
            const double Along=FrontierArena::Entry(S.Position,Step,Centre);
            if (Along<0. || Along>=First || FrontierArena::Blocked(P,S.Position,Centre)) continue;
            First=Along;
            Victim=Slot;
        }
        // A fan of heavy rounds is one attack per recipient. At point-blank
        // range several of the nine lanes can cross the same pilot, including
        // across frames. Keep a mask on the remaining rounds of that fan only.
        if (Victim!=INDEX_NONE && S.Salvo)
        {
            const uint8 SeatBit=uint8(1u<<Victim);
            if (S.Struck&SeatBit) { Shots.RemoveAtSwap(I); continue; }
            for (auto& Round:Shots)
                if (Round.Salvo==S.Salvo) Round.Struck|=SeatBit;
        }
        if (Victim>0)
        {
            P.CoopAllyDamage(Victim,S.Damage);
            Shots.RemoveAtSwap(I);
        }
        else if (Victim==0)
        {
            const float Before=P.PilotGear->Life;
            Damage(P,S.Damage);
            if(P.PilotGear->Life<Before)P.Shared->WorldFx.ArmorHit(P,Here+FVector(0,0,106)-S.Velocity,Before-P.PilotGear->Life);
            Shots.RemoveAtSwap(I);
            if (P.PilotGear->Life<=0 && P.CoopSize()<2) return;
        }
        else if (Wall || S.Left<=0.f) Shots.RemoveAtSwap(I);
        else S.Position=End;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierProjectileSweep,"Frontier.Data.ProjectileSweep",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierProjectileSweep::RunTest(const FString&)
{
    using FrontierArena::Entry;
    const FVector Origin=FVector::ZeroVector, Step(200,0,0);
    TestEqual(TEXT("Spawn inside"),Entry(Origin,Step,Origin),0.);
    TestEqual(TEXT("Wrong direction"),Entry(Origin,Step,FVector(-100,0,0)),-1.);
    TestEqual(TEXT("Near miss"),Entry(Origin,Step,FVector(100,67.1,0)),-1.);
    TestEqual(TEXT("Tangent"),Entry(Origin,Step,FVector(100,67,0)),.5);
    TestEqual(TEXT("End included"),Entry(Origin,Step,FVector(267,0,0)),1.);
    TestTrue(TEXT("Direct before glancing"),Entry(Origin,Step,FVector(120,0,0))<Entry(Origin,Step,FVector(100,66,0)));
    for (const int32 FPS:{10,15,30,60,90,120,144})
    {
        // The last 4 cm of flight contain the first contact.
        double Distance=0.,Hit=-1.;
        while (Distance<500.)
        {
            const double N=FMath::Min(500.-Distance,1300./FPS);
            const double T=Entry(FVector(Distance,0,0),FVector(N,0,0),FVector(563,0,0));
            if (T>=0.) { Hit=Distance+T*N; break; }
            Distance+=N;
        }
        TestTrue(TEXT("Same impact regardless of FPS"),FMath::IsNearlyEqual(Hit,496.,.0001));
    }
    return !HasAnyErrors();
}
#endif

void FFrontierField::Present(AFrontierPilot& P)
{
    if (!P.HasMissionView()) return;
    if (P.Shared->Survival.Active) P.Shared->Survival.AnimateRifts();
    if(Freight && Freight->Installed)
    {
        const bool Show=P.Shared->MapId==2 && !P.Shared->bCheckpoint && FMath::Abs(Depth*100.-P.Feet().X)<7200;
        Freight->Present(FrontierArena::CargoRoute(),Depth,Progress,Timer,Show);
        if(!Freight->Installed)
        {
            Refresh=0;
            if(Progress==1)SideEquipment=INDEX_NONE;
        }
    }
    PresentSide(P);
    if (Refresh<=0) { Render(P); Refresh=P.Preferences->Quality==0?.055f:.03f; }
}

void FFrontierField::Draw(AFrontierPilot& P,AFrontierHUD& Hud) const
{
    const FLinearColor Red(1,.085f,.024f),Gold(1,.59f,.04f);
    if (P.CoopSize() && P.CoopStage()<FrontierCoopStages::Count)
    {
        const auto& Line=Lines[P.CoopStage()];
        const FVector Here=P.Feet();
        for (int32 Id:Line.Squad.Post)
        {
            if (!Agents.IsValidIndex(Id)) continue;
            const auto& Member=Agents[Id];
            if (!Member.Visible || Member.HP<=0) continue;
            const auto Mark=Member.Feet+FVector(0,0,8);
            Hud.Arc(Mark,Member.Captain?117:88,0,2*PI,Member.Captain?Gold:Red);
            if (Member.Captain) Hud.Arc(Mark,102,0,2*PI,Gold);
        }
        FVector Goal;
        if (CoopTarget(P,Goal) && FVector::Dist2D(Goal,Here)>420.)
        {
            const auto Along=(Goal-Here).GetSafeNormal2D(),Right=FVector::CrossProduct(Along,FVector::UpVector);
            const auto Tip=Here+Along*175.+FVector(0,0,19);
            for (int32 S : {1,-1}) Hud.GroundLine(Tip,Tip-Along*46.+Right*S*32.,Red,4);
        }
    }
    if (!P.Shared->bCheckpoint && Optional.IsValidIndex(Progress))
    {
        const FVector Here=P.Feet(),Goal=Optional[Progress];
        Hud.Arc(Goal+FVector(0,0,9),119,0,2*PI,Gold);
        if (FVector::Dist2D(Goal,Here)>550.)
        {
            const FVector Along=(Goal-Here).GetSafeNormal2D();
            const auto Right=FVector::CrossProduct(Along,FVector::UpVector);
            const auto Tip=Here+Along*237.+FVector(0,0,19);
            for (int32 S:{1,-1}) Hud.GroundLine(Tip,Tip-Along*46.+Right*S*32.,Gold,3);
        }
    }
    // A dodgeable projectile keeps a compact core at its simulated position.
    // Do not turn fast rounds into metre-long streaks.
    for (const auto& Shot:Shots)
    {
        const FVector Axis=Shot.Velocity.GetSafeNormal();
        Hud.GroundLine(Shot.Position,Shot.Position-Axis*11.,Red,6);
        Hud.GroundLine(Shot.Position,Shot.Position-Axis*5.,FLinearColor(1.f,.82f,.34f),3);
    }
    for (const auto& A:Agents)
    {
        if (!A.Visible || !A.Action || A.HP<=0) continue;
        using namespace FrontierEncounters;
        const auto& M=A.Move;
        const auto Tint=A.Wind<.24f?FLinearColor(1,.74f,.17f):Red;
        const FVector Up(0,0,15);
        const auto Aim=(A.Lock-A.Start).GetSafeNormal2D();
        if(P.Shared->Survival.Active)
        {
            // Short directional warning at the attacker's feet. A large
            // campaign cone per attacker would obscure the pilot in a swarm.
            const double Progression=FMath::Clamp(1.-A.Wind/FMath::Max(M.Delay,.01f),0.,1.);
            const double Angle=FMath::Atan2(Aim.Y,Aim.X);
            const double Half=.45+.45*Progression;
            FVector Last=A.Feet+Up+FVector(FMath::Cos(Angle-Half),FMath::Sin(Angle-Half),0)*79.;
            for(int32 Edge=1;Edge<=7;++Edge)
            {
                const double Theta=Angle-Half+2.*Half*Edge/7.;
                const FVector Rim=A.Feet+Up+FVector(FMath::Cos(Theta),FMath::Sin(Theta),0)*79.;
                Hud.GroundLine(Last,Rim,Tint,3);
                Last=Rim;
            }
            continue;
        }
        const double Radius=FMath::Max(85.f,M.Width*100.f)*(!M.Cells && A.Repeat>0 && (A.Boss?P.Shared->MapId==6:A.Id==17)?1.77f:1.f);
        if (M.Kind==Blast)
        {
            for (const auto& Mark:A.Pattern) Hud.Arc(Mark+Up,Radius,0,2*PI,Tint);
        }
        else if (M.Kind==Shot)
        {
            for(int32 I=0;I<FMath::Min(16,M.Count);++I)
            {
                const auto Path=Aim.RotateAngleAxis((I-(M.Count-1)*.5)*M.Width,FVector::UpVector);
                Hud.GroundLine(A.Start+Up,A.Start+Up+Path*M.Reach*100.,Tint,1.3f);
            }
        }
        else if (M.Kind==Dash)
        {
            const FVector Side=FVector::CrossProduct(Aim,FVector::UpVector)*Radius;
            for (int32 S:{-1,1}) Hud.GroundLine(A.Start+Up+Side*S,A.Lock+Up+Side*S,Tint,3);
        }
        else
        {
            const double Half=M.Kind==Cut?FMath::DegreesToRadians(M.Width):PI;
            const double Axis=FMath::Atan2(Aim.Y,Aim.X);
            Hud.Arc(A.Start+Up,M.Reach*100.,Axis-Half,2*Half,Tint);
            if (M.Kind==Cut) for(int32 S:{-1,1}) Hud.GroundLine(A.Start+Up,A.Start+Up+Aim.RotateAngleAxis(S*M.Width,FVector::UpVector)*M.Reach*100.,Tint);
        }
    }
}

void FFrontierField::Render(AFrontierPilot& P)
{
    const FFrontierFrustum Frustum(*P.View);
    // The convoy and emergency silhouettes share material batches.
    TArray<FTransform> Instances[10];
    for (auto& A:Agents)
    {
        // Off-screen telegraphs still update in Think/Draw, but the attacker
        // itself has no visible pixels and casts no mobile shadow.
        const float Bounds=A.Boss?FrontierBalance::BossHeight(P.Shared->MapId):0.f;
        if (!A.Visible || A.HP<=0 || ((PLATFORM_ANDROID || (!A.Boss && !A.Action)) && Frustum.Outside(A.Feet,Bounds)))
        {
            A.Figure.Hide(Timer,A.HP<=0 && !Frustum.Outside(A.Feet,Bounds));
            continue;
        }
        const int32 Rank=FrontierEncounters::Species[A.Id].Rank;
        const float Height=A.Boss?Bounds:A.Id==12?82.f:A.Id==23?115.f:134.f+Rank*30.f;
        const float Warn=A.Action?1.f-A.Wind/FMath::Max(.36f,A.Move.Delay):0.f;
        if(A.Figure.Draw(P,A.Boss?FrontierMissions::BossPage(P.Shared->MapId):A.RecordId(),A.Feet,A.Heading,Timer,Height,
                         Warn,A.Kick/.265f,A.Flash/.1f,FrontierTactics::UpdateInterval(
                             FVector::DistSquared2D(A.Feet,P.Feet()),A.Boss,A.Action || A.Kick>0,A.Flash>0)))continue;
        // A missing cooked asset must not leave the player fighting invisible enemies.
        const float Size=A.Boss?1.98f*FrontierBalance::BossScale(P.Shared->MapId):.87f+.09f*Rank;
        const float Swing=FMath::Sin(Timer*7+A.Id);
        const float Sway=FMath::Sin(Timer*3+A.Id);
        const FQuat Axis=FRotator(0,A.Heading,0).Quaternion();
        auto Piece=[&](int32 Layer,FVector At,FVector Dims,FRotator Twist=FRotator::ZeroRotator)
        {
            if (A.Flash>0 && Layer!=3) Layer=9;
            Instances[Layer].Add(FTransform(Axis*Twist.Quaternion(),A.Feet+Axis.RotateVector(At*Size),Dims*(.01*Size)));
        };
        const int32 Accent=A.Boss?8:Rank>=2?9:Rank==1?2:1;
        const int32 Eye=A.Action?3:7;
        if (A.Id>=19)
        {
            const bool Flying=A.Id==21 || A.Id==22;
            const double Lift=Flying?32+Sway*12:3*Sway;
            Piece(0,{0,0,96+Lift},{77,82,80});
            Piece(Accent,{15,0,121+Lift},{69,102,37},FRotator(-9,0,0));
            Piece(0,{15,0,151+Lift},{46,60,32});
            Piece(Eye,{40,0,152+Lift},{12,53,11});
            Piece(2,{40,0,97+Lift},{10,44,27});
            Piece(3,{46,0,98+Lift},{8,10,16});
            for (int32 Side:{-1,1})
            {
                const double Y=Side*54.;
                Piece(Accent,{0,Y,124+Lift},{65,31,45},FRotator(0,0,Side*12.));
                Piece(0,{20,Y,93+Lift},{87,22,22});
                Piece(1,{54,Y,93+Lift},{25,28,28});
                Piece(Eye,{67,Y,93+Lift},{6,19,19});
                if (Flying)
                {
                    Piece(0,{0,Y*1.6,119+Lift},{20,76,15});
                    Piece(7,{0,Y*1.9,104+Lift},{25,27,19});
                }
                else
                {
                    Piece(0,{Side*Swing*11,Y*.45,43},{31,31,70},FRotator(Side*Swing*14,0,0));
                    Piece(Accent,{13+Side*Swing*16,Y*.45,13},{51,36,23});
                }
                if (A.Id==19 || A.Id==24 || A.Boss)
                    Piece(Accent,{-21,Y*.93,156+Lift},{54,32,63},FRotator(23,0,0));
                if (A.Boss)
                {
                    Piece(0,{0,Y*1.37,110},{55,25,97},FRotator(0,0,Side*15.));
                    Piece(Eye,{30,Y*1.37,112},{9,11,74});
                }
            }
        }
        else
        {
            const double Rise=3*Sway;
            Piece(4,{-22,0,82+Rise},{149,88,84},FRotator(-7,0,0));
            Piece(5,{5,0,108+Rise},{89,107,81},FRotator(8,0,0));
            Piece(6,{55,0,101+Rise},{64,68,61});
            Piece(4,{67,0,82+Rise},{51,57,31});
            const int32 Pairs=2+A.Id%3;
            for (int32 Side:{-1,1})
            {
                Piece(Eye,{76,Side*22.,107+Rise},{19,16,11});
                Piece(6,{80,Side*30.,78+Rise},{17,15,51},FRotator(-23,0,0));
                for (int32 J=0;J<Pairs;++J)
                {
                    const double X=35.-J*98./(Pairs-1), Bend=Swing*Side*(J%2?-1:1);
                    Piece(5,{X,Side*53.,78+Rise},{26,75,27},FRotator(0,Bend*15,Side*23.));
                    Piece(4,{X+Bend*9,Side*79.,48+Rise},{25,21,106},FRotator(Bend*16,0,Side*11.));
                }
                if (A.Id==18 || A.Id==9 || A.Id==11 || A.Boss)
                    Piece(5,{-19,Side*90.,129+Rise},{72,139,14},FRotator(-11,0,Side*(24+Swing*12)));
            }
            for (int32 J=0;J<3+Rank;++J)
                Piece(A.Boss?8:6,{15.-J*19,0,145.+Rise-J*4},{15,15,44.+5*(A.Id%4)},FRotator(-28,0,0));
        }
    }
    if ((!Freight || !Freight->Installed) && P.Shared->MapId==2 && !P.Shared->bCheckpoint && FMath::Abs(Depth*100.-P.Feet().X)<7200)
    {
        const auto Origin=FrontierArena::Road(Depth);
        const FQuat Rotation=(FrontierArena::Road(Depth+1.44)-FrontierArena::Road(Depth-.81)).Rotation().Quaternion();
        auto Truck=[&](int32 Layer,FVector At,FVector Dims,FRotator Tilt=FRotator::ZeroRotator)
        {
            Instances[Layer].Add(FTransform(Rotation*Tilt.Quaternion(),Origin+Rotation.RotateVector(At),Dims*.01));
        };
        Truck(0,{0,0,55},{405,182,58});
        Truck(1,{113,0,114},{152,182,115});
        Truck(0,{163,0,137},{65,189,43},FRotator(12,0,0));
        Truck(8,{-75,0,127},{200,174,107});
        for (int32 S:{-1,1})
        {
            Truck(2,{-80.,S*88.,126},{182,6,16});
            Truck(7,{190,S*61.,81},{9,47,19});
            Truck(3,{-200.,S*64.,77},{9,25,24});
            for(int32 N:{-122,-43,116})
            {
                Truck(4,{double(N),S*94.,34},{73,37,73},FRotator(Depth*194.,0,0));
                Truck(1,{double(N),S*112.,34},{29,9,29},FRotator(Depth*194.,0,0));
            }
        }
        Truck((Progress==1 || Progress==3) && FMath::Sin(12*Timer)>0?3:7,{97,0,178},{18,96,11});
    }
    for (int32 I=0;I<Batches.Num();++I)
    {
        auto* Part=Batches[I].Get();
        if (!Part) continue;
        auto& List=Instances[I];
        if (Part->GetInstanceCount()==List.Num())
        {
            if (List.Num()) Part->BatchUpdateInstancesTransforms(0,List,true,true,true);
        }
        else
        {
            Part->ClearInstances();
            if (List.Num()) Part->AddInstances(List,false,true,false);
        }
    }
}
