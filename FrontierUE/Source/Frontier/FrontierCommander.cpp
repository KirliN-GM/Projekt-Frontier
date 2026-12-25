#include "FrontierCommander.h"
#include "FrontierDuel.h"
#include "FrontierReaction.h"
#include "FrontierDeathMotion.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FrontierRigMesh.h"

namespace FrontierChassis
{
    // ArsenalCommandant.cs, FoeRobots.cs and FoeAgent.cs. Positions in bind-pose metres.
    constexpr double Scale = 216.0; // 100 cm x weight class 3
    constexpr uint32 Red = 0xBE2724, Black = 0x232934, Maroon = 0x83291E, Graphite = 0x333C48;
    constexpr uint32 Steel = 0x65707A, Nickel = 0xBBC5C3, Rubber = 0x171C23, Yellow = 0xF5AE31;
    constexpr uint32 Glass = 0x3DDEFF, Lamp = 0xFFF3AC, Hot = 0xFF2821;
    FVector P(double X, double Y, double Z) { return FVector(Z,X,Y); }

    enum EPart { Body, Head, Gun, Drum, Shield, LeftHip, LeftKnee, RightHip, RightKnee, Count };
    const FVector Pivots[Count] = {
        P(0,.82,0), P(0,1.56,0), P(.86,1.38,0), P(.86,1.38,0), P(-.83,1.38,0),
        P(-.31,.91,0), P(-.43,.55,.19), P(.31,.91,0), P(.43,.55,.19)
    };
    constexpr int32 Parents[Count] = { Body,Body,Body,Gun,Body,Body,LeftHip,Body,RightHip };

    struct FBuilder : FrontierRigMesh::FBuilder
    {
        explicit FBuilder(int32 Index) : FrontierRigMesh::FBuilder(Pivots[Index], FrontierChassis::Scale) {}

        void Plate(FVector C, FVector Size, uint32 Base, uint32 Cap)
        {
            Box(C,Size,Base);
            Box(C+P(0,Size.Z*.51,0),Size*P(.89,.13,.93),Cap);
        }

        void Lens(FVector C,double R,uint32 Tint)
        {
            const FVector D = P(0,0,R);
            Tube(C-.7*D,C+.42*D,R*1.22,R,Rubber,7);
            Tube(C+.37*D,C+.72*D,R*.74,R*.59,Tint,7);
        }

        void Link(FVector A,FVector B,double R,uint32 Shell)
        {
            const FVector D = B-A;
            Tube(A,B,R*.63,R*.52,Nickel,6);
            Tube(A+D*.05,A+D*.72,R*1.1,R*.85,Shell,7);
            Tube(A+D*.67,A+D*.78,R*.96,R*.96,Graphite,7);
        }

        void Hinge(FVector C,int Side,double R,uint32 Cap)
        {
            const FVector D = P(Side*R,0,0);
            Tube(C-.68*D,C+.78*D,R,R,Graphite);
            Tube(C+.76*D,C+.9*D,R*.76,R*.70,Cap);
            Tube(C+.86*D,C+D,R*.38,R*.31,Nickel,6);
        }
    };

