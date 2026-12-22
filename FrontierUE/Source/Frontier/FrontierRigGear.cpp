#include "FrontierRig.h"
#include "FrontierRigMesh.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "Components/ChildActorComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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
    bool On() const { return Grade>=0; }
    uint32 Trim() const { return GradeColors[FMath::Clamp(Grade,0,5)]; }
    uint32 Color() const { return Livery>0 ? PaintColors[FMath::Clamp(Livery,0,5)] : Trim(); }
    double Bulk() const { return (Weight==2?1.12:Weight==1?.93:1.)*(1.+.014*Grade); }
};

struct FEquipment
{
    FFinish Slots[6], Weapon;
    FString Signature;
    FEquipment(const UFrontierCareer& Source, int32 Pilot, const FString& Id)
    {
        Signature=FString::Printf(TEXT("%d/%s"),Pilot,*Id);
        for (const auto& Item:Source.GetItems())
        {
            if (!Item.IsEquipped(Pilot)) continue;
            const int32 Slot=Item.ArmorType;
            if (Slot>=6 || (Slot<0 && Item.Id!=Id)) continue;
            FFinish& F=Slot>=0 ? Slots[Slot] : Weapon;
            F={Item.Grade,Item.Weight,Item.Livery,Item.Stars};
            Signature+=FString::Printf(TEXT("/%d_%d_%d_%d_%d"),Slot,F.Grade,F.Weight,F.Livery,F.Stars);
        }
    }
};

// FGP1 stores source profiles normalized to barrel tip, axis and source height.
// Read a bounded catalog, never build a path from a player-controlled item ID.
struct FProfile
{
    const uint8* Data = nullptr;
    int32 Vertices = 0, Indices = 0, Kind = 0;
    FVector Dimensions = FVector::ZeroVector;
    static int32 Word(const uint8* P) { return P[0]+256*P[1]; }
    static double Unit(const uint8* P) { return Word(P)/65535.; }
    static double Signed(const uint8* P) { return int16(Word(P))/32767.; }

    bool Read(const TArray<uint8>& Bytes, const FString& Id)
    {
        if (Bytes.Num()<8 || FMemory::Memcmp(Bytes.GetData(),"FGP1",4)!=0) return false;
        int32 Cursor=8;
        const int32 Size=Word(Bytes.GetData()+4);
        if (Size<1 || Size>512 || Word(Bytes.GetData()+6)) return false;
        for (int32 I=0;I<Size;++I)
        {
            if (Bytes.Num()-Cursor<32) return false;
            const uint8* Row=Bytes.GetData()+Cursor;
            if (Row[19]!=0) return false;
            Vertices=Word(Row+20);
            Indices=Word(Row+22);
            Kind=Word(Row+24);
            Dimensions=FVector(Word(Row+30),Word(Row+26),Word(Row+28))*.01;
            Cursor+=32;
            const int32 Length=Vertices*16+Indices*2;
            if (Vertices<3 || Vertices>=8192 || Indices<3 || Indices>=49152 || Indices%3 ||
                Bytes.Num()-Cursor<Length || Dimensions.GetMin()<=0.) return false;
            if (Id.Equals(ANSI_TO_TCHAR(reinterpret_cast<const ANSICHAR*>(Row)),ESearchCase::CaseSensitive))
            {
                Data=Bytes.GetData()+Cursor;
                for (int32 J=0;J<Indices;++J) if (Word(Data+Vertices*16+2*J)>=Vertices) return false;
                return true;
            }
            Cursor+=Length;
        }
        return false;
    }

