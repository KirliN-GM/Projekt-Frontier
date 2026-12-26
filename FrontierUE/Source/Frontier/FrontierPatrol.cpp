#include "FrontierPatrol.h"
#include "FrontierIdentity.h"
#include "FrontierCoopStages.h"
#include "FrontierBalance.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontierGame.h"
#include "FrontierCareer.h"
#include "FrontierRigMesh.h"
#include "FrontierFrustum.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontierWatch
{
    // FoeCatalog 19..25. The reactor ramps have an explicit height profile.
    // The low hangar platform is outside the three sentries' home positions.
    struct FKit
    {
        int32 Rank,Weight;
        float Radius,Height,Reach,Power,Speed,Delay;
        uint32 Color;
    };
    constexpr FKit Types[]={
        {2,2,76,231,1900,13,256,2.95f,0xCC6534}, // Bastion
        {3,3,155,367,2600,10,344,1.95f,0xD6A442}, // Regent
        {1,1,56,198,1500,4,325,2.1f,0x27B991}, // Rotor
        {2,2,76,239,2200,22,256,3.8f,0xB975F6}, // Prism
        {0,0,45,158,870,4,376,2.f,0xE69628}, // Walking mine
        {1,1,56,196,1580,5,325,2.1f,0xB33746}, // Executioner
        {0,0,45,161,1150,5,376,2.45f,0x5987B1} // Sentry
    };
    const FKit& Kit(int32 Id) { return Types[Id-19]; }
    FVector Post(const FrontierRangeRules::FPost& Point)
    {
        return FVector(Point.North,Point.East,FrontierRangeRules::DeckHeight(Point.Sector,Point.East));
    }
    constexpr uint32 Hull=0x202B3F,Edge=0xABC3CF,Dark=0x0F1622,Steel=0x546476;

    // One static mesh per model, shared by all copies. A separate turret moves
    // independently to track the player. All dimensions below are centimetres.
    UStaticMesh* Body(UMaterialInterface* Material,int32 Id)
    {
        FrontierRigMesh::FBuilder B;
        const uint32 C=Kit(Id).Color;
        B.Box(FVector(0,0,86),FVector(72,73,55),Hull);
        B.Box(FVector(3,0,103),FVector(65,84,21),C);
        B.Box(FVector(32,0,89),FVector(19,54,30),Steel,FRotator(-15,0,0));
        B.Box(FVector(43,0,92),FVector(5,42,12),Dark);
        for (int32 I=-1;I<=1;++I) B.Box(FVector(46,I*11,93),FVector(2,7,5),0x6BDAFF);
        B.Tube(FVector(0,0,110),FVector(0,0,126),24,19,Dark,12);
        B.Tube(FVector(0,0,62),FVector(0,0,46),29,22,Steel,12);
        B.Tube(FVector(0,0,46),FVector(0,0,41),22,17,0x83FBFF,12);
        for (int32 S : {-1,1})
        {
            B.Box(FVector(-17,S*38,86),FVector(46,15,37),C);
            for (int32 I=0;I<4;++I)
                B.Box(FVector(-32+I*9,S*46,86),FVector(4,4,25),Dark,FRotator(-16,0,0));
            B.Box(FVector(-39,24*S,95),FVector(6,15,10),0xE32B30);
            if (Id==21 || Id==25)
            {
                const double Reach=Id==21 ? 72:51;
                B.Tube(FVector(0,28*S,83),FVector(0,Reach*S,83),11,9,Steel);
                B.Tube(FVector(0,Reach*S,71),FVector(0,Reach*S,94),21,24,Dark,16);
                B.Tube(FVector(0,Reach*S,94),FVector(0,Reach*S,98),23,22,Edge,16);
                B.Tube(FVector(0,Reach*S,98),FVector(0,Reach*S,100),17,17,C,16);
                B.Tube(FVector(0,Reach*S,100),FVector(0,Reach*S,105),6,4,Steel);
            }
            else if (Id==23)
            {
                for (int32 Leg : {-1,1})
                {
                    const FVector Root(Leg*25,S*27,81),Knee(Leg*44,S*50,65);
                    B.Tube(Root,Knee,8,7,C);
                    B.Tube(Knee,FVector(Leg*47,S*56,12),7,3,Steel);
                    B.Box(Knee,FVector(14),Edge);
                }
            }
            else
            {
                B.Box(FVector(0,S*46,107),FVector(50,22,64),C,FRotator(0,0,S*12));
                B.Box(FVector(26,S*47,106),FVector(5,13,36),Edge);
                B.Tube(FVector(0,S*28,68),FVector(0,S*41,32),15,11,Steel);
                B.Tube(FVector(-22,S*41,32),FVector(28,S*41,32),15,15,Dark);
                B.Tube(FVector(-17,S*41,32),FVector(20,S*41,32),16,16,C);
                if (Id==22) B.Box(FVector(0,S*57,121),FVector(24,7,59),0xD798FA,FRotator(0,0,S*26));
                if (Id==19) B.Box(FVector(35,S*49,94),FVector(13,40,82),Steel);
            }
        }
        if (Id==20)
        {
            // Hydraulic exoskeleton. Keep the articulated drill a separate piece.
            B.Tube(FVector(35,0,86),FVector(55,0,86),20,15,Dark,12);
            B.Tube(FVector(50,0,86),FVector(56,0,86),17,14,C,12);
            for (int32 S : {-1,1})
            {
                for (int32 I=0; I<3; ++I)
                {
                    B.Box(FVector(-13+I*9,S*43,129+I*3),FVector(7,11,45),Dark,FRotator(16,0,0));
                    B.Box(FVector(-8+I*9,S*43,129+I*3),FVector(3,8,39),0xF5AE3C,FRotator(16,0,0));
                }
                B.Tube(FVector(21,S*47,117),FVector(53,S*58,72),8,10,Steel);
                B.Tube(FVector(53,S*58,72),FVector(57,S*54,39),9,7,Edge);
                B.Box(FVector(56,S*55,47),FVector(23,29,39),C,FRotator(8,0,0));
                for (int32 K=-1; K<=1; ++K)
                    B.Box(FVector(68,S*54+7*K,49),FVector(5,4,30),Dark,FRotator(8,0,0));
                B.Tube(FVector(48,S*55,28),FVector(73,S*55,17),9,2,Edge);
                B.Box(FVector(-29,S*51,49),FVector(55,21,31),Steel);
                for (int32 I=0; I<5; ++I)
                    B.Box(FVector(-50+10*I,S*62,50),FVector(6,4,22),C,FRotator(18,0,0));
            }
        }
        return B.Bake(Material);
    }
    UStaticMesh* Turret(UMaterialInterface* Material)
    {
        FrontierRigMesh::FBuilder B;
        B.Box(FVector(0,0,5),FVector(52,59,28),Steel);
        B.Box(FVector(4,0,15),FVector(46,52,13),Edge);
        B.Box(FVector(25,0,3),FVector(7,51,13),Dark);
        for (int32 S : {-1,1})
        {
            B.Box(FVector(4,31*S,4),FVector(33,11,22),Hull);
            B.Tube(FVector(20,33*S,3),FVector(48,33*S,3),6,5,Dark);
            B.Tube(FVector(46,33*S,3),FVector(51,33*S,3),7,7,Edge);
            B.Tube(FVector(51,33*S,3),FVector(52,33*S,3),4,4,0xEB5520);
        }
        return B.Bake(Material);
    }
    // A modest cone of approach is checked before each displacement. Never run
    // through a hull, step into a neighbouring sector or through another robot.
    bool Inside(int32 Sector,const FVector& Point)
    {
        constexpr double Start[]={-3400,3150,7350,11950,16950};
        constexpr double End[]={3400,6450,11050,16050,22850};
        constexpr double Half[]={2210,980,1080,1280,1900};
        const double Depth=Sector ? Point.Y:Point.X;
        const double Side=Sector ? Point.X-800:Point.Y;
        return Depth>Start[Sector] && Depth<End[Sector] && FMath::Abs(Side)<Half[Sector];
    }
    bool Sees(AFrontierPilot& Pilot,const FVector& From,const FVector& To)
    {
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipPatrolSight),false,&Pilot);
        return !Pilot.GetWorld()->LineTraceTestByChannel(From,To,ECC_Visibility,Query);
    }
}