    void Sculpt(FBuilder& B,int32 Index)
    {
        const FVector C = Pivots[Index];
        if (Index==Body)
        {
            B.Plate(P(0,.91,0),P(1.02,.38,.76),Graphite,Steel);
            B.Plate(P(0,1.3,-.04),P(1.34,.59,.86),Black,Red);
            B.Plate(P(0,1.34,.4),P(.96,.39,.16),Red,Maroon);
            B.Lens(P(0,1.35,.48),.14,Glass);
            for (int S : {-1,1})
            {
                const FVector Shoulder = P(.83*S,1.38,0);
                B.Link(P(.46*S,1.33,-.14),Shoulder,.194,Steel);
                B.Hinge(Shoulder,S,.204,Maroon);
                B.Plate(P(.49*S,1.52,-.48),P(.36,.81,.42),Graphite,Red);
                for (int I=0; I<2; ++I) B.Lens(P(.49*S,1.69+I*.155,-.26),.069,Lamp);
            }
        }
        else if (Index==Head)
        {
            B.Plate(P(0,1.8,.08),P(.615,.428,.543),Black,Red);
            B.Box(P(0,1.86,.36),P(.63,.16,.093),Rubber);
            B.Box(P(0,1.85,.413),P(.52,.062,.034),Glass);
            B.Box(P(0,2.053,.206),P(.515,.033,.108),Rubber);
            for (int I=0; I<4; ++I)
                B.Box(P((I-1.5)*.103,2.069,.206),P(.103*.48,.012,.114),Yellow,FRotator(0,-29,0));
        }
        else if (Index==Gun) B.Plate(C,P(.525,.52,.81),Graphite,Red);
        else if (Index==Drum)
        {
            for (int I=0; I<6; ++I)
            {
                const FVector Bore = C+FRotator(0,0,-I*60).RotateVector(P(0,.151,0));
                B.Tube(Bore+P(0,0,.37),Bore+P(0,0,1.19),.072,.071,Nickel,6);
                B.Tube(Bore+P(0,0,1.18),Bore+P(0,0,1.212),.056,.049,Hot,6);
            }
            B.Tube(C+P(0,0,.84),C+P(0,0,1.07),.235,.228,Black);
            B.Tube(C+P(0,0,.99),C+P(0,0,1.05),.239,.237,Red);
        }
        else if (Index==Shield)
        {
            const FVector Plate = P(-.85,1.14,.67);
            B.Link(C,Plate,.18,Steel);
            B.Plate(Plate,P(.87,1.32,.187),Black,Red);
            for (int S : {-1,1})
            {
                B.Box(Plate+P(.357*S,0,.097),P(.128,1.33,.081),Red);
                B.Box(Plate+P(.358*S,.237,.144),P(.049,.351,.021),Glass);
                for (int I=0; I<3; ++I)
                    B.Box(Plate+P(.119*S,.019-I*.16,.11),P(.279,.065,.052),Nickel,FRotator(0,0,28*S));
            }
        }
        else
        {
            constexpr double R = .158, Foot = R*1.15;
            const int S = Index<RightHip ? -1 : 1;
            if (Index==LeftHip || Index==RightHip)
            {
                B.Link(C,Pivots[Index+1],R,Red);
                B.Hinge(C,S,R*1.26,Steel);
                return;
            }
            const FVector Ankle = P(.51*S,.16,-.08);
            const FVector D = P(S*R*.83,0,0);
            B.Link(C,Ankle,R*.82,Red);
            B.Hinge(C,S,R*1.12,Red);
            B.Tube(C+D,Ankle+D*.5,.34*R,.23*R,Rubber,5);
            const FVector Heel = P(.51*S,Foot*.37,-.08);
            B.Tube(Heel,Ankle,Foot,Foot*.75,Graphite,7);
            B.Box(Heel+P(0,0,Foot*.27),P(Foot*2,Foot*.74,Foot*2.7),Rubber);
            B.Box(Heel+P(0,.39*Foot,Foot*.37),P(Foot*1.8,Foot*.35,Foot*2.15),Steel);
        }
    }
}

void FFrontierCommander::Build(AActor& Owner,UStaticMesh* Cube,UMaterialInterface* Surface)
{
    using namespace FrontierChassis;
    if (!Pieces.IsEmpty()) return;
    auto* Armor = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
    UStaticMesh* Shapes[Count]{};
    int32 Triangles = 0;
    for (int32 I=0; Armor && I<Count; ++I)
    {
        FBuilder Builder(I);
        Sculpt(Builder,I);
        Triangles += Builder.Mesh.Triangles().Num();
        auto* Shape = Builder.Bake(Armor);
        if (!Shape) { Armor = nullptr; break; }
        Shapes[I] = Shape;
    }
    const int32 NumParts = Armor ? Count : 1;
    if (!Armor)
    {
        UE_LOG(LogTemp,Error,TEXT("Frontier: Commandant geometry unavailable; using collision proxy visual"));
    }
    else
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_COMMANDER parts=%d triangles=%d"),NumParts,Triangles);
    }

    for (int32 I=0; I<NumParts; ++I)
    {
        auto* Piece = NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetStaticMesh(Armor ? Shapes[I] : Cube);
        if (!Armor)
        {
            auto* Tint = UMaterialInstanceDynamic::Create(Surface,Piece);
            Tint->SetVectorParameterValue(TEXT("Color"),FLinearColor::Red);
            Piece->SetMaterial(0,Tint);
            Piece->SetWorldScale3D(FVector(2.5,2.5,3.8));
        }
        Piece->SetVisibility(false);
        Piece->RegisterComponent();
        Pieces.Add(Piece);
    }
}

void FFrontierCommander::RecoilFrom(const FVector& Shot,float Damage,bool Plated,bool Broken)
{
    Blow=Shot.GetSafeNormal2D();
    Force=FrontierReaction::Force(Damage,Plated,Broken);
    HitAge=0;
}