    void Sculpt(FBuilder& B,int32 Role,const FVector& Tip) const
    {
        // FieldWeapon.Profile. Preserve the sockets used for firing and recoil.
        const bool Titan=Role==4;
        const double Front=Titan ? (Kind==7 ? 71.9 : 36.) : Tip.X;
        const double Rear=Titan ? -20.5 : Role==2 ? -12.5 : -19.1;
        const double Width=Titan ? 30. : Role==3 ? 16.6 : 9.6;
        const double Height=FMath::Min(Titan?28.:21.4,Dimensions.Z*(Titan?1.12:.91));
        const FVector InverseScale=Dimensions/FVector(Front-Rear,Width,Height);
        TArray<FVertexInstanceID> Ids;
        Ids.Reserve(Vertices);
        for (int32 I=0;I<Vertices;++I)
        {
            const uint8* V=Data+16*I;
            const FVector P(Front-Unit(V)*(Front-Rear),Signed(V+2)*Width*.5,Tip.Z+Signed(V+4)*Height);
            const FVector N=FVector(Signed(V+6),Signed(V+8),Signed(V+10))*InverseScale;
            const auto Id=B.V(P,N.GetSafeNormal(SMALL_NUMBER,FVector::UpVector),0xFFFFFF);
            B.Attr.GetVertexInstanceUVs()[Id]=FVector2f(float(Unit(V+12)),float(Unit(V+14)));
            Ids.Add(Id);
        }
        for (int32 I=0;I<Indices;I+=3)
        {
            const uint8* Face=Data+16*Vertices+2*I;
            B.Face(Ids[Word(Face)],Ids[Word(Face+2)],Ids[Word(Face+4)]);
        }
    }
};

UStaticMesh* WeaponProfile(const FString& Id,int32 Role,const FVector& Tip,bool& Optical)
{
    static const TArray<uint8> Profiles=[]()
    {
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("FrontierData/RigWeapons.bin")));
        return Bytes;
    }();
    FProfile Source;
    if (!Source.Read(Profiles,Id)) return nullptr;
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Originals/M_Forge.M_Forge"));
    FBuilder Mesh;
    Source.Sculpt(Mesh,Role,Tip);
    Optical=Role==4 && Source.Kind==7;
    return Mesh.Bake(Material);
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

// Titan's limbs use the same local axes as the Unity bind skeleton. Body and
// head keep the original sculpt. Elastic sleeves cover the rotating joints.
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

void Mount(FBuilder& B,const FEquipment& Kit,int32 Role,const FVector& Tip,bool Modified)
{
    const bool Heavy=Role==4;
    if (Modified)
    {
        if (Heavy)
        {
            B.Box(FVector::ZeroVector,FVector(5,19,4),Joint);
            B.Box(FVector(10,-22,4),FVector(29,4,4),Steel,FRotator(13,-52,0));
            B.Box(FVector(19.4,-36,9),FVector(5,17,5),Joint);
            for (int32 S:{-1,1}) B.Box(FVector(0,S*9,-7),FVector(6,4,14),Steel);
            B.Box(FVector(2,0,-18),FVector(16,30,15),Iron);
            B.Tube(FVector(23,0,-18),FVector(32,0,-18),16.6,16.3,Joint,14);
            B.Tube(FVector(27,0,-18),FVector(28.6,0,-18),17,17,Neon,14);
        }
        else
        {
            B.Box(FVector::ZeroVector,FVector(5,4,14),Joint);
            B.Box(FVector(10,0,6),FVector(30,7,6),Iron);
            B.Box(FVector(19,0,3),FVector(14,8,5),Joint);
            B.Box(FVector(8,0,-2),FVector(9,6,14),Iron,FRotator(8,0,0));
            B.Tube(Tip-FVector(4,0,0),Tip,2.4,2.7,Joint);
            B.Tube(Tip-FVector(.3,0,0),Tip+FVector(.2,0,0),1.4,1.4,Neon);
            if (Role==0)
            {
                B.Box(FVector(4,0,17),FVector(15,3,6),Joint);
                B.Tube(FVector(-11,0,20.4),FVector(20,0,20.4),3.7,3.8,Iron,12);
                B.Tube(FVector(-12,0,20.4),FVector(-11,0,20.4),2.6,2.6,Lens,12);
            }
        }
    }
    if (!Kit.Weapon.On()) return;
    const FFinish& F=Kit.Weapon;
    for (int32 S:{-1,1})
        B.Box(FVector(Heavy?10.:6.,S*(Heavy?17.:5.2),Heavy?-17.:11.),FVector(Heavy?10.:12.,.9,3.4),F.Color());
    for (int32 J=0;J<FMath::Clamp(F.Stars,0,5);++J)
        B.Box(FVector((Heavy?11.:-1.)+J*1.5,0,Heavy?1.9:17.7),FVector(.82,Heavy?5.4:3.2,1.2),F.Trim());
}

