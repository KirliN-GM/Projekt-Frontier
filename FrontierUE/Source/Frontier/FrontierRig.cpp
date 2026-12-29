#include "FrontierRig.h"
#include "FrontierGame.h"
#include "FrontierRigIK.h"
#include "FrontierAvatarMotion.h"
#include "FrontierBodyMotion.h"
#include "FrontierOperatorAction.h"
#include "FrontierShowcase.h"
#include "FrontierReaction.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierFlight.h"
#include "Misc/AutomationTest.h"
#include "FrontierMenuSave.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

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
    return FQuat::Slerp(FRotator(2,35,-79).Quaternion(),Tilt*FRotator(14.,28.-5.*Feed.Thumb,-81.).Quaternion(),Feed.Grasp)
        *FRotator(90,0,0).Quaternion();
}

void Articulate(FTransform* Pose,const FTransform& Palm,double Release,double TriggerPressure,
    bool Folding,bool TriggerHand)
{
    using namespace FrontierOperatorAction;
    for(int32 I=0;I<4;++I)
    {
        const auto Joint=Flex(I,Release,0.);
        const FVector Root(3.82,-4.22,-3.85-I*2.67);
        Pose[FingerIndex+I]=FTransform(FRotator(Joint.Spread,Joint.Proximal,0.),Root)*Palm;
        if(Folding)
            Pose[TipIndex+I]=FTransform(FRotator(0.,Joint.Distal,0.),FVector(RootLength(I),0,0))*Pose[FingerIndex+I];
    }
    Pose[FingerThumb]=FTransform(FRotator(-23.,Flex(0,Release,0.).Thumb,-14.),FVector(-4.82,3.98,-3.81))*Palm;
    if(TriggerHand)
    {
        const auto Hook=Flex(0,.35*(1.-TriggerPressure),TriggerPressure);
        Pose[FingerTrigger]=FTransform(FRotator(-Hook.Spread,-Hook.Proximal,0.),FVector(3.82,4.22,-3.85))*Pose[WristR];
    }
}

// Rotate the visible barrel about its grip. The sight lies on the extension
// of the bore (not the grip), even for a minigun with its rotor below the hand.
// The server owns the shot. Arm motion never rotates a pilot or their camera.
static FQuat SightRotation(FQuat Carry,const FVector& ToSight,const FVector& Tip)
{
    const double Along2=ToSight.SizeSquared()-Tip.Y*Tip.Y-Tip.Z*Tip.Z;
    if (Along2<=FMath::Square(Tip.X+2.)) return Carry;
    const FVector Local(FMath::Sqrt(Along2),Tip.Y,Tip.Z);
    const auto From=Carry.RotateVector(Local).GetSafeNormal();
    const auto Toward=ToSight.GetSafeNormal();
    if (From.Dot(Toward)<.72) return Carry; // contact beside or behind the barrel
    return (FQuat::FindBetweenNormals(From,Toward)*Carry).GetNormalized();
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
#if WITH_DEV_AUTOMATION_TESTS
    const bool DeathAudit=bCheckRun && Seconds>0 && FParse::Param(FCommandLine::Get(),TEXT("FrontierDeathAudit"));
    if(DeathAudit && FrameIndex==6)
    {
        int32 Mode=1;
        FParse::Value(FCommandLine::Get(),TEXT("FrontierDeathView="),Mode);
        Preferences->ViewMode=FMath::Clamp(Mode,0,2);
    }
    if(DeathAudit && FrameIndex==36 && PilotGear->Life>0)
    {
        PilotGear->Life=0;
        PilotGear->PilotMotion.Stop();
        GetCharacterMovement()->DisableMovement();
        Shared->WorldFx.ArmorHit(*this,Feet()+GetActorForwardVector()*420.+GetActorRightVector()*185.+FVector(0,0,120),60.f);
    }
#endif
    const bool Rolling=PilotGear->Life>0 && PilotGear->PilotMotion.Dodging();
    const bool Heavy=RoleIndex==4 || RoleIndex==5;
    const auto* Move=GetCharacterMovement();
    const FVector Local=GetActorQuat().UnrotateVector(GetVelocity());
    const float TurnRate=Seconds>0.f ? FMath::Clamp(Step.TurnDegrees/(Seconds*FFrontierMotion::TurnRate),-1.f,1.f) : 0.f;
    Gait.Advance(Seconds,float(Local.X),float(Local.Y),float(Local.Size2D()),Move->MaxWalkSpeed,
        TurnRate,PilotGear->Life<=0 || Move->IsMovingOnGround(),Rolling,Heavy,PilotGear->Reload,
        float(Local.Z)/FFrontierMotion::JumpSpeedCm);
    if (Rolling && (Step.X!=0.f || Step.Y!=0.f))
    {
        const FVector Along=GetActorQuat().UnrotateVector(FVector(Step.X,Step.Y,0)).GetSafeNormal();
        Gait.RollX=float(Along.X);
        Gait.RollY=float(Along.Y);
    }
    const FrontierBodyMotion::FRoll Roll(Rolling?PilotGear->PilotMotion.Progress():0.,Gait.RollX,Gait.RollY,Heavy);
    const float Tuck=float(Roll.Tuck);
    FQuat Fold=FQuat::Identity;
    const double Lowering=Roll.Sink;
    if (Rolling)
    {
        Fold=FQuat(FVector(-Gait.RollY,Gait.RollX,0).GetSafeNormal(SMALL_NUMBER,FVector::RightVector),
            2.*UE_DOUBLE_PI*Roll.Turns);
    }
    Suit->SetRelativeLocationAndRotation(Fold.RotateVector(FVector(0,0,-98))-FVector(0,0,Lowering),Fold);
    BreathPhase+=Seconds;
    BarrelAngle=FMath::Fmod(BarrelAngle+Seconds*1280.f*Gait.Spin,360.f);
    SuitRig.Solve(*this,Gait,Seconds,BreathPhase,Tuck,AimPitch,BarrelAngle,PilotGear->Life>0?PilotGear->Reload:0.f,PilotGear->Life>0 && bEyes,false);
#if WITH_DEV_AUTOMATION_TESTS
    if(DeathAudit && PilotGear->Life<=0)SuitRig.VerifyDeath(*this);
#endif
}

