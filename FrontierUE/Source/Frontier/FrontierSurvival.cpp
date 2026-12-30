#include "FrontierSurvival.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierRecycle.h"
#include "FrontierMenuSave.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

FVector FFrontierSurvival::Point(int32 Index)
{
    return Centre()+FVector((Index%Width-Width/2)*Step,(Index/Width-Height/2)*Step,0.);
}

int32 FFrontierSurvival::IndexAt(const FVector& At)
{
    const FVector Offset=(At-Centre())/Step;
    return FMath::Clamp(FMath::RoundToInt32(Offset.X)+Width/2,0,Width-1)+
        Width*FMath::Clamp(FMath::RoundToInt32(Offset.Y)+Height/2,0,Height-1);
}

int32 FFrontierSurvival::Nearest(const FVector& At) const
{
    const int32 Current=IndexAt(At);
    if(Open[Current]) return Current;
    // A dodge or knockback may finish closer to a pillar than a navigation cell.
    double Best=DBL_MAX;
    int32 Found=INDEX_NONE;
    for(int32 I=0;I<Cells;++I) if(Open[I])
    {
        const double D=FVector::DistSquared2D(Point(I),At);
        if(D<Best) { Best=D; Found=I; }
    }
    return Found;
}

void FFrontierSurvival::Track(const FVector& At)
{
    const int32 Destination=Nearest(At);
    if(Destination==INDEX_NONE || Goal==Destination) return;
    Goal=Destination;
    for(int32& Link:Next) Link=INDEX_NONE;
    int32 Queue[Cells],Head=0,Tail=0;
    Next[Goal]=Goal;
    Queue[Tail++]=Goal;
    const int32 DX[]={1,-1,0,0,1,-1,1,-1};
    const int32 DY[]={0,0,1,-1,1,1,-1,-1};
    while(Head<Tail)
    {
        const int32 Key=Queue[Head++];
        for(int32 N=0;N<8;++N)
        {
            const int32 X=Key%Width+DX[N],Y=Key/Width+DY[N];
            if(X<0 || Y<0 || X>=Width || Y>=Height) continue;
            const int32 I=Y*Width+X;
            if(!Open[I] || Next[I]!=INDEX_NONE)continue;
            if(N>=4 && (!Open[Key+DX[N]] || !Open[Key+DY[N]*Width]))continue;
            Next[I]=Key;
            Queue[Tail++]=I;
        }
    }
}

bool FFrontierSurvival::Build(AFrontierPilot& Pilot)
{
    auto* World=Pilot.GetWorld();
    auto* Boundary=World->SpawnActor<AActor>();
    if(!Boundary)return false;
    auto* Root=NewObject<USceneComponent>(Boundary);
    Boundary->SetRootComponent(Root);
    Root->RegisterComponent();
    // Field walls occupy the same plane as the amber light curtain. Mounted
    // to the world, not the player, so sweeps and the Titan rush respect them.
    for(int32 Sign:{-1,1}) for(bool Side:{false,true})
    {
        auto* Wall=NewObject<UBoxComponent>(Boundary);
        Wall->SetupAttachment(Root);
        Wall->SetRelativeLocation(Centre()+FVector(Side?0.:1160.*Sign,Side?1080.*Sign:0.,485.));
        Wall->SetBoxExtent(Side?FVector(1180,12,515):FVector(12,1100,515));
        Wall->SetCollisionProfileName(TEXT("BlockAll"));
        Wall->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
        Wall->SetGenerateOverlapEvents(false);
        Wall->SetCanEverAffectNavigation(false);
        Wall->RegisterComponent();
    }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ContainmentFloor),false,&Pilot);
    for(int32 I=0;I<Cells;++I)
    {
        const FVector Floor=Point(I);
        Open[I]=!World->OverlapBlockingTestByChannel(Floor+FVector(0,0,88),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(52.f,78.f),Query) &&
            World->LineTraceTestByChannel(Floor+FVector(0,0,22),Floor-FVector(0,0,32),ECC_Visibility,Query);
    }
    if(!Open[IndexAt(Centre())]) return false;
    Track(Centre());
    // Isolated corner pockets behind the curved wall cannot be spawn or chase targets.
    for(int32 I=0;I<Cells;++I)
    {
        if(Next[I]==INDEX_NONE)Open[I]=false;
        else if(I%Width==0 || I%Width==Width-1 || I<Width || I>=Cells-Width) Portals.Add(I);
    }
    return Portals.Num()>=12;
}