void Iris(FBuilder& B)
{
    for (int32 J=0;J<6;++J)
    {
        const FQuat Q=FRotator(0,0,J*60.).Quaternion();
        const FVector V=Q.RotateVector(FVector(0,0,9.1));
        B.Tube(V+FVector(1,0,0),V+FVector(44,0,0),3.8,4.2,Steel);
        B.Tube(V+FVector(35,0,0),V+FVector(48.3,0,0),4.4,3.5,Joint);
        B.Tube(V+FVector(48.3,0,0),V+FVector(48.6,0,0),2.4,2.4,Neon);
        B.Box(Q.RotateVector(FVector(22,0,13)),FVector(33,1.9,1.3),Neon,Q.Rotator());
    }
    B.Tube(FVector(0,0,0),FVector(43,0,0),6,6,Iron);
    B.Tube(FVector(43,0,0),FVector(46,0,0),5,4.5,Neon);
}

void Configure(UPrimitiveComponent& Piece,AActor& Owner)
{
    Piece.SetupAttachment(Owner.GetRootComponent());
    Piece.SetMobility(EComponentMobility::Movable);
    Piece.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece.SetGenerateOverlapEvents(false);
    Piece.SetCanEverAffectNavigation(false);
    Piece.SetCastShadow(false);
    Piece.SetVisibility(false);
}

UPoseableMeshComponent* Bind(AActor& Owner,AActor& Pilot,int32 Index,int32* Map)
{
    if (Index<0 || Index>3) return nullptr;
    static const TCHAR* Names[]={TEXT("Recon"),TEXT("Assault"),TEXT("Medic"),TEXT("Technician")};
    const FString Path=FString::Printf(TEXT("/Game/Frontier/Skinned/%s/SkeletalMeshes/%s.%s"),Names[Index],Names[Index],Names[Index]);
    auto* Asset=LoadObject<USkeletalMesh>(nullptr,*Path);
    if (!Asset) return nullptr;
    auto* Body=NewObject<UPoseableMeshComponent>(&Owner,NAME_None,RF_Transient);
    Configure(*Body,Owner);
    Body->SetSkinnedAssetAndUpdate(Asset);
    Body->SetBoundsScale(2.3f);
    Body->RegisterComponent();
    Body->AddTickPrerequisiteActor(&Pilot);
    static const FName Keys[Bones]={
        TEXT("Pelvis"),TEXT("Spine"),TEXT("Head"),
        TEXT("Thigh-0"),TEXT("Knee-0"),TEXT("Ankle-0"),TEXT("Shoulder-0"),TEXT("Elbow-0"),TEXT("Wrist-0"),TEXT("Coat-0"),TEXT("Hem-0"),
        TEXT("Thigh-1"),TEXT("Knee-1"),TEXT("Ankle-1"),TEXT("Shoulder-1"),TEXT("Elbow-1"),TEXT("Wrist-1"),TEXT("Coat-1"),TEXT("Hem-1")
    };
    for (int32 I=0;I<Bones;++I)
    {
        Map[I]=Body->GetBoneIndex(Keys[I]);
        if (!Body->BoneSpaceTransforms.IsValidIndex(Map[I]))
        {
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG cannot map %s"),*Keys[I].ToString());
            Body->DestroyComponent();
            return nullptr;
        }
    }
    return Body;
}
}

