#include "FrontierFlight.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace FrontierFlight
{
    enum EPart { Hull, Motors, Skids, Ramp, Sleeves, Pistons, Dock, Left, Right, Guide, Count };
    struct FReader
    {
        TArray<uint8> Data;
        int32 Cursor=0;
        bool Fits(int32 Length) const { return Length<=Data.Num()-Cursor; }
        template<class V> V Next()
        {
            V Value;
            FMemory::Memcpy(&Value,Data.GetData()+Cursor,sizeof(V));
            Cursor+=sizeof(V);
            return Value;
        }
    };
    struct FShuttleGeometry
    {
        TArray<FVector> P,N;
        TArray<FColor> Colors;
        TArray<int32> I;
        void Bake(UProceduralMeshComponent* Mesh,UMaterialInterface* Material)
        {
            Mesh->SetMaterial(0,Material);
            Mesh->CreateMeshSection(0,P,I,N,{},Colors,{},false);
            Mesh->RegisterComponent();
        }
        bool Read(FReader& In)
        {
            if (!In.Fits(8)) return false;
            const int32 V=In.Next<int32>(),K=In.Next<int32>();
            if (V<3 || V>65535 || K<3 || K%3 || K>393216 || !In.Fits(V*19+K*2)) return false;
            P.Reserve(V);N.Reserve(V);Colors.Reserve(V);I.Reserve(K);
            for (int32 J=0;J<V;++J)
            {
                const float X=In.Next<float>(),Y=In.Next<float>(),Z=In.Next<float>();
                const FVector At(X,Y,Z);
                if (At.ContainsNaN() || At.GetAbsMax()>6000) return false;
                const int32 A=In.Next<uint8>()-127,B=In.Next<uint8>()-127,C=In.Next<uint8>()-127;
                const uint8 R=In.Next<uint8>(),G=In.Next<uint8>(),Blue=In.Next<uint8>(),Tag=In.Next<uint8>();
                P.Add(At);
                N.Add(FVector(A,B,C).GetSafeNormal(SMALL_NUMBER,FVector::UpVector));
                const auto Tint=FLinearColor::FromSRGBColor(FColor(R,G,Blue,255));
                Colors.Add((Tint*(Tag<100?2.45f:1.f)).ToFColor(false));
            }
            for (int32 J=0;J<K;++J)
            {
                const uint16 Index=In.Next<uint16>();
                if (Index>=V) return false;
                I.Add(Index);
            }
            return true;
        }

        // Wind the triangle so the cross product points away from the visible face.
        void Face(int32 A,int32 B,int32 C)
        {
            const bool Flip=FVector::DotProduct(FVector::CrossProduct(P[B]-P[A],P[C]-P[A]),N[A])>0.;
            I.Add(A); I.Add(Flip?C:B); I.Add(Flip?B:C);
        }
        void Stars(int32 Map)
        {
            // The dock shader in Unity draws its own sky. Replace that pass with one
            // interior dome including a limb, atmosphere and fixed stars per mission.
            FRandomStream Seed(3701+Map);
            const FVector LocalSun=FVector(-.32,.19,.91).GetSafeNormal();
            const FVector Planet=FVector(1.,-.66,-.48).GetSafeNormal();
            const FLinearColor Tints[]={{.13f,.46f,.81f},{.88f,.34f,.08f},{.07f,.67f,.55f},
                                       {.49f,.31f,.85f},{.64f,.17f,.11f},{.19f,.6f,.87f}};
            const auto Shade=Tints[(Map-1)%6];
            constexpr int32 M=144,Rows=80;
            for (int32 R=0;R<=Rows;++R)
            for (int32 J=0;J<=M;++J)
            {
                const double U=J*(2.*PI/M),V=PI*(R/double(Rows)-.5);
                const FVector D(FMath::Cos(U)*FMath::Cos(V),FMath::Sin(U)*FMath::Cos(V),FMath::Sin(V));
                const double Limb=D.Dot(Planet)-.80;
                const float Glint=float(FMath::Exp(-FMath::Abs(Limb)*40.));
                const float Light=FMath::Clamp(float(D.Dot(LocalSun))+.46f,.08f,1.f);
                const float Band=.65f+.16f*FMath::Sin(44.f*float(D.Z+.14*D.Y))+.10f*Seed.FRand();
                const float Rim=Glint*Light;
                const auto Tint=FLinearColor(.002f,.004f,.014f)+Shade*(Rim+(Limb>0?Light*Band:0.f))+
                    FLinearColor(.28f,.42f,.52f)*(Rim*Rim);
                P.Add(D*11600.);N.Add(-D);Colors.Add(Tint.ToFColor(false));
                if (R && J)
                {
                    const int32 K=P.Num()-1;
                    Face(K,K-1,K-M-1);Face(K-1,K-M-2,K-M-1);
                }
            }
            for (int32 J=0;J<2600;++J)
            {
                const FVector D=Seed.VRand();
                if (D.Dot(Planet)>.79) continue;
                FVector B,C; D.FindBestAxisVectors(B,C);
                const double Width=Seed.FRandRange(3.f,10.f);
                const int32 K=P.Num();
                for (int32 A=0;A<4;++A)
                {
                    P.Add(D*11200.+(A&1?B:-B)*Width+(A&2?C:-C)*Width);
                    N.Add(-D);Colors.Add(FColor(176,216,255));
                }
                Face(K,K+1,K+2);Face(K+1,K+2,K+3);
            }
        }
        void Exhaust()
        {
            constexpr int32 Sides=14;
            for (int32 J=0;J<=Sides;++J)
            {
                const double Angle=J*(2.*PI/Sides);
                const FVector Radial(0,FMath::Cos(Angle),FMath::Sin(Angle));
                P.Add(Radial);P.Add(FVector(1,0,0)+.025*Radial);
                N.Add(Radial);N.Add(Radial);
                Colors.Add(FColor::White);Colors.Add(FColor::White);
                const int32 K=2*J;
                if (J) { Face(K-2,K-1,K);Face(K,K-1,K+1); }
            }
        }
    };
    bool SkipButton(float X,float Y,float W,float H)
    {
        const float S=FMath::Min(W/1280.f,H/720.f);
        return S>0 && X>=W-214*S && X<=W-18*S && Y>=H-96*S && Y<=H-16*S;
    }
}