// Depth-tested geometry keeps the containment field behind pillars in both
// shoulder views. Two draw calls cover all rails, emitters and spawn discharges.
void FFrontierSurvival::InstallLightCurtain(AFrontierPilot& Pilot,UStaticMesh* Box)
{
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    if(!Glow || !Box)return;
    auto MakeBatch=[&](FLinearColor Shade)
    {
        auto* Mesh=NewObject<UInstancedStaticMeshComponent>(&Pilot);
        Mesh->SetStaticMesh(Box);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCastShadow(false);
        Mesh->SetCanEverAffectNavigation(false);
        auto* Hue=UMaterialInstanceDynamic::Create(Glow,Mesh);
        Hue->SetVectorParameterValue(TEXT("Color"),Shade);
        Mesh->SetMaterial(0,Hue);
        Mesh->RegisterComponent();
        return Mesh;
    };
    auto* Rails=MakeBatch(FLinearColor(1.75f,.30f,.025f));
    TArray<FTransform> Frames;
    for(int32 Sign:{-1,1})for(bool Side:{false,true})
    {
        const auto Wall=Centre()+FVector(Side?0.:1148.*Sign,Side?1068.*Sign:0.,0.);
        const auto Axis=Side?FVector(1,0,0):FVector(0,1,0);
        const double WidthCm=Side?2296.:2136.;
        const FRotator Facing(0,Side?0.:90.,0);
        for(double Level:{7.,19.,97.,180.})
        {
            const double Gauge=Level==7.?.062:.012;
            Frames.Emplace(Facing,Wall+FVector(0,0,Level),FVector(WidthCm*.01,.03,Gauge));
        }
        for(int32 Block=0;Block<=16;++Block)
        {
            const FVector Emitter=Wall+Axis*WidthCm*(Block/16.-.5);
            Frames.Emplace(Facing,Emitter+FVector(0,0,14),FVector(.045,.15,.28));
            if(Block%4==0)
            {
                Frames.Emplace(Facing,Emitter+FVector(0,0,95),FVector(.02,.02,1.9));
                for(int32 Tip:{-1,1})
                    Frames.Emplace(Facing,Emitter+Axis*Tip*9.+FVector(0,0,172),FVector(.16,.05,.05));
            }
        }
    }
    Rails->AddInstances(Frames,false,true,false);
    Rifts=MakeBatch(FLinearColor(.07f,1.7f,2.1f));
    AnimateRifts();
}

void FFrontierSurvival::AnimateRifts()
{
    auto* Mesh=Rifts.Get();
    if(!Mesh || Age-LastRibbon<.045f)return;
    LastRibbon=Age;
    TArray<FTransform> Sheet;
    Sheet.Reserve(80);
    for(const auto& Spark:Sparks)
    {
        const float T=FMath::Clamp((Age-Spark.Time)/.5f,0.f,1.f);
        if(T>=1.f)continue;
        for(int32 I=0;I<12;++I)
        {
            const double Spin=I*30.+52.*T;
            const auto Axis=FRotator(0,Spin,0).Vector();
            const auto At=Spark.At+Axis*(32.+T*61.)+FVector(0,0,5.+75.*T*T);
            Sheet.Emplace(FRotator(0,Spin+90.,0),At,FVector(.21+.21*T,.043*(1.-T),.052));
            if(I%2==0)
                Sheet.Emplace(FRotator(0,Spin,0),At+FVector(0,0,67.+43.*T),
                    FVector(.033,.033,(1.-T)*1.3));
        }
    }
    if(Mesh->GetInstanceCount()!=Sheet.Num())
    {
        Mesh->ClearInstances();
        if(!Sheet.IsEmpty()) Mesh->AddInstances(Sheet,false,true,false);
    }
    else if(!Sheet.IsEmpty()) Mesh->BatchUpdateInstancesTransforms(0,Sheet,true,true,true);
}

