#include "FrontierPatrol.h"
#include "FrontierRelief.h"
#include "FrontierGate.h"
#include "FrontierMissionPropsView.h"

#include "FrontierCareer.h"
#include "FrontierGame.h"
#include "FrontierRigMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierShip
{
    namespace Art
    {
        constexpr uint32 Void=0x101827, Steel=0x4E6177, Brass=0xE49538, Shell=0xB1CED9, Light=0x64E6FF;

        UStaticMesh* Leaf(UMaterialInterface* Material)
        {
            // Door dimensions and panel rhythms follow ShipGate.Shutter.
            FrontierRigMesh::FBuilder B;
            B.Box({0,0,196},{156,23,392},Steel);
            for (int32 I=0;I<5;++I)
            {
                const double Z=40+78*I;
                B.Box({0,0,Z},{147,26,71},Void);
                B.Box({0,0,Z},{132,28,61},Steel);
                B.Box({0,0,Z-21},{122,29,5.5},Brass);
                for (int32 S : {-1,1})
                {
                    B.Box({57.*S,0,Z+18},{8,31,6},Shell);
                    B.Box({72.*S,0,Z},{4,32,28},Void);
                }
            }
            B.Box({0,0,178},{156,31,31},Void);
            B.Box({0,0,178},{143,34,5.8},0xEE5520);
            B.Box({0,0,178},{40,35,42},Brass);
            B.Box({0,0,178},{33,37,34},Void);
            B.Box({0,0,178},{22,39,6.5},0xF45D42);
            return B.Bake(Material);
        }

        UStaticMesh* Station(UMaterialInterface* Material,int32 Variant)
        {
            FrontierRigMesh::FBuilder B;
            if (Variant==3) // Extraction platform, landing lights and chevrons.
            {
                B.Tube({0,0,0},{0,0,7},226,214,Void,24);
                B.Tube({0,0,7},{0,0,10},214,213,Steel,24);
                B.Tube({0,0,10},{0,0,12},178,178,Void,24);
                for (int32 I=0;I<24;++I)
                {
                    const FRotator Yaw(0,15.*I,0);
                    B.Box(Yaw.Vector()*196.+FVector(0,0,11),{17,30,4},I%3?Light:Brass,Yaw);
                }
                for (int32 I=-1;I<=1;++I)
                    for (int32 S : {-1,1})
                        B.Box({32.*S,55.*I,15},{78,13,3},Shell,FRotator(0,-32.*S,0));
                return B.Bake(Material);
            }
            B.Box({0,0,7},{109,88,14},Steel);
            B.Box({0,0,50},{78,66,79},Void);
            B.Box({0,0,54},{80,68,66},Steel);
            B.Box({0,-35,53},{50,6,50},Void);
            for (int32 I=0;I<5;++I) B.Box({0,-39,33.+10*I},{38,4,3},I==4?Light:Steel);
            B.Box({0,0,95},{102,84,12},Shell);
            for (int32 S:{-1,1}) B.Box({45.*S,0,56},{9,72,76},Brass);
            if (Variant==0)
            {
                for (int32 I=0;I<3;++I)
                {
                    B.Box({0,0,105.+8*I},{57,39,7},I==1?Shell:Brass,FRotator(0,9.*I,0));
                    B.Box({0,0,108.+8*I},{49,31,2},Light,FRotator(0,9.*I,0));
                }
            }
            else if (Variant==1)
            {
                B.Tube({0,0,102},{0,0,161},15,8,Steel);
                B.Tube({0,0,161},{0,0,185},16,54,Shell,16);
                B.Tube({0,0,185},{0,0,187},48,50,Void,16);
                B.Tube({0,0,187},{0,0,209},4,4,Light);
            }
            else
            {
                B.Box({0,16,136},{110,18,80},Void);
                B.Box({0,5,136},{97,5,67},Light);
                B.Box({0,2,136},{90,3,61},0x102F45);
                for (int32 I=0;I<5;++I)
                    B.Box({-7.-I*3,-1,116.+10*I},{62.-I*6,4,4},I==4?Brass:Light);
                B.Box({0,-23,106},{78,30,12},Void);
                for (int32 I=-3;I<=3;++I) B.Box({10.*I,-23,114},{8,19,4},I==3?Brass:Shell);
            }
            return B.Bake(Material);
        }

        UStaticMesh* Auger(UMaterialInterface* Material)
        {
            FrontierRigMesh::FBuilder B;
            B.Tube({0,0,0},{104,0,0},34,2,Steel,14);
            for (int32 I=0;I<22;++I)
            {
                const FRotator Spin(0,0,I*33.);
                B.Box(Spin.RotateVector({5.+4.25*I,34.-1.35*I,0}),{9,9,21},I%2?Shell:Brass,Spin);
            }
            return B.Bake(Material);
        }
    }

    FVector Job(int32 Index)
    {
        if (Index==0) return {MainNorth,MainEast,0};
        if (Index==1) return {SideNorth,SideEast,0};
        return {EvacNorth,EvacEast,0};
    }
}