struct FFrontierShuttle
{
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Parts;
    TWeakObjectPtr<UPointLightComponent> Fill,Wash;
    TWeakObjectPtr<UAudioComponent> Voice;
    FVector Ground;
    FTransform OldView,OldSuit;
    float OldFov=0,Elapsed=0,Duration=0,NextStep=56.f,Depth=0;
    FFrontierGait Walk;
    bool Pickup=false,OldEyes=false,WasMoving=false;

    UProceduralMeshComponent* Part(AFrontierPilot& Pilot,bool Shadows)
    {
        auto* Item=NewObject<UProceduralMeshComponent>(&Pilot,NAME_None,RF_Transient);
        Item->SetMobility(EComponentMobility::Movable);
        Item->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Item->SetGenerateOverlapEvents(false);
        Item->SetCanEverAffectNavigation(false);
        Item->SetCastShadow(Shadows);
        Item->SetWorldLocation(Ground);
        Parts.Add(Item);
        return Item;
    }
    bool Stage(AFrontierPilot& Pilot,int32 Map)
    {
        using namespace FrontierFlight;
        FReader In;
        if (!FFileHelper::LoadFileToArray(In.Data,*(FPaths::ProjectContentDir()/TEXT("FrontierData/Kestrel.bin"))) ||
            !In.Fits(8) || In.Next<int32>()!=0x3154534B || In.Next<int32>()!=Count) return false;
        auto* Armor=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor"));
        auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if (!Armor || !Glow) return false;
        // The off-map stage has its own hull, sky and illumination. No nearby roofs,
        // moving platforms, doors, target volumes or gameplay cameras are altered.
        Ground=Pilot.GetActorLocation()+FVector(0,0,24500);
        for (int32 J=0;J<Count;++J)
        {
            FShuttleGeometry Shape;
            if (!Shape.Read(In)) return false;
            Shape.Bake(Part(Pilot,J<Dock),Armor);
        }
        if (In.Cursor!=In.Data.Num()) return false;
        FShuttleGeometry Sky;
        Sky.Stars(Map); Sky.Bake(Part(Pilot,false),Armor);
        FShuttleGeometry Cone;
        Cone.Exhaust();
        for (int32 J=0;J<4;++J)
        {
            auto* Nozzle=Part(Pilot,false);
            auto* Mat=UMaterialInstanceDynamic::Create(Glow,Nozzle);
            Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(1.65f,.49f,.085f));
            Cone.Bake(Nozzle,Mat);
        }
        auto Light=[&](FVector Point,FLinearColor Color,float Radius,float Power)
        {
            auto* Lamp=NewObject<UPointLightComponent>(&Pilot,NAME_None,RF_Transient);
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetWorldLocation(Ground+Point);
            Lamp->SetCastShadows(false);
            Lamp->SetLightColor(Color);
            Lamp->SetAttenuationRadius(Radius);
            Lamp->SetIntensity(Power);
            Lamp->RegisterComponent();
            return Lamp;
        };
        Fill=Light(FVector(-590,180,720),FLinearColor(.84f,.92f,1.f),2200,22000);
        Wash=Light(FVector(0,0,90),FLinearColor(1.f,.31f,.07f),710,0);
        return true;
    }
    void Remove()
    {
        if (Voice.IsValid()) Voice->Stop();
        if (Fill.IsValid()) Fill->DestroyComponent();
        if (Wash.IsValid()) Wash->DestroyComponent();
        for (const auto& Item:Parts) if (Item.IsValid()) Item->DestroyComponent();
        Parts.Reset();
    }

    void Pose(const FrontierFlight::FCourse& P,const FTransform& Craft)
    {
        using namespace FrontierFlight;
        const FVector HingeAt(-300,0,92),Seat(-318,0,134),Axle(-214,0,202.5);
        const FQuat Tilt=FRotator(P.Hover()*90,0,0).Quaternion();
        const FQuat Door=FRotator(FMath::RadiansToDegrees(P.Angle()),0,0).Quaternion();
        const FVector Pin=HingeAt+Door.RotateVector(FVector(-13.8,0,152.5));
        const FVector Axis=Pin-Seat;
        const FQuat Jack=FQuat(FVector::RightVector,FMath::Atan2(Axis.X,Axis.Z));
        Parts[Hull]->SetWorldTransform(Craft);
        Parts[Motors]->SetWorldTransform(FTransform(Tilt,Axle)*Craft);
        Parts[Skids]->SetWorldTransform(FTransform(FVector(0,0,100*P.Retract()))*Craft);
        Parts[Ramp]->SetWorldTransform(FTransform(Door,HingeAt)*Craft);
        Parts[Sleeves]->SetWorldTransform(FTransform(Jack,Seat)*Craft);
        Parts[Pistons]->SetWorldTransform(FTransform(Jack,Pin)*Craft);
        const float Open=Pickup ? 1.f:Ease(Landing+1.25f,Sealed,Elapsed);
        Parts[Left]->SetWorldLocation(Ground-FVector(0,328*Open,0));
        Parts[Right]->SetWorldLocation(Ground+FVector(0,328*Open,0));
        Parts[Guide]->SetVisibility(Open>0);
        for (int32 J=0;J<4;++J)
        {
            auto* Jet=Parts[Count+1+J].Get();
            const bool Front=J>=2;
            const float Power=P.Thrust*(Front?P.Hover():1.f);
            Jet->SetVisibility(Power>.02f);
            if (Power<=.02f) continue;
            const int32 Sign=J%2?1:-1;
            const FVector At=Front ? FVector(64,Sign*219,70.2):Axle+Tilt.RotateVector(FVector(-136.7,Sign*235,0));
            const FVector Ray=Front ? FVector::DownVector:Tilt.RotateVector(-FVector::ForwardVector);
            const float Reach=(Front?251.f:479.f-210.f*P.Hover())*Power*(.92f+.08f*FMath::Sin(Elapsed*46+J));
            const float Radius=(Front?29.f:40.f)*FMath::Sqrt(Power);
            Jet->SetWorldTransform(FTransform(Ray.Rotation(),At,FVector(Reach,Radius,Radius))*Craft);
        }
        const float Bay=Ease(3.21f,Landing,Elapsed)*(1-Ease(Sealed,Sealed+.36f,Elapsed));
        if (Bay>0)
        {
            Wash->SetWorldLocation(Ground+FVector(-349,33,265));
            Wash->SetLightColor(FLinearColor(.29f,.74f,1.f));
            Wash->SetIntensity(Bay*380);
        }
        else
        {
            Wash->SetWorldLocation(Craft.TransformPosition(FVector(-62,0,40)));
            Wash->SetLightColor(FLinearColor(1.f,.31f,.07f));
            Wash->SetIntensity(P.Thrust*5300);
        }
    }
};