void FFrontierField::StartSurvival(AFrontierPilot& P)
{
    auto& S=P.Shared->Survival;
    P.Shared->WorldFx.PrepareObjects(P);
    if(!S.Build(P))
    {
        P.LoadError=TEXT("Arena 19: inaccessible containment floor");
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_SURVIVAL FAIL arena portals=%d goal=%d"),S.Portals.Num(),S.Goal);
        return;
    }
    // A fixed skin per slot lets FFrontierCreature retain its GPU resources across waves.
    constexpr int32 Mix[]={1,5,8,24,9,15,16,25,18,3,13,6,9,5,8,0,25,1};
    static_assert(UE_ARRAY_COUNT(Mix)==FFrontierSurvival::PoolSize);
    if(P.HasMissionView()) S.InstallLightCurtain(P,P.Cube.Get());
    Agents.SetNum(FFrontierSurvival::PoolSize);
    for(int32 I=0;I<Agents.Num();++I)
    {
        Agents[I].Id=Mix[I];
        Agents[I].Skin=FrontierEncounters::VariantId(Mix[I],I);
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_SURVIVAL ready role=%d portals=%d pool=%d"),P.RoleIndex,S.Portals.Num(),Agents.Num());
}

bool FFrontierField::SpawnSurvivorFoe(AFrontierPilot& P)
{
    auto& S=P.Shared->Survival;
    const FVector Here=P.Feet();
    for(int32 I=0;I<Agents.Num();++I)
    {
        const int32 Index=(S.Slot+I)%Agents.Num();
        auto& A=Agents[Index];
        if(A.HP>0 || A.RecycleAt>Timer)continue;
        // Golden-angle perimeter stride, then prefer an unoccupied pad far from the pilot.
        const int32 First=(S.Portal+FMath::RoundToInt(.382f*S.Portals.Num()))%S.Portals.Num();
        int32 Pick=INDEX_NONE;
        double Best=0.;
        for(int32 N=0;N<S.Portals.Num();++N)
        {
            const int32 Pad=(First+N)%S.Portals.Num();
            const auto Place=S.Point(S.Portals[Pad]);
            double Clear=FVector::DistSquared2D(Place,Here);
            if(Clear<650.*650.)continue;
            for(const auto& Other:Agents)if(Other.HP>0)
                Clear=FMath::Min(Clear,12.*FVector::DistSquared2D(Place,Other.Feet));
            if(Clear>Best) {Best=Clear;Pick=Pad;}
            if(Clear>=750.*750.) break;
        }
        if(Pick==INDEX_NONE)return false;
        S.Portal=Pick;
        S.Slot=(Index+1)%Agents.Num();
        A.Home=A.Feet=S.Point(S.Portals[Pick]);
        S.Sparks[S.Spawned%4]={A.Feet,S.Age};
        const int32 Rank=FrontierEncounters::Species[A.Id].Rank;
        A.Disengage={};
        A.SpawnHP=A.HP=(Rank?105.f:56.f)*S.Strength();
        A.SurvivalScale=A.HP/FrontierEncounters::Levels[A.Id][P.Shared->MapId-1].Integrity;
        A.Move={FrontierEncounters::Cut,Rank?1.95f:1.6f,Rank?65.f:52.f,1,Rank?.52f:.38f,
                (Rank?10.f:6.f)*(1.f+.067f*S.Round),0.f,Rank?1.28f:1.06f,0,0};
        A.HitAt=-100.f;
        A.ThinkDebt=0;
        A.RecycleAt=0;
        A.Wind=A.Delay=A.Kick=A.Flash=0;
        A.Heading=(Here-A.Feet).Rotation().Yaw;
        A.Action=false;
        A.Visible=true;
        A.Memory=1;
        ++S.Spawned;
        Refresh=0;
        return true;
    }
    return false;
}

void FFrontierField::Pursue(AFrontierPilot& P,FAgent& A,float Dt)
{
    const auto& S=P.Shared->Survival;
    auto* World=P.GetWorld();
    const auto Here=P.Feet(),Up=FVector(0,0,85);
    const auto Toward=(Here-A.Feet).GetSafeNormal2D();
    const double Range=FVector::Dist2D(A.Feet,Here);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ContainmentChase),false,&P);
    A.Delay=FMath::Max(0.f,A.Delay-Dt);
    A.Flash=FMath::Max(0.f,A.Flash-Dt);
    A.Kick=FMath::Max(0.f,A.Kick-Dt);
    // Refresh pursuit line of sight at 8 Hz and always recheck contact at impact.
    A.ThinkDebt-=Dt;
    if(A.ThinkDebt<=0.f)
    {
        A.Lane=World->LineTraceTestByChannel(A.Feet+Up,Here+Up,ECC_Visibility,Query)?0:1;
        // A ray may fit in the gap between a column and the curtain even
        // where a body cannot. Use the same clearance as the approach field.
        // Leave the last step free so a player hugging cover is still reachable.
        const auto Route=Here-A.Feet;
        const int32 Count=FMath::CeilToInt32(FMath::Max(FMath::Abs(Route.X),FMath::Abs(Route.Y))/32.);
        for(int32 I=1;A.Lane && I<Count-1;++I)
            if(!S.Open[S.IndexAt(A.Feet+Route*(double(I)/Count))]) A.Lane=0;
        A.ThinkDebt=.115f+.005f*(A.Id%5);
    }
    const int32 Cell=S.Nearest(A.Feet);
    const int32 Next=Cell==INDEX_NONE?INDEX_NONE:S.Next[Cell];
    FVector Way=Here;
    if(!A.Lane && Next!=INDEX_NONE && Next!=Cell) Way=S.Point(Next);
    const auto Desired=(Way-A.Feet).GetSafeNormal2D();
    FVector Push=FVector::ZeroVector;
    for(const auto& Other:Agents)
    {
        if(&Other==&A || Other.HP<=0)continue;
        const double D2=FVector::DistSquared2D(Other.Feet,A.Feet);
        if(D2<=1. || D2>12100.) continue;
        Push+=(A.Feet-Other.Feet)*(1./FMath::Sqrt(D2)-1./110.);
    }
    // The pilot may stand on the 125 cm shield. A grounded target there
    // can be struck over its lip. The same shield still blocks a low attack
    // across the floor, and a jump remains a legitimate dodge.
    const double Rise=Here.Z-A.Feet.Z;
    const bool Close=Range<100.*A.Move.Reach && FMath::Abs(Rise)<142.;
    const bool Perched=Close && Rise>88. &&
        World->LineTraceTestByChannel(Here+FVector(0,0,6),Here-FVector(0,0,12),ECC_Visibility,Query);
    const FVector Claw=A.Feet+FVector(0,0,Perched?133.:85.);
    const FVector Body=Here+FVector(0,0,Perched?44.:85.);
    const bool InReach=Close && (Perched || A.Lane);
    if(!A.Action && A.Delay<=0.f && InReach)
    {
        A.Action=true;
        A.Wind=A.Move.Delay;
        A.Lock=Here;
        A.Start=A.Feet;
    }
    if(A.Action)
    {
        A.Wind-=Dt;
        if(A.Wind<=0)
        {
            A.Action=false;
            A.Kick=.265f;
            A.Delay=A.Move.Interval;
            const double Dot=FVector::DotProduct((A.Lock-A.Start).GetSafeNormal2D(),Toward);
            if(InReach && (Dot>=FMath::Cos(FMath::DegreesToRadians(A.Move.Width)) || Range<65.) &&
                !World->LineTraceTestByChannel(Claw,Body,ECC_Visibility,Query))
            {
                const float Before=P.PilotGear->Life;
                Damage(P,A.Move.Power);
                if(P.PilotGear->Life<Before)
                    P.Shared->WorldFx.ArmorHit(P,A.Feet+Up,Before-P.PilotGear->Life);
            }
        }
        else A.Heading=(A.Lock-A.Start).Rotation().Yaw;
    }
    if(!A.Action) A.Heading=(InReach?Toward:Desired).Rotation().Yaw;
    // Wind-up is a short commitment, never a retreat. All out-of-range foes move,
    // including behind the camera, mid-cooldown and while the pilot is jumping.
    const int32 Rank=FrontierEncounters::Species[A.Id].Rank;
    const double Speed=FMath::Min(620.,(Rank?264.:316.)+9.*(A.Id%5)+8.*S.Round);
    const double Standoff=Rank?136.:119.;
    const double Advance=((Range<Standoff && A.Lane) || Perched)?0.:1.;
    const auto Direction=(Desired*Advance+Push.GetClampedToMaxSize2D(Advance>0?.76:1.)).GetClampedToMaxSize2D(1.);
    const double Travel=Speed*(A.Action?.32:1.)*Dt;
    auto Destination=A.Feet+Direction*Travel;
    if(InReach && !Perched)
    {
        // The player is not a physics collider for these pooled bodies. Keep
        // their feet out of the pilot while neighbours fan out around the ring.
        const auto Radial=(Destination-Here).GetSafeNormal2D();
        if(!Radial.IsNearlyZero() && FVector::DistSquared2D(Destination,Here)<FMath::Square(Standoff))
        {
            const FVector Rim(Here.X+Radial.X*Standoff,Here.Y+Radial.Y*Standoff,A.Feet.Z);
            Destination=A.Feet+(Rim-A.Feet).GetClampedToMaxSize2D(Travel);
        }
    }
    const int32 Candidate=S.IndexAt(Destination);
    if(S.Open[Candidate] && FMath::Abs(Destination.X-2600.)<1088. && FMath::Abs(Destination.Y)<1008.)
    {
        A.Feet=Destination;
    }
    else if(Next!=INDEX_NONE)
    {
        // Knockbacks can put the centre between nav cells. Recentre before turning.
        const auto Point=S.Point(S.Open[S.IndexAt(A.Feet)]?Next:Cell);
        const auto Step=(Point-A.Feet).GetClampedToMaxSize2D(Travel);
        if(!World->LineTraceTestByChannel(A.Feet+Up,A.Feet+Step+Up,ECC_Visibility,Query))
            A.Feet+=Step;
    }
}