void FFrontierPatrol::Start(AFrontierPilot& Pilot)
{
    using namespace FrontierWatch;
    if (!Guards.IsEmpty()) return;
    for (auto Entry:FrontierRangeRules::Posts)
    {
        const int32 Slot=Pilot.CoopSize()?FrontierCoopStages::ShipSlot(Guards.Num()):-1;
        if (Slot>=0)
        {
            Entry.Id=FrontierCoopStages::SpeciesFor(1,Entry.Sector,Slot);
            Entry.Team=10+Entry.Sector;
        }
        FGuard& G=Guards.AddDefaulted_GetRef();
        G.Post=Entry;
        G.Location=G.Goal=Post(Entry);
        G.ObjectId=FrontierIdentity::Key(1,Entry.Sector==4?TEXT("boss"):TEXT("guard"),G.Location,Entry.Id);
        const auto& K=Kit(Entry.Id);
        const auto& Map=Pilot.Campaign.Maps[0];
        G.HP=K.Rank==3 ? FrontierRangeRules::FShield{Map.HP,Map.Armor}:FrontierRangeRules::Guard(K.Rank,K.Weight);
        const float Scalar=FrontierCoopStages::Scale(Pilot.CoopSize(),Slot==0);
        G.HP.Life*=Scalar;
        G.HP.Armor*=Scalar;
        G.MaxHP=FMath::Max(1.f,G.HP.Life);
        G.MaxArmor=G.HP.Armor;
        G.Yaw=Entry.Sector ? -90.f:180.f;
        G.Cooldown=.85f+.35f*(Guards.Num()%4);
        G.Rest=.16f*(Guards.Num()%6);
    }
    BuildShip(Pilot);
    Truce=1.65f;
    Current=0;
    if (Pilot.HasMissionView()) BuildPatrolView(Pilot);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_PATROL posts=%d sectors=5"),Guards.Num());
}

