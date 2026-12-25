#include "FrontierRig.h"
#include "FrontierGame.h"
#include "FrontierRigIK.h"
#include "FrontierAvatarMotion.h"
#include "FrontierShowcase.h"
#include "FrontierReaction.h"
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

FQuat WristTurn(const FrontierAvatarMotion::FExchange& Feed)
{
    const FQuat Tilt=FRotator(Feed.Pitch,Feed.Yaw,Feed.Roll).Quaternion();
    return FQuat::Slerp(FRotator(2,35,-79).Quaternion(),Tilt*FRotator(14,28,-81).Quaternion(),Feed.Grasp)
        *FRotator(90,0,0).Quaternion();
}

void ReachGun(FTransform* Pose,const FQuat& Aim,FVector Desired,bool Titan,const FrontierAvatarMotion::FExchange& Feed)
{
    // ScoutGear.Socket, SupportCenter and CycloneSupportCenter, in UE cm.
    const FVector Socket(0,0,-7.4);
    const FQuat Palm=Aim*FRotator(0,-14,0).Quaternion()*FRotator(90,0,0).Quaternion();
    const FQuat Support=Aim*WristTurn(Feed);
    const FVector Contact(Feed.HandX,Feed.HandY,Feed.HandZ);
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
    const bool Heavy=RoleIndex==4 || RoleIndex==5;
    const auto* Move=GetCharacterMovement();
    const FVector Local=GetActorQuat().UnrotateVector(GetVelocity());
    const float TurnRate=Seconds>0.f ? FMath::Clamp(Step.TurnDegrees/(Seconds*FFrontierMotion::TurnRate),-1.f,1.f) : 0.f;
    Gait.Advance(Seconds,float(Local.X),float(Local.Y),float(Local.Size2D()),Move->MaxWalkSpeed,
        TurnRate,Life<=0 || Move->IsMovingOnGround(),Rolling,Heavy,Reload);
    const float T=PilotMotion.Progress();
    const float Tuck=FFrontierGait::Smooth(5.f*FMath::Min(T,1.f-T));
    FQuat Fold=FQuat::Identity;
    double Lowering=17.*Tuck;
    if(Life<=0)
    {
        // The capsule remains fixed for retry. The body pitches back, knees
        // fold, and the last incoming bearing biases the shoulder roll.
        const FrontierReaction::FDown D(WorldFx.DownAge,Heavy);
        const double Lean=88.*D.Drop-4.*D.Settle;
        const double Side=WorldFx.DownSide*D.Drop;
        Fold=FRotator(Lean,16.*Side,11.*Side).Quaternion();
        Lowering=(Heavy?55.:62.)*(1.-FMath::Cos(FMath::DegreesToRadians(Lean)))-2.*D.Settle;
        // Death freezes the capsule, even in mid-jump. Only the visual rig
        // continues to fall to the deck sampled at the instant of impact.
        Lowering+=FMath::Min(WorldFx.DownDistance,
            .5*FrontierReaction::Gravity*WorldFx.DownAge*WorldFx.DownAge);
    }
    else if (Rolling)
    {
        const FVector Along=GetActorQuat().UnrotateVector(FVector(Step.X,Step.Y,0));
        Fold=FQuat(FVector(-Along.Y,Along.X,0).GetSafeNormal(SMALL_NUMBER,FVector::RightVector),
            2.f*PI*FFrontierGait::Smooth(T));
    }
    Suit->SetRelativeLocationAndRotation(Fold.RotateVector(FVector(0,0,-98))-FVector(0,0,Lowering),Fold);
    BreathPhase+=Seconds;
    BarrelAngle=FMath::Fmod(BarrelAngle+Seconds*1280.f*Gait.Spin,360.f);
    SuitRig.Solve(*this,Gait,Seconds,BreathPhase,Tuck,AimPitch,BarrelAngle,Reload,bEyes,false);
}