float AFrontierPilot::RampRise(double OffsetCm) const
{
    const float D=Shuttle->Depth;
    const float Offset=float(OffsetCm)*.01f*(Shuttle->Pickup?1.f:-1.f);
    return 100.f*(FrontierFlight::Floor(D+Offset)-FrontierFlight::Floor(D));
}

void AFrontierPilot::BeginFlight(bool Pickup)
{
    if (Shuttle || !bReady) return;
    // End the scout cloak, titan charge and medic drone at extraction. A cloaked
    // child actor would otherwise stay invisible while the mission clock is held.
    if (Pickup) ClearPower();
#if WITH_DEV_AUTOMATION_TESTS
    // Keep input-only smoke tests on the first playable frame. Traversal QA covers
    // both complete cinematics and still uses the real settlement guard.
    if (bStickProbe || bMenuProbe || (bCheckRun &&
        !FParse::Param(FCommandLine::Get(),TEXT("FrontierTraverse")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("FrontierFlightTest")))) return;
#endif
    Shuttle=MakeShared<FFrontierShuttle>();
    auto& S=*Shuttle;
    S.Pickup=Pickup;
    S.Duration=FrontierFlight::Duration(Pickup);
    if (!S.Stage(*this,MapId))
    {
        S.Remove();
        Shuttle.Reset();
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_FLIGHT missing geometry on map %d"),MapId);
        if (Pickup) PlayCue(bChest?TEXT("open_box"):TEXT("Cleared"));
        return;
    }
    S.OldView=View->GetRelativeTransform();
    S.OldSuit=Suit->GetRelativeTransform();
    S.OldFov=View->FieldOfView;
    S.OldEyes=bEyes;
    S.WasMoving=GetCharacterMovement()->IsComponentTickEnabled();
    GetCharacterMovement()->SetComponentTickEnabled(false);
    Pads.Clear();
    Deck.bSuppressFire=true;
    bEyes=false;
    SuitRig.SetView(*this);
    if (!Preferences->bMuted && Preferences->EffectsLevel>0)
        if (const auto* Sound=Audio.Find(TEXT("Arrival")))
            S.Voice=UGameplayStatics::SpawnSound2D(this,Sound->Get(),.0055f*Preferences->EffectsLevel);
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_FLIGHT BEGIN map=%d pickup=%d class=%d"),MapId,int32(Pickup),RoleIndex);
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0)) Fly(*PC,0);
}