// Render proxies can be initialized after the first command, or never.
void FFrontierPatrol::BuildPatrolView(AFrontierPilot& Pilot)
{
    using namespace FrontierWatch;
    auto* Armor=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
    auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
    UStaticMesh* Hulls[7]={};
    // Generate the old fallback geometry only when the rig library is missing.
    const bool Emergency=!FFrontierCreature::Available();
    if (Emergency) for (int32 I=0;I<7;++I) Hulls[I]=Body(Armor,19+I);
    UStaticMesh* Cannon=Emergency?Turret(Armor):nullptr;
    auto Part=[&](UStaticMesh* Mesh,FLinearColor Glow)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(&Pilot,NAME_None,RF_Transient);
        Piece->SetMobility(EComponentMobility::Movable);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCastShadow(false);
        Piece->SetStaticMesh(Mesh ? Mesh:Pilot.Cube.Get());
        Piece->SetVisibility(false);
        if (!Mesh)
        {
            auto* Tint=UMaterialInstanceDynamic::Create(Signal ? Signal:Pilot.Surface.Get(),Piece);
            Tint->SetVectorParameterValue(TEXT("Color"),Glow);
            Piece->SetMaterial(0,Tint);
        }
        Piece->RegisterComponent();
        return Piece;
    };
    for (auto& G:Guards)
    {
        if (Emergency)
        {
            G.Body=Part(Hulls[G.Post.Id-19],FLinearColor(.07f,.13f,.19f));
            G.Gun=Part(Cannon,FLinearColor(.24f,.28f,.3f));
            G.Sight=Part(nullptr,FLinearColor(1.7f,.08f,.025f));
        }
        G.Alert=Part(nullptr,FLinearColor(1.3f,.19f,.02f));
        G.Track=Part(nullptr,FLinearColor(1.85f,.48f,.05f));
    }
    BuildShipView(Pilot);
}

int32 FFrontierPatrol::CoopRemaining(const AFrontierPilot& P) const
{
    if (!P.CoopSize() || P.CoopStage()>=FrontierCoopStages::Count) return 0;
    int32 Live=0;
    for (const auto& G:Guards)
        if (G.Post.Team==11+P.CoopStage() && G.Alive()) ++Live;
    return Live;
}

void FFrontierPatrol::UnlockCoop(AFrontierPilot& P)
{
    const int32 Stage=P.CoopStage()+1;
    if (!P.CoopSize() || Stage>FrontierCoopStages::Count || !Mission.Open(Stage) || CoopRemaining(P)>0) return;
    const double Depth=FrontierCoopStages::ShipDepth(FrontierCoopStages::ShipEntry(Stage));
    P.OnCoopCheckpoint(Stage,FVector(800,Depth,0));
    if (P.CoopStage()!=Stage) return;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_COOP_STAGE map=%d stage=%d"),P.Shared->MapId,Stage);
}

void FFrontierPatrol::Retry(AFrontierPilot& P)
{
    UnlockCoop(P);
    const int32 Sector=P.CoopSize()?FrontierCoopStages::ShipEntry(P.CoopStage()):FMath::Clamp(P.SectorIndex(),0,4);
    // Keep defeats and damage, especially against the Regent. Resume at the
    // current section's entry rather than invoking the Arsenal duel reset.
    const FVector Origin=Sector==0 ? P.Campaign.Spawn:FVector(800,FrontierCoopStages::ShipDepth(Sector),0);
    if (P.HasMissionView()) P.Pads.Clear();
    P.PilotGear->PilotMotion.Stop();
    P.PilotGear->PowerCooldown=P.Hurt=P.Hold=P.CueDelay=0;
    P.Choose(P.RoleIndex);
    P.GetCharacterMovement()->StopMovementImmediately();
    P.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    P.SetActorLocationAndRotation(Origin+FVector(0,0,100),FRotator(0,Sector ? 90:0,0),false,nullptr,ETeleportType::TeleportPhysics);
    if (P.CoopSize()>1 && P.Shared->Updates>0) return;
    Truce=2.5f;
    Regent=FrontierShip::FRegent{};
    DodgeAge=0;
    DodgeWait=2.f;
    for (auto& G:Guards)
    {
        G.Memory=G.Tell=G.Burst=G.Red=G.Stun=0;
        G.TargetSlot=0;
        G.Location=G.Goal=FrontierWatch::Post(G.Post);
        G.Cooldown=1.f;
    }
    if (P.HasMissionView() && Drill.IsValid()) DrawRegent(Guards.Last());
}

