#include "FrontierRange.h"
#include "FrontierWeaponClock.h"
#include "FrontierDischarge.h"
#include "FrontierPlayerController.h"
#include "FrontierScatter.h"
#include "FrontierAim.h"
#include "FrontierFlight.h"
#include "FrontierReticle.h"
#include "FrontierTouch.h"
#include "FrontierBalance.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "FrontierGlyphs.h"
#include "Engine/StaticMesh.h"
#include "FrontierCareer.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierRigMesh.h"
#include "FrontierRelief.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#endif

namespace FrontierBay
{
    // Match RangeBay.cs: three lane colours, sixteen ribs and three high guide tracks.
    const FVector Origin(145000,85000,9000);
    constexpr uint32 Void=0x0A121D,Wall=0x2B4257,Steel=0x566A78,Silver=0x93ABBB,Paint=0xF2A736;
    constexpr uint32 Ice=0x4BDAF0,White=0xD5E8F1, Amber=0xFAA533,Coral=0xFE603C;
    constexpr uint32 Tones[]={Amber,Ice,Coral,White};
    constexpr double Radius=89.;
    using FBuild=FrontierRigMesh::FBuilder;

    constexpr double Track(int32 Lane,bool Close)
    {
        return Close ? (Lane==0 ? 5. : Lane==1 ? 7. : 6.) : (Lane==0 ? 10. : Lane==1 ? 18. : 14.);
    }

    UStaticMesh* Shell(UMaterialInterface* Material,bool Close)
    {
        FBuild B(FVector::ZeroVector,100.);
        auto Box=[&](double X,double Y,double Z,double W,double H,double D,uint32 Color)
        {
            B.Box(FVector(Z,X,Y),FVector(D,W,H),Color);
        };
        Box(0,-.4,11,40,.8,44,Void);
        Box(0,13,11,40,.35,44,Wall);
        Box(0,6.35,-10.5,40,13,.4,Steel);
        Box(0,6.35,32,40,13,.4,Void);
        for (int32 S : {-1,1})
        {
            Box(S*19.7,6.35,11,.4,13,44,Wall);
            Box(S*19.4,5.5,11,.2,5,44,0x0D323B);
            for (int32 I=0;I<8;++I)
            {
                const double Z=-9+I*5.7;
                Box(S*18.9,6.3,Z,.9,13,1.2,Steel);
                Box(S*18.33,5.8,Z,.32,9,.53,Void);
                Box(S*18.14,6.5,Z,.06,4.7,.17,Ice);
                Box(S*13,12.3,Z,12,.49,1.3,Void);
                Box(S*12,12,Z,9,.14,.38,White);
            }
        }
        for (int32 I=0;I<3;++I)
        {
            const double X=(I-1)*10;
            const uint32 Tone=Tones[I];
            Box(X,6.2,31.7,9.7,12,.52,Wall);
            Box(X,6,31.24,8.6,10,.5,Void);
            for (int32 J=0;J<13;++J) Box(X,1.38+J*.77,30.9,8.33,.655,.31,J ? Wall:Paint);
            for (int32 J=0;J<9;++J) Box(X-4+J,6.03,30.69,.038,10,.09,Steel);
            Box(X,10.43,30.57,6,.1,.12,Tone);
            Box(X,1,30.57,6,.13,.1,Tone);
            for (int32 S : {-1,1})
            {
                const double Edge=X+S*4.68;
                Box(Edge,6,30.63,.33,10,.7,Steel);
                Box(Edge,6,30.22,.13,7,.21,Tone);
                Box(Edge,12.4,12,.4,.55,39,Steel);
                Box(Edge,12.03,12,.1,.13,39,Ice);
                Box(Edge,.066,11,.142,.025,40,Paint);
            }
            for (int32 J=0;J<10;++J)
            {
                const double Z=-7.6+J*4.;
                Box(X,.007,Z,9.86,.08,3.91,J%2 ? Steel:Wall);
                Box(X,.061,Z,.13,.02,1.2,Tone);
                Box(X,.061,Z+.75,1.3,.02,.08,Silver);
            }
            const double Z=Track(I,Close);
            Box(0,11.8,Z,38,.68,.7,Void);
            Box(0,11.43,Z,38,.13,.54,Silver);
            Box(0,11.7,Z-.37,37,.12,.1,Ice);
        }
        Box(0,1.38,4.6,38,.18,.12,Paint);
        Box(0,1.14,4.6,38,.14,.11,Void);
        for (int32 I=-5;I<=5;++I) Box(I*3.6,.68,4.6,.18,1.34,.33,Steel);
        B.FitEquipmentUVs();
        return B.Bake(Material);
    }
    UStaticMesh* Plate(UMaterialInterface* Material,uint32 Tint)
    {
        FBuild B(FVector::ZeroVector,100.);
        const uint32 Paints[]={Void,Silver,Void,Tint,Wall,Tint,Void,White,Tint};
        const double Radii[]={.91,.866,.78,.75,.68,.54,.48,.27,.20};
        for (int32 I=0;I<9;++I)
        {
            const double X=.13-I*.033;
            B.Tube(FVector(X,0,0),FVector(X-.041,0,0),Radii[I],Radii[I],Paints[I],32);
        }
        for (int32 I=0;I<4;++I)
        {
            const double Angle=.5*PI*I;
            B.Box(FVector(-.09,FMath::Cos(Angle)*.805,FMath::Sin(Angle)*.805),FVector(.084,.12,.12),Tint);
        }
        B.FitEquipmentUVs();
        return B.Bake(Material);
    }

    FVector Position(int32 Lane,float T,bool Close=false)
    {
        const double X=100.*Track(Lane,Close);
        if(Close)
        {
            if(Lane==0) return FVector(X,-300.+98.*FMath::Sin(1.14f*T),377.+19.*FMath::Sin(1.3f*T));
            if(Lane==1) return FVector(X,120.*FMath::Sin(.82f*T),450.+38.*FMath::Sin(1.41f*T));
            return FVector(X,338.+105.*FMath::Sin(1.31f*T),564.+59.*FMath::Sin(.92f*T));
        }
        switch (Lane)
        {
        case 0: return FVector(X,-540+210*FMath::Sin(1.14f*T),304+24*FMath::Sin(1.3f*T));
        case 1: return FVector(X,310*FMath::Sin(.82f*T),450+68*FMath::Sin(1.41f*T));
        default:return FVector(X,700+287*FMath::Sin(1.31f*T),750+100*FMath::Sin(.92f*T));
        }
    }