void FFrontierRig::Solve(AFrontierPilot& Pilot,const FFrontierGait& Gait,float Seconds,double Clock,
    float Tuck,float ElevationAngle,float Barrel,float ReloadTime,bool FirstPerson,bool Portrait)
{
    using namespace FrontierRig;
    if(!Portrait && !bCompanion)
    {
        if(Pilot.PilotGear->Life>0)
        {
            if(Death)EndDeath(Pilot);
            LastVelocity=Pilot.GetVelocity();
        }
        else if(Death && Pilot.Shared->WorldFx.DownAge>=.18f)
        {
            DeathPose(Pilot,nullptr);
            return;
        }
    }
    const bool Breacher=ClassId==5;
    const bool Heavy=ClassId==4 || Breacher;
    // The six tailored suits share joint anchors. Heavy governs momentum
    // and how the weapon is held, independently of skeleton proportions.
    const bool Wide=bTailored || Heavy;
    const bool Hands=bTailored || Breacher;
    const auto& Weapon=Pilot.Campaign.Classes[ClassId];
    auto Phase=FrontierAvatarMotion::Phase(ReloadTime,Weapon.Reload);
    const auto Stance=FrontierAvatarMotion::Stance(ClassId,bOptical);
    const double Collapse=!Portrait && !bCompanion && Pilot.PilotGear->Life<=0?
        FrontierReaction::Smooth(Pilot.Shared->WorldFx.DownAge/(Heavy?.54f:.36f)):0.;
    const FrontierBodyMotion::FFall Fall(!Portrait && !bCompanion && Pilot.PilotGear->Life<=0?
        Pilot.Shared->WorldFx.DownAge/(Heavy?1.07:.66):0.);
    const double HurtSide=Pilot.Shared->WorldFx.DownSide*Collapse;
    const FrontierBodyMotion::FRoll Dodge(Tuck>0 ? Pilot.PilotGear->PilotMotion.Progress():0.,Gait.RollX,Gait.RollY,Heavy);
    const FrontierBodyMotion::FFlight Flight(Gait.Vertical,Gait.Air*(1.-Collapse)*(1.-Tuck));
    const double Age=Gait.TimeSinceShot();
    const auto& Signal=FrontierOperatorAction::Signals[ClassId];
    double Activation=!bCompanion && !Portrait && Pilot.PilotGear->PowerLeft>0 && Pilot.PilotGear->Life>0 && !Pilot.Shared->Shuttle ?
        FMath::Max(0.,double(Weapon.Duration-Pilot.PilotGear->PowerLeft)) : -1.;
#if WITH_DEV_AUTOMATION_TESTS
    // Sample the real pose solver at fixed keyframes without modifying the
    // weapon, ability timer, inputs or player saves in an automated run.
    const int32 TestFrame=Pilot.FrameIndex+1;
    const bool PoseAudit=Pilot.bCheckRun && !Portrait && TestFrame>=22 && TestFrame<60 &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierPoseAudit"));
    const int32 AuditStep=TestFrame%20;
    if(PoseAudit)
    {
        Activation=AuditStep==5 ? Signal.Peak : -1.;
        Phase=AuditStep==9 ? .387 : AuditStep==13 ? .56 : AuditStep==17 ? .918 : -1.;
    }
#endif
    auto Feed=FrontierAvatarMotion::Reload(ClassId,bOptical,Phase,Balance,FeedShape);
    const auto Gesture=FrontierOperatorAction::Sample(ClassId,Activation,
        (1.-Tuck)*(1.-Feed.Hold)*(1.-.63*Gait.Air));
    Feed.HandX+=Gesture.Slide;
    const double Brace=Gait.Brace*(1.-Feed.Hold)*(1.-Tuck);
    const double Plant=Brace*(1.-.62*Gait.Speed);
    const bool Calm=Age>.8 && Phase<0 && Gesture.Press<.01 && Tuck<.01 && Gait.Air<.01 && Gait.Speed<.015 &&
        FMath::Abs(Gait.Turn)<.035 && !FirstPerson && FMath::Abs(ElevationAngle)<3.;
    IdleBlend=Portrait ? 1.:FMath::Clamp(IdleBlend+Seconds*(Calm?1.8:-8.),0.,1.);
    IdleTime=Portrait ? Clock:IdleBlend>0?IdleTime+Seconds:0.;
    const auto Idle=FrontierAvatarMotion::Idle(ClassId,Clock,IdleTime);
    const double Hurt=Portrait ? 0.:FrontierAvatarMotion::Pulse(.28-Pilot.Hurt,0,.044,.05,.28)*(1.-Tuck);
    const auto Act=Portrait?FrontierShowcase::Sample(ClassId,Clock):FrontierShowcase::FAct{};
    const double Scan=IdleBlend*(1.-Act.Attention);
    const double AimPitch=Portrait ? (Breacher?-22.:-23.)+29.*Act.Raise-7.*Act.Wave-5.*Act.Vest:ElevationAngle;
    const double Ground=(1.-Gait.Air)*(1.-Tuck)*(1.-Collapse);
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
    const auto Stride=FrontierBodyMotion::Stride(Gait,Ground,Brace,Heavy);
    // Let the receiver settle just ahead of the shoulder. This visual recoil
    // follows the accepted shot timer and never changes the damage ray.
    const double Settle=Breacher?FrontierAvatarMotion::Pulse(Age,.081,.19,.208,.352)*(1.-Feed.Hold)*(1.-Tuck):0.;
    const double Sway=Breacher?FMath::Sin(Gait.Phase*2.*PI-.61)*Walk:0.;
    // Let the helmet lag the aimed weapon slightly. The spine countermoves
    // the belt on every stride. This does not rotate the aim ray or camera.
    const double Lag=FMath::Sin(2.*PI*Gait.Phase-.48)*Drive;
    const double LoadShift=Gesture.Press*Signal.Sink;
    const double LoadTwist=Gesture.Follow*Signal.Twist;

    FTransform Pose[Count];
    const FQuat Tilt=FRotator(-9.*Tuck,6.*Swing*Forward+10.*Side-.28*LoadTwist-.41*Dodge.Twist,
        Weight.BeltRoll-4.*HurtSide).Quaternion();
    FVector Hips(-2.-.3*Stride.HipSink+Stance.HipX*Plant-1.5*Absorb-3.1*Fall.Knee,
        Weight.Across+Idle.Shift*IdleBlend+Stance.HipY*Plant-.5*Sway+.32*Dodge.Bank+3.4*HurtSide,
        (Breacher?108.75:110.8)+.45*Breath-.8*Drive-3.*Weight.Compression-Stride.HipSink-8.*Tuck
        +Stance.HipZ*Plant-.9*Absorb-2.*Hurt-21.*Collapse-5.*Fall.Knee-LoadShift);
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
        const auto AirBoot=Flight.Boot(Gait.Lead*S>0.);
        const double Pitch=FMath::Clamp(Support.Roll+Along*.48*Forward*FMath::Min(1.,L/10.),-29.,19.)
            +AirBoot.Pitch-Tuck*32.-Collapse*(13.+S*6.)+6.*Fall.Recover;
        const double Yaw=S*(5.-3.*Walk)+10.*Side+S*Collapse*21.+HurtSide*9.;
        Boot[I]=FRotator(Pitch,Yaw,0).Quaternion();
        const double Toe=Pitch<0 ? (Wide?24.55:23.8) : (Wide?11.75:11.6);
        const double Angle=FMath::DegreesToRadians(Pitch);
        const double Floor=16.26*FMath::Cos(Angle)+Toe*FMath::Abs(FMath::Sin(Angle));
        const double Depth=-1.4+Along*Gait.Forward+S*9.*Side+10.*Pivot*Swing*S
            -(Breacher?S*(8.+3.*Brace)*(1.-Walk)*Ground:0.);
        const double Lift=L+6.8*FMath::Max(0.,S*Swing)*FMath::Abs(Pivot);
        Ankle[I]=FVector(Depth+AirBoot.X-Tuck*11.+S*11.*Dodge.Lead-Collapse*(11.+S*5.)-7.*S*HurtSide,
            S*(Lateral+(Wide ? 6.8-3.4*Walk : 0.)+2.8*Flight.Blend+6.*Collapse),
            Floor+Lift+AirBoot.Z+35.*Tuck+S*5.*Dodge.Lead+Fall.Knee*(6.+4.*S));
        const bool Contact=!bCompanion && !Portrait && !FirstPerson && !Pilot.Shared->Shuttle && Pilot.PilotGear->Life>0 && Seconds>0 && Ground>.6 &&
            Pilot.GetCharacterMovement()->IsMovingOnGround();
        const bool Hold=Contact && !Pilot.PilotGear->PilotMotion.Dodging() && Walk>.02 && Support.Anchor>0.;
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
                Ankle[I].Y=S*FMath::Max(Wide?11.2:9.3,S*Ankle[I].Y);
            }
        }
        Planted[I]=Hold;
        if (!Portrait && Pilot.Shared->Shuttle)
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
        Root[I]=Tilt.RotateVector(FVector(0,S*(Wide?13.8:10.436893),Wide?-1.:-.9708643));
        const FVector Span=Ankle[I]-Hips-Root[I];
        const double Limit=Ankle[I].Z-Root[I].Z+FMath::Sqrt(FMath::Max(0.,LegReach*LegReach-Span.SizeSquared2D()));
        Hips.Z=FrontierRigIK::LimitHeight(Hips.Z,Limit);
    }
    Pose[Pelvis]=FTransform(Tilt,Hips);
    for (int32 I=0;I<2;++I)
    {
        const double S=I ? 1. : -1.;
        const int32 J=I*SideStride;
        SolveChain(Pose,ThighL+J,Hips+Root[I],Ankle[I],FVector(1,S*(.12+.32*Collapse+.16*Tuck)+Side*.25,0),
            FVector(0,S*2.1844663,-48.300976),FVector(0,S*.24271756,-47.087377),Boot[I]);
        Pose[CoatL+J]=FTransform(FRotator(-7.-9.*Forward-7.*S*Swing*Walk,5.*S*Swing*Drive,S*4.+Side*7.),
            Hands ? FVector(-2.,S*26.,7.):Heavy && I ? FVector(-3.6,23.8,8.9):FVector(0,S*12.135922,8.009708))*Pose[Pelvis];
        Pose[HemL+J]=FTransform(FRotator(-4.-7.*Drive*Swing+Breath+S*7.*Sway,0,S*(3.+8.*Gait.Air)),
            Hands ? FVector(0.,S*.4,-18.):Heavy && I ? FVector(-3.6,4.1,-24.9):FVector(0,S*4.368932,-33.009702))*Pose[CoatL+J];
    }
    const double Pulse=IdleBlend*Breath;
    const double HeadPitch=Portrait?0.:AimPitch*(1.-Tuck)*(1.-Collapse);
    const FQuat Torso=FRotator(
        -4.-7.*Forward+Flight.Pitch()+Stride.Pitch-40.*Tuck+4.4*Absorb+.24*HeadPitch+6.*Hurt
            +1.25*Pulse+Brace*Stance.SpinePitch-2.8*Feed.Hold+Act.Bow-7.*Collapse-1.65*Settle+Signal.Lean*Gesture.Press,
        (Heavy?8.:16.)-4.*Swing*Forward+3.*Gait.Turn+Scan*Idle.ChestYaw+Stride.Twist+Dodge.Twist-8.*HurtSide
            +Brace*Stance.SpineYaw+3.8*Absorb-7.*Feed.Hold+Act.Twist+LoadTwist-1.46*Lag,
        4.*Side+3.*Gait.Turn+Weight.ShoulderRoll+.82*Idle.Shift*IdleBlend+Stride.Bank+Dodge.Bank+6.*HurtSide
            +Brace*Stance.SpineRoll+2.1*Absorb+3.4*Hurt+1.4*Sway+Signal.Bank*Gesture.Press).Quaternion();
    Pose[Spine]=FTransform(Torso,Pose[Pelvis].TransformPosition(FVector(0,0,18.689322)));
    Pose[Head]=FTransform(FRotator(.65*HeadPitch+.68*Breath-2.*Absorb-57.*Tuck+Scan*Idle.HeadPitch-12.*Feed.Hold+Act.Pitch
            +Signal.HeadPitch*Gesture.Follow-.61*Lag-3.1*Stride.ShoulderSink-6.*Fall.Head+5.*Fall.Recover,
        5.*Gait.Turn+Scan*Idle.HeadYaw+Feed.Hold*9.+Act.Yaw+Signal.HeadYaw*Gesture.Press+.62*Dodge.Twist
            +Fall.Head*(13.+15.*HurtSide),
        2.*Side-.45*Idle.Shift*IdleBlend+Weight.NeckRoll+.2*Signal.Bank*Gesture.Follow+.34*Stride.Bank
            +Dodge.Bank+Fall.Head*(6.+13.*HurtSide)),
        Pose[Spine].TransformPosition(FVector(Wide?2.4:0.,0,Wide?43.8:40.048552)));
    const double Bob=FirstPerson?.29:1.;
    const FQuat Rest=FRotator((Breacher?5.4:3.2)*Kick-2.6*Settle-9.*Tuck+.6*Breath
            +Bob*(-4.*Flight.Blend-1.6*Drive*Swing-3.7*Stride.Follow)-21.*Fall.Hand,
        Gait.Turn+Act.Raise*(Heavy?6.:17.)+Act.Vest*9.+1.2*Sway-(Breacher && Portrait?25.:0.)
            +Dodge.CarryYaw+21.*Fall.Hand,
        1.8*Side+Stance.Cant*Brace+Act.Check*29.+Signal.Roll*Gesture.Press+1.1*Lag
            +19.*Tuck+42.*Fall.Hand).Quaternion();
    const FQuat Turn=FRotator(Feed.Rise-3.*Feed.Pull+3.*Feed.Latch,Feed.Sweep,Feed.Cant+.8*Balance).Quaternion();
    const FQuat Aim=FQuat::Slerp(Rest,Turn,Feed.Hold*(1.-Tuck)*(1.-Fall.Hand));
    const FVector Displace=Gesture.Press*FVector(Signal.GripX,Signal.GripY,Signal.GripZ)
        +FVector(Stride.CarryX,Stride.CarryY,Stride.CarryZ+Flight.Carry())*(Bob*(1.-Feed.Hold));
    const bool Sighted=!Portrait && !bCompanion && !Pilot.Shared->Shuttle && Pilot.PilotGear->Life>0 &&
        !Pilot.PilotGear->PilotMotion.Dodging() && !Pilot.IsRushing() && !Pilot.Shared->bCleared &&
        !Pilot.Deck.bOpen && !Pilot.SightPoint().IsNearlyZero() && Feed.Hold<.001;
    const FVector Sight=Sighted ? Pilot.Suit->GetComponentTransform().InverseTransformPosition(Pilot.SightPoint()) :
        FVector::ZeroVector;
    if (!FirstPerson)
    {
        const FQuat Elevation=FRotator(AimPitch*(1.-.72*Feed.Hold)*(1.-Tuck)*(1.-Collapse),0,0).Quaternion();
        const FVector Shoulder=Pose[Spine].TransformPosition(FVector(0,0,Wide?34.7:31.310678));
        const FVector BreachGrip=Portrait?FVector(41.,16.,-11.):FVector(37.,12.,-18.);
        const FVector Carry=(Breacher?BreachGrip:FVector(Heavy?39.8:38.6,Heavy?49.:14.5,Heavy?-18.:-13.3))
            +FVector(Stance.GripX,Stance.GripY,Stance.GripZ)*Brace;
        const FVector Pocket=(Breacher?FVector(32.4,9.,-13.2):FVector(Heavy?29.7:29.8,Heavy?33.4:8.4,Heavy?-16.3:-17.4))
            +FVector(0,0,1.2*Feed.Pull+1.4*Feed.Latch);
        const FVector Grip=Shoulder+Elevation.RotateVector(FMath::Lerp(Carry,Pocket,Feed.Hold))
            +FVector(-4.2*Kick-18.*Tuck+.81*Settle,.82*Sway,.4*Breath-9.*Tuck)+Displace
            +FVector(-23.,Heavy?2.:22.,-28.)*Fall.Hand;
        const FVector Inspection=Act.Raise*FVector(-5.,Heavy?-9.:0.,9.)+(Act.Wave+Act.Vest)*FVector(-2.,7.,-4.)
            +Act.LowReady*FVector(-6.,0.,-13.);
        const FQuat CarryAngle=Elevation*Aim;
        const auto Wanted=Grip+Inspection;
        ReachGun(Pose,Sighted ? SightRotation(CarryAngle,Sight-Wanted,BarrelTip) : CarryAngle,Wanted,Wide,Feed);
        // Account for reach limits before fitting the final arm chains.
        if (Sighted && !Pose[Gun].GetTranslation().Equals(Wanted,.1))
            ReachGun(Pose,SightRotation(CarryAngle,Sight-Pose[Gun].GetTranslation(),BarrelTip),Wanted,Wide,Feed);
        if (Act.Wave+Act.Vest+Gesture.Offhand+Fall.Hand>0.)
        {
            // Free the support arm from the gun, leaving the firing hand and its
            // socket aligned. Lift in an arc outside the shoulder, then wave.
            const FVector RootL=Pose[ShoulderL].GetTranslation();
            const double Mix=FrontierAvatarMotion::Clamp(Act.Wave+Act.Vest+Gesture.Offhand+Fall.Hand);
            const FVector Wave=RootL+FVector(22.,-18.+13.*Act.Sweep,27.+1.8*Act.Sweep);
            const FVector Chest=Pose[Spine].TransformPosition(FVector(Wide?32.:24.,-12.,19.));
            // Fingers release and the support hand falls out from under the
            // receiver. Keep the firing hand registered to its grip.
            const FVector Cast=Fall.Hand>0.?RootL+FVector(-9.+7.*Fall.Recover,-24.+6.*HurtSide,-45.):
                Pose[Spine].TransformPosition(FVector(Signal.ArmX,Signal.ArmY,Signal.ArmZ));
            const FVector PalmEnd=FMath::Lerp(Pose[WristL].GetTranslation(),Portrait?(Act.Wave>0?Wave:Chest):Cast,Mix)
                +FVector(7.,Portrait?-24.:-14.,3.)*(Mix*(1.-Mix)*4.);
            const FRotator CastTurn=Fall.Hand>0.?FRotator(3.,-17.,-24.):
                FRotator(Signal.PalmPitch,Signal.PalmYaw,Signal.PalmRoll);
            const FRotator StockTurn=Act.Wave>0 ? FRotator(2,0,178+Act.Sweep*24.) : FRotator(-95,8,2);
            const FQuat Palm=FQuat::Slerp(Pose[WristL].GetRotation(),(Portrait?StockTurn:CastTurn).Quaternion(),Mix);
            const FVector A(0,Wide?-5.6:-6.0679615,Wide?-35.1:-30.09708);
            const FVector B(0,Wide?-1.6:-1.4563113,Wide?-31.2:-25.970876);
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
        const FVector Hold=FMath::Lerp(Grip,Pocket,Feed.Hold)+FVector(-2.2*Kick+.64*Settle,Drive*Swing,.6*Breath)+Displace*.55;
        // Keep solving the hidden hierarchy so switching view never reveals stale arms.
        const auto HeldAt=FVector(0,0,169)+Eyes.RotateVector(Hold);
        const auto HeldAim=Sighted ? SightRotation(Eyes*Aim,Sight-HeldAt,BarrelTip) : Eyes*Aim;
        ReachGun(Pose,HeldAim,HeldAt,Wide,Feed);
        Pose[Gun]=FTransform(HeldAim,HeldAt);
    }
    Pose[Rotor]=FTransform(FRotator(0,0,Barrel),FVector(29.6,0,-18))*Pose[Gun];
    // The full magazine emerges at the belt and travels with the hand. Once
    // dropped, the empty one is in world space, not parented to the gun.
    const FVector Spare(Feed.X,Feed.Y,Feed.Z);
    Pose[Magazine]=FTransform(FRotator(Feed.Pitch,Feed.Yaw,Feed.Roll),Spare,
        FVector(FMath::Max(.0001,1.-Feed.Spare)))*Pose[Gun];
    Pose[Spent]=FTransform(FQuat::Identity,FVector::ZeroVector,FVector(.0001));
    if(Feed.Scale>0.)
    {
        const FTransform& SuitSpace=Pilot.Suit->GetComponentTransform();
        if(!bDropActive)
        {
            const auto Removed=FrontierAvatarMotion::Reload(ClassId,bOptical,.45,Balance,FeedShape);
            DroppedAt=FTransform(FRotator(Removed.Pitch,Removed.Yaw,Removed.Roll),
                FVector(Removed.X,Removed.Y,Removed.Z))*Pose[Gun]*SuitSpace;
            DropVelocity=Pilot.GetVelocity()+Pilot.GetActorQuat().RotateVector(FVector(-8.,-46.,-56.));
            bDropActive=true;
            bDropEyes=FirstPerson;
        }
        if(bDropEyes==FirstPerson)
        {
            const double D=Feed.Drop*.24*Weapon.Reload;
            const FVector Here=DroppedAt.GetLocation()+D*DropVelocity-FVector(0,0,490.*D*D);
            const FQuat Spin=FRotator(-211.*D,69.*D,154.*D).Quaternion()*DroppedAt.GetRotation();
            Pose[Spent]=FTransform(Spin,Here,FVector(FMath::Max(.0001,Feed.Scale))).GetRelativeTransform(SuitSpace);
        }
    }
    else bDropActive=false;
    const FQuat Wrist=WristTurn(Feed);
    const FVector CuffDirection=Pose[Gun].GetRotation().UnrotateVector(
        Pilot.View->GetRelativeRotation().RotateVector(FVector(-.78,ClassId==4?-.24:-.48,-.94).GetSafeNormal()));
    const FQuat Cuff=FQuat::FindBetweenNormals(Wrist.GetAxisZ(),CuffDirection)*Wrist;
    const FVector Hand=FVector(Feed.HandX,Feed.HandY,Feed.HandZ)+Cuff.GetAxisZ()*7.4;
    Pose[Sleeve]=FTransform(Cuff,Hand)*Pose[Gun];
    if(FirstPerson && Gesture.Offhand>0.)
    {
        const FQuat Eyes=Pilot.View->GetRelativeRotation().Quaternion();
        const FVector Reach=FVector(Signal.CameraX,Signal.CameraY,Signal.CameraZ)+FVector(.8,-7.,-3.)*Gesture.Wind;
        const FVector Lifted=FVector(0,0,169)+Eyes.RotateVector(Reach);
        const FQuat Facing=Eyes*FRotator(Signal.PalmPitch,Signal.PalmYaw,Signal.PalmRoll).Quaternion();
        const FTransform Wanted(Facing,Lifted);
        const FTransform Lowered=Pose[Sleeve];
        Pose[Sleeve].Blend(Lowered,Wanted,Gesture.Offhand);
    }
    if(FirstPerson || Hands)
    {
        const double Open=FMath::Max(Feed.Thumb,Gesture.Curl)+.35*Act.Vest+.84*Fall.Hand;
        const double TriggerPull=1.-FrontierAvatarMotion::Ramp(Age,.015,.122);
        Articulate(Pose,Pose[FirstPerson?Sleeve:WristL],Open,TriggerPull,bFoldingTips,Hands && !FirstPerson);
    }
#if WITH_DEV_AUTOMATION_TESTS
    if(PoseAudit && (Activation>=0 || Phase>=0))
    {
        const auto& GripPose=Pose[FirstPerson?Sleeve:WristL];
        const FVector Centre=GripPose.TransformPosition(FVector(0,0,-7.4));
        const double Gap=FVector::Distance(Centre,Pose[Magazine].GetLocation());
        bool Valid=FMath::IsFinite(Gap) && (Feed.Grasp<1. || Gap<.05);
        for(int32 I=0;I<FingerIndex;++I)
            Valid&=!Pose[I].ContainsNaN() && Pose[I].GetRotation().IsNormalized();
        if(FirstPerson || Hands)
            for(int32 I=FingerIndex;I<(bFoldingTips?FingerTrigger:TipIndex);++I)
                Valid&=!Pose[I].ContainsNaN() && Pose[I].GetRotation().IsNormalized();
        if(!Valid)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_POSE invalid class=%d frame=%d gap=%.5f"),ClassId,TestFrame,Gap);
        }
        else
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_POSE PASS class=%d frame=%d eyes=%d phase=%.3f cast=%.3f grasp=%.3f gap=%.5f"),
                ClassId,TestFrame,int32(FirstPerson),Phase,Gesture.Press,Feed.Grasp,Gap);
        }
    }