FrontierAim::TTarget<FVector> FFrontierPatrol::AimTarget(int32 Index,int32 Sector) const
{
    if (!Guards.IsValidIndex(Index)) return {};
    const auto& G=Guards[Index];
    if (!G.Alive() || G.Post.Sector!=Sector || (Sector==4 && !Mission.Sealed)) return {};
    const auto& K=FrontierWatch::Kit(G.Post.Id);
    return {G.Location,K.Radius,K.Height,G.HP.Life/G.MaxHP,
            FrontierAim::ThreatScore(FrontierEncounters::Species[G.Post.Id].Threat,G.Tell>0 && G.Stun<=0)};
}

bool FFrontierPatrol::Fire(AFrontierPilot& P,const FVector& Origin,FVector& End,float Power,const FVector& Direction)
{
    // The pilot's TraceAim has already clipped the endpoint to the nearest
    // obstruction. Clamp again by the projection to reject an offset muzzle hit.
    double Limit=FVector::DotProduct(End-Origin,Direction);
    if (Limit<=0 || !FVector::PointsAreNear(End,Origin+Direction*Limit,.5)) return false;
    FGuard* Victim=nullptr;
    for (auto& G:Guards)
    {
        if (!G.Alive() || G.Post.Sector!=P.SectorIndex() || (G.Post.Sector==4 && !Mission.Sealed)) continue;
        const auto& K=FrontierWatch::Kit(G.Post.Id);
        const double T=FrontierRangeRules::Intersect(Origin,Direction,Limit,G.Location,K.Radius,K.Height,
            [](double X){ return FMath::Sqrt(X); });
        if (T>=0 && T<Limit)
        {
            Limit=T;
            Victim=&G;
        }
    }
    if (!Victim) return false;
    End=Origin+Direction*Limit;
    Power*=FrontierBalance::Breach(P.RoleIndex,P.PilotGear->PowerLeft>0,Limit);
    const float ArmorBefore=Victim->HP.Armor;
    HitGuard(P,Victim,Power);
    if (P.HasMissionView()) Victim->Figure.Recoil(Direction,Power,ArmorBefore>0,ArmorBefore>0 && Victim->HP.Armor<=0,Time);
    P.Shared->WorldFx.Contact(P,End,Direction,Victim->Location.Z,ArmorBefore,Victim->HP.Armor,
        !Victim->Alive(),Victim->Post.Sector==4);
    return true;
}

bool FFrontierPatrol::SupportFire(AFrontierPilot& P,const FVector& Origin,float Power,double RangeCm,FVector& HitPoint)
{
    if (P.CoopSize()<2 || Power<=0 || RangeCm<=0) return false;
    const int32 Sector=P.SectorIndex();
    if (Sector==4 ? !Mission.Sealed : Mission.Sealed || (Sector>0 && !Mission.Open(Sector-1))) return false;
    FGuard* Victim=nullptr;
    double Best=RangeCm*RangeCm;
    for (auto& G:Guards)
    {
        if (!G.Alive() || G.Post.Sector!=Sector) continue;
        const auto Point=G.Location+FVector(0,0,FrontierWatch::Kit(G.Post.Id).Height*.52);
        const double D=FVector::DistSquared(Origin,Point);
        if (D>Best || !FrontierWatch::Sees(P,Origin,Point)) continue;
        HitPoint=Point;
        Best=D;
        Victim=&G;
    }
    if (!Victim) return false;
    const auto Direction=(HitPoint-Origin).GetSafeNormal();
    const float Armor=Victim->HP.Armor;
    HitGuard(P,Victim,Power);
    if (P.HasMissionView()) Victim->Figure.Recoil(Direction,Power,Armor>0,Armor>0 && Victim->HP.Armor<=0,Time);
    P.Shared->WorldFx.Contact(P,HitPoint,Direction,Victim->Location.Z,Armor,Victim->HP.Armor,!Victim->Alive(),Sector==4);
    return true;
}

void FFrontierPatrol::HitGuard(AFrontierPilot& P,FGuard* Victim,float Power)
{
    // Player pellets, companion fire, Titan rush and exploding tanks converge here.
    const float PreviousPool=Victim->HP.Life+Victim->HP.Armor;
    Victim->HP.Hit(Power);
    P.CreditDamage(PreviousPool,Victim->HP.Life+Victim->HP.Armor,Victim->ObjectId);
    Victim->Red=.12f;
    Victim->Memory=5;
    Victim->LastContact=P.GetActorLocation();
    if (Victim->Post.Team>0)
        for (auto& G:Guards) if (G.Post.Team==Victim->Post.Team && G.Post.Sector==Victim->Post.Sector)
        { G.Memory=4.f; G.LastContact=Victim->LastContact; }
    if (!Victim->Alive() && Mission.Defeat(Victim->Post.Sector))
    {
        P.Shared->JobIndex=1; // The sortie belongs to this pilot from the first defeat.
        if (Victim->Post.Sector==4)
        {
            Regent=FrontierShip::FRegent{};
            if (P.CanRecordCareer()) P.bCareerWriteError|=!P.Career->RecordBoss(P.RoleIndex,1);
            P.PlayCue(TEXT("Cleared"));
        }
        else P.NoteKill(Victim->Post.Id);
        UnlockCoop(P);
        P.PlayCue(TEXT("Hit"));
    }
}