    // The animation and traces share the same centres. No mission actor is queried.
    double Hit(const FVector& Start,const FVector& Dir,double Range,const FVector& Centre,double R)
    {
        const FVector Delta=Centre-Start;
        const double Along=FVector::DotProduct(Delta,Dir);
        const double Gap=R*R-(Delta-Dir*Along).SizeSquared();
        if (Gap<0.) return -1.;
        const double Offset=FMath::Sqrt(Gap);
        return Along+Offset<0. || Along-Offset>Range ? -1.:FMath::Max(0.,Along-Offset);
    }

    enum EKey : int32 { None,Return,Reset,WeaponDown,WeaponUp,ProfileDown,ProfileUp,
        Mode,Play,Motion,Centre,Left,Right,Fire,ReloadKey,Count };
    struct FLayout
    {
        float Scale,Width,Height;
        FBox2D Keys[Count];
        explicit FLayout(float W,float H)
            : Scale(FMath::Max(.01f,FMath::Min(W/1280.f,H/720.f))),Width(W/Scale),Height(H/Scale)
        {
            auto Box=[&](int32 I,double X,double Y,double Wide,double Tall)
            {
                Keys[I]=FBox2D(FVector2D(X,Y),FVector2D(X+Wide,Y+Tall));
            };
            Box(Return,16,14,145,66); Box(Reset,Width-161,14,145,66);
            Box(WeaponDown,16,96,60,62); Box(WeaponUp,326,96,60,62);
            Box(ProfileDown,Width-386,96,60,62); Box(ProfileUp,Width-76,96,60,62);
            const double Middle=Width*.5;
            Box(Mode,Middle-340,Height-94,165,68); Box(Play,Middle-168,Height-94,165,68);
            Box(Motion,Middle+4,Height-94,165,68); Box(Centre,Middle+176,Height-94,165,68);
            Box(Left,24,Height-216,180,180); Box(Right,Width-204,Height-216,180,180);
            Box(Fire,Middle-68,Height-201,136,68);
            Box(ReloadKey,Middle+80,Height-201,160,68);
        }
        int32 Find(FVector2D Cursor,bool =false) const
        {
            const int32 Last=Count;
            for (int32 I=1;I<Last;++I) if(Keys[I].IsInsideOrOn(Cursor)) return I;
            return None;
        }
    };
}

#if WITH_DEV_AUTOMATION_TESTS
int32 FFrontierRange::AuditKeys(int32 W,int32 H,FVector2D Point,TArray<FBox2D>* List)
{
    const FrontierBay::FLayout Layout(W,H);
    if (List) for(int32 I=1;I<FrontierBay::Count;++I)
        List->Emplace(Layout.Keys[I].Min*Layout.Scale,Layout.Keys[I].Max*Layout.Scale);
    return Layout.Find(Point/Layout.Scale);
}
#endif