void AFrontierPilot::Fly(APlayerController& PC,float Seconds)
{
    using namespace FrontierFlight;
    auto& S=*Shuttle;
    const bool Pickup=S.Pickup;
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    bool Skip=false;
    if (S.Elapsed>.26f && !bCheckRun)
    {
        Skip=PC.WasInputKeyJustPressed(EKeys::Enter) || PC.WasInputKeyJustPressed(EKeys::Escape) ||
            PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
        float X=0,Y=0;
        bool Down=false;
        if (PC.WasInputKeyJustPressed(EKeys::TouchKeys[0]))
        {
            PC.GetInputTouchState(ETouchIndex::Touch1,X,Y,Down);
            Skip|=Down && SkipButton(X,Y,W,H);
        }
        if (PC.WasInputKeyJustPressed(EKeys::LeftMouseButton) && PC.GetMousePosition(X,Y))
            Skip|=SkipButton(X,Y,W,H);
    }
    const float Previous=S.Elapsed;
    const float Dt=FMath::Clamp(Seconds,0.f,.0667f);
    S.Elapsed=FMath::Min(S.Duration,Previous+Dt);
    const float T=S.Elapsed;
    if (Skip || T>=S.Duration)
    {
        S.Remove();
        bEyes=S.OldEyes;
        Suit->SetRelativeTransform(S.OldSuit);
        View->SetRelativeTransform(S.OldView);
        View->SetFieldOfView(S.OldFov);
        GetCharacterMovement()->SetComponentTickEnabled(S.WasMoving);
        Pads.Clear();
        Deck.bSuppressFire=true;
        Shuttle.Reset();
        FollowFloor(0,W,H);
        SuitRig.Solve(*this,Gait,0,BreathPhase,0,AimPitch,BarrelAngle,Reload,bEyes,false);
        if (Pickup) PlayCue(bChest?TEXT("open_box"):TEXT("Cleared"));
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_FLIGHT END map=%d pickup=%d skipped=%d elapsed=%.3f"),MapId,int32(Pickup),int32(Skip),T);
#if WITH_DEV_AUTOMATION_TESTS
        if (Pickup && bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
            FPlatformMisc::RequestExit(false);
#endif
        return;
    }
    if (Previous<2.96f && T>=2.96f) PlayCue(TEXT("Gate"));
    if (Pickup && Previous<Sealed && T>=Sealed && !Preferences->bMuted && Preferences->EffectsLevel>0)
    {
        if (S.Voice.IsValid()) S.Voice->Stop();
        if (const auto* Sound=Audio.Find(TEXT("Liftoff")))
            S.Voice=UGameplayStatics::SpawnSound2D(this,Sound->Get(),.0055f*Preferences->EffectsLevel);
    }

    const auto P=Sample(MapId,Pickup,T);
    const FVector Offset=FVector(P.Forward,P.Right,P.Height)*100.;
    const FTransform Craft(FRotator(P.Pitch,P.Yaw,P.Roll),S.Ground+Offset);
    S.Pose(P,Craft);
    S.Depth=P.Walker;
    const float Z=Floor(P.Walker);
    const FVector FootAt(100*P.Walker,0,100*Z);
    const bool Onboard=(!Pickup && T<Landing) || (Pickup && T>=Sealed);
    const FVector Hero=Onboard?Craft.TransformPosition(FootAt):S.Ground+FootAt;
    const FQuat Towards=FRotator(0,Pickup?0:180,0).Quaternion();
    Suit->SetWorldLocationAndRotation(Hero,Onboard?Craft.GetRotation()*Towards:Towards);
    const float PrevDepth=Sample(MapId,Pickup,Previous).Walker;
    const float DX=100*(P.Walker-PrevDepth),DZ=100*(Z-Floor(PrevDepth));
    const float Speed=Dt>0 ? FMath::Sqrt(DX*DX+DZ*DZ)/Dt:0.f;
    const float Travel=100*FMath::Abs(P.Walker-(Pickup?Pad:Cabin));
    if (Travel>=S.NextStep)
    {
        PlayCue(S.Walk.Phase<.5f?TEXT("Metal0"):TEXT("Metal1"));
        S.NextStep+=80.f;
    }
    S.Walk.Advance(Dt,Speed,0,Speed,690,0,true,false,RoleIndex==4,0);
    SuitRig.Solve(*this,S.Walk,Dt,BreathPhase+T,0,-22,BarrelAngle,0,false,false);

    FVector Eye,Target;
    float Vertical;
    if (T<Landing)
    {
        const float EaseIn=Ease(0,3.73f,T);
        Eye=FMath::Lerp(FVector(-1065,510,210),FVector(-955,580,276),double(EaseIn));
        if (MapId>1) Eye.Y-=220;
        Eye.Y*=FrontierFlight::Side(MapId);
        Target=.87*Offset+FVector(-45,0,142);
        Vertical=44-2*EaseIn;
        if (Pickup)
        {
            // Pull back toward the open airlock to include the scout on the
            // pickup mark, with the approaching craft above the same sightline.
            Eye=FVector(-1190+30*EaseIn,(165+98*EaseIn)*FrontierFlight::Side(MapId),139+24*EaseIn);
            Target=FVector(-165,0,152)+Offset*FVector(.64,.36,.48);
            Vertical=61-8*EaseIn;
        }
    }
    else if (!Pickup || T<Sealed)
    {
        // Track the actual suit instead of Unity's camera duplicate. Both angles
        // keep the contact point of the moving boot and the ramp in the frame.
        const float WalkT=Ease(Landing,Sealed,T);
        const float A=Pickup?1-WalkT:WalkT;
        Eye=FVector(-760-255*A,(192+42*A)*FrontierFlight::Side(MapId),206+59*A);
        Target=FootAt+FVector(6,0,101);
        Vertical=39+11*A;
    }
    else
    {
        const float A=T-Sealed;
        if (A<.83f)
        {
            Eye=FVector(-821-46*A,322,159);
            Target=Offset+FVector(-236,0,156);
            Vertical=53;
        }
        else
        {
            const float Pan=Ease(.83f,2.65f,A);
            Eye=FVector(645+215*Pan,-814+235*Pan,105+140*Pan);
            Target=Offset+FVector(0,0,158);
            Vertical=47+17*Ease(.93f,1.83f,A);
        }
    }
    View->SetWorldLocationAndRotation(S.Ground+Eye,(Target-Eye).Rotation());
    const float Aspect=(W>0 && H>0)?float(W)/H:16.f/9.f;
    View->SetFieldOfView(FMath::Clamp(2.f*FMath::RadiansToDegrees(
        FMath::Atan(FMath::Max(1.38f,Aspect)*FMath::Tan(FMath::DegreesToRadians(Vertical*.5f)))),42.f,123.f));
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun && Dt>0) InspectFlight(Pickup,T,S.Duration);
#endif
}