void FFrontierRig::Build(AFrontierPilot& Pilot)
{
    using namespace FrontierRig;
    AActor* Owner=Pilot.Suit->GetChildActor();
    if (!Owner || !Pilot.Career) return;
    const int32 Role=Pilot.RoleIndex;
    const auto& Loadout=Pilot.Campaign.Classes[Role];
    const FEquipment Kit(*Pilot.Career,Role,Loadout.Weapon);
    const bool Reuse=Owner==Model.Get();
    if (!Reuse || Appearance!=Kit.Signature)
    {
        for (auto& Layer:Layers) if (auto* C=Layer.Piece.Get()) C->DestroyComponent();
        Layers.Reset();
        if (!Reuse)
        {
            Skin=Bind(*Owner,Pilot,Role,BoneIndex);
            Model=Owner;
            if (Role!=4 && !Skin.IsValid())
                UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG falling back to linked parts for class %d"),Role);
        }
        Appearance=Kit.Signature;
        bReplacement=bOptical=bSegmented=false;
        auto Store=[&](UStaticMesh* Mesh,int32 Key)
        {
            if (!Mesh) return false;
            auto* C=NewObject<UStaticMeshComponent>(Owner,NAME_None,RF_Transient);
            Configure(*C,*Owner);
            C->SetStaticMesh(Mesh);
            C->RegisterComponent();
            Layers.Add(FLayer{C,Key});
            return true;
        };
        const FVector Tip=Loadout.Muzzle-Pilot.JointRest.FindRef(TEXT("weapon"));
        if (Loadout.Weapon!=Pilot.BaseClasses[Role].Weapon)
        {
            bReplacement=Store(WeaponProfile(Loadout.Weapon,Role,Tip,bOptical),Gun);
            if (!bReplacement)
            {
                bOptical=false;
                UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG missing catalog profile %s"),*Loadout.Weapon);
            }
        }
        auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        if (Material)
        {
            bSegmented=!Skin.IsValid();
            for (int32 I=Spine;I<Count;++I)
            {
                if (I==CoatL || I==CoatR || I==HemL || I==HemR) continue;
                FBuilder B;
                if (I==Gun) Mount(B,Kit,Role,Tip,bReplacement);
                else if (I==Rotor)
                {
                    if (bOptical) Iris(B);
                }
                else
                {
                    if (bSegmented && I>=ThighL)
                        Limb(B,I>=ThighR ? I-SideStride:I,I>=ThighR?1:-1,Role==4);
                    Armor(B,I,Kit,Role==4);
                }
                if (B.Mesh.Triangles().Num()>0 && !Store(B.Bake(Material),I))
                {
                    if (I==Rotor) bOptical=false;
                    UE_LOG(LogTemp,Warning,TEXT("FRONTIER_RIG geometry failed at joint %d"),I);
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_RIG class=%d bones=%d skin=%d layers=%d gun=%s profile=%d optical=%d"),
            Role,Bones,int32(Skin.IsValid()),Layers.Num(),*Loadout.Weapon,int32(bReplacement),int32(bOptical));
    }
    // A respawn or equipment swap may happen before the next game tick.
    Pilot.UpdatePose(0.f,FFrontierMotion::FStep{});
    SetView(Pilot);
}

void FFrontierRig::SetView(AFrontierPilot& Pilot) const
{
    const bool BodyVisible=!Pilot.bEyes;
    const bool GunVisible=BodyVisible || !Pilot.PilotMotion.Dodging();
    auto Show=[](UPrimitiveComponent* Item,bool Visible)
    {
        if (Item && Item->IsVisible()!=Visible) Item->SetVisibility(Visible);
    };
    Show(Skin.Get(),BodyVisible);
    for (auto& Entry:Pilot.Joints)
    {
        const FName Key=Entry.Key;
        const bool Part=(Key==TEXT("body") || Key==TEXT("head")) ? !Skin.IsValid() : !Skin.IsValid() && !bSegmented;
        Show(Entry.Value.Get(),Key==TEXT("weapon") ? GunVisible && !bReplacement :
            Key==TEXT("rotor") ? GunVisible && !bOptical : BodyVisible && Part);
    }
    for (const auto& Layer:Layers)
        Show(Layer.Piece.Get(),Layer.Joint>=FrontierRig::Gun ? GunVisible : BodyVisible);
}

void FFrontierRig::Apply(AFrontierPilot& Pilot,const FTransform* Pose) const
{
    using namespace FrontierRig;
    if (auto* Body=Skin.Get())
    {
        if (Body->BoneSpaceTransforms.Num()==Bones)
        {
            for (int32 I=0;I<Bones;++I)
            {
                Body->BoneSpaceTransforms[BoneIndex[I]]=I==Pelvis ? Pose[I] : Pose[I].GetRelativeTransform(Pose[Parents[I]]);
            }
            Body->MarkRefreshTransformDirty();
        }
    }
    auto Place=[](UStaticMeshComponent* C,const FTransform& T)
    {
        if (C) C->SetRelativeLocationAndRotation(T.GetLocation(),T.GetRotation());
    };
    auto Base=[&](FName Name,int32 I)
    {
        if (auto* C=Pilot.Joints.Find(Name)) Place(C->Get(),Pose[I]);
    };
    Base(TEXT("weapon"),Gun);
    Base(TEXT("rotor"),Rotor);
    if (!Skin.IsValid())
    {
        // The rigid Titan torso mesh carries the belt and pivots at the hips.
        if (auto* C=Pilot.Joints.Find(TEXT("body"))) Place(C->Get(),FTransform(Pose[Spine].GetRotation(),Pose[Pelvis].GetLocation()));
        Base(TEXT("head"),Head);
        if (!bSegmented)
        {
            Base(TEXT("armL"),ShoulderL); Base(TEXT("armR"),ShoulderR);
            Base(TEXT("legL"),ThighL); Base(TEXT("legR"),ThighR);
        }
    }
    for (const auto& Layer:Layers) Place(Layer.Piece.Get(),Pose[Layer.Joint]);
}


#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRigGeometryTest,"Frontier.Data.PilotRig",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierRigGeometryTest::RunTest(const FString&)
{
    using namespace FrontierRig;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*FPaths::Combine(FPaths::ProjectContentDir(),TEXT("FrontierData/RigWeapons.bin"))))
    {
        AddError(TEXT("Missing RigWeapons.bin"));
        return false;
    }
    const TCHAR* Guns[]={TEXT("Polaris"),TEXT("Lynx"),TEXT("Quark"),TEXT("Hydra"),TEXT("Spectra")};
    const FVector Tips[]={FVector(76,0,10.7),FVector(53,0,10.7),FVector(36,0,10.7),FVector(56,0,10.7),FVector(78.2,0,-18)};
    for (int32 I=0;I<5;++I)
    {
        FProfile Profile;
        if (!TestTrue(Guns[I],Profile.Read(Bytes,Guns[I]))) return false;
        FBuilder B;
        Profile.Sculpt(B,I,Tips[I]);
        TestEqual(TEXT("Profile topology"),B.Mesh.Triangles().Num(),Profile.Indices/3);
        TestTrue(TEXT("Non-empty weapon"),B.Mesh.Triangles().Num()>100);
    }
    FProfile Invalid;
    TestFalse(TEXT("Unknown weapon"),Invalid.Read(Bytes,TEXT("NotAWeapon")));
    Bytes.SetNum(12);
    TestFalse(TEXT("Truncated header"),Invalid.Read(Bytes,TEXT("Vektor")));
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
        Kit.Slots[Slot]=FFinish{};
    }
    for (int32 I=ThighL;I<=WristL;++I)
    {
        FBuilder B;
        Limb(B,I,1,true);
        TestTrue(TEXT("Articulated Titan limb"),B.Mesh.Triangles().Num()>24);
    }
    return true;
}
#endif
