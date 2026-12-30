#include "FrontierRoute.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierGame.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace FrontierRoute
{
    // A ramp or railing can obscure the torso while leaving another part
    // of the same upright hit volume exposed. Use the same legal sight
    // lines for route planning, stopping and the final aim direction.
    static bool GuardShot(UWorld& World,const FCollisionQueryParams& Query,const FVector& Origin,
                          const FVector& Feet,double Range,FVector& Aim)
    {
        const double Flat=FVector::Dist2D(Origin,Feet);
        if (Flat<1. || Flat>Range) return false;
        for (double Height : {102.,62.,145.,32.})
        {
            const FVector Candidate=Feet+FVector(0,0,Height);
            if (FMath::Abs(Candidate.Z-Origin.Z)>=Flat*1.14 ||
                FVector::DistSquared(Origin,Candidate)>=Range*Range ||
                World.LineTraceTestByChannel(Origin,Candidate,ECC_Visibility,Query)) continue;
            Aim=Candidate;
            return true;
        }
        return false;
    }

    // Sample the floor from the current deck, rather than from above the map.
    // Successors at identical XY can be on different decks under a catwalk.
    struct FSurvey
    {
        UWorld& World;
        FCollisionQueryParams Query;
        FCollisionShape Body;
        FSurvey(AFrontierPilot& Pilot,float Margin) :
            World(*Pilot.GetWorld()), Query(SCENE_QUERY_STAT(FrontierRoute),false,&Pilot),
            Body(FCollisionShape::MakeCapsule(Pilot.GetCapsuleComponent()->GetScaledCapsuleRadius()+Margin,74.f)) {}
        bool Step(const FVector& A,FVector& B) const
        {
            FHitResult Floor;
            B.Z=A.Z;
            if (!World.LineTraceSingleByChannel(Floor,B+FVector(0,0,42),B-FVector(0,0,47),ECC_Pawn,Query)
                || Floor.ImpactNormal.Z<.695 || Floor.bStartPenetrating) return false;
            B.Z=Floor.ImpactPoint.Z;
            return Clear(A,B);
        }
        bool Clear(const FVector& A,const FVector& B) const
        {
            // Reserve clearance for the character movement component to step onto a ramp.
            const FVector Offset(0,0,116);
            return !World.SweepTestByChannel(A+Offset,B+Offset,FQuat::Identity,ECC_Pawn,Body,Query);
        }
    };
    struct FNode { FVector Point; int32 Parent; double Cost; };
    struct FEntry
    {
        double Priority;
        int32 Index;
        bool operator<(const FEntry& Other) const
        {
            return Priority<Other.Priority || (Priority==Other.Priority && Index<Other.Index);
        }
    };

    static bool Plan(AFrontierPilot& Pilot,FFrontierRoute& Run,FVector From,const FVector& Goal,double Radius,
                     double Grid,float Margin,double FiringRange)
    {
        TArray<FNode> Nodes;
        TArray<FEntry> Queue;
        TMap<FIntVector,int32> Best;
        FSurvey Survey(Pilot,Margin);
        const double InitialDistance=FVector::Dist2D(From,Goal);
        auto Key=[&](const FVector& P)
        {
            return FIntVector(FMath::RoundToInt((P.X-From.X)/Grid),FMath::RoundToInt((P.Y-From.Y)/Grid),
                              FMath::RoundToInt(P.Z/80.));
        };
        auto Push=[&](const FVector& Point,int32 Parent,double Cost)
        {
            const int32 Id=Nodes.Add(FNode{Point,Parent,Cost});
            Best.Add(Key(Point),Id);
            Queue.HeapPush(FEntry{Cost+1.12*FVector::Dist(Point,Goal),Id});
        };
        Push(From,INDEX_NONE,0.);
        while (Queue.Num() && Nodes.Num()<52000)
        {
            FEntry Item;
            Queue.HeapPop(Item,EAllowShrinking::No);
            const FNode N=Nodes[Item.Index];
            const FVector Here=N.Point;
            if (Best.FindRef(Key(Here))!=Item.Index) continue;
            // Maps 2 and 3 have a single distant target. Use rolling legs so that
            // one search never has to resolve the entire map at centimetre scale.
            const bool Leg=InitialDistance>7800. && FVector::Dist2D(Here,Goal)<InitialDistance-4200.;
            // A guard may be stationed on a gantry. Find a firing position on
            // this deck, without requiring the pawn to occupy the guard's post.
            FVector Aim;
            const bool FiringPosition=FiringRange>0 &&
                GuardShot(Survey.World,Survey.Query,Here+FVector(0,0,123),Goal,FiringRange,Aim);
            if (Leg || (FiringRange>0?FiringPosition:
                FVector::DistSquared2D(Here,Goal)<=Radius*Radius && FMath::Abs(Here.Z-Goal.Z)<84))
            {
                for (int32 Id=Item.Index;Id>=0;Id=Nodes[Id].Parent) Run.Path.Add(Nodes[Id].Point);
                for (int32 I=0;I<Run.Path.Num()/2;++I) Run.Path.Swap(I,Run.Path.Num()-1-I);
                return true;
            }
            for (int32 X=-1;X<=1;++X) for (int32 Y=-1;Y<=1;++Y)
            {
                if (!X && !Y) continue;
                FVector To=Here+FVector(X*Grid,Y*Grid,0);
                if (To.X<FMath::Min(From.X,Goal.X)-2100 || To.X>FMath::Max(From.X,Goal.X)+2100 ||
                    To.Y<FMath::Min(From.Y,Goal.Y)-2700 || To.Y>FMath::Max(From.Y,Goal.Y)+2700) continue;
                if (!Survey.Step(Here,To)) continue;
                const double Cost=N.Cost+FVector::Dist(Here,To);
                const int32* Old=Best.Find(Key(To));
                if (Old && Nodes[*Old].Cost<=Cost+.1) continue;
                Push(To,Item.Index,Cost);
            }
        }
        return false;
    }

    static FVector Walk(AFrontierPilot& Pilot,FFrontierRoute& Run,FVector Here,FVector Goal,int32 Key,double Radius,double FiringRange=0)
    {
        if (Run.Goal!=Key || FVector::DistSquared(Run.Destination,Goal)>FMath::Square(220.))
        {
            Run.Path.Reset();
            Run.Stalled=Run.Attempts=0;
            Run.Goal=Key;
        }
        if (FiringRange<=0 && FVector::DistSquared2D(Here,Goal)<=Radius*Radius && FMath::Abs(Here.Z-Goal.Z)<100) return FVector::ZeroVector;
        if (!Run.Path.IsValidIndex(Run.Waypoint) || Run.Stalled>25)
        {
            if (Run.Stalled>25) ++Run.Attempts;
            Run.Path.Reset();
            Run.Destination=Goal;
            Run.Waypoint=Run.Stalled=0;
            Run.Anchor=Here;
            ++Run.Plans;
            // If already touching a wall the padded survey cannot leave the
            // start node. The fine retry uses a small skin, with the actual
            // unmodified capsule still enforcing all movement collisions.
            const bool Found=Plan(Pilot,Run,Here,Goal,Radius*.75,Run.Attempts%2?40.:55.,Run.Attempts?10.f:8.f,FiringRange)
                || Plan(Pilot,Run,Here,Goal,Radius*.90,32.,-2.f,FiringRange);
            if (!Found && FiringRange>0 && Run.Attempts<5)
            {
                // A just-possessed ally can be touching a rail on a narrow
                // ramp. Let the normal motor take a short step, then survey
                // again. No change to the pawn's collision, range or health.
                constexpr double Turn[]={0.,55.,-55.,90.,-90.};
                Run.Stalled=26;
                return (Goal-Here).GetSafeNormal2D().RotateAngleAxis(Turn[Run.Attempts],FVector::UpVector);
            }
            if (!Found || Run.Attempts>5)
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_ROUTE blocked id=%d from=%s target=%s attempts=%d"),
                    Key,*Here.ToCompactString(),*Goal.ToCompactString(),Run.Attempts);
                FPlatformMisc::RequestExit(false);
                return FVector::ZeroVector;
            }
        }
        if (FVector::DistSquared2D(Run.Anchor,Here)>42.*42.) { Run.Anchor=Here; Run.Stalled=0; }
        else ++Run.Stalled;
        const int32 Last=Run.Path.Num()-1;
        if (FVector::DistSquared2D(Here,Run.Path[Last])<32.*32.)
        {
            Run.Path.Reset();
            return FVector::ZeroVector;
        }
        while (Run.Waypoint<Last && FVector::DistSquared2D(Here,Run.Path[Run.Waypoint])<32.*32.) ++Run.Waypoint;
        FSurvey Survey(Pilot,2.f);
        // Follow a short, clear chord. Do not cut corners across missing floors or ramps.
        for (int32 I=FMath::Min(Last,Run.Waypoint+3);I>Run.Waypoint;--I)
        {
            const FVector To=Run.Path[I];
            if (FMath::Abs(To.Z-Here.Z)>55. || !Survey.Clear(Here,To)) continue;
            bool Smooth=true;
            for (int32 J=Run.Waypoint;J<I;++J)
                if (FMath::PointDistToSegment(Run.Path[J],Here,To)>34.) { Smooth=false; break; }
            if (Smooth) { Run.Waypoint=I; break; }
        }
        return (Run.Path[Run.Waypoint]-Here).GetSafeNormal2D();
    }
}