void FFrontierPatrol::BuildShip(AFrontierPilot& P)
{
    using namespace FrontierShip;
    for (int32 I=0;I<P.Campaign.Classes.Num();++I) Mission.Variant=(Mission.Variant+P.Career->ForRole(I).Evacuations%3)%3;
    // Airlock collision exists even if nobody is watching the mission.
    for (int32 I=0; I<4; ++I)
    {
        auto& Door=Doors[I];
        const FVector Center(800,Depths[I],0);
        // The character ignores its own components in movement and visibility sweeps.
        // Keep the solid crossbar on a separate actor, exactly between the baked jambs.
        auto* Actor=P.GetWorld()->SpawnActor<AStaticMeshActor>(Center+FVector(0,0,220),FRotator::ZeroRotator);
        if (!Actor)
        {
            P.LoadError=TEXT("Nie udało się utworzyć śluzy statku");
            P.bReady=false;
            return;
        }
        auto* Wall=Actor->GetStaticMeshComponent();
        Wall->SetMobility(EComponentMobility::Movable);
        Wall->SetStaticMesh(P.Cube.Get());
        Wall->SetWorldScale3D({5.2,.32,4.4});
        Wall->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Wall->SetVisibility(false);
        Wall->SetCastShadow(false);
        FrontierGate::Install(*Wall);
        Door.Wall=Wall;
    }
}

void FFrontierPatrol::BuildShipView(AFrontierPilot& P)
{
    using namespace FrontierShip;
    auto* Armor=FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")));
    auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    auto Part=[&](UStaticMesh* Mesh,FVector Position)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(&P,NAME_None,RF_Transient);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetStaticMesh(Mesh?Mesh:P.Cube.Get());
        Piece->SetWorldLocation(Position);
        Piece->RegisterComponent();
        return Piece;
    };
    auto Glow=[&](FVector Position,FVector Scale,FLinearColor Color)
    {
        auto* Piece=Part(nullptr,Position);
        auto* Mat=UMaterialInstanceDynamic::Create(Signal?Signal:P.Surface.Get(),Piece);
        Mat->SetVectorParameterValue(TEXT("Color"),Color);
        Piece->SetWorldScale3D(Scale);
        Piece->SetMaterial(0,Mat);
        Piece->SetCastShadow(false);
        return Piece;
    };

    UStaticMesh* Leaf=Art::Leaf(Armor);
    for (int32 I=0; I<4; ++I)
    {
        auto& Door=Doors[I];
        const FVector Center(800,Depths[I],0);
        for (int32 K=0;K<2;++K)
        {
            const double Side=K?1.:-1.;
            Door.Leaves[K]=Part(Leaf,Center+FVector(Side*78,0,0));
            Door.Signal[K]=Glow(Center+FVector(Side*121,-55,277),{.10,.10,1.52},FLinearColor(1.7f,.06f,.01f));
        }
    }

    for (int32 I=0;I<3;++I)
    {
        Sites[I]=Part(Art::Station(Armor,I==1?Mission.Variant:I==0?2:3),Job(I));
        const FLinearColor Hue=I==1?FLinearColor(1.9f,.74f,.03f):FLinearColor(.07f,1.5f,.96f);
        Markers[I]=Glow(Job(I)+FVector(0,0,225),{.28,.28,.28},Hue);
        FrontierMissionProps::Install(*Markers[I].Get(),1,FrontierMissionProps::K::Pin,I==1);
        Markers[I]->SetWorldRotation(FRotator(0,90,0));
        Sites[I]->SetVisibility(I!=2);
        Markers[I]->SetVisibility(false);
    }
    Drill=Part(Art::Auger(Armor),FVector::ZeroVector);
    Drill->SetVisibility(false);
    for (auto& Lamp:CrownLights)
    {
        Lamp=Glow(FVector::ZeroVector,{.18,.2,.4},FLinearColor(1.9f,.45f,.01f));
        Lamp->SetVisibility(false);
    }
    for (auto& Bolt:Bolts)
    {
        Bolt=Glow(FVector::ZeroVector,{.56,.23,.23},FLinearColor(2.f,.31f,.03f));
        Bolt->SetVisibility(false);
    }
}