void AFrontierHUD::DrawFlight(const AFrontierPilot& Pilot)
{
    using namespace FrontierFlight;
    const auto& S=*Pilot.Shuttle;
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float Scale=FMath::Min(W/1280.f,H/720.f);
    if (Scale<=0) return;
    const auto& Map=Pilot.Campaign.Maps[Pilot.MapId-1];
    const bool En=Pilot.Preferences->bEnglish;
    const float T=S.Elapsed;
    const TCHAR* Phase=T<(S.Pickup?3.2f:Landing) ?
        (S.Pickup?(En?TEXT("SHUTTLE INBOUND"):TEXT("PROM W DRODZE")):(En?TEXT("LANDING"):TEXT("LĄDOWANIE"))):
        (S.Pickup?(T<Sealed?(En?TEXT("BOARDING"):TEXT("WEJŚCIE NA POKŁAD")):(En?TEXT("LIFTOFF"):TEXT("ODLOT"))):
                  (En?TEXT("DEPLOYMENT"):TEXT("DESANT")));
    const FString Location=FString::Printf(TEXT("%02d   /   %s"),Pilot.MapId,*(En?Map.NameEN:Map.Name).ToUpper());
    const FLinearColor Ink(.003f,.009f,.018f,.9f),Cyan(.12f,.85f,.97f);
    DrawRect(Ink,0,0,W,24*Scale);
    DrawRect(Ink,0,H-90*Scale,W,90*Scale);
    DrawRect(Cyan,34*Scale,H-70*Scale,3*Scale,50*Scale);
    DrawText(Location,Cyan,51*Scale,H-74*Scale,GEngine->GetMediumFont(),1.08f*Scale);
    DrawText(FString::Printf(TEXT("KESTREL 07   /   %s"),Phase),FLinearColor::White,
        51*Scale,H-48*Scale,GEngine->GetMediumFont(),1.26f*Scale);
    DrawRect(FLinearColor(.025f,.075f,.103f),W-210*Scale,H-70*Scale,182*Scale,48*Scale);
    DrawText(En?TEXT("SKIP    [ENTER]"):TEXT("POMIŃ    [ENTER]"),FLinearColor::White,
        W-191*Scale,H-57*Scale,GEngine->GetMediumFont(),1.08f*Scale);
    DrawRect(Cyan,0,H-3*Scale,W*(T/S.Duration),3*Scale);
    const float Fade=Sample(Pilot.MapId,S.Pickup,T).Fade;
    if (Fade>0) DrawRect(FLinearColor(0,0,0,Fade),0,0,W,H);
}