#endif
    if(!Portrait && !bCompanion && Pilot.PilotGear->Life<=0)
    {
        DeathPose(Pilot,Pose);
        return;
    }
    if(!Portrait && !FirstPerson && Tuck>0.f)
    {
        // On an inverted frame the head and shoulders become the contact
        // points. Project the solved joints onto the deck instead of rotating
        // a straight standing body through the floor. No extra physics traces.
        const FTransform LocalBody=Pilot.Suit->GetRelativeTransform();
        double Low=0.;
        auto ContactPoint=[&](int32 Joint,const FVector& Point,double Radius)
        {
            const FVector Local=Pose[Joint].TransformPosition(Point);
            Low=FMath::Min(Low,LocalBody.TransformPosition(Local).Z-Radius);
        };
        ContactPoint(Head,FVector(0,0,14.),Wide?16.:13.);
        ContactPoint(Spine,FVector(-2.,0,20.),Wide?22.:18.);
        ContactPoint(Pelvis,FVector::ZeroVector,18.);
        for(int32 J:{0,SideStride})
        {
            ContactPoint(ShoulderL+J,FVector::ZeroVector,Wide?14.:11.);
            ContactPoint(ElbowL+J,FVector::ZeroVector,10.);
            ContactPoint(WristL+J,FVector(0,0,-6.),7.);
            ContactPoint(KneeL+J,FVector::ZeroVector,12.);
            ContactPoint(AnkleL+J,FVector(-7.,0,-10.),6.);
            ContactPoint(AnkleL+J,FVector(19.,0,-10.),6.);
        }
        const double Depth=-98.-Low;
        const double Blend=FrontierAvatarMotion::Ramp(Tuck,0.,.42);
        Pilot.Suit->AddRelativeLocation(FVector(0,0,FMath::Max(-20.,Depth)*Blend));
    }
    Muzzle=Pose[Gun].TransformPosition(BarrelTip);
    Apply(Pose,Portrait,FirstPerson);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierSightTest,"Frontier.Data.SightLine",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierSightTest::RunTest(const FString&)
{
    using FrontierRig::SightRotation;
    for (double Height : {-18.,10.7})
    for (double Distance : {240.,480.,1300.,5000.})
    for (double Yaw : {-12.,0.,6.,12.})
    for (double Pitch : {-25.,0.,30.})
    {
        const auto Rest=FRotator(Pitch,0,8).Quaternion();
        const auto Tip=FVector(102,0,Height);
        const auto Destination=FRotator(Pitch,Yaw,0).Vector()*Distance-FVector(42,36,19);
        const auto Turn=SightRotation(Rest,Destination,Tip);
        const auto Muzzle=Turn.RotateVector(Tip);
        TestTrue(TEXT("Barrel axis intersects projected sight"),Turn.IsNormalized() &&
            (Destination-Muzzle).GetSafeNormal().Equals(Turn.GetAxisX(),.00001));
    }
    TestTrue(TEXT("Contact behind the muzzle cannot flip the gun"),
        SightRotation(FQuat::Identity,FVector(-410,12,0),FVector(84,0,8)).IsIdentity());
    for (int32 Hz : {30,60,120})
    {
        float Tilt=0.f;
        const float Dt=1.f/Hz;
        for (int32 I=0;I<Hz;++I) Tilt=FrontierFlight::Pitch(Tilt,.19f,0,false,true,Dt);
        TestEqual(TEXT("Horizontal drag tolerates drift"),Tilt,0.f);
        for (int32 I=0;I<Hz;++I) Tilt=FrontierFlight::Pitch(Tilt,1,0,false,true,Dt);
        TestEqual(TEXT("Upper limit"),Tilt,30.f);
        for (int32 I=0;I<2*Hz;++I) Tilt=FrontierFlight::Pitch(Tilt,-1,0,false,true,Dt);
        TestEqual(TEXT("Lower limit"),Tilt,-25.f);
        TestEqual(TEXT("Top view stays level"),FrontierFlight::Pitch(Tilt,-1,0,false,false,Dt),0.f);
    }
    return true;
}
#endif