void FFrontierPatrol::AdvanceShip(AFrontierPilot& P,float Dt)
{
    using namespace FrontierShip;
    UnlockCoop(P);
    Notice=FMath::Max(0.f,Notice-Dt);
    for (int32 I=0; I<4; ++I)
    {
        auto& Door=Doors[I];
        const bool Open=Mission.Open(I) && (!P.CoopSize() || I<=P.CoopStage());
        if (Door.Unlocked!=Open)
        {
            Door.Unlocked=Open;
            FrontierGate::Open(*Door.Wall.Get(),Open);
            P.PlayCue(TEXT("Gate"));
        }
    }

    if (P.PilotGear->Life<=0 || P.Shared->bCleared || !Mission.Cleared(4)) return;
    if (P.CoopSize() && (P.CoopStage()<3 || P.Shared->Crew.Status || !P.NetworkDesk ||
        P.NetworkDesk->Directory.Grace(1) || !P.NetworkDesk->Directory.CanAct(P.ActiveAccount()))) return;
    const bool OnPad=FVector::Dist2D(P.Feet(),Job(2))<=212. && FMath::Abs(P.Feet().Z)<60 && !P.PilotGear->PilotMotion.Dodging();
    if (Mission.Extract(OnPad,Dt))
        P.SettleMission(Mission.Down[0]+Mission.Down[1]+Mission.Down[2]+Mission.Down[3],Mission.Side);
}

// Only the animation interpolates. Collision changes on the authoritative
// unlock step even when this visual pass is not called.
void FFrontierPatrol::PresentShip(float Dt)
{
    using namespace FrontierShip;
    for (int32 I=0; I<4; ++I)
    {
        auto& Door=Doors[I];
        const bool Open=Door.Unlocked;
        if (Door.Lit!=Open)
        {
            Door.Lit=Open;
            for (auto& Lamp:Door.Signal)
                if (auto* Mat=Cast<UMaterialInstanceDynamic>(Lamp->GetMaterial(0)))
                    Mat->SetVectorParameterValue(TEXT("Color"),Open?FLinearColor(.02f,1.7f,.98f):FLinearColor(1.7f,.06f,.01f));
        }
        const float Next=FMath::Clamp(Door.Opening+(Open?3.8f:-3.8f)*Dt,0.f,1.f);
        if (Next==Door.Opening) continue;
        Door.Opening=Next;
        const double Shift=78.+157.*Next*Next*(3.-2.*Next);
        for (int32 K=0; K<2; ++K)
        {
            Door.Leaves[K]->SetWorldLocation({800.+(K?Shift:-Shift),double(Depths[I]),0});
            Door.Leaves[K]->SetVisibility(Next<1);
        }
    }

    for (int32 I=0;I<3;++I)
    {
        const bool Visible=I==2?Mission.Cleared(4):!Mission.Sealed && (I==0?!Mission.Main:!Mission.Side);
        const bool Near=I==0?Current==2:I==1?Current==1:Current==4;
        Sites[I]->SetVisibility(Visible);
        Markers[I]->SetVisibility(Visible && Near);
        if (Visible && Near)
        {
            Markers[I]->SetWorldLocationAndRotation(Job(I)+FVector(0,0,(I==2?110:253)+12*FMath::Sin(3.f*Time)),
                FRotator(0,90+15*FMath::Sin(Time*2.f),0));
        }
    }
}

void FFrontierPatrol::FinishObjective(AFrontierPilot& P,bool Optional)
{
    if (!Mission.Complete(Optional)) return;
    P.Shared->CompleteGoal(P.ActiveAccount(),Optional?100:0);
    if (P.CanRecordCareer()) P.bCareerWriteError|=!P.Career->RecordObjective(P.RoleIndex);
    LastAward=Optional?1:0;
    Notice=3.2f;
    Truce=FMath::Max(Truce,.75f);
    P.PlayCue(TEXT("Uplink"));
}

int32 FFrontierPatrol::Nearby(AFrontierPilot& P) const
{
    if (P.PilotGear->Life<=0 || P.Shared->bCleared || Mission.Sealed || P.PilotGear->PilotMotion.Dodging() ||
        !P.GetCharacterMovement()->IsMovingOnGround()) return INDEX_NONE;
    const int32 Sector=P.SectorIndex();
    const int32 Index=Sector==2 && !Mission.Main ? 0:Sector==1 && !Mission.Side ? 1:INDEX_NONE;
    if (Index<0) return INDEX_NONE;
    const FVector Here=P.Feet(), Site=FrontierShip::Job(Index);
    if (FVector::DistSquared(Here,Site)>365.*365.) return INDEX_NONE;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipTerminalSight),false,&P);
    // Use the same blocking-hit query as the mission interaction ray.
    FHitResult Hit;
    if (P.GetWorld()->LineTraceSingleByChannel(Hit,Here+FVector(0,0,100),Site+FVector(0,0,100),ECC_Visibility,Query))
        return INDEX_NONE;
    return Index;
}
