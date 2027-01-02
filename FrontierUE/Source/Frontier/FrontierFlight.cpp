#include "FrontierFlight.h"
#include "FrontierRelief.h"
#include "FrontierMissions.h"
#include "FrontierPlayerController.h"
#include "FrontierKestrel.inl"
#include "FrontierJet.inl"
#include "FrontierGame.h"
#include "FrontierGlyphs.h"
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
#if WITH_DEV_AUTOMATION_TESTS
#include "UnrealClient.h"
#endif

namespace FrontierFlight
{
    enum EPart { Hull, Motors, Skids, Ramp, Sleeves, Pistons, Dock, Left, Right, Guide, Count };
    FLinearColor SurfaceColor(uint32 RGB)
    {
        return FLinearColor::FromSRGBColor(FColor(uint8(RGB>>16),uint8(RGB>>8),uint8(RGB)));
    }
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
        void Bake(UProceduralMeshComponent* Mesh,UMaterialInterface* Material,bool Plating=false)
        {
            Mesh->SetMaterial(0,Material);
            TArray<FVector2D> UV;
            TArray<FProcMeshTangent> Tangents;
            if (Plating)
            {
                // Project wear in joint-local space. UVs, flake normals and
                // the metallic response stay fixed as the nacelles pivot.
                UV.Reserve(P.Num()); Tangents.Reserve(P.Num());
                for(int32 J=0;J<P.Num();++J)
                {
                    const FVector Normal=N[J].GetSafeNormal(SMALL_NUMBER,FVector::UpVector);
                    const auto Axis=FMath::Abs(Normal.Z)>.72 ? FVector::RightVector:FVector::UpVector;
                    const FVector U=FVector::CrossProduct(Axis,Normal).GetSafeNormal();
                    const FVector V=FVector::CrossProduct(Normal,U);
                    Tangents.Emplace(U,false);
                    UV.Emplace(P[J].Dot(U)/98.,P[J].Dot(V)/98.);
                    auto& Paint=Colors[J];
                    const uint8 Bright=FMath::Max3(Paint.R,Paint.G,Paint.B);
                    // Finish is stored in the packed shader's alpha channel.
                    Paint.A=Bright<12?84:Bright>161?153:202;
                    Paint.R=uint8(FMath::Min(255,Paint.R*5/4));
                    Paint.G=uint8(FMath::Min(255,Paint.G*5/4));
                    Paint.B=uint8(FMath::Min(255,Paint.B*5/4));
                }
            }
            Mesh->CreateMeshSection(0,P,I,N,UV,Colors,Tangents,false);
            Mesh->RegisterComponent();
        }
        bool Read(FReader& In,bool Airframe)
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
                const uint32 Paint=(uint32(R)<<16)|(uint32(G)<<8)|Blue;
                const auto Tint=SurfaceColor(Airframe?FrontierKestrel::Enamel(Tag,Paint):Paint);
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
        void operator()(FrontierLanding::FSitePoint A,FrontierLanding::FSitePoint B,FrontierLanding::FSitePoint C,
            FrontierLanding::FSitePoint D,uint32 Paint)
        {
            const auto Convert=[](FrontierLanding::FSitePoint V){return FVector(V.X,V.Y,V.Z);};
            const FVector Start=Convert(A),Edge=Convert(B),Far=Convert(C),Last=Convert(D);
            const FVector Normal=FVector::CrossProduct(Edge-Start,Far-Start).GetSafeNormal();
            const FColor Tint=SurfaceColor(Paint).ToFColor(false);
            const int32 K=P.Num();
            auto Push=[&](FVector Point)
            {
                P.Add(Point); N.Add(Normal); Colors.Add(Tint);
            };
            Push(Start); Push(Edge); Push(Far);
            Face(K,K+1,K+2);
            if (!Last.Equals(Far,.0001))
            {
                Push(Last);
                Face(K,K+2,K+3);
            }
        }
        // Retain the Unity pad, railings, markings, inner airlock and moving
        // pressure doors. Clear the orbital arrays and tall service towers
        // from the skyline on planetary missions. Work on whole faces.
        void LocalFinish(int32 Map,bool Platform)
        {
            const auto& Site=FrontierLanding::Profiles[Map-1];
            if (Platform && Map!=1 && I.Num()%6==0)
            {
                int32 Write=0;
                for (int32 ReadAt=0;ReadAt<I.Num();ReadAt+=6)
                {
                    FVector Centre=FVector::ZeroVector;
                    double Top=-6000.;
                    for (int32 K=0;K<6;++K)
                    {
                        const FVector& V=P[I[ReadAt+K]];
                        Centre+=V/6.;
                        Top=FMath::Max(Top,V.Z);
                    }
                    const double Across=FMath::Abs(Centre.Y);
                    if (Across>2180. || (Centre.X>-1040. && (Across>1007. || (Across>846. && Top>134.)))) continue;
                    for (int32 K=0;K<6;++K) I[Write++]=I[ReadAt+K];
                }
                I.SetNum(Write,EAllowShrinking::No);
            }
            const FColor Panel=SurfaceColor(Site.Panel).ToFColor(false);
            const FColor Rib=(SurfaceColor(Site.Panel)*.50f).ToFColor(false);
            const FColor Trim=SurfaceColor(Site.Trim).ToFColor(false);
            const FColor Visor=(SurfaceColor(Site.Lamp)*.19f).ToFColor(false);
            const FColor Lamp=(SurfaceColor(Site.Lamp)*2.45f).ToFColor(false);
            const FColor Beacon=(SurfaceColor(Site.Beacon)*2.45f).ToFColor(false);
            const FColor Plate=SurfaceColor(0x5B7392).ToFColor(false), Blue=SurfaceColor(0x384966).ToFColor(false);
            const FColor Hazard=SurfaceColor(0xF3A12E).ToFColor(false), Copper=SurfaceColor(0xDC793B).ToFColor(false);
            const FColor Glass=SurfaceColor(0x1E638C).ToFColor(false), Amber=(SurfaceColor(0xFF9A2F)*2.45f).ToFColor(false);
            for (auto& Hue:Colors)
            {
                if (Hue==Plate) Hue=Panel;
                else if (Hue==Blue) Hue=Rib;
                else if (Hue==Hazard || Hue==Copper) Hue=Trim;
                else if (Hue==Glass) Hue=Visor;
                else if (Hue==Amber) Hue=Beacon;
                else if (Hue.B==255 && Hue.G>235 && Hue.R<160) Hue=Lamp;
            }
        }
        void SkyDome(int32 Map)
        {
            // The dock shader in Unity draws its own sky. Replace that pass with one
            // interior dome including a limb, atmosphere and fixed stars per mission.
            FRandomStream Seed(3701+Map);
            const FVector LocalSun=FVector(-.32,.19,.91).GetSafeNormal();
            const FVector Planet=FVector(1.,-.66,-.48).GetSafeNormal();
            const auto& Site=FrontierLanding::Profiles[Map-1];
            const auto Shade=SurfaceColor(Site.Horizon);
            const auto Zenith=SurfaceColor(Site.Zenith);
            const bool Space=Map==1 || Map==8;
            const bool Daylight=Map==2 || Map==4 || Map==5 || Map==6 || Map==11 || Map==15 || Map==17;
            const FVector Sun=FVector(.85,-.54,.48).GetSafeNormal();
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
                auto Tint=FLinearColor(.002f,.004f,.014f)+Shade*(Rim+(Limb>0?Light*Band:0.f))+
                    FLinearColor(.28f,.42f,.52f)*(Rim*Rim);
                if (!Space)
                {
                    const float Horizon=FMath::Clamp(1.f-1.08f*float(FMath::Abs(D.Z)),0.f,1.f);
                    Tint=Zenith+(Shade-Zenith)*(Horizon*Horizon);
                    if (Daylight)
                    {
                        const float Solar=FMath::Max(0.f,float(D.Dot(Sun)));
                        const float Cloud=FMath::Sin(float(24.*D.Z+4.*D.X+2.*FMath::Sin(D.Y*7.)));
                        Tint+=FLinearColor(1.f,.82f,.62f)*(FMath::Pow(Solar,42.f)*.54f+FMath::Pow(Solar,980.f));
                        Tint+=FLinearColor(.73f,.81f,.86f)*(.18f*Horizon*FMath::Max(0.f,Cloud-.33f));
                    }
                    if (Map==6)
                    {
                        const float Ribbon=FMath::Abs(float(D.Z-.62-.18*FMath::Sin(3.*U)));
                        Tint+=FLinearColor(.055f,.57f,.36f)*FMath::Exp(-16.f*Ribbon);
                    }
                }
                P.Add(D*11600.);N.Add(-D);Colors.Add(Tint.ToFColor(false));
                if (R && J)
                {
                    const int32 K=P.Num()-1;
                    Face(K,K-1,K-M-1);Face(K-1,K-M-2,K-M-1);
                }
            }
            if (!Space) return;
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
    };
    // Each environment uses four draw batches irrespective of the number of
    // columns, windows, pipes or spillways. World-space shaders need no UVs.
    struct FLandingBatches
    {
        FShuttleGeometry Metal,Stone,Strip,Marker;
        void operator()(FrontierLanding::FSitePoint A,FrontierLanding::FSitePoint B,FrontierLanding::FSitePoint C,
            FrontierLanding::FSitePoint D,uint32 Paint)
        {
            using namespace FrontierLanding;
            auto& Batch=Paint==Signal?Strip:Paint==PilotLight?Marker:
                Paint==Gunmetal || Paint==Iron || Paint==Steel || Paint==Ivory || Paint==Brass?Metal:Stone;
            Batch(A,B,C,D,Paint);
        }
    };
    bool SkipButton(float X,float Y,float W,float H)
    {
        const float S=FMath::Min(W/1280.f,H/720.f);
        return S>0 && X>=W-214*S && X<=W-18*S && Y>=H-96*S && Y<=H-16*S;
    }
    bool SkipRequested(APlayerController& PC,int32 W,int32 H)
    {
        if (PC.WasInputKeyJustPressed(EKeys::Enter) || PC.WasInputKeyJustPressed(EKeys::Escape) ||
            PC.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) return true;
        float X=0,Y=0;
        const FFrontierSurface Surface(PC,W,H);
        return Surface.Tap(X,Y) && SkipButton(X,Y,W,H);
    }
}

