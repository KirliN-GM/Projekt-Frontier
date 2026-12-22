#include "FrontierRig.h"
#include "FrontierGame.h"
#include "FrontierRigIK.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

namespace FrontierRig
{
constexpr double UpperLeg=48.35035, LowerLeg=47.088;
constexpr double LegReach=UpperLeg+LowerLeg-.25;

void SolveChain(FTransform* Pose,int32 Key,FVector Root,FVector End,FVector Pole,FVector A,FVector B,FQuat Extremity)
{
    const FVector Bend=FrontierRigIK::Bend(Root,End,Pole,A.Size(),B.Size());
    const FQuat Upper=FQuat::FindBetweenNormals(A.GetSafeNormal(),(Bend-Root).GetSafeNormal());
    const FQuat Lower=FQuat::FindBetweenNormals(B.GetSafeNormal(),(End-Bend).GetSafeNormal());
    Pose[Key]=FTransform(Upper,Root);
    Pose[Key+1]=FTransform(Lower,Bend);
    Pose[Key+2]=FTransform(Extremity,End);
}

void ReachGun(FTransform* Pose,const FQuat& Aim,FVector Desired,bool Titan,double Load)
{
    // ScoutGear.Socket, SupportCenter and CycloneSupportCenter, in UE cm.
    const FVector Socket(0,0,-7.4);
    const FQuat Palm=Aim*FRotator(0,-14,0).Quaternion()*FRotator(90,0,0).Quaternion();
    const FQuat Support=Aim*FRotator(2,35,-79).Quaternion()*FRotator(90,0,0).Quaternion();
    const FVector Carry=Titan ? FVector(19.4,-36,9) : FVector(18.7,-2.2,-1.8);
    const FVector Feed=Titan ? FVector(7,-20,-7) : FVector(8,-3,-9);
    const FVector Contact=FMath::Lerp(Carry,Feed,Load);
    const FVector Left=Aim.RotateVector(Contact)-Support.RotateVector(Socket);
    const FVector Right=-Palm.RotateVector(Socket);
    const FVector L=Pose[Spine].TransformPosition(FVector(0,Titan?-30.:-22.815534,Titan?34.7:31.310678));
    const FVector R=Pose[Spine].TransformPosition(FVector(0,Titan?30.:22.815534,Titan?34.7:31.310678));
    const FVector Upper(0,Titan?5.6:6.0679615,Titan?-35.1:-30.09708);
    const FVector Lower(0,Titan?1.6:1.4563113,Titan?-31.2:-25.970876);
    const FVector Grip=FrontierRigIK::FitGrip(Desired,L-Left,R-Right,Upper.Size()+Lower.Size()-1.15);
    const FVector Mirror(1,-1,1);
    SolveChain(Pose,ShoulderL,L,Grip+Left,FVector(-.23,-.8,-1.),Upper*Mirror,Lower*Mirror,Support);
    SolveChain(Pose,ShoulderR,R,Grip+Right,FVector(-.31,1.,-.92),Upper,Lower,Palm);
    Pose[Gun]=FTransform(Aim,Grip);
}
}

FVector AFrontierPilot::VisualMuzzle() const
{
    return Suit->GetComponentTransform().TransformPosition(SuitRig.Muzzle);
}