// Only ask for a ground charge over traversable floor. Independently sweep
// the same corridor again on each charge step when auditing the actual path.
bool FFrontierRoute::ClearRush(AFrontierPilot& Pilot,const FVector& Here,const FVector& Entry,double Length) const
{
    if(!Entry.IsNormalized() || Length<=0. || Length>1000.1) return false;
    FrontierRoute::FSurvey Survey(Pilot,1.f);
    FVector From=Here;
    const int32 Count=FMath::CeilToInt(Length/32.);
    for(int32 I=1;I<=Count;++I)
    {
        FVector To=Here+Entry*(Length*I/Count);
        if(!Survey.Step(From,To) || FMath::Abs(To.Z-From.Z)>12.) return false;
        From=To;
    }
    return true;
}

// Steering and target selection only. This probe cannot move the capsule, deal
// damage, grant health, mark objectives complete, or change encounter state.
void AFrontierPilot::DriveRoute(FFrontierIntent& Input)
{
    bool& Fire=Input.Fire;
    bool& Power=Input.Power;
    if (!TestRoute) TestRoute=MakeShared<FFrontierRoute>();
    auto& Run=*TestRoute;
    const FVector Here=Feet();
    const int32 Sector=SectorIndex();
    const FVector Origin=GetActorLocation()+FVector(0,0,25);
    const auto& Kit=Campaign.Classes[RoleIndex];
    const FCollisionQueryParams Sight(SCENE_QUERY_STAT(FrontierRouteAim),false,this);
    FVector Target=Here, Move=FVector::ZeroVector;
    const auto Visible=[&](const FVector& Point)
    {
        const auto Delta=Point-Origin;
        return Delta.Size2D()>1 && FMath::Abs(Delta.Z)<Delta.Size2D()*1.14 &&
            Delta.Size()<Kit.Range*100. && !GetWorld()->LineTraceTestByChannel(Origin,Point,ECC_Visibility,Sight);
    };
    const auto Approach=[&](FVector Point,int32 Key,double Radius=160.)
    {
        Move=FrontierRoute::Walk(*this,Run,Here,Point,Key,Radius);
    };
    Fire=false;
    Power=false;
    Run.RushStep=IsRushing();
    Run.RushStart=Here;
    // The first WorldFx.Tick installs physical cover after the input phase.
    // Wait a frame so the very first route search already sees those boxes.
    if (FrameIndex==0) return;
    if (Shared->bCheckpoint)
    {
        const bool Evac=Shared->bShip?Shared->Patrol.Mission.Cleared(4):Shared->Duel.HP<=0;
        if (Evac)
        {
            Approach(Shared->bShip?FVector(FrontierShip::EvacNorth,FrontierShip::EvacEast,0):Campaign.Exit,1000);
        }
        else
        {
            const FVector Boss=Shared->bShip?Shared->Patrol.Guards.Last().Location:BossPosition();
            Target=Boss+FVector(0,0,125);
            const FVector Aim=(Boss-Here).GetSafeNormal2D();
            const double Gap=FVector::Dist2D(Boss,Here);
            const double Reach=FMath::Min(1260.,Kit.Range*80.);
            if (Gap>Reach) Move=Aim;
            else if (Gap<550) Move=-Aim*.6;
            if (Gap<Reach+320) Move+=FVector(-Aim.Y,Aim.X,0)*((FrameIndex/84)%2?.68:-.68);
            Fire=true;
            if(Run.AidTrial>=0)
            {
                // A lateral rush can leave both combatants on opposite sides
                // of a pillar. If a full reload has passed without a hit,
                // leave the strafe loop and walk around cover to reacquire.
                const float Pool=Shared->bShip ?
                    Shared->Patrol.Guards.Last().HP.Life+Shared->Patrol.Guards.Last().HP.Armor :
                    Shared->Duel.HP+Shared->Duel.Armor;
                Run.BossDryFrames=Pool==Run.PreviousBossPool ? Run.BossDryFrames+1 : 0;
                Run.PreviousBossPool=Pool;
                if(Run.BossDryFrames>=180 && !Run.RushStep)
                {
                    if(Run.BossDryFrames==180)
                        UE_LOG(LogTemp,Display,TEXT("FRONTIER_ROUTE reacquire map=%d role=%d frame=%d"),Shared->MapId,RoleIndex,FrameIndex);
                    Approach(Boss,900,180.);
                    FVector Exposed;
                    if(FrontierRoute::GuardShot(*GetWorld(),Sight,Origin,Boss,Kit.Range*100.,Exposed))
                        Target=Exposed;
                }
            }
            // React only to already visible telegraphs. The same normal input
            // stream is captured for replay. No timers or combat state change.
            if(!Run.RushStep && !PilotGear->PilotMotion.Dodging() &&
                GetCharacterMovement()->IsMovingOnGround())
            {
                bool Danger=false;
                bool Volley=false;
                if(Shared->bShip)
                {
                    using R=FrontierShip::FRegent;
                    const auto& Attack=Shared->Patrol.Regent;
                    const FrontierShip::FPoint Body{Here.X,Here.Y};
                    if(Attack.Attack!=R::Rest && Attack.Delay<=.32f)
                    {
                        Danger=Attack.Hits(Body,Here.Z) || (Attack.Attack==R::Ram &&
                            Attack.HitsRam({Boss.X,Boss.Y},R::Get(R::Ram).Speed*.34,Body,Here.Z));
                    }
                    for(int32 I=0;I<Attack.ShotCount;++I)
                        Volley|=R::HitsBolt(Attack.Bolts[I],R::Get(R::Rivets).Speed*.32,Body,Here.Z);
                }
                else if(Shared->Field.Agents.IsValidIndex(Shared->Field.Leader))
                {
                    const auto& A=Shared->Field.Agents[Shared->Field.Leader];
                    if(A.Action && A.Wind<=.32f)
                    {
                        const double Radius=FMath::Max(85.,A.Move.Width*100.)*
                            (A.Repeat>0 && !A.Move.Cells && Shared->MapId==6?1.77:1.)+95.;
                        if(A.Move.Kind==FrontierEncounters::Blast)
                        {
                            for(const auto& Mark:A.Pattern)
                                Danger|=FVector::Dist2D(Mark,Here)<Radius;
                        }
                        else if(A.Move.Kind==FrontierEncounters::Dash)
                            Danger=FVector::Dist2D(FMath::ClosestPointOnSegment(Here,A.Start,A.Lock),Here)<Radius;
                        else if(A.Move.Kind!=FrontierEncounters::Shot)
                            Danger=FVector::Dist2D(Here,A.Start)<A.Move.Reach*100.+95.;
                    }
                    for(const auto& Bolt:Shared->Field.Shots)
                    {
                        const FVector End=Bolt.Position+Bolt.Velocity*.32;
                        const FVector Nearest=FMath::ClosestPointOnSegment(Here+FVector(0,0,100),Bolt.Position,End);
                        Volley|=FVector::Dist2D(Here,Nearest)<95.;
                    }
                }
                if(Danger || Volley)
                {
                    Input.Dodge=PilotGear->PilotMotion.Remaining()<=0 && Run.BossDryFrames<120;
                    Input.Jump=!Input.Dodge;
                }
            }
            // Titan rush follows the movement stick, not the reticle.
            // Restrict the test to a sealed fight: don't outrun a console,
            // captain or other mission objective. Favour contact, otherwise
            // reposition with a lateral charge and fire under the shield.
            if(RoleIndex==4 && Run.AidTrial>=0 && !Input.Jump && !Input.Dodge && CanActivatePower() &&
                GetCharacterMovement()->IsMovingOnGround() && Gap<1650. && Gap>1. && Visible(Target))
            {
                for(double Angle:{0.,35.,-35.,65.,-65.,90.,-90.})
                {
                    const FVector Along=Aim.RotateAngleAxis(Angle,FVector::UpVector);
                    const FVector End=Here+Along*1000.;
                    if(FVector::Dist2D(End,Boss)<330. || FVector::Dist2D(End,Boss)>1650. ||
                       (Shared->bShip ? !Shared->Patrol.CanRushTo(Here,End) || End.Y<=FrontierShip::Depths[3]+100. :
                           End.X<=Campaign.Gate.X+100.) ||
                       !Run.ClearRush(*this,Here,Along,1000.)) continue;
                    Run.SurveyHeading=Along;
                    Run.RushStep=Power=true;
                    Move=Along;
                    break;
                }
            }
        }
    }
    else if (Shared->bShip)
    {
        const auto& M=Shared->Patrol.Mission;
        const bool Side=Sector==1 && !M.Side, Main=Sector==2 && !M.Main;
        int32 Best=INDEX_NONE;
        double Near=DBL_MAX;
        bool Found=false;
        for (int32 I=0;I<Shared->Patrol.Guards.Num();++I)
        {
            const auto& G=Shared->Patrol.Guards[I];
            if (G.Post.Sector!=Sector || !G.Alive()) continue;
            FVector Point=G.Location+FVector(0,0,105);
            bool Clear=Visible(Point);
            if(Run.AidTrial>=0)
            {
                // The ship bot stops walking as soon as it can shoot. Over
                // railings a clear reticle can leave a long muzzle buried in
                // cover. Check the same three paths as FFrontierHit::Select
                // before stopping. The actual shot still goes through Trace.
                const auto Body=Shared->Patrol.AimTarget(I,Sector);
                Clear=false;
                for(double Height:{105.,145.,64.,32.})
                {
                    const FVector Candidate=G.Location+FVector(0,0,Height);
                    if(!Visible(Candidate)) continue;
                    const auto Ray=(Candidate-Origin).GetSafeNormal();
                    const double Distance=Body.Contact(Origin,Ray,Kit.Range*100.);
                    if(Distance<0.) continue;
                    const FVector Muzzle=Origin+Ray.Rotation().RotateVector(Kit.Muzzle-FVector(0,0,123));
                    const FVector Contact=Origin+Ray*Distance;
                    if(GetWorld()->LineTraceTestByChannel(Origin,Muzzle,ECC_Visibility,Sight) ||
                       GetWorld()->LineTraceTestByChannel(Muzzle,Contact,ECC_Visibility,Sight)) continue;
                    Point=Candidate;
                    Clear=true;
                    break;
                }
            }
            const double D=FVector::DistSquared(Here,Point);
            if ((Found && !Clear) || (Found==Clear && D>=Near)) continue;
            Found=Clear;
            Best=I;
            Near=D;
            Target=Point;
        }
        if (Best!=INDEX_NONE)
        {
            Fire=Found;
            if (!Fire) Approach(Shared->Patrol.Guards[Best].Location,100+Best,115.);
        }
        else if (Side || Main)
        {
            Approach(Side?FVector(FrontierShip::SideNorth,FrontierShip::SideEast,0):
                          FVector(FrontierShip::MainNorth,FrontierShip::MainEast,0),200+Sector);
        }
        else if (Sector<4)
        {
            // A solved panel releases the door during Patrol.Tick later in this frame.
            if (M.Open(Sector) && Shared->Patrol.Doors[Sector].Unlocked)
                Approach(FVector(800,FrontierShip::Depths[Sector]+605,0),300+Sector);
        }
    }
    else
    {
        // A non-arena death can send the player all the way back to deployment.
        // Revisit completed locations as short navigation legs on the return trip.
        if (CoopStage()>0) Run.Recovery=-1;
        if (Run.Recovery>=0)
        {
            if (Run.Recovery<Shared->JobIndex && FVector::Dist(Here,Campaign.Jobs[Run.Recovery].Point)<235.)
                ++Run.Recovery;
            if (Run.Recovery>=Shared->JobIndex || Shared->MapId<=3) Run.Recovery=-1;
        }
        const int32 Next=Run.Recovery>=0?Run.Recovery:Shared->JobIndex;
        FVector GuardPoint=FVector::ZeroVector;
        const bool Group=Run.Recovery<0 && Shared->Field.CoopTarget(*this,GuardPoint);
        const bool Device=!Group && Shared->JobIndex==0 && Shared->Field.Breakable>0;
        const bool Job=Campaign.Jobs.IsValidIndex(Next);
        const FVector Goal=Group?GuardPoint:Job?Campaign.Jobs[Next].Point:Campaign.Gate+FVector(425,0,0);
        const FVector ObjectiveAim=Goal+FVector(0,0,116);
        if (Device && Visible(ObjectiveAim))
        {
            Target=ObjectiveAim;
            Fire=true;
            // A clear centre line can still leave the muzzle against a rail.
            // If repeated shots make no progress, keep aiming while closing the gap.
            if (Run.DevicePool!=Shared->Field.Breakable)
            {
                Run.DevicePool=Shared->Field.Breakable;
                Run.BlindShots=0;
            }
            if (++Run.BlindShots>90 && FVector::Dist2D(Here,Goal)>225.)
                Approach(Goal,400+Next,220.);
        }
        else
        {
            if (!Group) Approach(Goal,400+Next,Device?220.:160.);
            else
            {
                // Short weapons need nearly their full legal reach on slopes.
                const double Reach=FMath::Min(Kit.Range*98.,1850.);
                FVector AimPoint;
                if (!GetCharacterMovement()->IsFalling() &&
                    !FrontierRoute::GuardShot(*GetWorld(),Sight,Origin,Goal,Reach,AimPoint))
                    Move=FrontierRoute::Walk(*this,Run,Here,Goal,500+CoopStage(),160.,Reach*.96);
            }
            double Near=FMath::Square(FMath::Min(Kit.Range*100.,2250.));
            for (const auto& Hostile:Shared->Field.Agents)
            {
                if (Hostile.Boss || Hostile.HP<=0) continue;
                FVector Point=Hostile.Feet+FVector(0,0,102);
                if (Group && !FrontierRoute::GuardShot(*GetWorld(),Sight,Origin,Hostile.Feet,FMath::Sqrt(Near),Point)) continue;
                const double D=FVector::DistSquared(Origin,Point);
                if (D>=Near || (!Group && !Visible(Point))) continue;
                Target=Point;
                Fire=true;
                Near=D;
            }
        }
    }
    // As with mouse aim in shoulder view, pitch is constrained to the game's limits.
    Input.AllowPitch=true;
    const auto Aim=Fire?(Target-Origin):Move;
    if (Aim.SizeSquared2D()>0)
    {
        const FRotator Rotation=Aim.Rotation();
        Input.DirectAim=true;
        Input.Yaw=Rotation.Yaw;
        Input.Pitch=FMath::Clamp(float(Rotation.Pitch),-50.f,55.f);
    }
    const FVector Forward=Input.DirectAim?FRotator(0,Input.Yaw,0).Vector():GetActorForwardVector();
    Input.Forward=FVector::DotProduct(Forward,Move);
    Input.Right=FVector::DotProduct(FVector(-Forward.Y,Forward.X,0),Move);
    if(RoleIndex!=4)
        Power=PilotGear->PowerCooldown<=0 && PilotGear->PowerLeft<=0 &&
              ((RoleIndex==2 && PilotGear->Life<Kit.HP*.88f) || (RoleIndex!=2 && Fire));
    // Alternate verification policy. Lose the target for 0.6s every 3s,
    // then track with a small angular error. Keep movement and charges
    // in the original world directions. No changes to damage or time.
    static const bool Hesitate=FParse::Param(FCommandLine::Get(),TEXT("FrontierPressureQA"));
    if(Hesitate && bCheckRun && Shared->bCheckpoint && Run.AidTrial==1 && Fire && Input.DirectAim)
    {
        if(FrameIndex%90<18)
        {
            if(FrameIndex%90==0) UE_LOG(LogTemp,Display,TEXT("FRONTIER_PRESSURE pause frame=%d"),FrameIndex);
            Fire=false;
        }
        const float Error=3.5f*FMath::Sin(float(FrameIndex)*.113f);
        Input.Yaw=FRotator::NormalizeAxis(Input.Yaw+Error);
        const FVector Axis=FRotator(0,Input.Yaw,0).Vector();
        const double Along=FVector::DotProduct(Axis,Move);
        const double Across=FVector::DotProduct(FVector(-Axis.Y,Axis.X,0),Move);
        // Changing the aim can rotate a diagonal stick onto a single axis.
        // Keep the intended travel direction without exceeding legal inputs.
        const double Scale=FMath::Max3(1.,FMath::Abs(Along),FMath::Abs(Across));
        Input.Forward=float(Along/Scale);
        Input.Right=float(Across/Scale);
    }
}
#endif