void FFrontierCommander::Hide(float Seconds)
{
    using namespace FrontierChassis;
    if (!bVisible) return;
    if(Seconds>0 && Pieces.Num()==Count)
    {
        if(Collapse<0)
        {
            Collapse=0;
            Down.Reset(Count);
            for(const auto& Ref:Pieces)
            {
                const auto* Part=Ref.Get();
                Down.Add(Part?Part->GetComponentTransform():FTransform::Identity);
            }
        }
        Collapse+=Seconds;
        const FrontierReaction::FDown Fall(Collapse,true);
        if(Fall.Sink<1.f)
        {
            const FVector Travel=Blow.IsNearlyZero() ? -Down[Body].GetRotation().GetAxisX() : Blow;
            const FVector Axis=FVector::CrossProduct(FVector::UpVector,Travel).GetSafeNormal();
            const FVector Hip=Down[Body].GetLocation();
            const float Fold=FrontierReaction::Smooth(Fall.T/.46f);
            const double Roll=1.09*Fall.Drop-.072*Fall.Settle;
            const FQuat Tilt(Axis,Roll);
            const FrontierDeathMotion::FThrow Drift(Collapse,390.,Force,true);
            const FVector Base=Hip+Travel*Drift.Slide+FVector(0,0,Drift.Height-52.*Fold+9.*Fall.Settle-420.*Fall.Sink);
            for(int32 I=0;I<Pieces.Num();++I)
            {
                auto* Part=Pieces[I].Get();
                if(!Part)continue;
                const bool Leg=I>=LeftHip;
                const bool Barrel=I==Gun || I==Drum;
                const double Angle=Barrel ? .56*Fold : I==Shield ? -.45*Fall.Drop : I==Head ? .39*Fold : 0.;
                const FVector Local=Down[I].GetLocation()-Hip;
                const FQuat Turn=Leg ? FQuat(Axis,Roll*.36) : Tilt;
                FVector At=Base+Turn.RotateVector(Local);
                if(Leg && (I==LeftKnee || I==RightKnee)) At+=FVector(0,0,45.*Fold);
                const FQuat Pose=Turn*Down[I].GetRotation()*FRotator(-FMath::RadiansToDegrees(Angle),0,0).Quaternion();
                Part->SetWorldLocationAndRotation(At,Pose);
            }
            return;
        }
    }
    for (const auto& Ref : Pieces) if (auto* Part=Ref.Get()) Part->SetVisibility(false);
    Down.Reset();
    bVisible = false;
}