void FFrontierField::TickSurvival(AFrontierPilot& P,float Dt)
{
    auto& S=P.Shared->Survival;
    if(!S.Active || !P.HasMissionAuthority() || !P.IsMissionRoleValid() || P.PilotGear->Life<=0 || Dt<=0 ||
        P.Deck.bOpen || P.Deck.bPaused || P.Deck.bTravel || P.CoopSize()) return;
    Timer+=Dt;
    S.Age+=Dt;
    Refresh-=Dt;
    if(S.Countdown>0)
    {
        S.Countdown=FMath::Max(0.f,S.Countdown-Dt);
        if(S.Countdown<=0) P.PlayCue(TEXT("Wave"));
        else return;
    }
    if(S.Left()==0)
    {
        if(S.Wave()==FFrontierSurvival::WavesPerStage)
        {
            // Recoverable save failure: freeze at the boundary, retry the same
            // receipt. Never spawn the next stage with an unpaid previous stage.
            S.RetryIn-=Dt;
            if(S.RetryIn>0.f)return;
            int32 FirstItem=P.Career->GetItems().Num();
            auto Claim=P.Career->SettleSurvival(P.SoloRunId,P.RoleIndex,S.Stage());
            if(Claim==FrontierPersonalLoot::EClaim::Failed && P.Career->IsReadOnly() && !P.Career->IsTransientCareer())
            {
                // A delayed co-op receipt may have advanced the same account's revision.
                // Never rebind an active run to a different owner or roll back a save.
                auto* Member=P.Shared->Member(1);
                auto* Latest=UFrontierCareer::Read();
                if(Member && Latest && !Latest->IsReadOnly() && Latest->OwnerId()==Member->BoundProfile &&
                    Latest->CurrentRevision()>P.Career->CurrentRevision())
                {
                    P.Career=Latest;
                    Member->Recipient=Latest;
                    FirstItem=Latest->GetItems().Num();
                    Claim=Latest->SettleSurvival(P.SoloRunId,P.RoleIndex,S.Stage());
                }
            }
            if(Claim==FrontierPersonalLoot::EClaim::Failed)
            {
                S.SavePending=true;
                S.RetryIn=2.f;
                return;
            }
            S.SavePending=false;
            S.Paid=S.Stage();
            S.GrantedItem.Empty();
            if(Claim==FrontierPersonalLoot::EClaim::Granted)
            {
                auto& Summary=P.Shared->Debrief;
                Summary.Claim=Claim;
                Summary.BindLoot(*P.Career,P.RoleIndex,FirstItem,true);
                const auto& Items=P.Career->GetItems();
                const bool English=P.Preferences->bEnglish;
                for(int32 I=FirstItem;I<Items.Num();++I)
                {
                    if(!S.GrantedItem.IsEmpty()) S.GrantedItem+=TEXT(" + ");
                    S.GrantedItem+=Items[I].Label(English);
                }
                if(Items.IsValidIndex(FirstItem))
                    S.GrantedItem+=TEXT("   ·   ")+Items[FirstItem].Rarity(English);
                if(const int32 Recycled=P.Career->LastRecycled())
                {
                    if (!S.GrantedItem.IsEmpty()) S.GrantedItem+=TEXT("   ·   ");
                    S.GrantedItem+=FString::Printf(TEXT("%s × %d   +%d %s"),
                        English?TEXT("Recycled"):TEXT("Rozłożono"),Recycled,
                        Recycled*FrontierRecycle::Units,English?TEXT("materials"):TEXT("mat."));
                }
            }
            P.PlayCue(TEXT("Uplink"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SURVIVAL stage=%d kills=%d time=%.1f"),S.Paid,S.Kills,S.Age);
        }
        S.Countdown=S.Wave()==FFrontierSurvival::WavesPerStage?5.f:1.75f;
        ++S.Round;
        S.Spawned=S.WaveKills=0;
        S.SpawnDelay=0;
        return;
    }
    S.Track(P.Feet());
    S.SpawnDelay-=Dt;
    if(S.SpawnDelay<=0 && S.Spawned<S.Total() && S.Alive()<S.Limit())
    {
        if(SpawnSurvivorFoe(P))
            S.SpawnDelay=FMath::Max(.13f,.29f-.012f*S.Round);
    }
    for(auto& A:Agents)
    {
        if(A.HP<=0) { A.Visible=false;continue; }
        Pursue(P,A,Dt);
        if(P.PilotGear->Life<=0)break;
    }
}

#if WITH_DEV_AUTOMATION_TESTS
// Real arena, collision, pooled pursuit, hit path, stage settlement and defeat.
// The synthetic pilot only removes targets that have actually closed to 3 metres.
void FFrontierField::VerifySurvival(AFrontierPilot& P)
{
    auto& S=P.Shared->Survival;
    bool OK=P.bCheckRun && P.Career && P.Career->IsTransientCareer() && P.HasMissionAuthority() &&
        P.IsMissionRoleValid() && P.PilotGear->Life>0 && S.Active && S.Round==0 &&
        P.Campaign.Jobs.IsEmpty() && P.SoloRunId.IsValid() && !P.CoopSize() && !P.CanRecordCareer() &&
        !P.Shared->Gate && !P.Shared->Shuttle && Leader==INDEX_NONE && Optional.IsEmpty() && !P.CanChoose();
    if(!OK)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_SURVIVAL FAIL setup check=%d transient=%d authority=%d valid=%d life=%.1f active=%d round=%d jobs=%d guid=%d crew=%d career=%d gate=%d flight=%d leader=%d optional=%d choose=%d"),
            int32(P.bCheckRun),int32(P.Career && P.Career->IsTransientCareer()),int32(P.HasMissionAuthority()),
            int32(P.IsMissionRoleValid()),P.PilotGear->Life,int32(S.Active),S.Round,P.Campaign.Jobs.Num(),
            int32(P.SoloRunId.IsValid()),P.CoopSize(),int32(P.CanRecordCareer()),int32(P.Shared->Gate!=nullptr),
            int32(P.Shared->Shuttle.IsValid()),Leader,Optional.Num(),int32(P.CanChoose()));
        return;
    }
    const auto Baseline=P.Career->ForRole(P.RoleIndex);
    const int32 Unlocked=P.Career->LastUnlockedMap();
    {
        TGuardValue<bool> Pause(P.Deck.bPaused,true);
        Tick(P,.1f);
        OK &= S.Age==0 && S.Countdown==3.f;
    }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ContainmentAudit),false,&P);
    for(const FVector Delta:{FVector(-1300,0,0),FVector(1300,0,0),FVector(0,1300,0),FVector(0,-1300,0)})
    {
        const auto From=S.Centre()+FVector(0,0,425);
        OK &= P.GetWorld()->LineTraceTestByChannel(From,From+Delta,ECC_Pawn,Query);
    }
    const auto Along=FVector(0,0,90);
    int32 Kills=0,Peak=0,Visited=0;
    bool Fired=false;
    for(int32 Wave=0;Wave<6 && OK;++Wave)
    {
        const int32 Target=S.Total();
        const int32 StageAtStart=S.Stage();
        const FVector Locations[]={{0,0,0},{870,0,0},{-870,0,0},{0,850,0},{0,-850,0},{0,0,0}};
        const FVector Feet=S.Point(S.Nearest(S.Centre()+Locations[Wave]));
        P.SetActorLocation(Feet+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
        for(int32 StepIndex=0;StepIndex<910 && OK && Wave==S.Round;++StepIndex)
        {
            Tick(P,.05f);
            OK &= P.PilotGear->Life>0 && !S.SavePending && S.Alive()>=0 && S.Alive()<=S.Limit() &&
                S.Paid==S.Round/3 && S.WaveKills<=S.Total() && S.Spawned<=S.Total();
            Peak=FMath::Max(Peak,S.Alive());
            if(S.Round!=Wave)break;
            for(int32 Index=0;Index<Agents.Num();++Index)
            {
                auto& A=Agents[Index];
                if(A.HP<=0)continue;
                OK &= A.Visible && A.SurvivalScale>0 && !A.Feet.ContainsNaN() &&
                    FVector::DistSquared2D(A.Home,Feet)>=650.*650.;
                if(FVector::DistSquared2D(A.Feet,Feet)>300.*300. ||
                    P.GetWorld()->LineTraceTestByChannel(A.Feet+Along,Feet+Along,ECC_Visibility,Query))continue;
                const auto Ray=(A.Feet-Feet).GetSafeNormal2D();
                if(!Fired && Wave==0)
                {
                    // This is a real assisted trigger, including muzzle obstruction,
                    // per-pellet target selection, magazine debit and breakable armour.
                    const float Before=A.HP;
                    const int32 Count=P.PilotGear->Ammo;
                    P.SetActorRotation(Ray.Rotation());
                    const bool Locked=P.AcquireTarget(.016f,false,P.Preferences->AimPriority,false);
                    P.Shoot(.016f,Locked,true);
                    Fired=Locked && P.PilotGear->Ammo<Count && A.HP<Before;
                    OK &= Fired;
                    if(A.HP<=0){++Visited;continue;}
                }
                HitAgent(P,A,A.Feet+Along,Ray,A.HP+1.f);
                HitAgent(P,A,A.Feet+Along,Ray,50.f); // duplicate projectile cannot increment the tally
                ++Visited;
                OK &= S.Kills==Visited && A.HP==0;
            }
        }
        Kills+=Target;
        OK &= S.Round==Wave+1 && S.Kills==Kills && S.Total()>Target && S.Paid==(Wave+1)/3;
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_SURVIVAL wave=%d remaining=%d spawned=%d paid=%d player=%s"),
                Wave,S.Left(),S.Spawned,S.Paid,*P.Feet().ToCompactString());
            for(const auto& A:Agents)if(A.HP>0)
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_SURVIVAL stuck=%s from=%s"),*A.Feet.ToCompactString(),*A.Home.ToCompactString());
        }
        if((Wave+1)%3==0)
            OK &= P.Career->SettleSurvival(P.SoloRunId,P.RoleIndex,StageAtStart)==FrontierPersonalLoot::EClaim::AlreadyClaimed;
    }
    // Use the physical low shield beside the reactor. A floor-level target
    // behind it must be protected. A pilot camping on its top must still lose.
    const FVector Shield(2450,-565,0);
    FHitResult Top;
    OK &= P.GetWorld()->LineTraceSingleByChannel(Top,Shield+FVector(0,0,220),Shield,
        ECC_Visibility,Query) && FMath::Abs(Top.ImpactPoint.Z-125.)<1.;
    if(OK)
    {
        const auto Before=P.PilotGear->Life;
        const auto Across=Shield+FVector(88,0,100);
        P.SetActorLocation(Across,false,nullptr,ETeleportType::TeleportPhysics);
        S.Track(P.Feet());
        FAgent Guard;
        Guard.Feet=Guard.Start=Shield-FVector(88,0,0);
        Guard.Lock=P.Feet();
        Guard.Action=true;
        Guard.Wind=.01f;
        Guard.ThinkDebt=.12f;
        Guard.Lane=1; // stale vision must not allow a hit through the shield.
        Guard.Move={FrontierEncounters::Cut,1.95f,65.f,1,.4f,11.f,0.f,1.f,0,0};
        Pursue(P,Guard,.05f);
        OK &= P.PilotGear->Life==Before;
        P.SetActorLocation(Top.ImpactPoint+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
    }
    // With no more shots, the next wave must reach and kill the idle pilot.
    for(int32 Frame=0;Frame<900 && OK && P.PilotGear->Life>0;++Frame)Tick(P,.05f);
    const auto End=P.Career->ForRole(P.RoleIndex);
    const float Clock=S.Age;
    Tick(P,.1f);
    OK &= Fired && S.Age==Clock && S.Paid==2 && S.Stage()==3 && S.Wave()==1 && S.Kills==117 &&
        End.SurvivalChests==Baseline.SurvivalChests+2 && End.Evacuations==Baseline.Evacuations &&
        End.Deaths==Baseline.Deaths && End.Objectives==Baseline.Objectives && Unlocked==P.Career->LastUnlockedMap() &&
        P.Shared->Deaths==1 && P.PilotGear->Life<=0 && P.Shared->JobIndex==0 && !P.Shared->bCleared &&
        !P.Shared->bCheckpoint && P.Shared->Defeated.IsEmpty() && Peak>=3;
    if(OK)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_SURVIVAL PASS shot=1 cover=1 perch=1 role=%d stages=%d waves=%d kills=%d peak=%d rewards=%d portals=%d death=%d"),
            P.RoleIndex,S.Paid,S.Round,S.Kills,Peak,End.SurvivalChests-Baseline.SurvivalChests,S.Portals.Num(),P.Shared->Deaths);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_SURVIVAL FAIL role=%d stages=%d waves=%d kills=%d peak=%d rewards=%d hp=%.1f"),
            P.RoleIndex,S.Paid,S.Round,S.Kills,Peak,End.SurvivalChests-Baseline.SurvivalChests,P.PilotGear->Life);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSurvivalRules,"Frontier.Data.Survival",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierSurvivalRules::RunTest(const FString&)
{
    FFrontierSurvival S;
    for(int32 R=1;R<=300;++R)
    {
        const int32 Prev=S.Total();
        const float Old=S.Strength();
        ++S.Round;
        TestTrue(TEXT("Strict growth, three waves per stage, bounded pool"),S.Total()>Prev && S.Strength()>Old &&
            S.Stage()==R/3+1 && S.Wave()==R%3+1 && S.Limit()<=S.PoolSize);
    }
    for(int32 Side:{-1,1}) for(float X:{0.f,-122.f,122.f})for(float Y:{0.f,-31.f,31.f})
        TestEqual(TEXT("Result button surface"),S.ResultChoice(Side*S.ButtonX+X,S.ButtonY+Y),Side>0?2:1);
    TestEqual(TEXT("Gap"),S.ResultChoice(0,S.ButtonY),0);
    TestEqual(TEXT("Outside"),S.ResultChoice(S.ButtonX,S.ButtonY+33),0);
    for(int32 I=0;I<S.Cells;++I)S.Open[I]=I%S.Width!=S.Width/2 || I==S.Width+S.Width/2;
    S.Track(S.Point(0));
    int32 Current=S.Cells-1;
    for(int32 N=0;N<S.Cells && Current>0;++N) Current=S.Next[Current];
    TestEqual(TEXT("Pursuit turns around a wall"),Current,0);
    return !HasAnyErrors();
}
#endif