bool FFrontierPatrol::CanRushTo(const FVector& Start,const FVector& End) const
{
    for (int32 I=0;I<4;++I)
    {
        const double Depth=FrontierShip::Depths[I];
        if (!Mission.Open(I) && (Start.Y-Depth)*(End.Y-Depth)<=0.) return false;
    }
    return true;
}

void FFrontierPatrol::Rush(AFrontierPilot& P,const FVector& Start,const FVector& End,bool bWave,float Power)
{
    const int32 Sector=P.SectorIndex();
    if (Sector==4 ? !Mission.Sealed : Mission.Sealed || (Sector>0 && !Mission.Open(Sector-1))) return;
    for (int32 Index=0;Index<Guards.Num();++Index)
    {
        FGuard& G=Guards[Index];
        if (!G.Alive() || G.Post.Sector!=Sector) continue;
        const auto& K=FrontierWatch::Kit(G.Post.Id);
        if (!P.RushContact(Index,Start,End,G.Location,K.Radius,K.Rank,bWave)) continue;
        const float ArmorBefore=G.HP.Armor;
        HitGuard(P,&G,Power);
        if (P.HasMissionView()) G.Figure.Recoil(G.Location-Start,Power,ArmorBefore>0,ArmorBefore>0 && G.HP.Armor<=0,Time);
        P.Shared->WorldFx.Contact(P,G.Location+FVector(0,0,K.Height*.52),G.Location-Start,G.Location.Z,
            ArmorBefore,G.HP.Armor,!G.Alive(),G.Post.Sector==4);
        G.Tell=G.Burst=0;
        G.Stun=K.Rank==3?.34f:K.Weight==2?.78f:1.05f;
    }
}

bool FFrontierPatrol::Repel(AFrontierPilot& P,int32 Index,const FVector& Delta)
{
    if (!Guards.IsValidIndex(Index)) return false;
    FGuard& G=Guards[Index];
    const FVector Next=G.Location+Delta;
    if (!G.Alive() || G.Post.Sector!=P.SectorIndex() || !FrontierWatch::Inside(G.Post.Sector,Next)) return false;
    const float Radius=FrontierWatch::Kit(G.Post.Id).Radius;
    for (const auto& Other:Guards)
    {
        if (&Other==&G || Other.Post.Sector!=G.Post.Sector || !Other.Alive()) continue;
        if (FVector::Dist2D(Next,Other.Location)<Radius+FrontierWatch::Kit(Other.Post.Id).Radius) return false;
    }
    return P.PushEnemy(G.Location,Delta,Radius);
}

FVector FFrontierPatrol::Target(int32 Sector,const FVector& Feet,const FVector& Exit) const
{
    double Nearest=1.e30;
    if (Sector==4 && Mission.Cleared(4)) return FVector(FrontierShip::EvacNorth,FrontierShip::EvacEast,0);
    FVector Point=Sector<4 && Sector>=0?FVector(800,FrontierShip::Depths[Sector]+385,0):Exit;
    if (Sector==2 && Mission.Cleared(2) && !Mission.Main)
        return FVector(FrontierShip::MainNorth,FrontierShip::MainEast,0);
    for (const auto& G:Guards)
    {
        if (!G.Alive() || G.Post.Sector!=Sector) continue;
        const double D=FVector::DistSquared2D(Feet,G.Location);
        if (D<Nearest) { Point=G.Location; Nearest=D; }
    }
    return Point;
}

FString FFrontierPatrol::Order(int32 Sector,bool English) const
{
    int32 Total=0,Down=0;
    for (const auto& G:Guards)
        if (G.Post.Sector==Sector) { ++Total; if (!G.Alive()) ++Down; }
    if (Sector==4)
    {
        if (Down<Total)
        {
            const auto& Boss=Guards.Last();
            return FString::Printf(TEXT("Regent   /   %s %d   /   %s %d   HP %d"),English?TEXT("Phase"):TEXT("Faza"),
                Regent.Phase,English ? TEXT("ARM"):TEXT("PANC."),
                FMath::CeilToInt(Boss.HP.Armor),FMath::CeilToInt(Boss.HP.Life));
        }
        if (Mission.Extracting) return FString::Printf(TEXT("%s %.1f s"),English?TEXT("Extraction"):TEXT("Ewakuacja"),
            FMath::Max(0.f,1.5f-Mission.Extraction));
        return English?TEXT("Reach the extraction pad"):TEXT("Dotrzyj do lądowiska ewakuacyjnego");
    }
    if (Down==Total)
    {
        if (Sector==2 && !Mission.Main) return English?TEXT("Download flight data"):TEXT("Zgraj dane lotu");
        return English?TEXT("Proceed through the airlock"):TEXT("Przejdź przez śluzę");
    }
    return FString::Printf(TEXT("%s    %d / %d"),English ? TEXT("Clear patrols"):TEXT("Zlikwiduj patrol"),Down,Total);
}

