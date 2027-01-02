#include "FrontierRig.h"
#include "FrontierRelief.h"
#include "FrontierRigMesh.h"
#include "FrontierPilotSurface.h"
#include "FrontierPilotKit.h"
#include "FrontierWornKit.h"
#include "FrontierMobile.h"
#include "FrontierAvatarTitan.h"
#include "FrontierAvatarBreacher.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierArmory.h"
#include "FrontierArms.h"
#include "FrontierAvatarMotion.h"
#include "FrontierOperatorAction.h"
#include "Components/ChildActorComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

namespace FrontierRig
{
using FrontierRigMesh::FBuilder;

constexpr uint32 Joint=0x232934, Steel=0x91A3B4, Lens=0x112C3A, Rubber=0x12171E, Neon=0x0CD4FA;
constexpr uint32 Copper=0xAC5C32, Amber=0xEE6717, SkinTone=0xB36F4C, Iron=0x536477;
constexpr uint32 GradeColors[]={0xDCE3E8,0x78E68E,0x6CBAFF,0xD49AFF,0xFFC352,0xFF717F};
constexpr uint32 PaintColors[]={0xAEB8C7,0x2AC7D2,0xFA6E26,0xA8C354,0xA16EE0,0xEECF6E};

struct FFinish
{
    int32 Grade = -1;
    int32 Weight = 0;
    int32 Livery = 0;
    int32 Stars = 0;
    int32 Rank = 0;
    int32 Fitting = 0;
    bool On() const { return Grade>=0; }
    uint32 Trim() const { return GradeColors[FMath::Clamp(Grade,0,5)]; }
    uint32 Color() const { return Livery>0 ? PaintColors[FMath::Clamp(Livery,0,5)] : Trim(); }
    double Bulk() const { return (Weight==2?1.12:Weight==1?.93:1.)*(1.+.014*Grade); }
};

struct FEquipment
{
    FFinish Slots[6], Weapon;
    FrontierArms::Rack Modules;
    FString Signature;
    FEquipment(const UFrontierCareer& Source, int32 Pilot, const FString& Id,int32 Side=INDEX_NONE)
    {
        Signature=FString::Printf(TEXT("%d/%s/%d"),Pilot,*Id,Side);
        const auto& Items=Source.GetItems();
        for (int32 I=0;I<Items.Num();++I)
        {
            const auto& Item=Items[I];
            // Modules are shared by both weapon mounts. Swapping the
            // secondary must keep its magazine cap and rotary collars.
            if (Item.ArmorType<0 && Item.IsEquipped(Pilot))
            {
                const int32 Mount=Item.Slot();
                if (Mount>0 && Mount<FrontierArms::Rack::Count)
                {
                    // Catalog module IDs have a three-digit variant suffix.
                    const int32 Variant=FMath::Max(0,FCString::Atoi(*Item.Id.Right(3)));
                    Modules.mounts[Mount]={Item.Grade,Item.Livery,Variant,Item.Stars};
                    Signature+=FString::Printf(TEXT("/m%d_%s_%d_%d_%d"),
                        Mount,*Item.Id,Item.Grade,Item.Livery,Item.Stars);
                    continue;
                }
            }
            if (Side!=INDEX_NONE && Item.ArmorType<0 ? I!=Side : !Item.IsEquipped(Pilot)) continue;
            const int32 Slot=Item.ArmorType;
            if (Slot>=6 || (Slot<0 && Item.Id!=Id)) continue;
            FFinish& F=Slot>=0 ? Slots[Slot] : Weapon;
            F={Item.Grade,Item.Weight,Item.Livery,Item.Stars,Item.Rank,Item.Fitting};
            Signature+=FString::Printf(TEXT("/%d_%d_%d_%d_%d_%d_%d"),
                Slot,F.Grade,F.Weight,F.Livery,F.Stars,F.Rank,F.Fitting);
        }
    }
};

// A single build supplies the same geometry for the workbench, crew and field.
// Moving parts are separated at their real animation pivots, not rescaled in place.
UStaticMesh* BakeArmPart(const FrontierArms::Mesh& Surface,unsigned Start,unsigned End,
    const FVector& Pivot,UMaterialInterface* Material)
{
    if (!Material || End<=Start || End>Surface.indices.size()) return nullptr;
    FBuilder B(Pivot);
    const auto& V=Surface.vertices;
    TArray<FVertexInstanceID> Map;
    Map.Init(FVertexInstanceID(INDEX_NONE),int32(V.size()));
    auto Index=[&](unsigned I)
    {
        const unsigned J=Surface.indices[I];
        auto& Key=Map[int32(J)];
        if (Key==FVertexInstanceID(INDEX_NONE))
        {
            const auto& A=V[J];
            Key=B.V(FVector(A.x,A.y,A.z),FVector(A.nx,A.ny,A.nz),A.rgb);
        }
        return Key;
    };
    for (unsigned I=Start;I<End;I+=3)
        B.Face(Index(I),Index(I+1),Index(I+2));
    B.FitEquipmentUVs();
    return B.Bake(Material);
}

UStaticMesh* InspectionMesh(const FString& Id,int32 Kind,int32 Grade,int32 Livery,int32 Stars)
{
    const auto Surface=FrontierArms::Build(TCHAR_TO_UTF8(*Id),Kind,Grade,true,Livery,Stars);
    auto* Plate=FrontierRelief::Select(TEXT("Receiver"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_FieldPlate.M_FieldPlate")));
    if (!Plate) Plate=FrontierRelief::Select(TEXT("Armour"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
    return BakeArmPart(Surface,0,unsigned(Surface.indices.size()),FVector::ZeroVector,Plate);
}

// Break the heavy mesh only where Unity changed its full-weight joint.
// A common Recon skeleton drives every fitting, including the moving sash.
void HeavySurface(FBuilder& B,const FrontierAvatarTitan::FPart& Source)
{
    TArray<FVertexInstanceID> Ids;
    Ids.Reserve(int32(Source.Vertices.size()));
    for (const auto& Vertex:Source.Vertices)
    {
        const auto& P=Vertex.Position;
        const auto& N=Vertex.Normal;
        const auto Id=B.V(FVector(P.Z,P.X,P.Y)*100.,FVector(N.Z,N.X,N.Y),Vertex.Tint);
        B.Attr.GetVertexInstanceUVs()[Id]=FVector2f(float((P.X+.622*P.Z)*2.6),float((P.Y-.351*P.Z)*2.6));
        Ids.Add(Id);
    }
    for (const auto& Face:Source.Faces) B.Face(Ids[Face.A],Ids[Face.B],Ids[Face.C]);
}

void Cartridge(FBuilder& B,int32 Role,bool Laser,const FFinish& Weapon)
{
    // Both the fresh and ejected feed use this one mesh. The origin is at the
    // supporting palm rather than the centre of the clip.
    const uint32 Edge=Weapon.On()?Weapon.Color():Steel;
    if (Role==4)
    {
        if (Laser)
        {
            B.Tube(FVector(-9.3,6,0),FVector(9.2,6,0),6.3,6.3,Joint,16);
            B.Tube(FVector(-6.7,6,0),FVector(6.7,6,0),6.5,6.5,Neon,16);
            for(int32 I=-1;I<=1;++I)
                B.Tube(FVector(I*6.6-.9,6,0),FVector(I*6.6+.9,6,0),7.1,7.1,Edge,16);
            B.Tube(FVector(-10,6,0),FVector(-9.2,6,0),3.7,4.8,Neon,12);
        }
        else
        {
            B.Box(FVector(0,6.2,-1.4),FVector(18,12.2,13.7),Joint);
            B.Box(FVector(0,6.2,5.2),FVector(18.6,13,2.1),Edge);
            B.Box(FVector(0,.1,-1.2),FVector(5,1.2,10.6),Amber);
            for (int32 I=0;I<6;++I)
            {
                const double Y=1.7+I*1.8;
                B.Tube(FVector(-7.8,Y,7.1),FVector(3.9,Y,7.1),.8,.8,0xEDBC58,8);
                B.Tube(FVector(3.9,Y,7.1),FVector(6.4,Y,7.1),.65,.18,Copper,8);
            }
        }
        return;
    }
    if (Laser)
    {
        // Replace the box magazine with an energy cell on the technician's
        // grip. Its vertical axis follows the existing non-rotary reload.
        B.Tube(FVector(0,3.5,-4.7),FVector(0,3.5,9),3.3,3.3,Joint,12);
        for (const double Z:{-4.7,-1.,3.,7.})
            B.Tube(FVector(0,3.5,Z),FVector(0,3.5,Z+1.5),3.6,3.6,Z<0 && Z>-4.?Neon:Edge,12);
        return;
    }
    const double Width=Role==3?6.5:Role==2?4.6:5.4;
    const double Bottom=Role==2?-1.9:Role==0?-2.3:-4.7;
    const double Top=Role==2?7.2:9.;
    B.Box(FVector(0,3.5,(Top+Bottom)*.5),FVector(6.5,Width,Top-Bottom),Joint);
    B.Box(FVector(0,3.5,Bottom),FVector(7.5,Width+1,1.6),Edge);
    B.Box(FVector(0,3.5,Top-.7),FVector(6.7,Width+.6,1.1),Iron);
    for(int32 S:{-1,1}) for(int32 I=-1;I<=1;++I)
        B.Box(FVector(1.7*I,3.5+.5*Width*S,.5*(Top+Bottom)),FVector(.59,.43,(Top-Bottom)*.61),
            I?Iron:Role==2?Neon:Role==0?0xEDBC58:Copper);
}

void Glove(FBuilder& B,const FEquipment& Kit,bool Heavy)
{
    const auto& Leather=Kit.Slots[3];
    const uint32 Pad=Leather.On()?Leather.Color():Heavy?Copper:Iron;
    const double R=Heavy?7.4:5.7;
    B.Tube(FVector(0,0,-1),FVector(0,0,-13),R,R*.91,Joint,10);
    B.Box(FVector(0,-R*.78,-7),FVector(9,4,10),Pad);
    B.Box(FVector(0,-R*.78-2,-7),FVector(4,.9,2),Neon);
    B.Tube(FVector(0,0,-1),FVector(0,0,3),R*1.15,R*1.2,Pad,10);
    B.Tube(FVector(0,0,3),FVector(0,0,44),R*1.15,R*1.66,Joint,12);
    B.Tube(FVector(0,0,5),FVector(0,0,14),R*1.29,R*1.43,Pad,12);
}

// The firing finger can be driven by either the body or the camera glove.
// In the mobile path tip pads share the proximal pivot.
void FingerPart(FBuilder& B,int32 Key,bool Folding,uint32 Pad)
{
    using namespace FrontierOperatorAction;
    const bool ThumbPad=Key==FingerThumb;
    const bool TriggerPad=Key==FingerTrigger;
    const bool Tip=Key>=TipIndex && Key<=TipLittle;
    const int32 Digit=ThumbPad || TriggerPad?0:Tip?Key-TipIndex:Key-FingerIndex;
    const double Sign=TriggerPad?-1.:1.;
    const double L=ThumbPad?4.7:RootLength(Digit);
    const double Radius=ThumbPad?1.67:Digit==3?1.16:1.28;
    const int32 Sides=Folding?10:7;
    if(!Tip)
    {
        B.Tube(FVector(-.61,0,0),FVector(L+.34,0,0),Radius,Radius*.91,Rubber,Sides);
        B.Tube(FVector(.12,0,0),FVector(.85,0,0),Radius*1.04,Radius*1.03,Iron,Sides);
        B.Box(FVector(.52*L,-Sign*Radius*.81,0.),FVector(L*.63,.85,Radius*1.56),Pad);
        B.Box(FVector(.51*L,-Sign*(Radius*.81+.449),0.),FVector(.46,.13,Radius*1.26),Rubber);
        if(Folding && !TriggerPad && !ThumbPad) return;
    }
    // At rest every variant folds to the same finger silhouette.
    const FVector P=Tip?FVector::ZeroVector:FVector(L,0,0);
    const double Angle=Tip?0.:ThumbPad?-47.:Sign*Flex(Digit,0,0).Distal;
    const FRotator Turn(0,Angle,0);
    const FVector N=Turn.Vector();
    const FVector Outer=Turn.RotateVector(FVector(0,-Sign,0));
    const double End=TipLength(Digit);
    B.Tube(P-N*.48,P+N*End,Radius*.95,Radius*.82,Joint,Sides);
    B.Tube(P+N*.53,P+N*1.19,Radius*.99,Radius*.97,Rubber,Sides);
    B.Tube(P+N*(End-.08),P+N*(End+.41),Radius*.82,Radius*.48,Rubber,Sides);
    B.Box(P+N*(End*.62)+Outer*(Radius*.77),FVector(End*.53,.63,Radius*1.35),Pad,Turn);
}

// One guard, including status strip and tier marks, belongs to its joint's mesh.
void Guard(FBuilder& B,const FFinish& F,FVector At,FVector Size,double Yaw=0.,double Roll=0.)
{
    const FRotator R(0,Yaw,Roll);
    auto Panel=[&](double X,double Y,double Z,double D,double W,double H,uint32 Color)
    {
        B.Box(At+R.RotateVector(FVector(Size.X*.5+X,Size.Y*Y,Size.Z*Z)),FVector(D,Size.Y*W,Size.Z*H),Color,R);
    };
    B.Box(At,Size,Joint,R);
    Panel(.25,0,0,1.3,.91,.9,F.Color());
    Panel(1.,0,.1,.5,.72,.24,Lens);
    for (int32 I=0;I<=F.Grade;++I) Panel(1.34,-.27+.106*I,.1,.23,.069,.11,I?F.Trim():Neon);
    if (F.Weight==2 || F.Grade>=3) Panel(1.,0,-.31,.45,.6,.072,Steel);
}

// Emergency fallback if the common skinned mesh cannot be loaded.
void Limb(FBuilder& B,int32 Key,int32 S,bool Heavy)
{
    const bool Metal=Heavy && S>0;
    const uint32 C=Metal ? Iron : Heavy ? SkinTone : Joint;
    const double W=Heavy ? 1.15 : 1.;
    auto Hinge=[&](double Radius,uint32 Tint)
    {
        B.Tube(FVector(0,-S*Radius*.77,0),FVector(0,S*Radius*.77,0),Radius,Radius,Tint,12);
        B.Tube(FVector(0,S*Radius*.75,0),FVector(0,S*Radius*.95,0),Radius*.69,Radius*.61,Steel,10);
        B.Tube(FVector(0,S*Radius*.95,0),FVector(0,S*Radius,0),Radius*.37,Radius*.35,Neon,10);
    };
    const FVector Origin=FVector::ZeroVector;
    switch(Key)
    {
    case ThighL:
        B.Tube(FVector(0,0,5),FVector(0,S*2.18,-48.3),11.5*W,8.2*W,Joint,12);
        B.Box(FVector(0,S*10.4*W,-21),FVector(17,7,24),Iron,FRotator(0,0,S*5));
        B.Box(FVector(0,S*13.9*W,-18),FVector(8,2,5),Steel);
        break;
    case KneeL:
        Hinge(9.2*W,Joint);
        B.Tube(Origin,FVector(0,S*.24,-47),9.*W,6.6*W,Joint,12);
        B.Tube(FVector(0,0,-12),FVector(0,S*.16,-35),9.*W,8.*W,Iron,12);
        B.Box(FVector(8.7*W,0,-23),FVector(5,12,23),Steel,FRotator(-4,0,0));
        B.Box(FVector(11.5*W,0,-22),FVector(1.7,3,11),Amber,FRotator(-4,0,0));
        B.Box(FVector(8.6*W,0,0),FVector(6,15,14),Iron);
        break;
    case AnkleL:
        B.Box(FVector(6.6,0,-13.25),FVector(36.2,19.5*W,6),Rubber);
        B.Box(FVector(3,0,-4),FVector(29,18.3*W,14),Joint);
        B.Box(FVector(18,0,-6),FVector(11,18.*W,9),Iron);
        B.Box(FVector(-11,0,-6),FVector(2,10,3),Amber);
        B.Tube(FVector(0,0,-6),FVector(0,0,5),9.,8.,Iron);
        break;
    case ShoulderL:
        B.Tube(FVector(0,0,5),FVector(0,5.6*S,Heavy?-35.1:-30.1),10.7*W,8.2*W,C,12);
        B.Tube(FVector(0,0,-9),FVector(0,0,6),14.*W,15.2*W,Metal?Amber:C,16);
        B.Tube(FVector(0,0,6),FVector(0,0,12),15.2*W,10.*W,Metal?Amber:C,16);
        B.Tube(FVector(0,0,12),FVector(0,0,14),10.*W,5.*W,Metal?Amber:C,16);
        if (Metal)
        {
            B.Tube(FVector(0,0,-11),FVector(0,0,-9),16,16,Neon,16);
            for (int32 J=-1;J<=1;++J) B.Box(FVector(J*5,17,0),FVector(2.4,3.8,11),0xFFF2DD,FRotator(-34,0,0));
            B.Box(FVector(0,0,14),FVector(15,10,3),Iron);
        }
        break;
    case ElbowL:
        if (Metal) Hinge(11.,Iron);
        else B.Tube(FVector(0,0,-5),FVector(0,0,6),9.,8.5,C,12);
        B.Tube(Origin,FVector(0,S*1.6,Heavy?-31.2:-26.),9.4*W,6.4*W,C,12);
        B.Tube(FVector(0,S,-10),FVector(0,S*1.5,-25),9.2*W,7.8*W,Metal?Steel:Copper,12);
        B.Tube(FVector(0,S,-23),FVector(0,S,-26),8.6*W,8.5*W,Metal?Neon:Joint,12);
        break;
    case WristL:
        B.Tube(FVector(0,0,3),FVector(0,0,-11),5.4*W,6.*W,Joint,10);
        B.Box(FVector(0,0,-9),FVector(10,11,11),Metal?Iron:Joint);
        if (Metal) B.Tube(FVector(0,5,-8),FVector(0,7,-8),5,4,Neon);
        for (int32 I=0;I<4;++I) B.Box(FVector(4.8,0,-4-2.7*I),FVector(3.1,10,2.1),Metal?Steel:Iron);
        break;
    }
}

void Armor(FBuilder& B,int32 Bone,const FEquipment& Kit,bool Heavy)
{
    const FFinish& Helmet=Kit.Slots[0];
    const FFinish& Chest=Kit.Slots[1];
    const FFinish& Boots=Kit.Slots[2];
    const FFinish& Gloves=Kit.Slots[3];
    const FFinish& Legs=Kit.Slots[4];
    const FFinish& Pack=Kit.Slots[5];
    if (Bone==Head && Helmet.On())
    {
        const double R=(Heavy?16.8:18.3)+.21*Helmet.Grade;
        B.Tube(FVector(0,0,1),FVector(0,0,12),R*.84,R,Iron,16);
        B.Tube(FVector(0,0,12),FVector(0,0,25),R,R,Joint,16);
        B.Tube(FVector(0,0,25),FVector(0,0,32),R,R*.72,Helmet.Color(),16);
        B.Tube(FVector(0,0,32),FVector(0,0,35),R*.72,R*.33,Iron,16);
        B.Box(FVector(15,0,25),FVector(12,R*1.72,6),Helmet.Color());
        B.Box(FVector(17,0,16),FVector(10,R*1.75,13),Rubber);
        B.Box(FVector(21,0,16),FVector(4,R*1.52,9),Lens);
        B.Box(FVector(23,0,17),FVector(1,R*1.29,1.3),Neon);
        B.Box(FVector(16,0,6),FVector(10,14,10),Helmet.Color());
        for (int32 J=0;J<3;++J) B.Box(FVector(21.3,0,4+J*2),FVector(1,8,1),Joint);
        for (int32 S:{-1,1})
        {
            Guard(B,Helmet,FVector(-1,S*R,14),FVector(5,14,15),S*90.);
            B.Box(FVector(14,S*R*.75,8),FVector(9,11,10),Helmet.Color(),FRotator(0,S*40,S*9));
            if (Helmet.Grade>=3) B.Box(FVector(0,S*R*.59,30),FVector(19,3,7),Helmet.Trim());
        }
    }
    if (Bone==Spine)
    {
        if (Chest.On())
        {
            const double Width=Heavy ? 23.5 : 18.5;
            for (int32 S:{-1,1})
            {
                Guard(B,Chest,FVector(Heavy?22.:20.,S*Width*.51,22),FVector(9,Width,19),16.*S,7.*S);
                for (int32 J=0;J<2;++J)
                    B.Box(FVector(18-J*1.3,S*Width*.39,9-J*6),FVector(8,Width*.8,7.5),J?Iron:Joint,FRotator(0,14*S,6*S));
            }
        }
        if (Pack.On())
        {
            const double X=Heavy ? -25. : -30.;
            const double Bulk=Heavy ? 1.24 : Pack.Bulk();
            Guard(B,Pack,FVector(X,0,19),FVector(16,26*Bulk,34),180.);
            B.Box(FVector(X-10,0,14),FVector(2,7,17),Joint);
            B.Box(FVector(X-11,0,14),FVector(1,2.4,14),Neon);
            for (int32 S:{-1,1})
            {
                const double Y=S*14.*Bulk;
                B.Tube(FVector(X,Y,2),FVector(X,Y,35),5.5*Bulk,5.5*Bulk,Iron,10);
                for (int32 J=0;J<3;++J)
                    B.Tube(FVector(X,Y,4+J*13),FVector(X,Y,7+J*13),6*Bulk,6*Bulk,J==2?Pack.Trim():Joint,10);
                if (Pack.Grade>1) B.Tube(FVector(X,Y,35),FVector(X,Y,41+Pack.Grade*2),1.2,.7,Steel);
            }
        }
    }
    if (Bone<ThighL || Bone>HemR) return;
    const int32 S=Bone>=ThighR ? 1 : -1;
    const int32 Key=Bone-(S>0?SideStride:0);
    if (Chest.On() && Key==ShoulderL)
        Guard(B,Chest,FVector(0,S*(Heavy?17.:14.),2),FVector(5,17*Chest.Bulk(),13*Chest.Bulk()),S*84.);
    if (Gloves.On())
    {
        if (Key==WristL) Guard(B,Gloves,FVector(0,S*6.7,-8),FVector(3.2,11*Gloves.Bulk(),10),S*90.);
        if (Key==ElbowL)
        {
            const double Z=Heavy ? -22. : -18.;
            const double R=(Heavy ? 10.1:9.)*Gloves.Bulk();
            B.Tube(FVector(0,S,Z-6),FVector(0,S,Z+6),R*.92,R,Iron,12);
            Guard(B,Gloves,FVector(0,S*(R+1),Z),FVector(4,11,12),S*90.);
        }
    }
    if (Legs.On() && Key==ThighL)
    {
        Guard(B,Legs,FVector(Heavy?13.:11.,S*4,-21),FVector(6,14*Legs.Bulk(),24),S*15.);
        Guard(B,Legs,FVector(Heavy?14.:12.,S*2.2,-45),FVector(6,16*Legs.Bulk(),17),S*4.);
        if (Legs.Weight==2 || Legs.Grade>=3) B.Box(FVector(2,S*(Heavy?15.:12.),-32),FVector(15,4,14),Iron);
    }
    if (Boots.On())
    {
        if (Key==AnkleL)
        {
            Guard(B,Boots,FVector(23,0,-6),FVector(8,Heavy?22.:16.,9));
            B.Box(FVector(-12,0,-7),FVector(5,16*Boots.Bulk(),6),Boots.Trim());
        }
        if (Key==KneeL) Guard(B,Boots,FVector(Heavy?14.:11.,0,-26),FVector(5.5,14*Boots.Bulk(),22));
    }
}

void Configure(UPrimitiveComponent& Piece,AActor& Owner)
{
    Piece.SetupAttachment(Owner.GetRootComponent());
    Piece.SetMobility(EComponentMobility::Movable);
    Piece.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece.SetGenerateOverlapEvents(false);
    Piece.SetCanEverAffectNavigation(false);
    Piece.SetCastShadow(FrontierMobile::ArtDetail());
    Piece.SetVisibility(false);
}

static const TCHAR* const TailoredNames[]={TEXT("Pathfinder"),TEXT("Vanguard"),TEXT("Lifeline"),TEXT("Relay"),TEXT("Bulwark"),TEXT("Breacher")};

bool IsTailored(UPoseableMeshComponent* Body,int32 Index)
{
    return Body && Body->GetSkinnedAsset() && Index>=0 && Index<int32(UE_ARRAY_COUNT(TailoredNames)) &&
        Body->GetSkinnedAsset()->GetFName()==FName(TailoredNames[Index]);
}

UPoseableMeshComponent* Bind(AActor& Owner,int32 Index,int32* Map)
{
    static const TCHAR* const Legacy[]={TEXT("Recon"),TEXT("Assault"),TEXT("Medic"),TEXT("Technician"),TEXT("Recon"),TEXT("Recon")};
    static_assert(UE_ARRAY_COUNT(Legacy)==UE_ARRAY_COUNT(TailoredNames));
    if (Index<0 || Index>=int32(UE_ARRAY_COUNT(TailoredNames))) return nullptr;
    auto Read=[](const TCHAR* Name){
        const FString Path=FString::Printf(TEXT("/Game/Frontier/Skinned/%s/SkeletalMeshes/%s.%s"),Name,Name,Name);
        return LoadObject<USkeletalMesh>(nullptr,*Path);
    };
    auto* Asset=Read(TailoredNames[Index]);
    if (!Asset) Asset=Read(Legacy[Index]);
    if (!Asset) return nullptr;
    auto* Body=NewObject<UPoseableMeshComponent>(&Owner,NAME_None,RF_Transient);
    Configure(*Body,Owner);
    Body->SetSkinnedAssetAndUpdate(Asset);
    // Restore the authored LOD0 on High and Ultra, including the portrait studio.
    const bool Tailored=IsTailored(Body,Index);
    if(Tailored)
    {
        if(auto* Finish=FrontierRelief::Select(TailoredNames[Index]))Body->SetMaterial(0,Finish);
    }
    if(Tailored && !FrontierMobile::ArtDetail()) Body->OverrideMinLOD(1);
    if(!Tailored && Index<4 && !FrontierPilotSurface::Dress(*Body,Index))
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_SURFACE missing suit material, class %d"),Index);
    Body->SetBoundsScale(2.3f);
    Body->RegisterComponent();
    // The animation driver is explicitly refreshed after the solver, including
    // while invisible in first person or serving as Titan's socket hierarchy.
    Body->SetComponentTickEnabled(false);
    static const FName Keys[Bones]={
        TEXT("Pelvis"),TEXT("Spine"),TEXT("Head"),
        TEXT("Thigh-0"),TEXT("Knee-0"),TEXT("Ankle-0"),TEXT("Shoulder-0"),TEXT("Elbow-0"),TEXT("Wrist-0"),TEXT("Coat-0"),TEXT("Hem-0"),
        TEXT("Thigh-1"),TEXT("Knee-1"),TEXT("Ankle-1"),TEXT("Shoulder-1"),TEXT("Elbow-1"),TEXT("Wrist-1"),TEXT("Coat-1"),TEXT("Hem-1")
    };
    for (int32 I=0;I<Bones;++I)
    {
        Map[I]=Body->GetBoneIndex(Keys[I]);
        if (Body->BoneSpaceTransforms.Num()!=Bones || !Body->BoneSpaceTransforms.IsValidIndex(Map[I]))
        {
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG cannot map %s"),*Keys[I].ToString());
            Body->DestroyComponent();
            return nullptr;
        }
    }
    return Body;
}
}

UClass* FFrontierRig::ModelClass(int32 Role)
{
    // The host blueprint supplies named child sockets. The suit is independent.
    const int32 Host=Role==5?0:Role;
    const FString ModelPath=FString::Printf(TEXT("/Game/Frontier/Pilots/BP_Operator%d.BP_Operator%d_C"),Host,Host);
    return LoadClass<AActor>(nullptr,*ModelPath);
}

namespace FrontierRig
{
struct FPlateWriter
{
    FBuilder& Target;
    FPolygonGroupID Armor, Signal;
    TArray<FIntPoint,TInlineAllocator<4>> Slits{};
    void visor(bool Active)
    {
        Target.Group=Active?Signal:Armor;
        const int32 Next=Target.Mesh.VertexInstances().Num();
        if(Active) Slits.Emplace(Next,Next);
        else Slits.Last().Y=Next;
    }
    void Occlude(const FrontierBreacher::Shelter& Shade) const
    {
        const auto Positions=Target.Attr.GetVertexPositions();
        const auto Normals=Target.Attr.GetVertexInstanceNormals();
        auto Colors=Target.Attr.GetVertexInstanceColors();
        for(const FVertexInstanceID Id:Target.Mesh.VertexInstances().GetElementIDs())
        {
            if(Slits.ContainsByPredicate([Id](FIntPoint Span)
                { return Span.X<=Id.GetValue() && Id.GetValue()<Span.Y; }))continue;
            const FVector3f P=Positions[Target.Mesh.GetVertexInstanceVertex(Id)];
            const FVector3f N=Normals[Id];
            const float K=float(Shade.light({P.X,P.Y,P.Z},{N.X,N.Y,N.Z}));
            if(K>.999f)continue;
            const FVector4f C=Colors[Id];
            Colors[Id]=FVector4f(C.X*K,C.Y*K,C.Z*K,C.W);
        }
    }
    FVertexInstanceID vertex(FrontierBreacher::P P,FrontierBreacher::P N,uint32 Color) const
    {
        return Target.V(FVector(P.x,P.y,P.z),FVector(N.x,N.y,N.z),Color);
    }
    void tri(FVertexInstanceID A,FVertexInstanceID B,FVertexInstanceID C) const {Target.Face(A,B,C);}
};

FrontierBreacher::Paints PlateColors(const FEquipment& Kit)
{
    FrontierBreacher::Paints P;
    uint32* Slots[]={&P.helmet,&P.chest,&P.boots,&P.gloves,&P.legs,&P.pack};
    for(int32 I=0;I<6;++I)
    {
        const auto& F=Kit.Slots[I];
        if(!F.On()) continue;
        if(F.Livery>0) *Slots[I]=F.Color();
        P.trim[I]=F.Trim();
    }
    return P;
}

// Camera-only right glove in the weapon's grip frame. Leave a channel
// through the centre for the backstrap, and leave the index to the trigger
// joint. The forearm has its own pivot so it can roll under the hand while
// the receiver turns during a magazine change.
static void FiringGlove(FrontierBreacher::Suit<FPlateWriter>& G,bool Forearm,
    uint32 Enamel,uint32 Stripe)
{
    namespace B=FrontierBreacher;
    if(Forearm)
    {
        G.mould({{{0,0,-1.7},4.52,4.47,B::Seal},{{0,0,2.1},5.28,5.14,B::Black},
            {{0,0,5.6},6.12,5.95,B::Nylon},{{0,0,9.3},6.24,6.12,B::Fabric},
            {{0,0,12.4},6.91,6.36,B::Black},{{0,0,14.6},6.8,6.34,B::Nylon},
            {{0,0,21.5},7.19,7.05,B::Fabric},{{0,0,32},8.64,8.35,B::Nylon},
            {{0,0,36},8.11,7.93,B::Seal},{{0,0,53},9.02,8.98,B::Black}},true);
        G.tube({0,0,2.2},{0,0,4.4},5.88,B::Seal,16);
        G.tube({0,0,3.4},{0,0,3.8},5.99,Stripe,16);
        G.front({5.64,0,11.3},10.8,15.2,3.8,Enamel,2.2);
        G.front({7.52,0,10.6},7.9,9.1,1.22,B::Rail,1.4);
        for(int I=0;I<3;++I)
            G.front({8.2,0,8.3+2.32*I},5.7,1.,.51,I==0?Stripe:B::Black,.38,9.);
        for(int S:{-1,1})
        {
            G.bolt({7.58,S*3.1,5.5},B::X,.51);
            G.side({.4,S*5.52,14.8},7.03,13.2,2.37,Enamel,1.8);
        }
        return;
    }

    G.mould({{{-3.,4.7,-6.8},2.4,1.65,B::Black},{{-2.7,4.55,-4.5},4.9,2.46,B::Nylon},
        {{-2.7,4.93,1.4},5.12,2.92,B::Fabric},{{-3.1,4.95,4.8},3.84,2.14,B::Black}},true);
    G.side({-3.1,7.01,-.66},7.79,8.4,2.42,Enamel,1.53,-8.);
    G.side({-3.1,8.13,-.66},5.76,5.83,.64,B::Rail,1.31,-8.);
    G.side({-3.1,8.5,.57},4.45,.87,.19,Stripe,.39,-8.);
    G.tube({-5.3,4.14,-1.86},{-5.3,.17,1.4},2.78,B::Fabric,14);
    G.tube({-5.3,.17,1.4},{-3.28,-3.93,3.46},2.06,B::Nylon,14);
    G.tube({-3.28,-3.93,3.46},{.35,-4.23,4.32},1.53,B::Black,12);
    G.side({-2.,-5.,3.84},4.54,2.18,1.1,Enamel,.69,11.);
    for(int I=0;I<3;++I)
    {
        const double Z=.33-2.48*I;
        const double X=3.65-.57*I;
        G.tube({-.51,5.34,Z},{X,3.65,Z},1.41,B::Black,10);
        G.tube({X,3.65,Z},{X+.47,-.25,Z},1.29,B::Fabric,10);
        G.tube({X+.47,-.25,Z},{X-.56,-3.34,Z},1.23,B::Nylon,10);
        G.tube({X-.56,-3.34,Z},{X-3.29,-3.81,Z},1.13,B::Black,10);
        G.side({1.,5.46,Z},3.32,1.96,1.41,Enamel,.68);
        G.front({X+1.15,1.64,Z},2.75,1.94,.97,B::Rail,.51);
        G.side({X-1.85,-4.51,Z},2.34,1.81,.84,B::Rail,.61);
    }
}
}

void FFrontierRig::Build(AFrontierPilot& Pilot)
{
    AActor* Owner=Pilot.Suit->GetChildActor();
    if (!Owner || !Pilot.Career) return;
    BindModel(Pilot,*Owner,Pilot.RoleIndex,Pilot.JointRest.FindRef(TEXT("weapon")));
    IdleTime=IdleBlend=0.;
    Pilot.UpdatePose(0.f,FFrontierMotion::FStep{});
    SetView(Pilot);
}

void FFrontierRig::BindModel(AFrontierPilot& Pilot,AActor& Owner,int32 Role,const FVector& Socket)
{
    using namespace FrontierRig;
    const auto& Loadout=Pilot.Campaign.Classes[Role];
    FEquipment Kit(*Pilot.Career,Role,Loadout.Weapon,
        Pilot.PilotGear->Magazines.Second && Pilot.RoleIndex==Role?Pilot.PilotGear->SecondaryIndex:INDEX_NONE);
#if WITH_DEV_AUTOMATION_TESTS
    // Override only this transient display copy, never the player's loadout.
    if (Pilot.bMenuProbe && FParse::Param(FCommandLine::Get(),TEXT("FrontierKitCheck")))
    {
        for(int32 Slot=0;Slot<6;++Slot)
            Kit.Slots[Slot]={(Slot+Role)%6,FrontierStash::ArmorWeights[Role],0,Slot,12,2};
        for(int32 Mount=1;Mount<FrontierArms::Rack::Count;++Mount)
            Kit.Modules.mounts[Mount]={(Mount+Role)%6,0,Mount+Role,3};
        Kit.Signature+=TEXT("/test");
    }
#endif
    const bool SameOwner=&Owner==Model.Get();
    // The chosen detail affects the skeletal LOD, shadow flags, articulated
    // fingers and receiver. Rebind the skin on either side of a tier change.
    const bool FullDetail=FrontierMobile::ArtDetail();
    const bool Reuse=SameOwner && ClassId==Role && bFoldingTips==FullDetail;
    if (Reuse && Appearance==Kit.Signature) return;
    LastVisibility=-1;
#if WITH_DEV_AUTOMATION_TESTS
    if (Kit.Signature.EndsWith(TEXT("/test")))
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_KIT class=%d slots=6 modules=10"),Role);
#endif
    for (auto& Layer:Layers) if (auto* C=Layer.Piece.Get()) C->DestroyComponent();
    Layers.Reset();
    if (!SameOwner)
    {
        Pieces.Reset();
        TInlineComponentArray<UStaticMeshComponent*> Components(&Owner);
        for (auto* Part:Components)
            if (Part->ComponentTags.Num()) Pieces.Add(Part->ComponentTags[0],Part);
        Model=&Owner;
    }
    if (!Reuse)
    {
        // The scout and breacher can share one child actor. The skeleton,
        // material slots and bone table still belong to the requested role.
        if (SameOwner && Skin.IsValid()) Skin->DestroyComponent();
        Skin=Bind(Owner,Role,BoneIndex);
        if (!Skin.IsValid())
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG no matching skeleton for class %d"),Role);
    }
    ClassId=Role;
    bTailored=FrontierRig::IsTailored(Skin.Get(),Role);
    Appearance=Kit.Signature;
    bReplacement=bOptical=bSegmented=false;
    Balance=0.;
    auto Store=[&](UStaticMesh* Mesh,int32 Key)
    {
        if (!Mesh) return false;
        auto* C=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Configure(*C,Owner);
        if (Key<Bones && Skin.IsValid())
            C->SetupAttachment(Skin.Get(),Skin->GetBoneName(BoneIndex[Key]));
        C->SetStaticMesh(Mesh);
        C->RegisterComponent();
        Layers.Add(FLayer{C,Key});
        return true;
    };
    BarrelTip=Loadout.Muzzle-(Role==5?FVector(37.,12.,146.):Socket);
    auto* Material=FrontierRelief::Select(TEXT("Armour"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
    auto* Plate=FrontierRelief::Select(TEXT("Receiver"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_FieldPlate.M_FieldPlate")));
    if (!Plate) Plate=Material;
    const auto& Finish=Kit.Weapon;
    const int32 Kind=FrontierStash::WeaponKinds[Role];
    const auto* Design=FrontierArsenal::Find(TCHAR_TO_UTF8(*Loadout.Weapon));
    FeedShape=Design && Design->Kind==Kind ? FrontierArms::PatternFor(Kind,Design->Style).clip : 0;
    bFoldingTips=FullDetail;
    bDropActive=false;
    const auto Parts=FrontierArms::Build(TCHAR_TO_UTF8(*Loadout.Weapon),Kind,FMath::Max(0,Finish.Grade),
        bFoldingTips,Finish.Livery,Finish.Stars,&Kit.Modules);
    const bool Minigun=Role==4;
    bOptical=Kind==7;
    const auto AtRest=FrontierAvatarMotion::Reload(Role,bOptical,0.,0.);
    UStaticMesh* Main=BakeArmPart(Parts,0,Parts.rotorStart,FVector::ZeroVector,Plate);
    UStaticMesh* Barrel=Minigun ? BakeArmPart(Parts,Parts.rotorStart,Parts.feedStart,FVector(29.6,0,-18),Plate):nullptr;
    UStaticMesh* MagazineMesh=BakeArmPart(Parts,Parts.feedStart,unsigned(Parts.indices.size()),
        FVector(AtRest.X,AtRest.Y,AtRest.Z),Plate);
    if (Main && MagazineMesh && (!Minigun || Barrel))
    {
        bReplacement=Store(Main,Gun);
        if (Barrel) Store(Barrel,Rotor);
        Store(MagazineMesh,Magazine);
        Store(MagazineMesh,Spent);
        Balance=FMath::Clamp((Parts.tip-BarrelTip.X)*.108,-1.7,1.7);
        BarrelTip=FVector(Parts.tip,0,Minigun?-18.:10.7);
    }
    else
    {
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG missing catalog profile %s"),*Loadout.Weapon);
    }
    if (Material)
    {
        auto* Alloy=FrontierPilotSurface::Alloy();
        if(!Alloy) UE_LOG(LogTemp,Warning,TEXT("FRONTIER_SURFACE missing plate material"));
        auto* Clothing=Alloy ? Alloy : Plate;
        const bool Scanned=bTailored;
        const bool Hands=Scanned || Role==5;
        bSegmented=(!Scanned && (Role==4 || Role==5)) || !Skin.IsValid();
        if (Scanned)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SCAN bound class=%d bones=%d minLOD=%d"),Role,Bones,FullDetail?0:1);
        }
        const auto BreacherPaint=PlateColors(Kit);
        static TWeakObjectPtr<UStaticMesh> BareHands[2][FrontierStash::RoleCount][Count];
        auto& BareBreacher=BareHands[FullDetail?1:0][Role];
        // Keep authored local coordinates and pivots, not a rescaled scout body.
        TUniquePtr<FrontierAvatarTitan::FSculpt> Heavy;
        // A portrait and the field player can share bare surfaces. These weak
        // handles never pin geometry after the final operator has been removed.
        static TWeakObjectPtr<UStaticMesh> TitanMeshes[2][Bones];
        auto& BareTitan=TitanMeshes[FullDetail?1:0];
        // The extra high-detail articulations have a single material and
        // share geometry between previews and play when no gloves are worn.
        static TWeakObjectPtr<UStaticMesh> Digits[2][Count-FingerIndex];
        for(int32 I=FingerIndex;I<Count;++I)
        {
            if((I==FingerTrigger && !Hands && bCompanion) || (I>=TipIndex && I<=TipLittle && !bFoldingTips)) continue;
            auto& Cached=Digits[bFoldingTips?1:0][I-FingerIndex];
            const auto& Leather=Kit.Slots[3];
            if(!Leather.On() && Cached.IsValid()) { Store(Cached.Get(),I); continue; }
            FBuilder B;
            FingerPart(B,I,bFoldingTips,Leather.On()?Leather.Color():Iron);
            if(Alloy) FrontierPilotSurface::FinishMesh(B); else B.FitEquipmentUVs();
            UStaticMesh* Surface=B.Bake(Clothing);
            if(!Leather.On()) Cached=Surface;
            Store(Surface,I);
        }
        for (int32 I=Pelvis;I<FingerIndex;++I)
        {
            if (I==Spent) continue;
            if (I==Gun || I==Rotor) continue;
            if (I==TriggerPalm || I==TriggerCuff)
            {
                if(bCompanion) continue;
                FBuilder Shell;
                FPlateWriter Writer{Shell,Shell.Group,Shell.Group};
                FrontierBreacher::Suit<FPlateWriter> GloveSkin{Writer,BreacherPaint,bFoldingTips};
                const auto& Worn=Kit.Slots[3];
                const auto& Palette=FrontierWornKit::Cuts[Role];
                FiringGlove(GloveSkin,I==TriggerCuff,Worn.On() && Worn.Livery>0 ? Worn.Color():Palette.Enamel,
                    Worn.On()?Worn.Trim():Palette.Light);
                if(Alloy) FrontierPilotSurface::FinishMesh(Shell);
                else Shell.FitEquipmentUVs();
                Writer.Occlude(GloveSkin.shade);
                if(!Store(Shell.Bake(Clothing),I))
                    UE_LOG(LogTemp,Error,TEXT("FRONTIER_RIG camera hand missing %d"),I);
                continue;
            }
            if (Scanned && I<Bones && I!=WristL && I!=WristR)
            {
                FBuilder Mount;
                FrontierWornKit::Attach(Mount,Role,I,Kit,bFoldingTips);
                if (Mount.Mesh.Triangles().Num())
                {
                    if (Alloy) FrontierPilotSurface::FinishMesh(Mount);
                    else Mount.FitEquipmentUVs();
                    Store(Mount.Bake(Clothing),I);
                }
                continue;
            }
            if (Hands && (I<Bones || I==Sleeve))
            {
                // Cache by body joint only when no item changes its finish.
                const int32 LimbIndex=I>=ThighR?I-SideStride:I;
                const bool Bare=I==Pelvis || LimbIndex==CoatL || LimbIndex==HemL ? !Kit.Slots[4].On() :
                    I==Head ? !Kit.Slots[0].On() : I==Spine ? !Kit.Slots[1].On() && !Kit.Slots[5].On() :
                    LimbIndex==ShoulderL ? !Kit.Slots[1].On() :
                    LimbIndex==AnkleL ? !Kit.Slots[2].On() :
                    LimbIndex==KneeL ? !Kit.Slots[2].On() && !Kit.Slots[4].On() :
                    LimbIndex==ThighL ? !Kit.Slots[4].On() : !Kit.Slots[3].On();
                if (Bare && BareBreacher[I].IsValid())
                {
                    Store(BareBreacher[I].Get(),I);
                    continue;
                }
                FBuilder Shell;
                UMaterialInstanceDynamic* Emitter=nullptr;
                FPlateWriter Writer{Shell,Shell.Group,Shell.Group};
                if(I==Head)
                {
                    if(auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal")))
                    {
                        Emitter=UMaterialInstanceDynamic::Create(Shader,GetTransientPackage());
                        Emitter->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.37f,.225f,.012f));
                        Writer.Signal=Shell.Mesh.CreatePolygonGroup();
                        Shell.Attr.GetPolygonGroupMaterialSlotNames()[Writer.Signal]=TEXT("Signal");
                    }
                }
                FrontierBreacher::Suit<FPlateWriter> Suit{Writer,BreacherPaint,FullDetail};
                if(I==Sleeve || I==WristL || I==WristR) Suit.hand(I==WristR?1.:-1.,I==Sleeve,true);
                else Suit.joint(I);
                if(I==Sleeve)
                {
                    // Inside seam and fasteners face the camera. The outer
                    // plate is usually hidden behind the support forearm.
                    namespace B=FrontierBreacher;
                    Suit.side({-.3,4.3,-7.2},7.3,8.7,1.9,B::Nylon,1.46);
                    Suit.side({-.3,5.23,-7.2},6.1,5.1,.95,B::Rail,1.13);
                    for(int Iseam=-1;Iseam<=1;++Iseam)
                        Suit.side({-.3,5.76,-7.2+Iseam*1.41},4.52,.64,.26,B::Black,.25,-6.);
                    Suit.tube({0,0,5.36},{0,0,5.85},8.61,BreacherPaint.trim[3]?BreacherPaint.trim[3]:B::Edge,16);
                    Suit.side({-1.6,8.36,14.4},9.4,12.5,2.1,B::Rail,1.72);
                    Suit.side({-1.6,9.37,14.4},7.6,10.6,.64,B::Black,1.15);
                    for(int ISlit=0;ISlit<3;++ISlit)
                        Suit.side({-1.6,9.8,12.1+2.36*ISlit},5.,.97,.36,ISlit==0?B::Edge:B::Rail,.39,9.);
                }
                if(Scanned) FrontierWornKit::Attach(Shell,Role,I,Kit,bFoldingTips);
                if(Alloy) FrontierPilotSurface::FinishMesh(Shell);
                else Shell.FitEquipmentUVs();
                Writer.Occlude(Suit.shade);
                UStaticMesh* Surface=Shell.Bake(Clothing,Emitter);
                if(Bare) BareBreacher[I]=Surface;
                if(!Store(Surface,I)) UE_LOG(LogTemp,Error,TEXT("FRONTIER_RIG Breacher joint %d failed"),I);
                continue;
            }
            FBuilder B;
            if (I==Magazine)
            {
                if (bReplacement) continue;
                Cartridge(B,Role,bOptical,Kit.Weapon);
                B.FitEquipmentUVs();
                auto* Feed=B.Bake(Plate);
                Store(Feed,Magazine);
                Store(Feed,Spent);
                continue;
            }
            else if (I==Sleeve) Glove(B,Kit,Role==4);
            else
            {
                Armor(B,I,Kit,Role==4);
                if (Role==4)
                {
                    if (I==CoatL || I==HemL) continue;
                    const bool Bare=B.Mesh.Triangles().Num()==0;
                    if (Bare && BareTitan[I].IsValid())
                    {
                        Store(BareTitan[I].Get(),I);
                        continue;
                    }
                    if (!Bare) B.FitEquipmentUVs();
                    else FrontierPilotKit::Add(B,Role,I,FullDetail);
                    if (!Heavy) Heavy=MakeUnique<FrontierAvatarTitan::FSculpt>();
                    HeavySurface(B,Heavy->Parts[I]);
                    if (Bare)
                    {
                        if(Alloy) FrontierPilotSurface::FinishMesh(B);
                        BareTitan[I]=B.Bake(Alloy ? Alloy : Material);
                        if (Store(BareTitan[I].Get(),I)) continue;
                    }
                }
                else
                {
                    if (I<Bones && B.Mesh.Triangles().Num()==0)
                        FrontierPilotKit::Add(B,Role,I,FullDetail);
                    if (bSegmented && I>=ThighL)
                        Limb(B,I>=ThighR ? I-SideStride:I,I>=ThighR?1:-1,false);
                }
            }
            if (Alloy) FrontierPilotSurface::FinishMesh(B);
            else if (Role!=4 || I>=Bones) B.FitEquipmentUVs();
            if (B.Mesh.Triangles().Num()>0 && !Store(B.Bake(Clothing),I))
            {
                if (I==Rotor) bOptical=false;
                UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG geometry failed at joint %d"),I);
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_RIG class=%d bones=%d skin=%d layers=%d gun=%s profile=%d optical=%d"),
        Role,Bones,int32(Skin.IsValid()),Layers.Num(),*Loadout.Weapon,int32(bReplacement),int32(bOptical));
}

void FFrontierRig::SetView(AFrontierPilot& Pilot) const
{
    ShowModel(!Pilot.bEyes,!Pilot.bEyes || !Pilot.PilotGear->PilotMotion.Dodging());
}

void FFrontierRig::ShowModel(bool BodyVisible,bool GunVisible) const
{
    using namespace FrontierRig;
    const int8 Flags=(BodyVisible?1:0)|(GunVisible?2:0);
    if(LastVisibility==Flags) return;
    LastVisibility=Flags;
    const bool Heavy=(ClassId==4 || ClassId==5) && bSegmented;
    const bool Fallback=!Heavy && !Skin.IsValid();
    const bool Hands=bTailored || ClassId==5;
    auto Show=[](UPrimitiveComponent* Item,bool Visible)
    {
        if (Item && Item->IsVisible()!=Visible) Item->SetVisibility(Visible);
    };
    Show(Skin.Get(),BodyVisible && !Heavy && !Fallback);
    for (const auto& Entry:Pieces)
    {
        const FName Key=Entry.Key;
        const bool Part=Fallback && (!bSegmented || Key==TEXT("body") || Key==TEXT("head"));
        Show(Entry.Value.Get(),Key==TEXT("weapon") ? GunVisible && !bReplacement :
            Key==TEXT("rotor") ? GunVisible && !bReplacement : BodyVisible && Part);
    }
    for (const auto& Layer:Layers)
    {
        auto* Part=Layer.Piece.Get();
        if (!Part) continue;
        const int32 Key=Layer.Joint;
        const bool Visible=Key>=FingerIndex?GunVisible && (!BodyVisible || Hands):
            Key>=Sleeve?!BodyVisible && GunVisible:
            Key==Spent?GunVisible && Part->GetRelativeScale3D().X>.001:
            Key>=Gun?GunVisible:BodyVisible;
        Show(Part,Visible);
    }
}

void FFrontierRig::Apply(const FTransform* Pose,bool Portrait,bool FirstPerson) const
{
    using namespace FrontierRig;
    if (auto* Body=Skin.Get(); Body && !FirstPerson)
    {
        // The poseable mesh has its component tick disabled. Re-evaluate the
        // field LOD here so the top-down camera can select the coarser meshes.
        if(!Portrait && bTailored) Body->UpdateLODStatus();
        for (int32 I=0;I<Bones;++I)
        {
            Body->BoneSpaceTransforms[BoneIndex[I]]=I==Pelvis ? Pose[I] : Pose[I].GetRelativeTransform(Pose[Parents[I]]);
        }
        // Includes UpdateChildTransforms for socket-bound armor. A deferred tick
        // would otherwise display the previous pose in the portrait for one frame.
        Body->RefreshBoneTransforms();
    }
    auto Base=[&](FName Name,int32 I)
    {
        if (const auto* C=Pieces.Find(Name)) if (auto* Piece=C->Get()) Piece->SetRelativeTransform(Pose[I]);
    };
    // The fallback components remain hidden while the fitted weapon is active.
    // Avoid dirtying both of their transforms on each mobile frame.
    if(!bReplacement)
    {
        Base(TEXT("weapon"),Gun);
        Base(TEXT("rotor"),Rotor);
    }
    if (!Skin.IsValid())
    {
        Base(TEXT("body"),Pelvis);
        Base(TEXT("head"),Head);
        if (!bSegmented)
        {
            Base(TEXT("armL"),ShoulderL); Base(TEXT("armR"),ShoulderR);
            Base(TEXT("legL"),ThighL); Base(TEXT("legR"),ThighR);
        }
    }
    for (const auto& Layer:Layers)
    {
        if (Layer.Joint<Bones && Skin.IsValid()) continue;
        if (auto* C=Layer.Piece.Get())
        {
            // Hidden FPS fingers are already bound and can switch immediately,
            // but need no scene proxy updates while the skinned hand is active.
            if(Layer.Joint>=FingerIndex && !bTailored && ClassId!=5 && !FirstPerson) continue;
            if(Layer.Joint>=Sleeve && Layer.Joint<FingerIndex && !FirstPerson) continue;
            if(Layer.Joint==Spent)
            {
                const bool Show=(LastVisibility & 2)!=0 && Pose[Spent].GetScale3D().X>.001;
                if(C->IsVisible()!=Show) C->SetVisibility(Show);
                if(!Show) continue;
            }
            C->SetRelativeTransform(Pose[Layer.Joint]);
        }
    }
    if (Portrait) ShowModel(true,true);
}


#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRigGeometryTest,"Frontier.Data.PilotRig",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRigGeometryTest::RunTest(const FString&)
{
    using namespace FrontierRig;
    TestNotNull(TEXT("Armor PBR shipped"),FrontierPilotSurface::Alloy());
    for (const TCHAR* Name:TailoredNames)
    {
        const FString Path=FString::Printf(TEXT("/Game/Frontier/Skinned/%s/SkeletalMeshes/%s.%s"),Name,Name,Name);
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*Path);
        TestTrue(FString::Printf(TEXT("%s skeletal mesh, LODs and PBR"),Name), Mesh &&
            Mesh->GetRefSkeleton().GetNum()==Bones && Mesh->GetLODNum()==4 && Mesh->GetMaterials().Num()==1 &&
            Mesh->GetMaterials()[0].MaterialInterface!=nullptr);
    }
    auto* Packed=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Frontier/Surfaces/T_OperatorWear.T_OperatorWear"));
    TestTrue(TEXT("Packed material data survives cook without gamma transfer"),Packed && !Packed->SRGB);
    {
        FBuilder Preview, RotorProbe(FVector(29.6,0,-18)), Metres(FVector(.296,0,-.18),100.);
        const FVector Point(42.15,3.8,-16.2);
        const auto A=Preview.V(Point,FVector::RightVector,Steel);
        const auto B=RotorProbe.V(Point,FVector::RightVector,Steel);
        const auto C=Metres.V(Point*.01,FVector::RightVector,Steel);
        Preview.FitEquipmentUVs();
        RotorProbe.FitEquipmentUVs();
        Metres.FitEquipmentUVs();
        const FVector2f Expected=Preview.Attr.GetVertexInstanceUVs()[A];
        TestTrue(TEXT("Weapon grain survives pivot split and unit conversion"),
            Expected.Equals(RotorProbe.Attr.GetVertexInstanceUVs()[B],1.e-6f) &&
            Expected.Equals(Metres.Attr.GetVertexInstanceUVs()[C],1.e-6f));
    }
    for (int32 Id=0;Id<4;++Id)
    {
        auto* Sample=NewObject<UPoseableMeshComponent>();
        TestTrue(TEXT("Suit material and class atlas loaded"),FrontierPilotSurface::Dress(*Sample,Id));
        TestNotNull(TEXT("Material bound to the rig"),Sample->GetMaterial(0));
    }
    {
        FBuilder Probe;
        const auto Cloth=Probe.V(FVector(0,0,1),FVector::UpVector,FrontierBreacher::Fabric);
        const auto Panel=Probe.V(FVector(0,1,1),FVector::UpVector,FrontierBreacher::Petrol);
        const auto SteelEdge=Probe.V(FVector(1,0,1),FVector::UpVector,FrontierBreacher::Edge);
        Probe.Face(Cloth,Panel,SteelEdge);
        FrontierPilotSurface::FinishMesh(Probe);
        const auto Tints=Probe.Attr.GetVertexInstanceColors();
        const auto UV=Probe.Attr.GetVertexInstanceUVs();
        TestTrue(TEXT("Progressively harder finish"),Tints[Cloth].W<Tints[Panel].W && Tints[Panel].W<Tints[SteelEdge].W);
        TestTrue(TEXT("Wear follows local coordinates"),!UV[Panel].Equals(UV[SteelEdge],.001f));
    }
    for (const auto& Entry:FrontierArsenal::Designs)
    {
        const auto M=FrontierArms::Build(Entry.Id,Entry.Kind,Entry.Grade,true);
        TestTrue(ANSI_TO_TCHAR(Entry.Id),M.rotorStart>600 && M.feedStart>=M.rotorStart && M.feedStart<=M.indices.size());
        TestTrue(TEXT("Separate rotary joint"),(M.rotorStart<M.feedStart)==(Entry.Kind==5));
        if (FrontierStash::PlayableKind(Entry.Kind))
            TestTrue(TEXT("Separate magazine, box or capacitor"),M.feedStart<M.indices.size());
    }
    TestTrue(TEXT("Unknown weapon"),FrontierArms::Build("Invalid",0,0).indices.empty());
    TestTrue(TEXT("Mismatch"),FrontierArms::Build("Horizon",0,1).indices.empty());
    FEquipment Kit(*NewObject<UFrontierCareer>(),4,TEXT("Cyclone"));
    for (int32 Slot=0;Slot<6;++Slot)
    {
        Kit.Slots[Slot]={Slot,2,Slot,0};
        int32 Size=0;
        for (int32 Bone=Spine;Bone<Bones;++Bone)
        {
            FBuilder B;
            Armor(B,Bone,Kit,true);
            Size+=B.Mesh.Triangles().Num();
        }
        TestTrue(FString::Printf(TEXT("Visible armor in slot %d"),Slot),Size>24);
        for(int32 Role=0;Role<6;++Role)
        {
            Kit.Slots[Slot]={Slot,FrontierStash::ArmorWeights[Role],Slot,3,12,2};
            int32 Worn=0;
            for(int32 Bone=Pelvis;Bone<=Sleeve;++Bone)
            {
                FBuilder B;
                FrontierWornKit::Attach(B,Role,Bone,Kit,false);
                Worn+=B.Mesh.Triangles().Num();
            }
            TestTrue(FString::Printf(TEXT("Worn apparel class %d slot %d"),Role,Slot),Worn>24);
            if(Slot!=2) continue;
            // Check the narrowest contact envelope in Solve. On either side
            // of zero, clearance/cos(pitch) is affine in tan(pitch), so both
            // extrema and zero cover the entire rocking interval.
            for(bool Fine:{false,true})
            for(int32 Ankle:{int32(AnkleL),int32(AnkleR)})
            {
                FBuilder Hardware;
                FrontierWornKit::Attach(Hardware,Role,Ankle,Kit,Fine);
                const auto Points=Hardware.Attr.GetVertexPositions();
                bool Clear=Hardware.Mesh.Triangles().Num()>0;
                for(double Pitch:{-29.,0.,19.})
                {
                    const double Angle=FMath::DegreesToRadians(Pitch);
                    const double C=FMath::Cos(Angle), S=FMath::Sin(Angle);
                    const double Floor=16.26*C+(Pitch<0.?23.8:11.6)*FMath::Abs(S);
                    for(const FVertexInstanceID Id:Hardware.Mesh.VertexInstances().GetElementIDs())
                    {
                        const FVector3f P=Points[Hardware.Mesh.GetVertexInstanceVertex(Id)];
                        Clear&=Floor+C*P.Z+S*P.X>.1;
                    }
                }
                TestTrue(FString::Printf(TEXT("Boot clears deck, class %d joint %d fine %d"),Role,Ankle,int32(Fine)),Clear);
            }
        }
        Kit.Slots[Slot]=FFinish{};
    }
    for (int32 I=ThighL;I<=WristL;++I)
    {
        FBuilder B;
        Limb(B,I,1,true);
        TestTrue(TEXT("Articulated Titan limb"),B.Mesh.Triangles().Num()>24);
    }
    FrontierAvatarTitan::FSculpt Heavy;
    int32 SurfaceBones=0,Triangles=0;
    for (int32 I=Pelvis;I<Bones;++I)
    {
        FBuilder B;
        HeavySurface(B,Heavy.Parts[I]);
        const int32 Counted=B.Mesh.Triangles().Num();
        Triangles+=Counted;
        if (Counted>0) ++SurfaceBones;
        TestTrue(TEXT("Titan joint coverage"),(Counted!=0)==(I!=CoatL && I!=HemL));
    }
    TestEqual(TEXT("Titan moving surfaces"),SurfaceBones,17);
    TestEqual(TEXT("Titan sculpt triangles"),Triangles,23056);
    for(int32 I=0;I<6;++I)
    {
        FBuilder B;
        Cartridge(B,FMath::Min(4,I),I==5,Kit.Weapon);
        TestTrue(TEXT("Magazine, box or capacitor"),B.Mesh.Triangles().Num()>=48);
    }
    return true;
}
#endif
