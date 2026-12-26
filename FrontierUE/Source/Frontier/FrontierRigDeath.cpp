#include "FrontierRig.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierRagdoll.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "Engine/World.h"
#include "Math/RotationMatrix.h"

// Allocate once on a lethal hit. The world is frozen during retry, so sample
// the floor and nearby cover once and keep all simulation in suit space.
struct FFrontierRagdollState
{
    FrontierRagdoll::TBody<FVector> Body;
    FTransform Rest[FrontierRig::Count];
    FTransform OldView=FTransform::Identity;
    bool Follow=false;
#if WITH_DEV_AUTOMATION_TESTS
    int32 Captures=0;
#endif

    void Surroundings(UWorld& World,const FTransform& Frame,const FCollisionQueryParams& Query,
        const FVector& Normal,double Drop)
    {
        Body.Plane(Frame.InverseTransformVectorNoScale(Normal),FVector(0,0,-Drop));
        const FVector Start=Frame.TransformPosition(FVector(0,0,66.-Drop));
        for(int32 I=0;I<8;++I)
        {
            FHitResult Hit;
            const FVector End=Start+Frame.TransformVectorNoScale(FRotator(0,45.*I,0).Vector())*250.;
            if(!World.SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Visibility,
                FCollisionShape::MakeSphere(13.f),Query) || Hit.bStartPenetrating ||
                FMath::Abs(Hit.ImpactNormal.Z)>.28)continue;
            const FVector N=Frame.InverseTransformVectorNoScale(Hit.ImpactNormal).GetSafeNormal2D();
            const FVector Wall=Frame.InverseTransformPosition(Hit.ImpactPoint);
            if(N.Dot(Wall)<-26.)Body.Plane(N,Wall);
        }
    }

    // Avoid placing the death camera inside a helmet or behind nearby cover.
    void Camera(UWorld& World,UCameraComponent& View,const FTransform& Frame,
        const FCollisionQueryParams& Query,bool Close)
    {
        OldView=View.GetRelativeTransform();
        if(!Close)return;
        const FVector Start=Frame.TransformPosition(FVector(0,0,125));
        FVector Best=Start;
        double Distance=0;
        for(double Yaw : {0.,90.,-90.,180.})
        {
            const FVector Ray=Frame.TransformVectorNoScale(FRotator(0,Yaw,0).RotateVector(FVector(-290,55,118)));
            FHitResult Hit;
            const double Reach=World.SweepSingleByChannel(Hit,Start,Start+Ray,FQuat::Identity,ECC_Camera,
                FCollisionShape::MakeSphere(22.f),Query)?FMath::Max(0.,Hit.Distance-4.):Ray.Size();
            if(Reach>Distance)
            {
                Best=Start+Ray.GetSafeNormal()*Reach;
                Distance=Reach;
            }
            if(Reach>242.)break;
        }
        // A tight shaft still has clearance above the capsule.
        if(Distance<75.)
        {
            FHitResult Hit;
            const FVector Above=Start+FVector(0,0,242);
            if(!World.SweepSingleByChannel(Hit,Start,Above,FQuat::Identity,ECC_Camera,
                FCollisionShape::MakeSphere(18.f),Query))Best=Above;
            else if(Hit.Distance>Distance+5.)Best=Start+FVector(0,0,Hit.Distance-5.);
        }
        View.SetWorldLocation(Best);
    }

    void Bind(int32 Role,FVector Kick,FVector Velocity,double Force,FVector Tip)
    {
        using namespace FrontierRig;
        using namespace FrontierRagdoll;
        auto& P=Body.P;
        P[Belt]=Rest[Pelvis].GetLocation();
        P[Chest]=(Rest[ShoulderL].GetLocation()+Rest[ShoulderR].GetLocation())*.5;
        P[Helmet]=Rest[Head].TransformPosition(FVector(0,0,14.));
        for(int32 I=0;I<2;++I)
        {
            for(int32 J=0;J<Stride;++J)
                P[HipL+I*Stride+J]=Rest[ThighL+I*SideStride+J].GetLocation();
        }
        P[Handle]=Rest[Gun].GetLocation();
        P[Barrel]=Rest[Gun].TransformPosition(Tip);
        Body.Start(Role,Kick,Velocity,Force);
    }

    // The ankle and wrist particles only describe joint centers. Rotate a
    // protruding toe or fingertip up to the contact plane, without lengthening
    // the shin or forearm or adding more collision queries.
    void ClearDeck(FTransform& Joint,FVector Tip) const
    {
        const auto& Floor=Body.Planes[0];
        const FVector Offset=Joint.TransformVectorNoScale(Tip);
        const double Height=Floor.N.Dot(Joint.GetLocation())-Floor.H;
        const double Down=Offset.Dot(Floor.N);
        if(Height+Down>=0.)return;
        const FVector Ray=Offset.GetSafeNormal();
        const FVector Slide=(Offset-Floor.N*Down).GetSafeNormal(SMALL_NUMBER,
            FVector::CrossProduct(FVector::RightVector,Floor.N).GetSafeNormal());
        const double Z=FMath::Clamp(-Height/Offset.Size(),-1.,1.);
        const FVector Goal=Floor.N*Z+Slide*FMath::Sqrt(1.-Z*Z);
        Joint.SetRotation(FQuat::FindBetweenNormals(Ray,Goal)*Joint.GetRotation());
    }

    void Skin(FTransform* Pose,FVector Tip,bool Wide,double Age) const
    {
        using namespace FrontierRig;
        using namespace FrontierRagdoll;
        const auto& P=Body.P;
        const FVector Up=(P[Chest]-P[Belt]).GetSafeNormal(SMALL_NUMBER,FVector::UpVector);
        const FQuat Hip=FRotationMatrix::MakeFromZY(Up,P[HipR]-P[HipL]).ToQuat();
        const FQuat Shoulder=FRotationMatrix::MakeFromZY(Up,P[ArmR]-P[ArmL]).ToQuat();
        Pose[Pelvis]=FTransform(Hip,P[Belt]);
        Pose[Spine]=FTransform(Shoulder,Pose[Pelvis].TransformPosition(FVector(0,0,18.689322)));
        const FVector Neck=Pose[Spine].TransformPosition(FVector(Wide?2.4:0.,0,Wide?43.8:40.048552));
        const FVector HeadAxis=(P[Helmet]-Neck).GetSafeNormal(SMALL_NUMBER,Up);
        const FQuat Tilt=FQuat::FindBetweenNormals(Up,HeadAxis);
        const FQuat Bend=FQuat::Slerp(FQuat::Identity,Tilt,FMath::Min(1.,.72/FMath::Max(.001,Tilt.GetAngle())));
        Pose[Head]=FTransform(Bend*Shoulder,Neck);

        for(int32 I=0;I<2;++I)
        {
            const int32 J=I*SideStride,K=I*Stride;
            const double Side=I?1.:-1.;
            auto Carry=[&](int32 Joint,int32 Parent)
            {
                Pose[Joint]=Rest[Joint].GetRelativeTransform(Rest[Parent])*Pose[Parent];
            };
            Carry(CoatL+J,Pelvis);
            Carry(HemL+J,CoatL+J);
            const FVector Thigh=Pose[Pelvis].TransformPosition(FVector(0,Side*(Wide?13.8:10.436893),Wide?-1.:-.9708643));
            const FVector Arm=Pose[Spine].TransformPosition(FVector(0,Side*(Wide?30.:22.815534),Wide?34.7:31.310678));
            const FVector Pole=P[LegL+K]-Thigh;
            const FVector Boot=P[BootL+K];
            SolveChain(Pose,ThighL+J,Thigh,Boot,Pole,FVector(0,Side*2.1844663,-48.300976),
                FVector(0,Side*.24271756,-47.087377),FQuat::Identity);
            const FQuat Ankle=Pose[KneeL+J].GetRotation()*FRotator(-6.,Side*13.,0).Quaternion();
            Pose[AnkleL+J].SetRotation(Ankle);
            ClearDeck(Pose[AnkleL+J],FVector(-11.,0,-15.5));
            ClearDeck(Pose[AnkleL+J],FVector(24.,0,-15.5));
            SolveChain(Pose,ShoulderL+J,Arm,P[HandL+K],P[ForearmL+K]-Arm,
                FVector(0,Side*(Wide?5.6:6.0679615),Wide?-35.1:-30.09708),
                FVector(0,Side*(Wide?1.6:1.4563113),Wide?-31.2:-25.970876),FQuat::Identity);
            Pose[WristL+J].SetRotation(Pose[ElbowL+J].GetRotation()*FRotator(-7,Side*31,Side*13).Quaternion());
            ClearDeck(Pose[WristL+J],FVector(4.,0,-14.));
        }

        // A released weapon carries a separate translation, axis and roll.
        // Its feed and any rotor retain their original local sockets.
        const FVector Axis=(P[Barrel]-P[Handle]).GetSafeNormal(SMALL_NUMBER,FVector::ForwardVector);
        const FQuat Start=Rest[Gun].GetRotation();
        const FVector Bore=Tip.GetSafeNormal(SMALL_NUMBER,FVector::ForwardVector);
        const FQuat Free=FQuat::FindBetweenNormals(Start.RotateVector(Bore),Axis)*Start;
        const FQuat Flat=FRotationMatrix::MakeFromXY(Axis,Body.Planes[0].N).ToQuat()*
            FQuat::FindBetweenNormals(Bore,FVector::ForwardVector);
        const double Roll=FrontierReaction::Smooth(float(Age/.54));
        Pose[Gun]=FTransform(FQuat::Slerp(Free,Flat,Roll),P[Handle]);
        for(int32 I:{Rotor,Magazine})
            Pose[I]=Rest[I].GetRelativeTransform(Rest[Gun])*Pose[Gun];
        Pose[Spent]=FTransform(FQuat::Identity,FVector::ZeroVector,FVector(.0001));
    }
};