void FFrontierPatrol::Tick(AFrontierPilot& P,float Seconds)
{
    const float Dt=FMath::Clamp(Seconds,0.f,.1f);
    Time+=Dt;
    Truce=FMath::Max(0.f,Truce-Dt);
    const int32 Sector=P.SectorIndex();
    if (Sector==4 && (!P.CoopSize() || P.CoopStage()==FrontierCoopStages::Count) && Mission.EnterBridge())
    {
        P.Shared->bCheckpoint=true;
        P.PlayCue(TEXT("SpinUp"));
    }
    const bool Changed=Current!=Sector;
    if (Changed)
    {
        Current=Sector;
        Truce=.65f;
        for (auto& G:Guards) G.Tell=G.Burst=0;
    }
    for (int32 I=0;I<Guards.Num();++I)
    {
        auto& G=Guards[I];
        if (G.Post.Sector==Current && G.Alive() && (P.PilotGear->Life>0 || P.CoopSize()>1))
        {
            if (G.Stun>0) { G.Stun-=Dt; G.Red-=Dt; }
            else if (G.Post.Sector==4)
            {
                if (Mission.Sealed) P.Spot(26);
                AdvanceRegent(P,G,Dt);
            }
            else Update(P,G,I,Dt);
        }
    }
    AdvanceShip(P,Dt);
}

void FFrontierPatrol::Present(AFrontierPilot& P,float Seconds)
{
    if (!P.HasMissionView() || Guards.IsEmpty()) return;
    if (!Drill.IsValid()) BuildPatrolView(P);
    const bool Changed=Current!=PresentedSector;
    PresentedSector=Current;
    const FFrontierFrustum Camera(*P.View);
    for (int32 I=0;I<Guards.Num();++I)
    {
        auto& G=Guards[I];
        // Hide the previous sector on transition. Retired meshes may still
        // need the two-second cleanup, but inactive posts need no draw work.
        if (G.Post.Sector!=Current && !Changed)
        {
            G.Figure.Hide(Time,false);
            continue;
        }
        Draw(P,G,I,Camera);
    }
    DrawRegent(Guards.Last());
    PresentShip(FMath::Clamp(Seconds,0.f,.1f));
}

void FFrontierPatrol::Damage(AFrontierPilot& P,float Power)
{
    if (P.PilotGear->Life<=0 || P.Shared->WorldFx.Shielded() || Truce>0 || P.IsRushing() || P.PilotGear->PilotMotion.Dodging() || (P.RoleIndex==0 && P.PilotGear->PowerLeft>0)) return;
    const float ArmorFactor=1.f-P.Campaign.Classes[P.RoleIndex].Armor*.01f;
    const float Resist=P.IncomingMultiplier(Power*ArmorFactor);
    P.PilotGear->Life-=Power*Resist*ArmorFactor;
    if (P.Hurt<=0) P.PlayCue(TEXT("Hurt"));
    P.Hurt=.28f;
    if (P.PilotGear->Life<=0)
    {
        ++P.Shared->Deaths;
        if (P.CanRecordCareer()) P.bCareerWriteError|=!P.Career->RecordDeath(P.RoleIndex);
        if (P.HasMissionView()) P.Pads.Clear();
        P.ClearPower();
        P.PilotGear->PilotMotion.Stop();
        P.GetCharacterMovement()->DisableMovement();
    }
}