bool FFrontierRange::Build(AFrontierPilot& Pilot)
{
    using namespace FrontierBay;
    auto* Material=FrontierRelief::Select(TEXT("Receiver"),
            LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
    if (!Material) return false;
    auto Spawn=[&](UStaticMesh* Mesh)
    {
        auto* Part=NewObject<UStaticMeshComponent>(&Pilot,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetStaticMesh(Mesh);
        Part->SetWorldLocation(Origin);
        Part->RegisterComponent();
        Room.Add(Part);
        return Part;
    };
    UStaticMesh* Walls=Shell(Material,Role==5);
    if (!Walls) return false;
    Spawn(Walls);
    FBuild Rail(FVector::ZeroVector,100.);
    Rail.Box(FVector(.13,0,-.5),FVector(.12,.106,1),Steel);
    Rail.Box(FVector(.055,0,-.5),FVector(.035,.036,1),Ice);
    Rail.FitEquipmentUVs();
    UStaticMesh* Guide=Rail.Bake(Material);
    UStaticMesh* Bright=Plate(Material,White);
    if (!Guide || !Bright) return false;
    for (int32 I=0;I<3;++I)
    {
        UStaticMesh* Face=Plate(Material,Tones[I]);
        if (!Face) return false;
        Discs[I].Normal=Spawn(Face);
        Discs[I].Flash=Spawn(Bright);
        Discs[I].Guide=Spawn(Guide);
    }
    // Point lights are transient, exclusive to this room and removed on return.
    for (int32 S : {-1,1})
    {
        auto* Light=NewObject<UPointLightComponent>(&Pilot,NAME_None,RF_Transient);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetWorldLocation(Origin+FVector(900,S*650,860));
        Light->SetLightColor(S<0 ? FLinearColor(1.f,.84f,.72f):FLinearColor(.68f,.9f,1.f));
        Light->SetAttenuationRadius(2300.f);
        Light->SetIntensity(5500.f);
        Light->RegisterComponent();
        Room.Add(Light);
    }
    // Keep every physical round for time of flight, moving discs and pellet
    // accounting. Only the optical emitter needs a longitudinal mesh.
    int32 Capacity=1;
    if (Role!=4 && Role!=3)
        for (const auto& W : Choices)
            Capacity=FMath::Max(Capacity,FMath::Clamp(FMath::CeilToInt(W.Reach/(2000.f*W.Interval))+2,8,128));
    Pulses.SetNum(Capacity);
    if(FrontierDischarge::Gear(Role).Ammo==FrontierDischarge::EPayload::Laser)
    {
        FBuild Beam(FVector::ZeroVector,1.);
        Beam.Tube({-.5,0,0},{.5,0,0},.69,.69,Ice,6);
        UStaticMesh* Optical=Beam.Bake(Material);
        if(!Optical)return false;
        auto* Component=Spawn(Optical);
        Component->SetVisibility(false);
        if(auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal")))
        {
            auto* Tint=UMaterialInstanceDynamic::Create(Signal,Component);
            Tint->SetVectorParameterValue(TEXT("Color"),FLinearColor(.13f,2.38f,5.1f));
            Component->SetMaterial(0,Tint);
        }
        Pulses[0].Visual=Component;
    }
    return true;
}

void FFrontierRange::Start(AFrontierPilot& Pilot)
{
    if (bOpen || !Pilot.Deck.bOpen || !Pilot.Career || !Pilot.View) return;
    Role=Pilot.Deck.Role;
    Map=FMath::Clamp(Pilot.Deck.Destination,1,FrontierMissions::Last);
    if (!Pilot.Campaign.Classes.IsValidIndex(Role)) return;
    auto Add=[&](const FFrontierClass& Kit,int32 Stars)
    {
        FString Name=Kit.Weapon;
        if (Stars>0) Name+=FString::Printf(TEXT(" +%d"),Stars);
        Choices.Add(FSpecimen{Name,Kit.Hit,1.f/FMath::Max(.01f,Kit.Rate),100.f*Kit.Range,Kit.Reload,Kit.Capacity,Kit.Weapon});
    };
    // The mission may be paused on the secondary weapon. Always offer the
    // equipped primary once, then the eligible alternatives (including slot II).
    auto Primary=Pilot.BaseClasses[Role];
    Pilot.Career->ApplyLoadout(Role,Primary);
    Add(Primary,0);
    const auto& Items=Pilot.Career->GetItems();
    for (int32 I=0;I<Items.Num();++I)
    {
        const auto& Item=Items[I];
        if (Item.ArmorType>=0 || Item.IsEquipped(Role) || !Pilot.Career->CanEquip(Role,I)) continue;
        auto Kit=Pilot.BaseClasses[Role];
        if (Pilot.Career->PreviewLoadout(Role,I,Kit) && Kit.Weapon==Item.Id) Add(Kit,Item.Stars);
    }
    Previous=Pilot.View->GetRelativeTransform();
    PreviousFov=Pilot.View->FieldOfView;
    Weapon=Profile=0;
    bMoving=true;
    bAssist=Pilot.Preferences->bAutoAim;
#if WITH_DEV_AUTOMATION_TESTS
    if (Pilot.bMenuProbe) bAssist=false;
#endif
    bOpen=true;
    Pilot.SetMenuBackdropHidden(false);
#if WITH_DEV_AUTOMATION_TESTS
    if (Pilot.bMenuProbe)
    {
        CareerBefore.Reset();
        UGameplayStatics::SaveGameToMemory(Pilot.Career.Get(),CareerBefore);
        PilotBefore=Pilot.GetActorLocation();
        LifeBefore=Pilot.PilotGear->Life;
        AmmoBefore=Pilot.PilotGear->Ammo;
    }
#endif
    if (!Build(Pilot))
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTIER_RANGE failed to create training bay"));
        Close(Pilot);
        return;
    }
    Reset(Pilot);
    Place(Pilot,16.f/9.f);
#if WITH_DEV_AUTOMATION_TESTS
    if (Pilot.bMenuProbe)
    {
        // Use the real transient mesh, damage and pulse paths. Leave a paused
        // sample on screen until the menu probe takes its screenshot.
        bMoving=false;
        Profile=1;
        Reset(Pilot);
        if (Role!=5 && Choices[Weapon].Reach<1750.f)
        {
            Eye=FrontierBay::Origin+FVector(290,-540,450);
            Pitch=(FrontierBay::Origin+FrontierBay::Position(0,0)-Eye).Rotation().Pitch;
        }
        for (int32 I=0;I<90;++I)
        {
            Time+=1.f/60.f;
            Place(Pilot,16.f/9.f);
            Step(Pilot,1.f/60.f,true);
        }
    }
#endif
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_RANGE open role=%d weapons=%d map=%d"),Role,Choices.Num(),Map);
}

void FFrontierRange::Close(AFrontierPilot& Pilot)
{
    for (auto& Ref:Room) if (auto* C=Ref.Get()) C->DestroyComponent();
    Room.Reset();
    Pulses.Reset();
    Choices.Reset();
    Pilot.View->SetRelativeTransform(Previous);
    Pilot.View->SetFieldOfView(PreviousFov);
    Pilot.Deck.bSuppressFire=true;
    Pilot.Pads.Clear();
    bOpen=bRunning=false;
    Pilot.SetMenuBackdropHidden(Pilot.Deck.bOpen);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_RANGE closed shots=%d hits=%d useful=%.1f"),Score.Shots,Score.Hits,Score.Useful);
}

void FFrontierRange::Centre()
{
    Yaw=Pitch=0;
    Eye=FrontierBay::Origin+FVector(0,0,450);
}

void FFrontierRange::Reset(AFrontierPilot& Pilot)
{
    Score={};
    const auto& Zone=Pilot.Campaign.Maps[Map-1];
    using namespace FrontierRangeRules;
    Full=Profile==3 ? FShield{Zone.HP,Zone.Armor} : Profile>0 ? Guard(Profile,Profile,Map):FShield{};
    for (auto& D:Discs) { D.Shield=Full; D.Until=0; }
    for (auto& Pulse:Pulses) { Pulse.Left=0; if(auto* Beam=Pulse.Visual.Get())Beam->SetVisibility(false); }
    for (auto& Captured:Contact) Captured=0;
    Hat[0]=Hat[1]=FVector2D::ZeroVector;
    Locked=INDEX_NONE;
    bOnTarget=bManualTrigger=false;
    Nearest=1;
    bRunning=false;
    Time=Cooldown=Feedback=LastDamage=SoundAt=HitAt=0;
    Rounds=Choices[Weapon].Capacity;
    ReloadLeft=0;
    Centre();
}

void FFrontierRange::Place(AFrontierPilot& Pilot,float Aspect,float AutoSeconds,bool ManualLook)
{
    using namespace FrontierBay;
    Pilot.View->SetFieldOfView(FMath::RadiansToDegrees(2.f*FMath::Atan(Aspect*FMath::Tan(FMath::DegreesToRadians(28.5f)))));
    const auto Dir=FRotator(Pitch,Yaw,0).Vector();
    const bool Instant=Role==4 || Role==3 || Role==5;
    const double Reach=Choices[Weapon].Reach;
    FrontierAim::FSelection Pick(Locked,Pilot.Preferences->AimPriority);
    Locked=INDEX_NONE;
    bOnTarget=false;
    double Best=.990268; // In Pro, only the readout follows the nearest aimed plate.
    for (int32 I=0;I<3;++I)
    {
        auto& D=Discs[I];
        D.Point=Origin+Position(I,bMoving ? Time:0.f,Role==5);
        const FVector Delta=D.Point-Eye;
        const auto Pose=Delta.Rotation();
        D.Normal->SetWorldLocationAndRotation(D.Point,Pose);
        D.Flash->SetWorldLocationAndRotation(D.Point,Pose);
        D.Normal->SetVisibility(Time>=D.Until);
        D.Flash->SetVisibility(Time<D.Until);
        D.Guide->SetWorldLocation(FVector(D.Point.X,D.Point.Y,Origin.Z+1150));
        D.Guide->SetWorldScale3D(FVector(1,1,(Origin.Z+1150-D.Point.Z)/100.));
        const double Dot=FVector::DotProduct(Dir,Delta.GetSafeNormal());
        if (!bAssist && Dot>Best && Delta.Size()-Radius<=Reach)
        {
            Best=Dot;
            Locked=I;
            if (Time>=Feedback) Nearest=I;
        }
        if (!bAssist || AutoSeconds<=0 || Delta.Size()-Radius>Reach || !FrontierAim::InCone(Dot,ManualLook)) continue;
        // This isolated bay has no blockers between the bench and lanes.
        // Predict the same finite flight time used by Step, not a hitscan.
        const auto Point=FrontierAim::Lead(Eye,Instant || !bMoving ? 0. : Role==0 ? 4000. : 2000.,
            [&](double Ahead){ return Origin+Position(I,bMoving ? Time+float(Ahead) : 0.f,Role==5); });
        const auto Offset=Point-Eye;
        const double LeadDot=FVector::DotProduct(Dir,Offset.GetSafeNormal());
        if (!FrontierAim::InCone(LeadDot,ManualLook)) continue;
        if (Pick.Consider(I,Full.Life<=0 || D.Shield.Life>0,Offset.Size()-Radius,Reach,LeadDot,
            [&](){ return Hit(Eye,Offset.GetSafeNormal(),Reach,Point,Radius)>=0.; },
            Full.Life>0 ? D.Shield.Life/Full.Life : 1.))
            AimPoint=Point;
    }
    if (Pick.Target!=INDEX_NONE)
    {
        Locked=Pick.Target;
        if (Time>=Feedback) Nearest=Locked;
        bOnTarget=true;
    }
    Pilot.View->SetWorldLocationAndRotation(Eye,FRotator(Pitch,Yaw,0));
}

void FFrontierRange::Step(AFrontierPilot& Pilot,float Dt,bool Trigger)
{
    using namespace FrontierBay;
    bManualTrigger=Trigger;
    const auto& Spec=Choices[Weapon];
    const bool Instant=Role==4 || Role==3 || Role==5;
    const float Speed=Role==0 ? 4000.f:2000.f;
    float PatternDamage[3]={};
    auto RegisterHit=[&](int32 HitIndex,float Power,const FVector& Point)
    {
        auto& D=Discs[HitIndex];
        const int32 Old=Score.Destroyed;
        LastDamage=Score.Record(Power,D.Shield,Full);
        D.Until=Time+(Score.Destroyed>Old ? .22f:.066f);
        Feedback=Time+.2f;
        Impact=Point;
        Nearest=HitIndex;
        if (bRunning && Time>=HitAt) { Pilot.PlayCue(TEXT("Hit")); HitAt=Time+.125f; }
    };
    auto Sweep=[&](FPulse& P,float Length,float Weight=1.f)
    {
        int32 HitIndex=INDEX_NONE;
        double Distance=Length;
        for (int32 I=0;I<3;++I)
        {
            const double D=Hit(P.At,P.Direction,Distance,Discs[I].Point,Radius+(Instant ? 0.:7.5));
            if (D>=0) { HitIndex=I; Distance=D; }
        }
        P.At+=P.Direction*Distance;
        if (HitIndex>=0)
        {
            if(Role==5) PatternDamage[HitIndex]+=Spec.Power*Weight;
            else RegisterHit(HitIndex,Spec.Power,P.At);
            P.Left=0;
        }
        if(auto* Beam=P.Visual.Get())
        {
            // Converge from the bench below the eye rather than filling
            // the entire reticle with the end cap of a tube.
            const FVector Nozzle=Eye+FRotator(Pitch,Yaw,0).RotateVector(FVector(53,15,-18));
            const FVector Ray=P.At-Nozzle;
            Beam->SetWorldLocationAndRotation((P.At+Nozzle)*.5,Ray.Rotation());
            Beam->SetWorldScale3D(FVector(Ray.Size(),1,1));
            Beam->SetVisibility(Distance>60.);
        }
    };
    for (auto& P:Pulses)
    {
        if (P.Left<=0) continue;
        const float Duration=FMath::Min(Dt,P.Left);
        P.Left-=Duration;
        if (!Instant) Sweep(P,Speed*Duration);
        else if (P.Left<=0 && P.Visual.IsValid()) P.Visual->SetVisibility(false);
    }
    // Match Shoot(): the last shot starts reloading immediately. Rounds
    // already in flight still hit and the live player's magazine is untouched.
    if (ReloadLeft>0)
    {
        ReloadLeft=FMath::Max(0.f,ReloadLeft-Dt);
        Cooldown=0;
        if (ReloadLeft<=0) Rounds=Spec.Capacity;
        return;
    }
    Cooldown=FMath::Max(0.f,Cooldown);
    if (!Trigger && (!bAssist || !bOnTarget || Locked<0)) { Cooldown-=Dt; return; }
    if (Cooldown>0.f) Cooldown-=Dt;
    for (int32 N=0;Cooldown<=.00001f && N<12 && Rounds>0;++N)
    {
        auto& P=Pulses[Role==5 ? 0 : Score.Shots%Pulses.Num()];
        Cooldown+=Spec.Interval;
        Score.Fire(Time);
        if (--Rounds==0) ReloadLeft=FMath::Max(.01f,Spec.Reload);
        P.At=Eye;
        P.Direction=Assisted() ? (AimPoint-Eye).GetSafeNormal():FRotator(Pitch,Yaw,0).Vector();
        P.Left=Spec.Reach/Speed;
        if (Role==5)
        {
            const FFrontierScatter Pattern(P.Direction,Score.Shots,true);
            for(int32 I=0;I<FrontierBalance::Pellets;++I)
            {
                auto& Ray=Pulses[I];
                Ray.At=Eye;
                Ray.Direction=Pattern.Ray(I);
                Sweep(Ray,Spec.Reach,FrontierBalance::Payload(I));
                Ray.Left=.044f;
            }
            // Resolve one shell per plate. A split pattern counts once for accuracy.
            const int32 PreviousHits=Score.Hits;
            for(int32 I=0;I<3;++I)
                if(PatternDamage[I]>0)
                {
                    RegisterHit(I,PatternDamage[I],Discs[I].Point);
                    PatternDamage[I]=0;
                }
            if(Score.Hits>PreviousHits) Score.Hits=PreviousHits+1;
        }
        else if (Instant)
        {
            Sweep(P,Spec.Reach);
            P.Left=.044f;
        }
        if (bRunning) Pilot.QueueReport(Spec.WeaponId,0,Spec.Interval);
    }
}

void FFrontierRange::Tick(AFrontierPilot& Pilot,APlayerController& PC,float Seconds)
{
    using namespace FrontierBay;
    int32 W=0,H=0;
    const FFrontierSurface Surface(PC,W,H);
    if (W<=0 || H<=0) { bRunning=false; return; }
    const FLayout Layout(W,H);
    auto Press=[&](FKey Key) { return PC.WasInputKeyJustPressed(Key); };
    auto Hold=[&](FKey Key) { return PC.IsInputKeyDown(Key) || Press(Key); };
    int32 Action=None;
    if (Press(EKeys::Escape) || Press(EKeys::Android_Back) || Press(EKeys::BackSpace)) Action=Return;
    else if (Press(EKeys::Enter) || Press(EKeys::P)) Action=Play;
    else if (Press(EKeys::R)) Action=FrontierBay::Reset;
    else if (Press(EKeys::Tab)) Action=WeaponUp;
    else if (Press(EKeys::Home)) Action=FrontierBay::Centre;
    else if (Press(EKeys::T)) Action=ProfileUp;
    else if (Press(EKeys::G)) Action=Mode;
    else if (Press(EKeys::M)) Action=Motion;
    bool Trigger=Hold(EKeys::SpaceBar), Touch=false, Stick=false;
    Hat[0]=Hat[1]=FVector2D::ZeroVector;
    const int32 Index=Pilot.bSwap ? 0:1;
    for (int32 I=0;I<=10;++I)
    {
        const bool Mouse=I==10;
        bool Down=false,New=false;
        float X=0,Y=0;
        if (!Mouse)
        {
            New=Surface.Contact(I,X,Y,Down);
            Touch|=Down || New;
        }
        else if (!Touch && Surface.Pointer(X,Y))
        {
            Down=PC.IsInputKeyDown(EKeys::LeftMouseButton);
            New=Press(EKeys::LeftMouseButton);
        }
        auto& Key=Contact[I];
        if (!Down && !New) { Key=None; continue; }
        const FVector2D Point=FVector2D(X,Y)/Layout.Scale;
        if (New)
        {
            Key=Layout.Find(Point,bAssist);
            if (Key==None && Mouse) Key=Fire;
            if (Action==None && ((Key>None && Key<Left) || Key==ReloadKey)) Action=Key;
        }
        if (Key==Fire) Trigger=true;
        if (Key==Left || Key==Right)
        {
            const FVector2D Amount=(Point-Layout.Keys[Key].GetCenter())/75.;
            Hat[Key-Left]=Amount/FMath::Max(1.,Amount.Size());
            Stick=true;
        }
    }
    if (Action==Return) { Close(Pilot); return; }
    if (Action==FrontierBay::Centre) Centre();
    else if (Action==ReloadKey)
    {
        const auto& Spec=Choices[Weapon];
        if (bRunning) FrontierWeaponClock::StartReload(Spec.Capacity,Rounds,Spec.Reload,ReloadLeft);
    }
    else if (Action==Play)
    {
        bRunning=!bRunning;
        for (auto& Key:Contact) Key=None;
        Trigger=false;
    }
    else if (Action!=None)
    {
        if (Action==Mode) bAssist=!bAssist;
        if (Action==Motion) bMoving=!bMoving;
        if (Action==WeaponDown || Action==WeaponUp)
            Weapon=(Weapon+Choices.Num()+(Action==WeaponDown ? -1:1))%Choices.Num();
        if (Action==ProfileDown || Action==ProfileUp) Profile=(Profile+(Action==ProfileDown ? 3:1))%4;
        Reset(Pilot);
        Place(Pilot,float(W)/H);
        return;
    }
    auto Axis=[&](FKey A,FKey B){ return float(Hold(A))-float(Hold(B)); };
    FVector2D Walk=FrontierTouch::Response(Hat[1-Index],Pilot.Preferences->MoveSensitivity);
    const FVector2D AimInput=FrontierTouch::Response(Hat[Index],Pilot.Preferences->AimSensitivity);
    if (Walk.IsNearlyZero()) Walk=FVector2D(Axis(EKeys::D,EKeys::A),Axis(EKeys::S,EKeys::W));
    const double Turn=AimInput.X+Axis(EKeys::E,EKeys::Q)+Axis(EKeys::Right,EKeys::Left);
    const double Tilt=-AimInput.Y+Axis(EKeys::Up,EKeys::Down);
    if (Action==None && Time==0 && (Stick || !Walk.IsNearlyZero() || Trigger || Turn!=0 || Tilt!=0)) bRunning=true;
    const float Dt=bRunning ? FMath::Min(Seconds,.1f):0.f;
    Time+=Dt;
    Yaw=FMath::Clamp(Yaw+float(Turn)*62.f*Dt,-79.f,79.f);
    Pitch=FrontierFlight::Pitch(Pitch,-float(AimInput.Y),Axis(EKeys::Up,EKeys::Down),false,true,Dt);
    Eye+=FRotator(0,Yaw,0).RotateVector(FVector(-Walk.Y,Walk.X,0))*(450.*Dt/FMath::Max(1.,Walk.Size()));
    Eye.X=FMath::Clamp(Eye.X,Origin.X-300.,Origin.X+300.);
    Eye.Y=FMath::Clamp(Eye.Y,Origin.Y-570.,Origin.Y+570.);
    Place(Pilot,float(W)/H,Dt,Turn!=0 || Tilt!=0 || Action==FrontierBay::Centre);
    if (bRunning) Step(Pilot,Dt,Trigger);
}

void FFrontierRange::Draw(AFrontierPilot& Pilot,AFrontierHUD& HUD,UCanvas& Canvas) const
{
    using namespace FrontierBay;
    const bool EN=Pilot.Preferences->bEnglish;
    const FLayout L(Canvas.SizeX,Canvas.SizeY);
    const float W=L.Width,H=L.Height,S=L.Scale;
    const auto& Spec=Choices[Weapon];
    const FLinearColor Ink(.008f,.022f,.045f,.94f),Blue(.026f,.078f,.115f,.97f),Aqua(.08f,.96f,.83f);
    const FLinearColor Paper(.94f,.98f,1.f),Pale(.59f,.79f,.89f),Gold(1.f,.63f,.14f);
    auto Text=[&](const FString& Str,double X,double Y,double Width,int32 Height,FLinearColor Color)
    {
        FrontierDeck::DrawCaption(Canvas,Str,{X*S,Y*S},Width*S,S*Height,Color,.5f);
    };
    auto Box=[&](float X,float Y,float Width,float Height,FLinearColor Color) { HUD.DrawRect(Color,X*S,Y*S,Width*S,Height*S); };
    auto Fade=[](FLinearColor Color,int32 Opacity){ Color.A*=.01f*Opacity; return Color; };
    auto Button=[&](int32 Id,const FString& Title,bool Lit=false)
    {
        const auto& R=L.Keys[Id];
        const auto D=R.GetSize(),C=R.GetCenter();
        const int32 Alpha=Pilot.Preferences->ButtonOpacity;
        Box(R.Min.X,R.Min.Y,D.X,D.Y,Fade(Lit ? Aqua:Blue,Alpha));
        Box(R.Min.X,R.Max.Y-2,D.X,2,Fade(Lit ? Paper:Aqua,Alpha));
        Text(Title,C.X,C.Y,D.X-16,14,Fade(Lit ? Ink:Paper,Alpha));
    };
    Box(0,0,W,88,Ink);
    const auto& Zone=Pilot.Campaign.Maps[Map-1];
    const float Mid=W*.5f;
    const float Col=(W-360.f)/5.f;
    auto Metric=[&](int32 Index,const TCHAR* Caption,FString Value,FLinearColor Color)
    {
        const double X=180+Col*Index;
        if (Index) Box(X,21,1,49,Blue);
        Text(Caption,X+Col*.5,27,Col-8,11,Pale);
        Text(Value,X+Col*.5,57,Col-8,20,Color);
    };
    Button(Return,EN?TEXT("BACK"):TEXT("POWRÓT"));
    Button(FrontierBay::Reset,EN?TEXT("RESET"):TEXT("WYZERUJ"));
    Metric(0,EN?TEXT("SHOTS"):TEXT("STRZAŁY"),FString::FromInt(Score.Shots),Paper);
    Metric(1,EN?TEXT("HITS"):TEXT("TRAFIENIA"),FString::FromInt(Score.Hits),Paper);
    Metric(2,EN?TEXT("ACCURACY"):TEXT("CELNOŚĆ"),FString::Printf(TEXT("%.1f%%"),Score.Accuracy()),Aqua);
    Metric(3,EN?TEXT("DAMAGE"):TEXT("OBRAŻENIA"),FString::Printf(TEXT("%.1f"),Score.Useful),Gold);
    Metric(4,EN?TEXT("TEST DPS"):TEXT("DPS TESTU"),FString::Printf(TEXT("%.1f"),Score.Dps(Time,Spec.Interval)),Paper);
    Box(16,96,370,62,Ink);
    Box(W-386,96,370,62,Ink);
    Box(394,96,W-788,62,Ink);
    Button(WeaponDown,TEXT("<")); Button(WeaponUp,TEXT(">"));
    Button(ProfileDown,TEXT("<")); Button(ProfileUp,TEXT(">"));
    Text(Spec.Name,201,114,234,16,Paper);
    Text(FString::Printf(TEXT("%d / %d    ·    %.1f m"),Weapon+1,Choices.Num(),Spec.Reach*.01f),201,141,230,12,Pale);
    const TCHAR* Type=Profile==0 ? (EN?TEXT("PLATE"):TEXT("TARCZA")):
        Profile==1 ? (EN?TEXT("ELITE"):TEXT("ELITA")):Profile==2 ? (EN?TEXT("EPIC"):TEXT("EPICKI")):TEXT("BOSS");
    const auto& D=Discs[Nearest];
    Text(Profile==3 ? FString::Printf(TEXT("%s   %s"),Type,*(EN ? Zone.BossEN:Zone.Boss)):
        FString::Printf(TEXT("%s   /   %02d"),Type,Map),W-201,114,233,15,Paper);
    const float Distance=FVector::Distance(D.Point,Eye)*.01f;
    Text(Profile ? FString::Printf(TEXT("%.1f m  ·  HP %d  ·  %s %d"),Distance,FMath::CeilToInt(D.Shield.Life),
            EN?TEXT("ARM"):TEXT("PANC."),FMath::CeilToInt(D.Shield.Armor)):
        FString::Printf(TEXT("0%d    /    %.1f m"),Nearest+1,Distance),W-201,141,233,12,Pale);
    const float Sustained=FrontierBalance::Sustained(Spec.Power,1.f/Spec.Interval,Spec.Capacity,Spec.Reload);
    const FString Magazine=ReloadLeft>0 ?
        FString::Printf(TEXT("%s %.1f s"),EN?TEXT("Reload"):TEXT("Przeładowanie"),ReloadLeft):
        FString::Printf(TEXT("%d / %d"),Rounds,Spec.Capacity);
    const FString Result=Feedback>Time ?
        FString::Printf(TEXT("+%.1f   ·   %s %d"),LastDamage,EN?TEXT("Cleared"):TEXT("Zniszczono"),Score.Destroyed):
        FString::Printf(TEXT("%s %.1f"),EN?TEXT("Sustained DPS"):TEXT("Ciągły DPS"),Sustained);
    Text(Result+TEXT("    /    ")+Magazine,Mid,114,W-805,14,Gold);
    Text(FString::Printf(TEXT("%s %.1f    /    %.1f %s    /    %.1f s"),EN?TEXT("Hit"):TEXT("Trafienie"),
        Spec.Power,1.f/Spec.Interval,EN?TEXT("shots/s"):TEXT("strz./s"),Time),Mid,141,W-805,11,Aqua);
    auto Cross=[&](FVector2D C,FLinearColor Color,float Angle)
    {
        for (int32 I=0;I<4;++I)
        {
            const double R=Angle+.5*PI*I;
            const FVector2D Dir=FVector2D(FMath::Cos(R),FMath::Sin(R))*S;
            const FVector2D A=C+Dir*5,B=C+Dir*16;
            HUD.DrawLine(A.X,A.Y,B.X,B.Y,Ink,5*S);
            HUD.DrawLine(A.X,A.Y,B.X,B.Y,Color,2*S);
        }
    };
    if (Assisted())
    {
        // The lead point can be ahead of a moving plate. Use the same point
        // as the projectile. A manual override immediately restores the axis.
        const auto Sight=HUD.ProjectScene(AimPoint);
        if (Sight.Z>0 && !Sight.ContainsNaN()) Cross(FVector2D(Sight.X,Sight.Y),Paper,0);
        FrontierReticle::Draw(HUD,AimPoint,Pilot.View->GetRightVector(),Radius,Radius,S,true);
    }
    else
    {
        FVector2D Axis;
        if (HUD.ProjectScene(Eye+FRotator(Pitch,Yaw,0).Vector()*1000.,Axis)) Cross(Axis,Paper,0);
    }
    if (Time<Feedback)
    {
        const auto P=HUD.ProjectScene(Impact);
        if (P.Z>0) Cross(FVector2D(P.X,P.Y),Gold,PI*.25f);
    }
    Button(Mode,bAssist ? TEXT("AUTO"):TEXT("PRO"));
    Button(Play,bRunning ? (EN?TEXT("PAUSE"):TEXT("PAUZA")):Time>0 ? (EN?TEXT("RESUME"):TEXT("WZNÓW")):TEXT("START"),true);
    Button(Motion,bMoving ? (EN?TEXT("MOVING"):TEXT("RUCHOME")):(EN?TEXT("FIXED"):TEXT("STAŁE")));
    Button(FrontierBay::Centre,EN?TEXT("CENTER"):TEXT("WYCENTRUJ"));
    Button(Fire,EN?TEXT("FIRE"):TEXT("OGIEŃ"));
    Button(ReloadKey,EN?TEXT("RELOAD"):TEXT("PRZEŁADUJ"),
        bRunning && FrontierWeaponClock::CanReload(Spec.Capacity,Rounds,ReloadLeft));
    Box(Mid-333,H-251,666,38,Ink);
    Text(!bRunning ? (EN?TEXT("FIRING RANGE   /   No rewards or equipment changes"):TEXT("STRZELNICA   /   Bez nagród i zmiany wyposażenia")) :
        bAssist ? (EN?TEXT("Aim near a plate to assist and fire. You control the view."):TEXT("Skieruj celownik w pobliże tarczy. Asysta skoryguje strzał i otworzy ogień.")) :
#if PLATFORM_ANDROID || PLATFORM_IOS
        (EN?TEXT("Use the aiming stick and hold FIRE"):TEXT("Celuj drążkiem i przytrzymaj OGIEŃ")),
#else
        FrontierMobile::Enabled() ? (EN?TEXT("Use the aiming stick and hold FIRE"):TEXT("Celuj drążkiem i przytrzymaj OGIEŃ")) :
        (EN?TEXT("WASD   Move    ·    Q/E + Up/Down   Aim    ·    Space   Fire"):TEXT("WASD   Ruch    ·    Q/E + góra/dół   Cel    ·    Spacja   Ogień")),
#endif
        Mid,H-232,646,12,Paper);
    for (int32 I=0;I<2;++I)
    {
        const auto C=L.Keys[Left+I].GetCenter();
        auto Ring=[&](FVector2D O,double RadiusPx,float Thick,FLinearColor Color)
        {
            Color=Fade(Color,Pilot.Preferences->StickOpacity);
            FVector2D Last=O+FVector2D(RadiusPx,0);
            for (int32 J=1;J<=36;++J)
            {
                const double R=J*PI/18.;
                const auto Next=O+FVector2D(FMath::Cos(R),FMath::Sin(R))*RadiusPx;
                HUD.DrawLine(Last.X*S,Last.Y*S,Next.X*S,Next.Y*S,Color,Thick*S);
                Last=Next;
            }
        };
        Ring(C,84,7,Blue);
        Ring(C,88,2,Aqua);
        const auto K=C+Hat[I]*57;
        Ring(K,15,29,Ink);
        Ring(K,29,3,Paper);
        const bool Move=(I==0)!=Pilot.bSwap;
        Text(Move ? (EN?TEXT("MOVE"):TEXT("RUCH")):(EN?TEXT("AIM"):TEXT("CEL")),K.X,K.Y,50,10,
             Fade(Aqua,Pilot.Preferences->StickOpacity));
    }
}
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
bool FFrontierRange::VerifyBench(AFrontierPilot& Pilot)
{
    if (!bOpen || !Pilot.bMenuProbe) return false;
    bool OK=Time>0 && Score.Shots>0 && Score.Hits>0 && Score.Hits<=Score.Shots &&
        Score.Useful>0 && !bRunning && !Room.IsEmpty();
    const int32 Size=Choices[Weapon].Capacity;
    const auto Payload=FrontierDischarge::ForWeapon(TCHAR_TO_UTF8(*Choices[Weapon].WeaponId),Role);
    for(int32 I=0;I<Pulses.Num();++I)
        OK &= Pulses[I].Visual.IsValid()==(I==0 && Payload.Ammo==FrontierDischarge::EPayload::Laser);
    if (Role==5)
    {
        Reset(Pilot);
        Place(Pilot,16.f/9.f);
        Step(Pilot,1.f/60.f,true);
        OK &= Score.Shots==1 && Score.Hits==1 && Rounds==Size-1 &&
            FMath::IsNearlyEqual(Score.Useful,Choices[Weapon].Power,.01f);
        for(int32 I=0;I<FrontierBalance::Pellets;++I) OK &= Pulses[I].Left>0;
    }
    // Fire through a reload and check pause, reset and the first shot of the
    // following magazine. This uses the real transient room during menu QA.
    Reset(Pilot);
    for (int32 I=0;I<3600 && ReloadLeft<=0;++I) { Time+=1.f/60.f; Step(Pilot,1.f/60.f,true); }
    OK &= Rounds==0 && Score.Shots==Size && ReloadLeft>0;
    Step(Pilot,.01f,true);
    OK &= Rounds==0 && Score.Shots==Size;
    for (int32 I=0;I<1200 && ReloadLeft>0;++I) Step(Pilot,1.f/60.f,false);
    OK &= Rounds==Size && Score.Shots==Size && ReloadLeft==0;
    Step(Pilot,1.f/60.f,true);
    OK &= Rounds==Size-1 && Score.Shots==Size+1;
    // Exercise Auto with no trigger input, including a moving target, manual
    // override and a weapon that cannot reach any of the three lanes.
    bAssist=true;
    bMoving=true;
    Reset(Pilot);
    {
        TGuardValue<float> ShortRange(Choices[Weapon].Reach,100.f);
        Place(Pilot,16.f/9.f,1.f/60.f);
        Step(Pilot,1.f/60.f,false);
        OK &= Locked==INDEX_NONE && Score.Shots==0 && Rounds==Size;
    }
    Yaw=-75.f;
    Place(Pilot,16.f/9.f,1.f/60.f,true);
    Step(Pilot,1.f/60.f,false);
    OK &= Locked==INDEX_NONE && Score.Shots==0 && Yaw==-75.f && Pitch==0.f;
    Step(Pilot,1.f/60.f,true);
    OK &= Locked==INDEX_NONE && Score.Shots==1 && Rounds==Size-1 && Yaw==-75.f && Pitch==0.f;
    Reset(Pilot);
    // Short-range weapons must be pointed at the near lane by the test
    // operator. The assist must leave that manual orientation untouched.
    if (Role!=5 && Choices[Weapon].Reach<1750.f)
    {
        Eye=FrontierBay::Origin+FVector(290,-540,450);
        Pitch=(FrontierBay::Origin+FrontierBay::Position(0,0)-Eye).Rotation().Pitch;
    }
    const float ManualPitch=Pitch;
    Yaw=3.f;
    for (int32 I=0;I<240 && !Score.Hits;++I)
    {
        Time+=1.f/60.f;
        Place(Pilot,16.f/9.f,1.f/60.f);
        const int32 PreviousShots=Score.Shots;
        Step(Pilot,1.f/60.f,false);
        if (Score.Shots!=PreviousShots)
        {
            const auto& Round=Pulses[Role==5 ? 0 : PreviousShots%Pulses.Num()];
            OK &= Assisted() && Round.Direction.Equals((AimPoint-Eye).GetSafeNormal(),.00001);
        }
    }
    OK &= Score.Shots>0 && Score.Hits>0 && Yaw==3.f && Pitch==ManualPitch;
    bAssist=bMoving=false;
    // Build previews and in-mission secondary weapons start at BaseClasses.
    // A replacement may change cadence, but must carry the class multiplier
    // through the same calculation as the equipped primary.
    for (int32 Id=0;Id<Pilot.BaseClasses.Num();++Id)
    {
        int32 Checked=0;
        for (const auto& Item:UFrontierCareer::Library(0))
        {
            if (Item.Slot()!=0 || !Item.FitsClass(Id)) continue;
            auto Balanced=Pilot.BaseClasses[Id],Half=Balanced;
            Half.Hit*=.5f;
            OK &= Pilot.Career->Inspect(Id,Item,Balanced) && Pilot.Career->Inspect(Id,Item,Half);
            OK &= Balanced.Weapon==Item.Id && Balanced.Hit>0 && Balanced.Rate>0 && Balanced.Reload>0 &&
                Balanced.Capacity>0 && FMath::IsNearlyEqual(Balanced.Hit,2.f*Half.Hit,.001f);
            ++Checked;
        }
        OK &= Checked>=2;
    }
    Reset(Pilot);
    OK &= Score.Shots==0 && Score.Hits==0 && Score.Useful==0 && Time==0 && !bRunning &&
        Rounds==Size && ReloadLeft==0;
    Close(Pilot);
    TArray<uint8> After;
    OK &= UGameplayStatics::SaveGameToMemory(Pilot.Career.Get(),After) &&
        !CareerBefore.IsEmpty() && CareerBefore==After;
    CareerBefore.Empty();
    return OK && !Active() && Room.IsEmpty() && Pilot.Deck.bOpen &&
        Pilot.GetActorLocation().Equals(PilotBefore,.01) && Pilot.PilotGear->Ammo==AmmoBefore &&
        Pilot.PilotGear->Life==LifeBefore && Pilot.View->GetRelativeTransform().Equals(Previous,.01) &&
        Pilot.View->FieldOfView==PreviousFov;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierRangeTest,"Frontier.Data.Range",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FFrontierRangeTest::RunTest(const FString&)
{
    using namespace FrontierBay;
    using namespace FrontierRangeRules;
    const FVector Eye(0,0,450);
    for (int32 I=0;I<3;++I)
    {
        const auto Point=Position(I,0);
        const auto D=(Point-Eye).GetSafeNormal();
        TestTrue(TEXT("All three heights in range"),Hit(Eye,D,2000,Point,Radius)>0);
        TestTrue(TEXT("No target behind the shooter"),Hit(Eye,-D,2000,Point,Radius)<0);
        TestTrue(TEXT("Short shot misses"),Hit(Eye,D,600,Point,Radius)<0);
        TestTrue(TEXT("Patrol track moves"),!Point.Equals(Position(I,1.),.01));
    }
    for (int32 Width : {1280,1600})
    {
        const FLayout Layout(Width,720);
        for (int32 I=1;I<Count;++I)
            TestEqual(TEXT("Key center dispatches uniquely"),Layout.Find(Layout.Keys[I].GetCenter()),I);
        TestEqual(TEXT("Auto permits manual fire"),Layout.Find(Layout.Keys[Fire].GetCenter(),true),int32(Fire));
    }
    FScore Score;
    FShield Full{40,20}, PlateHP=Full;
    Score.Fire(10);
    Score.Record(45,PlateHP,Full);
    Score.Fire(10.5);
    Score.Record(99,PlateHP,Full);
    TestEqual(TEXT("Armor then HP, cap overkill"),Score.Useful,60.f);
    TestEqual(TEXT("No inflated initial DPS"),Score.Dps(10.5,.5f),60.f);
    TestTrue(TEXT("Plate regenerates"),PlateHP.Armor==20 && PlateHP.Life==40 && Score.Destroyed==1);
    return true;
}
#endif