void FFrontierCommander::Update(const FVector& Feet,const FVector& Facing,const FFrontierDuel& Duel,float Seconds)
{
    using namespace FrontierChassis;
    if (Duel.HP<=0) { Hide(); return; }
    const float Dt = FMath::Clamp(Seconds,0.f,.12f);
    const float Health = Duel.HP+Duel.Armor;
    if (Dt==0 || !bVisible)
    {
        Collapse=-1;
        HitAge=1;
        Force=0;
        Blow=FVector::ZeroVector;
        Previous = Feet;
        Clock = Cycle = Stride = Recoil = Flinch = 0;
        LastHealth = Health;
        LastAttack = FFrontierDuel::Idle;
    }
    if (!bVisible)
    {
        for (const auto& Ref : Pieces) if (auto* Part=Ref.Get()) Part->SetVisibility(true);
        bVisible = true;
    }
    if (Pieces.Num()==1)
    {
        if (auto* Proxy=Pieces[0].Get()) Proxy->SetWorldLocation(Feet+FVector(0,0,190));
        return;
    }
    // Keep the locked heading throughout a telegraphed attack, including the burst and charge.
    if (LastAttack==FFrontierDuel::Idle && Facing.SizeSquared2D()>1)
        Heading = Facing.Rotation().Yaw;
    const float Speed = Dt>0 ? FMath::Min(12.f,float(FVector::Dist2D(Feet,Previous)*.01/Seconds)) : 0;
    Previous = Feet;
    Stride += (FMath::Min(1.f,Speed/(2.25f*2.16f))-Stride)*(1.f-FMath::Exp(-Dt*12.f));
    Cycle += Dt*FMath::Min(17.f,Speed*5.5f/2.16f);
    Clock += Dt;
    const bool bReleased = LastAttack!=FFrontierDuel::Idle && Duel.Move==FFrontierDuel::Idle;
    const bool bBurst = Duel.Move==FFrontierDuel::Suppression && Duel.TellCount==0;
    Recoil = bReleased ? 1.f : FMath::Max(0.f,Recoil-Dt/.27f);
    Flinch = Health<LastHealth ? 1.f : FMath::Max(0.f,Flinch-Dt*8.f);
    LastHealth = Health;
    LastAttack = Duel.Move;
    const float Warn = Duel.TellCount>0 ? FMath::Clamp(1.f-Duel.Remaining*.55f,0.f,1.f) : 0;
    const float Snap = bBurst ? .6f : Recoil;
    const float Swing = FMath::Sin(Cycle)*Stride;
    const float Breathe = FMath::Sin(Clock*3.7f);
    const float Pitch = Stride*2*FMath::Sin(Cycle*2)-Warn*11+Snap*10-Flinch*6;
    const FVector LocalHit=FRotator(0,Heading,0).UnrotateVector(Blow);
    const float Absorb=Force*FrontierReaction::Kick(HitAge);
    HitAge+=Dt;
    const float Roll = Swing*3-float(LocalHit.Y)*Absorb*5.f;

    // FoeRig.Tick uses Unity X pitch, Y yaw and Z roll. Convert at the joint boundary.
    FTransform Pose[Count];
    const FVector Offset = P(0,.012*FMath::Sin(Clock*3.35f)+.052*FMath::Abs(Swing)-.055*Warn,
                              -.13*Warn+.17*Snap-.07*Flinch);
    const FQuat Rotation = FRotator(0,Heading,0).Quaternion();
    Pose[Body] = FTransform(Rotation*FRotator(-Pitch,4*Swing,-Roll).Quaternion(),
        Feet+Rotation.RotateVector((Pivots[Body]+Offset)*Scale)+Blow*(5.5*Absorb));
    auto Joint = [&](int32 I,double X,double Y,double Z,FVector Shift=FVector::ZeroVector)
    {
        const int32 Parent = Parents[I];
        const FVector Delta = (Pivots[I]-Pivots[Parent]+Shift)*Scale;
        Pose[I] = FTransform(FRotator(-X,Y,-Z),Delta)*Pose[Parent];
    };
    Joint(Head,-2*Breathe-10*Warn+13*Snap,3*FMath::Sin(Clock*2),-.42*Roll);
    Joint(Gun,-Pitch*.6+4*Warn-9*Snap,0,0,P(0,0,-.14*Snap));
    Joint(Drum,0,0,Clock*185+Snap*400);
    Joint(Shield,11*Swing+3*Breathe-31*Warn+21*Snap+8*Absorb,-24*Warn+35*Snap,-13*Warn+8*Snap-9*Absorb);
    for (int S : {-1,1})
    {
        const float Step = -S*Swing;
        const float Lift = FMath::Max(0.f,-S*FMath::Cos(Cycle))*Stride;
        const int32 Hip = S<0 ? LeftHip : RightHip;
        Joint(Hip,-Step*21-Lift*15,0,S*Lift*6,P(0,.065*Lift,.055*Step));
        Joint(Hip+1,Lift*26+Step*3,0,-S*Lift*4);
    }
    for (int32 I=0; I<Pieces.Num(); ++I)
        if (auto* Part=Pieces[I].Get()) Part->SetWorldTransform(Pose[I]);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCommanderGeometryTest, "Frontier.Data.CommandantGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCommanderGeometryTest::RunTest(const FString&)
{
    using namespace FrontierChassis;
    // 12 triangles per box, four per tube segment, matching the original sculpt.
    constexpr int32 Expected[Count] = {736,108,24,352,224,168,240,168,240};
    double Bottom = 1000, Top = -1000;
    for (int32 I=0; I<Count; ++I)
    {
        FBuilder Builder(I);
        Sculpt(Builder,I);
        const FMeshDescription& Mesh = Builder.Mesh;
        TestEqual(FString::Printf(TEXT("Triangles joint %d"),I),Mesh.Triangles().Num(),Expected[I]);
        const auto Positions = Builder.Attr.GetVertexPositions();
        const auto Normals = Builder.Attr.GetVertexInstanceNormals();
        for (FTriangleID Tri : Mesh.Triangles().GetElementIDs())
        {
            const auto IDs = Mesh.GetTriangleVertexInstances(Tri);
            FVector Points[3];
            for (int32 J=0; J<3; ++J)
            {
                Points[J] = FVector(Positions[Mesh.GetVertexInstanceVertex(IDs[J])]);
                const double Z = Points[J].Z+Pivots[I].Z*Scale;
                Bottom = FMath::Min(Bottom,Z);
                Top = FMath::Max(Top,Z);
            }
            const FVector Normal = FVector::CrossProduct(Points[2]-Points[0],Points[1]-Points[0]);
            if (FVector::DotProduct(Normal,FVector(Normals[IDs[0]]))<=0)
            {
                AddError(FString::Printf(TEXT("Inverted or collapsed triangle in joint %d"),I));
                return false;
            }
        }
    }
    TestTrue(TEXT("Feet at floor"),FMath::Abs(Bottom)<.01);
    TestTrue(TEXT("Crown height (cm)"),FMath::Abs(Top-2.075*Scale)<.01);
    return true;
}
#endif