void FFrontierPatrol::Update(AFrontierPilot& P,FGuard& G,int32 Index,float Dt)
{
    using namespace FrontierWatch;
    const auto& K=Kit(G.Post.Id);
    if (G.Tell<=0) G.TargetSlot=P.CoopSize()>1?P.CoopTargetSlot(G.Location):0;
    const bool Hidden=G.TargetSlot ? !P.CoopAllyAlive(G.TargetSlot) : P.RoleIndex==0 && P.PilotGear->PowerLeft>0;
    const FVector Mount=G.Location+FVector(0,0,K.Height*.80);
    const FVector Player=G.TargetSlot && !Hidden?P.CoopAllyFeet(G.TargetSlot)+FVector(0,0,100):P.GetActorLocation();
    const double Distance=FVector::Dist2D(Player,G.Location);
    const bool Visible=!Hidden && Distance<1900. && Sees(P,Mount,Player);
    if (Visible) P.Spot(G.Post.Id);
    const bool Active=Visible && Truce<=0;
    G.Cooldown-=Dt;
    G.Burst-=Dt;
    G.Red-=Dt;
    G.Rest-=Dt;
    G.Memory=Active ? 3.2f:FMath::Max(0.f,G.Memory-Dt);
    if (Active) G.LastContact=Player;
    if (G.Tell>0)
    {
        G.Tell-=Dt;
        if (Hidden || Truce>0) { G.Tell=0; G.Cooldown=.95f; return; }
        if (G.Tell>0) return;
        // The beam stays fixed to the advertised line, so strafing, dodging
        // or reaching cover during the warning avoids the incoming hit.
        const FVector Ray=(G.Aim-Mount).GetSafeNormal();
        const double Along=FVector::DotProduct(Player-Mount,Ray);
        constexpr double Radius=70.;
        G.Burst=.11f;
        G.Cooldown=K.Delay;
        if (Along>0 && Along<=K.Reach+60 && FVector::DistSquared(Mount+Ray*Along,Player)<Radius*Radius
            && (Distance<1900. ? Visible:Sees(P,Mount,Player)) && (G.TargetSlot || !P.PilotGear->PilotMotion.Dodging()))
        {
            if (G.TargetSlot) { P.CoopAllyDamage(G.TargetSlot,K.Power); return; }
            const float Before=P.PilotGear->Life;
            Damage(P,K.Power);
            if(P.PilotGear->Life<Before)P.Shared->WorldFx.ArmorHit(P,Mount,Before-P.PilotGear->Life);
        }
        return;
    }
    const FVector Home=Post(G.Post);
    FVector Goal=G.Goal;
    if (Active && Distance<=K.Reach && G.Cooldown<=0)
    {
        int32 Busy=0;
        for (const auto& Watch:Guards) if (Watch.Alive() && Watch.Tell>0) ++Busy;
        if (Busy<(Current<2 ? 1:2))
        {
            G.Tell=.68f+.11f*(Index%3);
            G.Aim=Player;
            G.Yaw=(Player-G.Location).Rotation().Yaw;
            ++G.Shot;
            return;
        }
    }
    const bool Pursuing=G.Memory>0 && !Hidden && Truce<=0;
    if (Pursuing)
    {
        const auto Toward=(Player-G.Location).GetSafeNormal2D();
        const FVector Side(-Toward.Y,Toward.X,0);
        const double Range=G.Post.Id==23 ? 275.:K.Reach*.59;
        if (!Visible) Goal=G.LastContact;
        else if (Distance>Range+135.) Goal=Player;
        else if (Distance<Range-145.) Goal=G.Location-Toward*145.;
        else Goal=G.Location+Side*((int32(Time*.5)+Index)%2 ? 180.:-180.);
    }
    else if (G.Rest>0) return;
    else if (FVector::DistSquared2D(Goal,G.Location)<30.*30.)
    {
        G.bReturning=!G.bReturning;
        const double Angle=(Index*137+G.State*73)%360;
        G.Goal=G.bReturning ? Home+FRotator(0,Angle,0).Vector()*(215.+65.*(Index%3)):Home;
        ++G.State;
        G.Rest=.36f+.2f*(Index%4);
        return;
    }
    const FVector Walk=(Goal-G.Location).GetSafeNormal2D();
    const double Step=FMath::Min(double(Dt*K.Speed)*(Pursuing ? .80:.42),FVector::Dist2D(Goal,G.Location));
    const double Turn=((Index+G.State)%2 ? 1.:-1.);
    bool Moved=false;
    for (double Angle : {0.,55.*Turn,-55.*Turn,91.*Turn,-91.*Turn})
    {
        const FVector Delta=(Angle==0. ? Walk:FRotator(0,Angle,0).RotateVector(Walk))*Step;
        FVector To=G.Location+Delta;
        if (!Inside(Current,To)) continue;
        To.Z=FrontierRangeRules::DeckHeight(Current,To.Y);
        const double Near=K.Radius+54.;
        if (FVector::DistSquared2D(To,Player)<Near*Near && FVector::Dist2D(To,Player)<Distance) continue;
        bool Overlaps=false;
        for (const auto& Other:Guards)
        {
            if (&Other==&G || Other.Post.Sector!=Current || !Other.Alive()) continue;
            const double Gap=K.Radius+Kit(Other.Post.Id).Radius+9.;
            const double GapSq=FVector::DistSquared2D(To,Other.Location);
            if (GapSq<Gap*Gap && GapSq<FVector::DistSquared2D(G.Location,Other.Location))
            {
                Overlaps=true;
                break;
            }
        }
        if (Overlaps) continue;
        const float R=K.Radius*.86f;
        const FVector Offset(0,0,R+6.);
        const auto Shape=FCollisionShape::MakeSphere(R);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipPatrolStep),false,&P);
        if (P.GetWorld()->SweepTestByChannel(G.Location+Offset,To+Offset,FQuat::Identity,ECC_Visibility,Shape,Query)) continue;
        G.Location=To;
        Moved=true;
        break;
    }
    if (!Moved && !Pursuing) { G.Goal=G.Location; G.Rest=.26f; }
    const double Heading=(Visible ? Player-G.Location:Walk).Rotation().Yaw;
    G.Yaw=FMath::FixedTurn(G.Yaw,float(Heading),Dt*190.f);
}