void FFrontierRig::Solve(AFrontierPilot& Pilot,const FFrontierGait& Gait,float Seconds,double Clock,
    float Tuck,float ElevationAngle,float Barrel,float ReloadTime,bool FirstPerson,bool Portrait)
{
    using namespace FrontierRig;
    const bool Breacher=ClassId==5;
    const bool Heavy=ClassId==4 || Breacher;
    const auto& Weapon=Pilot.Campaign.Classes[ClassId];
    const auto Phase=FrontierAvatarMotion::Phase(ReloadTime,Weapon.Reload);
    const auto Feed=FrontierAvatarMotion::Reload(ClassId,bOptical,Phase,Balance);
    const auto Stance=FrontierAvatarMotion::Stance(ClassId,bOptical);
    const double Collapse=!Portrait && Pilot.Life<=0?
        FrontierReaction::Smooth(Pilot.WorldFx.DownAge/(Heavy?.54f:.36f)):0.;
    const double Age=Gait.TimeSinceShot();
    const double Brace=Gait.Brace*(1.-Feed.Hold)*(1.-Tuck);
    const double Plant=Brace*(1.-.62*Gait.Speed);
    const bool Calm=Age>.8 && Phase<0 && Tuck<.01 && Gait.Air<.01 && Gait.Speed<.015 &&
        FMath::Abs(Gait.Turn)<.035 && !FirstPerson && FMath::Abs(ElevationAngle)<3.;
    IdleBlend=Portrait ? 1.:FMath::Clamp(IdleBlend+Seconds*(Calm?1.8:-8.),0.,1.);
    IdleTime=Portrait ? Clock:IdleBlend>0?IdleTime+Seconds:0.;
    const auto Idle=FrontierAvatarMotion::Idle(ClassId,Clock,IdleTime);
    const double Hurt=Portrait ? 0.:FrontierAvatarMotion::Pulse(.28-Pilot.Hurt,0,.044,.05,.28)*(1.-Tuck);
    const auto Act=Portrait?FrontierShowcase::Sample(ClassId,Clock):FrontierShowcase::FAct{};
    const double Scan=IdleBlend*(1.-Act.Attention);
    const double AimPitch=Portrait ? (Breacher?-22.:-23.)+29.*Act.Check-7.*Act.Wave-5.*Act.Vest:ElevationAngle;
    const double Ground=(1.-Gait.Air)*(1.-Tuck);
    const double Walk=FFrontierGait::Smooth(Gait.Speed/.53f)*Ground;
    const double Swing=FMath::Sin(Gait.Phase*2.*PI);
    const double Pivot=Gait.Turn*(1.-Gait.Speed)*Ground;
    const double Drive=Gait.Speed*Ground;
    const double Breath=FMath::Lerp(FMath::Sin(Clock*2.7),Idle.Breath,IdleBlend)*(1.-Gait.Speed)*Ground;
    const double Kick=FrontierAvatarMotion::Kick(Age,Stance)*(1.-Tuck)/(1.+.045*Balance);
    const double Absorb=Kick*FrontierAvatarMotion::Ramp(Age,0,.033);
    const double Side=Gait.Side*Walk;
    const double Forward=Gait.Forward*Walk;
    const double ContactPhase=FrontierAvatarMotion::StanceEnd(Gait.ContactEnd(),Side);
    const auto Weight=FrontierAvatarMotion::Transfer(Gait.Phase,ContactPhase,Walk,Gait.Speed,Side,Heavy);
    // Let the receiver settle just ahead of the shoulder. This visual recoil
    // follows the accepted shot timer and never changes the damage ray.
    const double Settle=Breacher?FrontierAvatarMotion::Pulse(Age,.081,.19,.208,.352)*(1.-Feed.Hold)*(1.-Tuck):0.;
    const double Sway=Breacher?FMath::Sin(Gait.Phase*2.*PI-.61)*Walk:0.;

    FTransform Pose[Count];
    const FQuat Tilt=FRotator(0,6.*Swing*Forward+10.*Side,Weight.BeltRoll).Quaternion();
    FVector Hips(-2.-2.4*Gait.Landing+Stance.HipX*Plant-1.5*Absorb,
        Weight.Across+Idle.Shift*IdleBlend+Stance.HipY*Plant-.5*Sway,
        (Breacher?108.75:110.8)+.45*Breath-.8*Drive-3.*Weight.Compression-7.*Gait.Landing-5.*Tuck+Stance.HipZ*Plant-.9*Absorb-2.*Hurt-21.*Collapse);
    FVector Root[2],Ankle[2];
    FQuat Boot[2];
    FCollisionQueryParams GroundCheck(SCENE_QUERY_STAT(FrontierRigFeet),false,&Pilot);
    if (const auto* OwnerModel=Model.Get()) GroundCheck.AddIgnoredActor(OwnerModel);
    for (int32 I=0;I<2;++I)
    {
        const double S=I ? 1. : -1.;
        const double FootTime=FrontierAvatarMotion::FootPhase(
            FMath::Fmod(double(Gait.Phase)+I*.5,1.),Gait.ContactEnd(),Side);
        auto LocalTrack=Gait;
        LocalTrack.Phase=float(FootTime);
        const auto Foot=LocalTrack.Foot(false);
        const auto Support=FrontierAvatarMotion::Sole(FootTime,Gait.ContactEnd(),Forward,Side,Foot.Lift);
        const double Along=Foot.Depth*Walk*(1.+.24*FMath::Min(0.,Forward));
        const double Lateral=FrontierAvatarMotion::Outward(Walk,Side,Along,S);
        const double L=Support.Clearance*Walk*(1.-.49*FMath::Abs(Side)+.36*FMath::Min(0.,Forward));
        const double Pitch=FMath::Clamp(Support.Roll+Along*.48*Forward*FMath::Min(1.,L/10.),-29.,19.)
            -Gait.Air*(16.+9.*Gait.Lead*S)-Tuck*34.;
        const double Yaw=S*(5.-3.*Walk)+10.*Side;
        Boot[I]=FRotator(Pitch,Yaw,0).Quaternion();
        const double Toe=Pitch<0 ? (Heavy?24.55:23.8) : (Heavy?11.75:11.6);
        const double Angle=FMath::DegreesToRadians(Pitch);
        const double Floor=16.26*FMath::Cos(Angle)+Toe*FMath::Abs(FMath::Sin(Angle));
        const double Depth=-1.4+Along*Gait.Forward+S*9.*Side+10.*Pivot*Swing*S
            -(Breacher?S*(8.+3.*Brace)*(1.-Walk)*Ground:0.);
        const double Lift=L+6.8*FMath::Max(0.,S*Swing)*FMath::Abs(Pivot);
        Ankle[I]=FVector(Depth+Gait.Air*(24.*S*Gait.Lead-9.)-Tuck*20.-Collapse*(13.+S*6.),
            S*(Lateral+(Heavy ? 6.8-3.4*Walk : 0.)+2.8*Gait.Air),Floor+Lift
            +Gait.Air*(18.+8.*S*Gait.Lead)+36.*Tuck);
        const bool Contact=!Portrait && !Pilot.Shuttle && Seconds>0 && Ground>.6 && Pilot.GetCharacterMovement()->IsMovingOnGround();
        const bool Hold=Contact && Walk>.02 && Support.Anchor>0.;
        const FVector Heading=FRotator(0,Yaw,0).Vector();
        if (Hold)
        {
            // Let the ankle rock around the planted point instead of sliding
            // the whole boot as the toe lifts. Never cross the opposite boot.
            const double Roll=-16.26*FMath::Sin(Angle)+(Angle<0?Toe:-Toe)*(1.-FMath::Cos(Angle));
            const FVector Rock=Heading*Roll;
            if (!Planted[I]) FixedFoot[I]=Pilot.GetActorTransform().TransformPosition(Ankle[I]-Rock);
            else
            {
                FVector Delta=Pilot.GetActorTransform().InverseTransformPosition(FixedFoot[I])+Rock-Ankle[I];
                Delta.Z=0;
                // A lateral reversal can move the ideal contact point across
                // the other leg. Bound the correction to the same side.
                const double Pin=Walk*Support.Anchor*FrontierAvatarMotion::Ramp(Ground,.60,.97);
                Ankle[I]+=Delta.GetClampedToMaxSize(Heavy?23.:20.)*Pin;
                Ankle[I].Y=S*FMath::Max(Heavy?11.2:9.3,S*Ankle[I].Y);
            }
        }
        Planted[I]=Hold;
        if (!Portrait && Pilot.Shuttle)
        {
            // The cutscene suit is away from its capsule. Use the actual ramp at
            // heel and toe instead of a physics query at the player's spawn.
            const double A=Pilot.RampRise(Depth+FrontierRigIK::Heel);
            const double B=Pilot.RampRise(Depth+FrontierRigIK::Toe);
            const double Grade=(B-A)/(FrontierRigIK::Toe-FrontierRigIK::Heel);
            const FVector Normal=FVector(-Grade,0,1).GetSafeNormal();
            Boot[I]=FQuat::FindBetweenNormals(FVector::UpVector,Normal)*Boot[I];
            Ankle[I].Z+=A-Grade*FrontierRigIK::Heel+Floor*(1./Normal.Z-1.);
            FootOffset[I]=0.f;
            FootNormal[I]=FVector::UpVector;
        }
        else if (Contact)
        {
            const FVector P=Pilot.Feet()+Pilot.GetActorQuat().RotateVector(FVector(Ankle[I].X,Ankle[I].Y,0));
            const FVector AlongWorld=Pilot.GetActorQuat().RotateVector(Heading);
            const FVector AcrossWorld=FVector::CrossProduct(FVector::UpVector,AlongWorld);
            auto Probe=[&](double X)
            {
                const FVector At=P+X*AlongWorld;
                FHitResult Hit;
                if (!Pilot.GetWorld()->LineTraceSingleByChannel(Hit,At+FVector(0,0,39),At-FVector(0,0,34),
                    ECC_Visibility,GroundCheck)) return FrontierRigIK::FContact{};
                const FVector N=Hit.ImpactNormal;
                return FrontierRigIK::Contact(Hit.ImpactPoint.Z-At.Z+2.,N.Dot(AlongWorld),N.Dot(AcrossWorld),N.Z);
            };
            const auto ContactPlane=FrontierRigIK::FootPlane(Probe(FrontierRigIK::Heel),Probe(FrontierRigIK::Toe));
            const FVector Target=(FVector::UpVector-AlongWorld*ContactPlane.Forward-AcrossWorld*ContactPlane.Side).GetSafeNormal();
            FootNormal[I]=FMath::Lerp(FootNormal[I],Target,1.-FMath::Exp(-35.*Seconds)).GetSafeNormal();
            // Ascend at a crest immediately, but filter downward seams.
            FootOffset[I]=FMath::Max(float(FMath::Clamp(ContactPlane.Rise,-34.,34.)),FootOffset[I]-450.f*Seconds);
            const double Fit=(1.-FrontierAvatarMotion::Ramp(Lift,2.5,17.))*Ground;
            const FVector Normal=Pilot.GetActorQuat().UnrotateVector(FootNormal[I]);
            const FVector Up=FMath::Lerp(FVector::UpVector,Normal,Fit).GetSafeNormal();
            Boot[I]=FQuat::FindBetweenNormals(FVector::UpVector,Up)*Boot[I];
            Ankle[I].Z+=Ground*FootOffset[I]+Floor*(1./FMath::Max(.76,Up.Z)-1.);
        }
        else
        {
            FootOffset[I]=0.f;
            FootNormal[I]=FVector::UpVector;
        }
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
            Breacher ? FVector(-2.,S*26.,7.):Heavy && I ? FVector(-3.6,23.8,8.9):FVector(0,S*12.135922,8.009708))*Pose[Pelvis];
        Pose[HemL+J]=FTransform(FRotator(-4.-7.*Drive*Swing+Breath+S*7.*Sway,0,S*(3.+8.*Gait.Air)),
            Breacher ? FVector(0.,S*.4,-18.):Heavy && I ? FVector(-3.6,4.1,-24.9):FVector(0,S*4.368932,-33.009702))*Pose[CoatL+J];
    }
    const double Pulse=IdleBlend*Breath;
    const double HeadPitch=Portrait?0.:AimPitch;
    const FQuat Torso=FRotator(
        -4.-7.*Forward-4.*Gait.Air-10.*Gait.Landing-24.*Tuck+4.4*Absorb+.24*HeadPitch+6.*Hurt
            +1.25*Pulse+Brace*Stance.SpinePitch-2.8*Feed.Hold+Act.Bow-7.*Collapse-1.65*Settle,
        (Heavy?8.:16.)-4.*Swing*Forward+3.*Gait.Turn+Scan*Idle.ChestYaw
            +Brace*Stance.SpineYaw+3.8*Absorb-7.*Feed.Hold+Act.Twist,
        4.*Side+3.*Gait.Turn+Weight.ShoulderRoll+.82*Idle.Shift*IdleBlend
            +Brace*Stance.SpineRoll+2.1*Absorb+3.4*Hurt+1.4*Sway).Quaternion();
    Pose[Spine]=FTransform(Torso,Pose[Pelvis].TransformPosition(FVector(0,0,18.689322)));
    Pose[Head]=FTransform(FRotator(.65*HeadPitch+.68*Breath-2.*Absorb-12.*Tuck+Scan*Idle.HeadPitch-12.*Feed.Hold+Act.Pitch,
        5.*Gait.Turn+Scan*Idle.HeadYaw+Feed.Hold*9.+Act.Yaw,2.*Side-.45*Idle.Shift*IdleBlend+Weight.NeckRoll),
        Pose[Spine].TransformPosition(FVector(Heavy?2.4:0.,0,Heavy?43.8:40.048552)));
    const FQuat Rest=FRotator((Breacher?5.4:3.2)*Kick-2.6*Settle-10.*Tuck-4.*Gait.Air+.6*Breath-1.6*Drive*Swing,
        Gait.Turn+Act.Check*(Heavy?6.:17.)+Act.Vest*9.+1.2*Sway-(Breacher && Portrait?25.:0.),
        1.8*Side+Stance.Cant*Brace+Act.Check*29.).Quaternion();
    const FQuat Turn=FRotator((Heavy?6.:9.)-3.*Feed.Pull+3.*Feed.Latch,Heavy?12.:21.,
        (Heavy?31.:38.)+.8*Balance).Quaternion();
    const FQuat Aim=FQuat::Slerp(Rest,Turn,Feed.Hold);
    if (!FirstPerson)
    {
        const FQuat Elevation=FRotator(AimPitch*(1.-.72*Feed.Hold),0,0).Quaternion();
        const FVector Shoulder=Pose[Spine].TransformPosition(FVector(0,0,Heavy?34.7:31.310678));
        const FVector BreachGrip=Portrait?FVector(41.,16.,-11.):FVector(37.,12.,-18.);
        const FVector Carry=(Breacher?BreachGrip:FVector(Heavy?39.8:38.6,Heavy?49.:14.5,Heavy?-18.:-13.3))
            +FVector(Stance.GripX,Stance.GripY,Stance.GripZ)*Brace;
        const FVector Pocket=(Breacher?FVector(32.4,9.,-13.2):FVector(Heavy?29.7:29.8,Heavy?33.4:8.4,Heavy?-16.3:-17.4))
            +FVector(0,0,1.2*Feed.Pull+1.4*Feed.Latch);
        const FVector Grip=Shoulder+Elevation.RotateVector(FMath::Lerp(Carry,Pocket,Feed.Hold))
            +FVector(-4.2*Kick-14.*Tuck+.81*Settle,.82*Sway,.4*Breath);
        const FVector Inspection=Act.Check*FVector(-5.,Heavy?-9.:0.,9.)+(Act.Wave+Act.Vest)*FVector(-2.,7.,-4.)
            +Act.LowReady*FVector(-6.,0.,-13.);
        ReachGun(Pose,Elevation*Aim,Grip+Inspection,Heavy,Feed);
        if (Act.Wave+Act.Vest>0.)
        {
            // Free the support arm from the gun, leaving the firing hand and its
            // socket aligned. Lift in an arc outside the shoulder, then wave.
            const FVector RootL=Pose[ShoulderL].GetTranslation();
            const double Mix=Act.Wave+Act.Vest;
            const FVector Wave=RootL+FVector(22.,-18.+13.*Act.Sweep,27.+1.8*Act.Sweep);
            const FVector Chest=Pose[Spine].TransformPosition(FVector(Heavy?32.:24.,-12.,19.));
            const FVector PalmEnd=FMath::Lerp(Pose[WristL].GetTranslation(),Act.Wave>0?Wave:Chest,Mix)
                +FVector(7.,-24.,3.)*(Mix*(1.-Mix)*4.);
            const FQuat Palm=FQuat::Slerp(Pose[WristL].GetRotation(),Act.Wave>0?
                FRotator(2,0,178+Act.Sweep*24.).Quaternion():FRotator(-95,8,2).Quaternion(),Mix);
            const FVector A(0,Heavy?-5.6:-6.0679615,Heavy?-35.1:-30.09708);
            const FVector B(0,Heavy?-1.6:-1.4563113,Heavy?-31.2:-25.970876);
            const FVector Reach=(PalmEnd-RootL).GetClampedToMaxSize(A.Size()+B.Size()-.7);
            SolveChain(Pose,ShoulderL,RootL,RootL+Reach,FVector(-.23,-.8,-1.),A,B,Palm);
        }
    }
    else
    {
        // Keep the gun in camera space through vertical aim, including the
        // automatic wall fallback. Tilt during reload is a rotation at the grip.
        const FQuat Eyes=Pilot.View->GetRelativeRotation().Quaternion();
        // The tall Cyclone receiver used to cover the crosshair. This offset
        // changes only the first-person rig, never the physical muzzle or aim.
        const FVector Grip=ClassId==4?FVector(50.,45.,-31.):FVector(41.,21.,-29.);
        const FVector Pocket=ClassId==4?FVector(61.,18.6,-5.6):FVector(51.4,8.3,-11.5);
        const FVector Hold=FMath::Lerp(Grip,Pocket,Feed.Hold)+FVector(-2.2*Kick+.64*Settle,Drive*Swing,.6*Breath);
        // Keep solving the hidden hierarchy so switching view never reveals stale arms.
        ReachGun(Pose,Eyes*Aim,FVector(0,0,169)+Eyes.RotateVector(Hold),Heavy,Feed);
        Pose[Gun]=FTransform(Eyes*Aim,FVector(0,0,169)+Eyes.RotateVector(Hold));
    }
    Pose[Rotor]=FTransform(FRotator(0,0,Barrel),FVector(29.6,0,-18))*Pose[Gun];
    const FVector Spare=FVector(Feed.X,Feed.Y,Feed.Z)+FVector(-8.4,-17.,-21.)*Feed.Spare;
    Pose[Magazine]=FTransform(FRotator(Feed.Pitch,Feed.Yaw,Feed.Roll),Spare)*Pose[Gun];
    const auto Released=FrontierAvatarMotion::Reload(ClassId,bOptical,.45,Balance);
    const double T=Feed.Drop;
    const FVector Fall(Released.X-3.5*T,Released.Y-14.*T,Released.Z-65.*T*T-7.*T);
    Pose[Spent]=FTransform(FRotator(Released.Pitch-100.*T,15.+25.*T,Released.Roll+80.*T),Fall,
        FVector(FMath::Max(.0001,Feed.Scale)))*Pose[Gun];
    const FQuat Wrist=WristTurn(Feed);
    const FVector CuffDirection=Pose[Gun].GetRotation().UnrotateVector(
        Pilot.View->GetRelativeRotation().RotateVector(FVector(-.78,ClassId==4?-.24:-.48,-.94).GetSafeNormal()));
    const FQuat Cuff=FQuat::FindBetweenNormals(Wrist.GetAxisZ(),CuffDirection)*Wrist;
    const FVector Hand=FVector(Feed.HandX,Feed.HandY,Feed.HandZ)+Cuff.GetAxisZ()*7.4;
    Pose[Sleeve]=FTransform(Cuff,Hand)*Pose[Gun];
    Muzzle=Pose[Gun].TransformPosition(BarrelTip);
    Apply(Pose,Portrait);
}