#include "FrontierDownwash.inl"
#include "FrontierJetView.inl"

struct FFrontierShuttle
{
    FrontierFlight::FJetView Jets;
    FrontierFlight::FDownwash Dust;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> Parts;
    TWeakObjectPtr<UProceduralMeshComponent> BayLights;
    TWeakObjectPtr<UMaterialInstanceDynamic> Interlock,SiteMarker;
    FLinearColor MarkerTint=FLinearColor::Black;
    int32 MarkerSite=0;
    TWeakObjectPtr<UPointLightComponent> Fill,Wash,Port,Starboard;
    TWeakObjectPtr<UAudioComponent> Voice;
    FVector Ground;
    FTransform OldView,OldSuit;
    float OldFov=0,Elapsed=0,Duration=0,Depth=0;
    FFrontierGait Walk;
    bool Pickup=false,OldEyes=false,WasMoving=false,Clear=false,Staged=false;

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
    bool Stage(AFrontierPilot& Pilot,int32 Map,bool Indoor)
    {
        using namespace FrontierFlight;
        if (Map<1 || Map>int32(UE_ARRAY_COUNT(FrontierLanding::Profiles))) return false;
        const auto& Site=FrontierLanding::Profiles[Map-1];
        FReader In;
        if (!FFileHelper::LoadFileToArray(In.Data,*(FPaths::ProjectContentDir()/TEXT("FrontierData/Kestrel.bin"))) ||
            !In.Fits(8) || In.Next<int32>()!=0x3154534B || In.Next<int32>()!=Count) return false;
        auto* Armor=FrontierRelief::Select(TEXT("Armour"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Pilots/M_Armor.M_Armor")));
        auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        auto* Alloy=FrontierRelief::Select(TEXT("Alloy"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy")));
        auto* Metal=FrontierRelief::Select(TEXT("Vehicle"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_DeckDetail.M_DeckDetail")));
        auto* Stone=FrontierRelief::Select(TEXT("Ground"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_ColonyDetail.M_ColonyDetail")));
        if (!Armor || !Glow) return false;
        if (!Metal) Metal=Armor;
        if (!Stone) Stone=Armor;
        // The off-map stage has its own hull, sky and illumination. No nearby roofs,
        // moving platforms, doors, target volumes or gameplay cameras are altered.
        Ground=Pilot.GetActorLocation()+FVector(0,0,24500);
        int32 Added=0;
        for (int32 J=0;J<Count;++J)
        {
            FShuttleGeometry Shape;
            if (!Shape.Read(In,J<Dock)) return false;
            if (J==Ramp)
            {
                // The original baker changed axes between engines. The
                // symmetrical gate's raised "07" reads backwards from aft.
                for(auto& Pos:Shape.P) Pos.Y=-Pos.Y;
                for(auto& Normal:Shape.N) Normal.Y=-Normal.Y;
                for(int32 I=0;I<Shape.I.Num();I+=3) Swap(Shape.I[I+1],Shape.I[I+2]);
            }
            const int32 Previous=Shape.I.Num();
            FrontierKestrel::TAirframe<FShuttleGeometry> Kit{Shape};
            if (J==Hull) Kit.Hull();
            if (J==Motors) Kit.Turbines();
            if (J==Skids) Kit.Suspension();
            if (J==Ramp) Kit.Ramp();
            Added+=(Shape.I.Num()-Previous)/3;
            if (J>=Dock) Shape.LocalFinish(Map,J==Dock);
            const bool Plating=Alloy && J<Dock;
            auto* Component=Part(Pilot,J<Dock);
            if(J==Guide)
            {
                // Lit runway strips share the already visible bay-light shader.
                // No need to introduce a new lit surface as the hangar opens.
                auto* Strip=UMaterialInstanceDynamic::Create(Glow,Component);
                Strip->SetVectorParameterValue(TEXT("Color"),FLinearColor(.16f,.80f,1.f));
                Shape.Bake(Component,Strip);
            }
            else if(J==Left || J==Right)
            {
                // Both sliding leaves are part of the dock. Reuse its surface
                // and project local wear once, before the doors start moving.
                Shape.Bake(Component,Metal,true);
            }
            else Shape.Bake(Component,Plating?Alloy:J==Dock?Metal:Armor,Plating);
        }
        if (In.Cursor!=In.Data.Num()) return false;
        // Surface facilities have an exterior approach. Orbital docks
        // share the moving celestial layers with gameplay and extraction.
        if (Indoor && Map!=1 && Map!=8)
        {
            FShuttleGeometry Sky;
            Sky.SkyDome(Map); Sky.Bake(Part(Pilot,false),Armor);
        }
        FShuttleGeometry Lamps;
        FrontierKestrel::TAirframe<FShuttleGeometry>{Lamps}.Status();
        BayLights=Part(Pilot,false);
        Interlock=UMaterialInstanceDynamic::Create(Glow,BayLights.Get());
        Interlock->SetVectorParameterValue(TEXT("Color"),FLinearColor(.86f,.21f,.02f));
        Lamps.Bake(BayLights.Get(),Interlock.Get());
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_KESTREL map=%d pickup=%d added_triangles=%d"),
            Map,int32(Pickup),Added+Lamps.I.Num()/3);
        const int32 YardStart=Parts.Num();
        FLandingBatches Yard;
        FrontierLanding::TLanding<FLandingBatches>(Yard,Map).Build();
        if (!Yard.Metal.I.IsEmpty()) Yard.Metal.Bake(Part(Pilot,false),Metal);
        if (!Yard.Stone.I.IsEmpty()) Yard.Stone.Bake(Part(Pilot,false),Stone);
        auto Illuminate=[&](FShuttleGeometry& Geometry,uint32 Tint)
        {
            if (Geometry.I.IsEmpty()) return;
            auto* Surface=Part(Pilot,false);
            auto* Emission=UMaterialInstanceDynamic::Create(Glow,Surface);
            if (FrontierMissions::Voyage(Map) && &Geometry==&Yard.Marker)
            {
                SiteMarker=Emission;
                MarkerTint=SurfaceColor(Tint);
                MarkerSite=Map;
            }
            Emission->SetVectorParameterValue(TEXT("Color"),SurfaceColor(Tint)*.47f);
            Geometry.Bake(Surface,Emission);
        };
        Illuminate(Yard.Strip,Site.Lamp);
        Illuminate(Yard.Marker,Site.Beacon);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_LANDING map=%d triangles=%d batches=%d"),Map,
            (Yard.Metal.I.Num()+Yard.Stone.I.Num()+Yard.Strip.I.Num()+Yard.Marker.I.Num())/3,Parts.Num()-YardStart);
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
        const auto Ambient=FLinearColor(.77f,.82f,.9f)+SurfaceColor(Site.Horizon)*.27f;
        Fill=Light(FVector(-590,180,720),Ambient,2200,20800);
        Port=Light(FVector(-305,-918*FrontierFlight::Side(Map),476),SurfaceColor(Site.Lamp),1790,7200);
        Starboard=Light(FVector(761,994*FrontierFlight::Side(Map),610),SurfaceColor(Site.Beacon),2170,10600);
        Wash=Light(FVector(0,0,90),FLinearColor(1.f,.31f,.07f),710,0);
        auto MakePart=[this,&Pilot](){return Part(Pilot,false);};
        Jets.Stage(MakePart());
        Dust.Stage(Pilot,Map,Indoor,Ground,MakePart);
        return true;
    }
    void Remove()
    {
        Dust.Remove();
        if (Voice.IsValid()) Voice->Stop();
        if (Fill.IsValid()) Fill->DestroyComponent();
        if (Wash.IsValid()) Wash->DestroyComponent();
        if (Port.IsValid()) Port->DestroyComponent();
        if (Starboard.IsValid()) Starboard->DestroyComponent();
        for (const auto& Item:Parts) if (Item.IsValid()) Item->DestroyComponent();
        Parts.Reset();
        SiteMarker.Reset();
    }

    void Pose(const FrontierFlight::FCourse& P,const FTransform& Craft,const FVector& Eye)
    {
        using namespace FrontierFlight;
        const FVector HingeAt(-300,0,92),Seat(-318,0,134),Axle(-214,0,202.5);
        const FQuat Tilt=FRotator(P.Hover()*90,0,0).Quaternion();
        const FQuat Door=FRotator(FMath::RadiansToDegrees(P.Angle()),0,0).Quaternion();
        const FVector Pin=HingeAt+Door.RotateVector(FVector(-13.8,0,152.5));
        const FVector Axis=Pin-Seat;
        const FQuat Jack=FQuat(FVector::RightVector,FMath::Atan2(Axis.X,Axis.Z));
        Parts[Hull]->SetWorldTransform(Craft);
        BayLights->SetWorldTransform(Craft);
        if (SiteMarker.IsValid())
            SiteMarker->SetVectorParameterValue(TEXT("Color"),MarkerTint*FrontierLanding::BeaconPower(MarkerSite,Elapsed));
        if (P.BoardingClear()!=Clear)
        {
            Clear=P.BoardingClear();
            Interlock->SetVectorParameterValue(TEXT("Color"),Clear ?
                FLinearColor(.04f,.78f,.42f):FLinearColor(.86f,.21f,.02f));
        }
        Parts[Motors]->SetWorldTransform(FTransform(Tilt,Axle)*Craft);
        Parts[Skids]->SetWorldTransform(FTransform(FVector(0,0,100*P.Retract()))*Craft);
        Parts[Ramp]->SetWorldTransform(FTransform(Door,HingeAt)*Craft);
        Parts[Sleeves]->SetWorldTransform(FTransform(Jack,Seat)*Craft);
        Parts[Pistons]->SetWorldTransform(FTransform(Jack,Pin)*Craft);
        const float Open=Pickup ? 1.f:Ease(Landing+1.25f,Sealed,Elapsed);
        Parts[Left]->SetWorldLocation(Ground-FVector(0,328*Open,0));
        Parts[Right]->SetWorldLocation(Ground+FVector(0,328*Open,0));
        Parts[Guide]->SetVisibility(Open>0);
        Jets.Pose(P,Craft,Ground,Eye,Elapsed);
        Dust.Pose(P,Craft,Elapsed,Pickup);
        const float Bay=Ease(3.21f,Landing,Elapsed)*(1-Ease(Sealed,Sealed+.36f,Elapsed));
        const float Lift=Pickup?Ease(Sealed+.25f,Sealed+1.6f,Elapsed):0.f;
        Fill->SetWorldLocation(Craft.TransformPosition(FVector(-590+1020*Lift,180-480*Lift,720)));
        if (Bay>0)
        {
            Wash->SetWorldLocation(Ground+FVector(100*P.Walker,-34,100*Floor(P.Walker)+218));
            Wash->SetLightColor(FLinearColor(.44f,.77f,1.f));
            Wash->SetIntensity(Bay*218);
        }
        else
        {
            Wash->SetWorldLocation(Craft.TransformPosition(FVector(-62,0,40)));
            Wash->SetLightColor(FLinearColor(1.f,.31f,.07f));
            Wash->SetIntensity(float(P.Thrust*5300*FrontierJet::Pressure(Elapsed,4)));
        }
    }
};

float AFrontierPilot::RampRise(double OffsetCm) const
{
    const float D=Shared->Shuttle->Depth;
    const float Offset=float(OffsetCm)*.01f*(Shared->Shuttle->Pickup?1.f:-1.f);
    return 100.f*(FrontierFlight::Floor(D+Offset)-FrontierFlight::Floor(D));
}

void AFrontierPilot::BeginFlight(bool Pickup)
{
    if (Shared->Shuttle || !bReady || Shared->Director.Get()!=this ||
        (Pickup ? (!Shared->bFinal || Shared->Departures>0) : Shared->Landings>0)) return;
    // End the scout cloak, titan charge and medic drone at extraction. A cloaked
    // child actor would otherwise stay invisible while the mission clock is held.
    if (Pickup) ClearPower();
#if WITH_DEV_AUTOMATION_TESTS
    // Keep input-only smoke tests on the first playable frame. Traversal QA covers
    // both complete cinematics and still uses the real settlement guard.
    if (bStickProbe || (bMenuProbe && !FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchAudit"))) || (bCheckRun &&
        !FParse::Param(FCommandLine::Get(),TEXT("FrontierTraverse")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("FrontierFlightTest")))) return;
#endif
    if (Pickup) ++Shared->Departures;
    else ++Shared->Landings;
    Shared->Shuttle=MakeShared<FFrontierShuttle>();
    auto& S=*Shared->Shuttle;
    S.Pickup=Pickup;
    S.Duration=FrontierFlight::Duration(Pickup);
    // Both flight phases hold movement and use the same timeline on a
    // simulation-only instance. Only the local view needs Kestrel geometry.
    S.WasMoving=GetCharacterMovement()->IsComponentTickEnabled();
    GetCharacterMovement()->SetComponentTickEnabled(false);
    if (HasMissionView())
    {
        S.Staged=S.Stage(*this,Shared->MapId,Campaign.Maps[Shared->MapId-1].bIndoor);
        if (!S.Staged)
        {
            S.Remove();
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_FLIGHT missing geometry on map %d"),Shared->MapId);
        }
        Pads.Clear();
        Deck.bSuppressFire=true;
    }
    if (S.Staged)
    {
        S.OldView=View->GetRelativeTransform();
        S.OldSuit=Suit->GetRelativeTransform();
        S.OldFov=View->FieldOfView;
        S.OldEyes=bEyes;
        bEyes=false;
        SuitRig.SetView(*this);
        if (!Preferences->bMuted && Preferences->EffectsLevel>0)
            if (const auto* Sound=Audio.Find(TEXT("Arrival")))
                S.Voice=UGameplayStatics::SpawnSound2D(this,Sound->Get(),.0055f*Preferences->EffectsLevel);
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_FLIGHT BEGIN map=%d pickup=%d class=%d view=%d"),
        Shared->MapId,int32(Pickup),RoleIndex,int32(S.Staged));
    if (S.Staged)
    {
        // BeginPlay may precede possession. Present the initial pose without
        // binding this pilot to a different player's controller.
        int32 W=0,H=0;
        if (auto* PC=Cast<APlayerController>(GetController())) PC->GetViewportSize(W,H);
        PresentFlight(0,0,W,H);
    }
}

void AFrontierPilot::Fly(APlayerController* PC,float Seconds)
{
    auto& S=*Shared->Shuttle;
    const bool Pickup=S.Pickup;
    const bool Local=PC && HasMissionView();
    int32 W=0,H=0;
    if (Local) PC->GetViewportSize(W,H);
    const bool Skip=Local && S.Elapsed>.26f && !bCheckRun && FrontierFlight::SkipRequested(*PC,W,H);
    const float Previous=S.Elapsed;
    const float Dt=FMath::Clamp(Seconds,0.f,.0667f);
    S.Elapsed=FMath::Min(S.Duration,Previous+Dt);
    const float T=S.Elapsed;
    if (Local && !Pickup && !Link)
    {
        if (Skip || T>=S.Duration) Shared->WorldFx.PrepareObjects(*this);
        else Shared->WorldFx.StageLanding(*this);
    }
    if (!Skip && T<S.Duration)
    {
        if (Local && S.Staged) PresentFlight(Previous,Dt,W,H);
        return;
    }
    if (S.Staged)
    {
        // Restore a previously attached view even if possession changed mid-flight.
        S.Remove();
        bEyes=S.OldEyes;
        Suit->SetRelativeTransform(S.OldSuit);
        View->SetRelativeTransform(S.OldView);
        View->SetFieldOfView(S.OldFov);
    }
    GetCharacterMovement()->SetComponentTickEnabled(S.WasMoving);
    Shared->Shuttle.Reset();
    if (Local)
    {
        Pads.Clear();
        Deck.bSuppressFire=true;
        FollowFloor(0,W,H);
        SuitRig.Solve(*this,Gait,0,BreathPhase,0,AimPitch,BarrelAngle,PilotGear->Reload,bEyes,false);
        if (Pickup && !bChest) PlayCue(TEXT("Cleared")); // The case has its own sound, synced to the first visible frame.
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_FLIGHT END map=%d pickup=%d skipped=%d elapsed=%.3f view=%d"),
        Shared->MapId,int32(Pickup),int32(Skip),T,int32(Local));
#if WITH_DEV_AUTOMATION_TESTS
    if (Pickup && bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierCombat")))
        FPlatformMisc::RequestExit(false);
#endif
}

void AFrontierPilot::PresentFlight(float Previous,float Dt,int32 W,int32 H)
{
    using namespace FrontierFlight;
    auto& S=*Shared->Shuttle;
    const bool Pickup=S.Pickup;
    const float T=S.Elapsed;
    if (Previous<2.96f && T>=2.96f) PlayCue(TEXT("Gate"));
    if (Pickup && Previous<Sealed && T>=Sealed && !Preferences->bMuted && Preferences->EffectsLevel>0)
    {
        if (S.Voice.IsValid()) S.Voice->Stop();
        if (const auto* Sound=Audio.Find(TEXT("Liftoff")))
            S.Voice=UGameplayStatics::SpawnSound2D(this,Sound->Get(),.0055f*Preferences->EffectsLevel);
    }

    const auto P=Sample(Shared->MapId,Pickup,T);
    const FVector Offset=FVector(P.Forward,P.Right,P.Height)*100.;
    const FTransform Craft(FRotator(P.Pitch,P.Yaw,P.Roll),S.Ground+Offset);
    const auto Shot=FrontierKestrel::Frame(Shared->MapId,Pickup,T,P);
    const FVector Eye(Shot.Eye.X,Shot.Eye.Y,Shot.Eye.Z);
    S.Pose(P,Craft,Eye);
    S.Depth=P.Walker;
    const float Z=Floor(P.Walker);
    const FVector FootAt(100*P.Walker,0,100*Z);
    const bool Onboard=(!Pickup && T<Landing) || (Pickup && T>=Sealed);
    const FVector Hero=Onboard?Craft.TransformPosition(FootAt):S.Ground+FootAt;
    const FQuat Towards=FRotator(0,(Pickup?0:180)+P.Look,0).Quaternion();
    Suit->SetWorldLocationAndRotation(Hero,Onboard?Craft.GetRotation()*Towards:Towards);
    const float PrevDepth=Sample(Shared->MapId,Pickup,Previous).Walker;
    const float DX=100*(P.Walker-PrevDepth),DZ=100*(Z-Floor(PrevDepth));
    const float Speed=Dt>0 ? FMath::Sqrt(DX*DX+DZ*DZ)/Dt:0.f;
    const float PrevPhase=S.Walk.Phase;
    S.Walk.Advance(Dt,Speed,0,Speed,690,0,true,false,RoleIndex>=4,0);
    // Follow actual heel strikes, including the longer stride of heavy rigs.
    if (PrevPhase<.5f && S.Walk.Phase>=.5f) PlayCue(TEXT("Metal0"));
    if (PrevPhase>S.Walk.Phase) PlayCue(TEXT("Metal1"));
    S.Walk.Landing=P.Brace;
    S.Walk.Impact=.76f;
    SuitRig.Solve(*this,S.Walk,Dt,BreathPhase+T,0,P.Carry,BarrelAngle,0,false,false);

    const FVector Target(Shot.Target.X,Shot.Target.Y,Shot.Target.Z);
    const float Vertical=Shot.Vertical;
    View->SetWorldLocationAndRotation(S.Ground+Eye,(Target-Eye).Rotation());
    UpdateCeiling(!Campaign.Maps[Shared->MapId-1].bIndoor);
    const float Aspect=(W>0 && H>0)?float(W)/H:16.f/9.f;
    View->SetFieldOfView(FMath::Clamp(2.f*FMath::RadiansToDegrees(
        FMath::Atan(FMath::Max(1.38f,Aspect)*FMath::Tan(FMath::DegreesToRadians(Vertical*.5f)))),42.f,123.f));
#if WITH_DEV_AUTOMATION_TESTS
    if (bCheckRun && Dt>0) InspectFlight(Pickup,T,S.Duration);
    if (bCheckRun && Previous<2.35f && T>=2.35f && FParse::Param(FCommandLine::Get(),TEXT("FrontierVisual")))
    {
        const FString Name=FString::Printf(TEXT("Map%d-%sWash.png"),Shared->MapId,Pickup?TEXT("Pickup"):TEXT("Drop"));
        FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/Name,false,false);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_VIEW %s"),*Name);
    }
#endif
}

void AFrontierHUD::DrawFlight(const AFrontierPilot& Pilot)
{
    using namespace FrontierFlight;
    const auto& S=*Pilot.Shared->Shuttle;
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float Scale=FMath::Min(W/1280.f,H/720.f);
    if (Scale<=0) return;
    const auto& Map=Pilot.Campaign.Maps[Pilot.Shared->MapId-1];
    const bool En=Pilot.Preferences->bEnglish;
    const float T=S.Elapsed;
    const TCHAR* Phase=T<(S.Pickup?3.2f:Landing) ?
        (S.Pickup?(En?TEXT("SHUTTLE INBOUND"):TEXT("PROM W DRODZE")):(En?TEXT("LANDING"):TEXT("LĄDOWANIE"))):
        (S.Pickup?(T<Sealed?(En?TEXT("BOARDING"):TEXT("WEJŚCIE NA POKŁAD")):(En?TEXT("LIFTOFF"):TEXT("ODLOT"))):
                  (En?TEXT("DEPLOYMENT"):TEXT("DESANT")));
    const FString Location=FString::Printf(TEXT("%02d   /   %s"),Pilot.Shared->MapId,*(En?Map.NameEN:Map.Name).ToUpper());
    const FLinearColor Ink(.003f,.009f,.018f,.9f),Cyan(.12f,.85f,.97f);
    DrawRect(Ink,0,0,W,24*Scale);
    DrawRect(Ink,0,H-90*Scale,W,90*Scale);
    DrawRect(Cyan,34*Scale,H-70*Scale,3*Scale,50*Scale);
    UFont* Font=FrontierDeck::CaptionFont();
    const float TextScale=FrontierDeck::CaptionScale(Font,Scale);
    DrawText(Location,Cyan,51*Scale,H-74*Scale,Font,1.08f*TextScale);
    DrawText(FString::Printf(TEXT("KESTREL 07   /   %s"),Phase),FLinearColor::White,
        51*Scale,H-48*Scale,Font,1.26f*TextScale);
    DrawRect(FLinearColor(.025f,.075f,.103f),W-210*Scale,H-70*Scale,182*Scale,48*Scale);
    DrawText(En?TEXT("SKIP    [ENTER]"):TEXT("POMIŃ    [ENTER]"),FLinearColor::White,
        W-191*Scale,H-57*Scale,Font,1.08f*TextScale);
    DrawRect(Cyan,0,H-3*Scale,W*(T/S.Duration),3*Scale);
    const float Fade=Sample(Pilot.Shared->MapId,S.Pickup,T).Fade;
    if (Fade>0) DrawRect(FLinearColor(0,0,0,Fade),0,0,W,H);
}