void FFrontierRig::EndDeath(AFrontierPilot& Pilot)
{
    if(Death && Death->Follow && Pilot.View)Pilot.View->SetRelativeTransform(Death->OldView);
    Death.Reset();
    SetView(Pilot);
}

void FFrontierRig::DeathPose(AFrontierPilot& Pilot,const FTransform* Animated)
{
    using namespace FrontierRig;
    const auto& Fx=Pilot.Shared->WorldFx;
    const auto& Frame=Pilot.Suit->GetComponentTransform();
    if(!Death)
    {
        check(Animated);
        Death=MakeShared<FFrontierRagdollState>();
        auto& D=*Death;
        for(int32 I=0;I<Count;++I)D.Rest[I]=Animated[I];
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontierRagdoll),false,&Pilot);
        if(const auto* Owner=Model.Get())Query.AddIgnoredActor(Owner);
        D.Surroundings(*Pilot.GetWorld(),Frame,Query,Fx.DownNormal,Fx.DownDistance);
        D.Bind(ClassId,Frame.InverseTransformVectorNoScale(Fx.DownImpulse),
            Frame.InverseTransformVectorNoScale(LastVelocity),Fx.DownForce,BarrelTip);
        D.Follow=Pilot.View && Pilot.Preferences && Pilot.Preferences->ViewMode!=0;
        if(D.Follow)D.Camera(*Pilot.GetWorld(),*Pilot.View,Frame,Query,Pilot.bEyes);
        ShowModel(true,true);
        bDropActive=false;
        Planted[0]=Planted[1]=false;
    }
    auto& D=*Death;
    D.Body.Advance(Fx.DownAge);
    FTransform Pose[Count];
    D.Skin(Pose,BarrelTip,bTailored || ClassId==4 || ClassId==5,Fx.DownAge);
    if(Animated)
    {
        const float Influence=1.f-FrontierReaction::Smooth(Fx.DownAge/.18f);
        for(int32 I=0;I<Spent;++I)Pose[I].BlendWith(Animated[I],Influence);
    }
    if(bTailored || ClassId==5)
        Articulate(Pose,Pose[WristL],.77*FrontierReaction::Smooth(Fx.DownAge/.14f),0.,bFoldingTips,true);
    if(D.Follow && Pilot.View)
    {
        const FVector Center=Frame.TransformPosition((Pose[Pelvis].GetLocation()+Pose[Spine].GetLocation())*.5);
        const FQuat Look=(Center-Pilot.View->GetComponentLocation()).Rotation().Quaternion();
        const double Pan=Pilot.bEyes?1.:FrontierReaction::Smooth(Fx.DownAge/.26f);
        Pilot.View->SetWorldRotation(FQuat::Slerp(Pilot.GetActorQuat()*D.OldView.GetRotation(),Look,Pan));
    }
    Muzzle=Pose[Gun].TransformPosition(BarrelTip);
    Apply(Pose,false,false);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"