void AFrontierPilot::UpdatePose(float Seconds,const FFrontierMotion::FStep& Step)
{
    using namespace FrontierRig;
    const bool Rolling=PilotMotion.Dodging();
    const bool Heavy=RoleIndex==4;
    const auto* Move=GetCharacterMovement();
    const FVector Local=GetActorQuat().UnrotateVector(GetVelocity());
    const float TurnRate=Seconds>0.f ? FMath::Clamp(Step.TurnDegrees/(Seconds*FFrontierMotion::TurnRate),-1.f,1.f) : 0.f;
    Gait.Advance(Seconds,float(Local.X),float(Local.Y),float(Local.Size2D()),Move->MaxWalkSpeed,
        TurnRate,Move->IsMovingOnGround(),Rolling,Heavy,Reload);
    const float T=PilotMotion.Progress();
    const float Tuck=FFrontierGait::Smooth(5.f*FMath::Min(T,1.f-T));
    FQuat Fold=FRotator(0,0,Life<=0 ? 88.f:0.f).Quaternion();
    if (Rolling)
    {
        const FVector Along=GetActorQuat().UnrotateVector(FVector(Step.X,Step.Y,0));
        Fold=FQuat(FVector(-Along.Y,Along.X,0).GetSafeNormal(SMALL_NUMBER,FVector::RightVector),
            2.f*PI*FFrontierGait::Smooth(T));
    }
    const double Lowering=Life<=0 ? 53. : 17.*Tuck;
    Suit->SetRelativeLocationAndRotation(Fold.RotateVector(FVector(0,0,-98))-FVector(0,0,Lowering),Fold);
    BreathPhase=FMath::Fmod(BreathPhase+Seconds*1.95f,2.f*PI);
    BarrelAngle=FMath::Fmod(BarrelAngle+Seconds*1280.f*Gait.Spin,360.f);

    const double Ground=(1.-Gait.Air)*(1.-Tuck);
    const double Walk=FFrontierGait::Smooth(Gait.Speed/.53f)*Ground;
    const double Swing=FMath::Sin(Gait.Phase*2.*PI);
    const double Pivot=Gait.Turn*(1.-Gait.Speed)*Ground;
    const double Drive=Gait.Speed*Ground;
    const double Breath=FMath::Sin(BreathPhase)*(1.-Gait.Speed)*Ground;
    const double Kick=Gait.Recoil*(Heavy ? .48:1.);
    const double Side=Gait.Side*Walk;
    const double Forward=Gait.Forward*Walk;

    FTransform Pose[Count];
    const FQuat Tilt=FRotator(0,6.*Swing*Forward+10.*Side,1.8*Walk*Swing).Quaternion();
    FVector Hips(-2.-2.4*Gait.Landing,-2.2*Swing*Walk,
        110.8+.45*Breath-(.8+3.*Swing*Swing)*Drive-7.*Gait.Landing-5.*Tuck);
    FVector Root[2],Ankle[2];
    FQuat Boot[2];
    FCollisionQueryParams GroundCheck(SCENE_QUERY_STAT(FrontierRigFeet),false,this);
    if (const auto* OwnerModel=Suit->GetChildActor()) GroundCheck.AddIgnoredActor(OwnerModel);
    for (int32 I=0;I<2;++I)
    {
        const double S=I ? 1. : -1.;
        const auto Foot=Gait.Foot(I!=0);
        const double Along=Foot.Depth*Walk*(1.+.24*FMath::Min(0.,Forward));
        const double Lateral=FMath::Max(10.3,15.4-2.9*Walk+8.4*FMath::Abs(Side)+S*Along*Side*.53);
        const double L=Foot.Lift*Walk*(1.-.49*FMath::Abs(Side)+.36*FMath::Min(0.,Forward));
        const double Pitch=FMath::Clamp(Along*.48*Forward,-23.,16.)*FMath::Min(1.,L/10.)
            -Gait.Air*(16.+9.*Gait.Lead*S)-Tuck*34.;
        const double Yaw=S*(5.-3.*Walk)+10.*Side;
        Boot[I]=FRotator(Pitch,Yaw,0).Quaternion();
        const double Toe=Pitch<0 ? 23.8 : 11.6;
        const double Angle=FMath::DegreesToRadians(Pitch);
        const double Floor=16.26*FMath::Cos(Angle)+Toe*FMath::Abs(FMath::Sin(Angle));
        const double Depth=-1.4+Along*Gait.Forward+S*9.*Side+10.*Pivot*Swing*S;
        const double Lift=L+6.8*FMath::Max(0.,S*Swing)*FMath::Abs(Pivot);
        Ankle[I]=FVector(Depth+Gait.Air*(24.*S*Gait.Lead-9.)-Tuck*20.,
            S*(Lateral+(Heavy ? 6.8-3.4*Walk : 0.)+2.8*Gait.Air),Floor+Lift
            +Gait.Air*(18.+8.*S*Gait.Lead)+36.*Tuck);
        // Probe only near the deck. Never pull a jumping leg toward a catwalk.
        float Offset=0.f;
        if (Seconds>0 && Ground>.6 && Move->IsMovingOnGround())
        {
            const FVector P=Feet()+GetActorQuat().RotateVector(FVector(Ankle[I].X,Ankle[I].Y,0));
            FHitResult Hit;
            if (GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,26),P-FVector(0,0,26),ECC_Visibility,GroundCheck)
                && Hit.ImpactNormal.Z>.66)
                Offset=FMath::Clamp(float(Hit.ImpactPoint.Z-P.Z+2.),-22.f,22.f);
        }
        SuitRig.FootOffset[I]=Seconds>0 ? FMath::FInterpTo(SuitRig.FootOffset[I],Offset,Seconds,19.f) : 0.f;
        Ankle[I].Z+=Ground*SuitRig.FootOffset[I];
        Root[I]=Tilt.RotateVector(FVector(0,S*(Heavy?13.8:10.436893),Heavy?-1.:-.9708643));
        const FVector Span=Ankle[I]-Hips-Root[I];
        const double Limit=Ankle[I].Z-Root[I].Z+FMath::Sqrt(FMath::Max(0.,LegReach*LegReach-Span.SizeSquared2D()));
        Hips.Z=FrontierRigIK::LimitHeight(Hips.Z,Limit);
    }
    Pose[Pelvis]=FTransform(Tilt,Hips);
    for (int32 I=0;I<2;++I)
    {
        const double S=I ? 1. : -1.;
        const int32 J=I*SideStride;
        SolveChain(Pose,ThighL+J,Hips+Root[I],Ankle[I],FVector(1,S*.12+Side*.25,0),
            FVector(0,S*2.1844663,-48.300976),FVector(0,S*.24271756,-47.087377),Boot[I]);
        Pose[CoatL+J]=FTransform(FRotator(-7.-9.*Forward-7.*S*Swing*Walk,5.*S*Swing*Drive,S*4.+Side*7.),
            FVector(0,S*12.135922,8.009708))*Pose[Pelvis];
        Pose[HemL+J]=FTransform(FRotator(-4.-7.*Drive*Swing+Breath,0,S*(3.+8.*Gait.Air)),
            FVector(0,S*4.368932,-33.009702))*Pose[CoatL+J];
    }
    const FQuat Torso=FRotator(-4.-7.*Forward-4.*Gait.Air-10.*Gait.Landing-24.*Tuck+Kick+.24*AimPitch,
        (Heavy?8.:16.)-4.*Swing*Forward+3.*Gait.Turn,4.*Side+3.*Gait.Turn+Swing*Drive).Quaternion();
    Pose[Spine]=FTransform(Torso,Pose[Pelvis].TransformPosition(FVector(0,0,18.689322)));
    Pose[Head]=FTransform(FRotator(.65*AimPitch+.9*Breath-2.*Kick-12.*Tuck,5.*Gait.Turn,2.*Side),
        Pose[Spine].TransformPosition(FVector(Heavy?2.4:0.,0,Heavy?43.8:40.048552)));
    const FQuat Aim=FRotator(3.2*Kick-21.*Gait.Load-10.*Tuck-4.*Gait.Air+.6*Breath-1.6*Drive*Swing,
        Gait.Turn,1.8*Side).Quaternion();
    {
        const FQuat Elevation=FRotator(AimPitch,0,0).Quaternion();
        const FVector Shoulder=Pose[Spine].TransformPosition(FVector(0,0,Heavy?34.7:31.310678));
        const FVector Carry=FVector(Heavy?39.8:38.6,Heavy?49.:14.5,Heavy?-18.:-13.3);
        const FVector Grip=Shoulder+Elevation.RotateVector(Carry)+FVector(-2.2*Kick-14.*Tuck,0,.4*Breath-1.6*Gait.Load);
        ReachGun(Pose,Elevation*Aim,Grip,Heavy,Gait.Load);
    }
    if (bEyes)
    {
        // Keep the gun in camera space through vertical aim, including the
        // automatic wall fallback. Tilt during reload is a rotation at the grip.
        const FQuat Eyes=View->GetRelativeRotation().Quaternion();
        const FVector Grip(Heavy?50.:41.,Heavy?33.:21.,Heavy?-17.:-29.);
        Pose[Gun]=FTransform(Eyes*Aim,FVector(0,0,169)+Eyes.RotateVector(Grip+FVector(-2.2*Kick,Drive*Swing,.6*Breath)));
    }
    Pose[Rotor]=FTransform(FRotator(0,0,BarrelAngle),FVector(29.6,0,-18))*Pose[Gun];
    SuitRig.Muzzle=Pose[Gun].TransformPosition(Campaign.Classes[RoleIndex].Muzzle-JointRest.FindRef(TEXT("weapon")));
    SuitRig.Apply(*this,Pose);
}