void FFrontierPatrol::Draw(AFrontierPilot& P,FGuard& G,int32 Index,const FFrontierFrustum& Camera) const
{
    const bool Show=G.Alive() && G.Post.Sector==Current;
    if(!Show)G.Figure.Hide(Time,!G.Alive() && G.Post.Sector==Current && !Camera.Outside(G.Location));
    const auto& K=FrontierWatch::Kit(G.Post.Id);
    const bool Crown=G.Post.Sector==4;
    const float Warn=Crown?(Regent.Delay>0?1-Regent.Delay/FMath::Max(.01f,Regent.Period):0):
        (G.Tell>0?1-G.Tell/(.68f+.11f*(Index%3)):0);
    const float Snap=Crown?Regent.Recoil/.27f:G.Burst/.11f;
    const bool Far=!Crown && Warn<=0 && Snap<=0 && G.Red<=0 && FVector::DistSquared2D(P.Feet(),G.Location)>2200.*2200.;
    const bool Outside=Show && Far && Camera.Outside(G.Location);
    if (Outside) G.Figure.Hide(Time,false);
    const bool Detail=Outside || (Show && G.Figure.Draw(P,Crown?26:G.Post.Id,
        G.Location,G.Yaw,Time,K.Height,Warn,Snap,G.Red/.12f,Far?.095f:.025f));
    if (G.Body.IsValid())
    {
        G.Body->SetVisibility(Show && !Detail);
        G.Gun->SetVisibility(Show && !Detail);
        G.Sight->SetVisibility(Show && !Detail);
    }
    const bool Tracking=Show && (G.Tell>0 || G.Burst>0);
    G.Alert->SetVisibility(Tracking);
    G.Track->SetVisibility(Tracking);
    if (!Show || (Detail && !Tracking)) return;
    const double Scale=K.Height/155.;
    const double Bob=FMath::Sin(Index+Time*3.f)*4.5;
    const FVector Base=G.Location+FVector(0,0,Bob+3.);
    const FVector Mount=Base+FVector(0,0,124.*Scale);
    const FRotator Bearing(0,G.Yaw,0);
    const auto Face=Tracking ? (G.Aim-Mount).Rotation():Bearing;
    const FVector GunAt=Mount-Face.Vector()*(G.Burst>0 ? 6.*Scale:0.);
    if (!Detail && G.Body.IsValid())
    {
        G.Body->SetWorldTransform(FTransform(FRotator(G.Red>0 ? 7:0,G.Yaw,0),Base,FVector(Scale)));
        G.Gun->SetWorldTransform(FTransform(Face,GunAt,FVector(Scale)));
        G.Sight->SetWorldTransform(FTransform(Face,GunAt+Face.RotateVector(FVector(30,0,4)*Scale),
            FVector(.045,G.Red>0 ? .51:.26,G.Red>0 ? .15:.055)*Scale));
    }
    if (!Tracking) return;
    G.Alert->SetWorldTransform(FTransform(FRotator(0,45,0),FVector(G.Aim.X,G.Aim.Y,
        FrontierRangeRules::DeckHeight(G.Post.Sector,G.Aim.Y)+8.),FVector(1.4,.065,.065)));
    const auto From=GunAt+Face.Vector()*47.*Scale;
    const double Beam=G.Burst>0 ? .072:.023;
    G.Track->SetWorldTransform(FTransform((G.Aim-From).Rotation(),(G.Aim+From)*.5,
        FVector(FVector::Dist(From,G.Aim)*.01,Beam,Beam)));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierPatrolTest,"Frontier.Data.Patrol",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FFrontierPatrolTest::RunTest(const FString&)
{
    using namespace FrontierRangeRules;
    using namespace FrontierWatch;
    int32 Count[5]={};
    for (const auto& Entry:Posts)
    {
        TestTrue(TEXT("Post inside its section"),Inside(Entry.Sector,Post(Entry)));
        ++Count[Entry.Sector];
        const auto& K=Kit(Entry.Id);
        if (Entry.Sector<4) TestTrue(TEXT("Regular guard"),K.Rank<3 && Guard(K.Rank,K.Weight).Life>0);
        else TestTrue(TEXT("Regent"),Entry.Id==20);
    }
    TestTrue(TEXT("Unity watch stations"),Count[0]==3 && Count[1]==5 && Count[2]==7 && Count[3]==9 && Count[4]==1);
    auto Fire=[](FVector From,FVector To,double Limit)
    {
        return Intersect(From,(To-From).GetSafeNormal(),Limit,FVector::ZeroVector,45,158,[](double X){return FMath::Sqrt(X);});
    };
    const FVector Source(-500,0,125);
    TestTrue(TEXT("Wall blocks shot"),Fire(Source,FVector(0,0,125),280)<0);
    TestTrue(TEXT("Level shot"),Fire(Source,FVector(0,0,125),600)>0);
    TestTrue(TEXT("Shot above guard"),Fire(Source,FVector(0,0,260),700)<0);
    TestTrue(TEXT("Down from catwalk"),Fire(FVector(-340,0,370),FVector(0,0,100),650)>0);
    return true;
}
#endif