void FFrontierRig::VerifyDeath(AFrontierPilot& Pilot)
{
    if(!Death)return;
    constexpr float Timings[]={.10f,.35f,.72f,1.52f};
    const int32 Index=Death->Captures;
    if(Index<UE_ARRAY_COUNT(Timings) && Pilot.Shared->WorldFx.DownAge>=Timings[Index])
    {
        const FString File=FString::Printf(TEXT("Map%d-Death-%d-%d-%d.png"),Pilot.Shared->MapId,ClassId,
            int32(Pilot.Preferences->ViewMode),Index);
        FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/File,false,false);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_DEATH frame=%d t=%.3f %s"),Index,Pilot.Shared->WorldFx.DownAge,*File);
        ++Death->Captures;
    }
    if(Pilot.Shared->WorldFx.DownAge<FrontierRagdoll::Duration)return;
    const int32 Shots=Death->Captures;
    const bool Valid=Shots==UE_ARRAY_COUNT(Timings) && LastVisibility==3 &&
        !Pilot.View->GetComponentTransform().ContainsNaN() && !Muzzle.ContainsNaN();
    const auto Before=Death->OldView;
    const bool Followed=Death->Follow;
    Pilot.Retry();
    if(!Valid || Death || Pilot.PilotGear->Life<=0 || Pilot.Shared->WorldFx.DownAge!=0 || !(LastVisibility&2) ||
       (Followed && !Before.Equals(Pilot.View->GetRelativeTransform(),.01)))
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_DEATH FAIL map=%d role=%d captures=%d"),Pilot.Shared->MapId,ClassId,Shots);
    }
    else
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_DEATH PASS map=%d role=%d captures=%d"),Pilot.Shared->MapId,ClassId,Shots);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRagdollTest,"Frontier.Data.Ragdoll",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRagdollTest::RunTest(const FString&)
{
    using namespace FrontierRig;
    for(int32 Role=0;Role<6;++Role)
    for(int32 Angle=0;Angle<360;Angle+=45)
    {
        FFrontierRagdollState D;
        const FVector Tip(Role>=4?103.:75.,0,4.);
        D.Rest[Pelvis].SetTranslation(FVector(0,0,110));
        D.Rest[Spine].SetTranslation(FVector(0,0,129));
        D.Rest[Head].SetTranslation(FVector(2,0,173));
        D.Rest[Gun].SetTranslation(FVector(39,24,139));
        for(int32 J:{0,SideStride})
        {
            const double S=J?1.:-1.;
            D.Rest[ThighL+J].SetTranslation(FVector(0,S*14,109));
            D.Rest[KneeL+J].SetTranslation(FVector(12,S*16,62));
            D.Rest[AnkleL+J].SetTranslation(FVector(0,S*18,16));
            D.Rest[ShoulderL+J].SetTranslation(FVector(0,S*30,161));
            D.Rest[ElbowL+J].SetTranslation(FVector(12,S*36,128));
            D.Rest[WristL+J].SetTranslation(FVector(39,S*24,139));
        }
        D.Body.Plane(FVector::UpVector,FVector(0,0,Angle%90?-120.:0.));
        D.Bind(Role,FRotator(0,Angle,0).Vector(),FVector(75,0,0),.8,Tip);
        for(int32 Frame=0;Frame<=72;++Frame)
        {
            const double T=Frame/30.;
            D.Body.Advance(T);
            FTransform Out[Count];
            D.Skin(Out,Tip,true,T);
            for(int32 Joint=0;Joint<Spent;++Joint)
                if(Out[Joint].ContainsNaN() || !Out[Joint].GetRotation().IsNormalized())
                {
                    AddError(FString::Printf(TEXT("Invalid death transform role=%d yaw=%d frame=%d joint=%d"),
                        Role,Angle,Frame,Joint));
                    return false;
                }
            if(FVector::Distance(Out[Gun].TransformPosition(Tip),D.Body.P[FrontierRagdoll::Barrel])>.25)
            {
                AddError(TEXT("Released weapon left its simulated axis"));
                return false;
            }
        }
    }
    return true;
}
#endif
