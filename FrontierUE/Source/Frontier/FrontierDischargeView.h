#pragma once

#include "FrontierDischarge.h"
#include "FrontierArms.h"
#include "FrontierFrustum.h"
#include "FrontierMobile.h"
#include "FrontierRigMesh.h"
#include "Components/PointLightComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace FrontierDischarge
{
    // One procedural section for all the drifting vapour. It uses the game's
    // existing unlit cutout (inverse alpha). The atlas is a linear opacity
    // field with sixteen fade levels, not a series of captured game frames.
    struct FFume
    {
        FVector Origin, Drift;
        float Age, Life, Spread, Spin;
    };

    struct FClouds
    {
        TWeakObjectPtr<UProceduralMeshComponent> Sheet;
        TArray<FVector> P;
        TArray<FVector2D> UV;
        TArray<FFume,TInlineAllocator<10>> Fumes;
        int32 Capacity=0;
        static constexpr int32 Tile=32, Size=Tile*4;

        static UTexture2D* Density()
        {
            static TWeakObjectPtr<UTexture2D> Cached;
            if(Cached.IsValid())return Cached.Get();
            TArray64<uint8> Texels;
            Texels.SetNumUninitialized(Size*Size*4);
            for(int32 Y=0;Y<Tile;++Y)
            for(int32 X=0;X<Tile;++X)
            {
                const float U=(X+.5f)*2.f/Tile-1.f,V=(Y+.5f)*2.f/Tile-1.f;
                const float Edge=FrontierReaction::Smooth(1.f-(U*U+V*V)*1.12f);
                const float Eddy=.61f+.17f*FMath::Sin(U*11.f+V*6.f)+.13f*FMath::Sin(V*16.f-U*5.f)
                    +.07f*FMath::Cos(U*26.f+V*13.f);
                for(int32 Level=0;Level<16;++Level)
                {
                    uint8* Pixel=Texels.GetData()+4*(X+Tile*(Level%4)+Size*(Y+Tile*(Level/4)));
                    Pixel[0]=29; Pixel[1]=26; Pixel[2]=24;
                    Pixel[3]=255-uint8(123.f*Eddy*Edge*(15-Level)/15.f);
                }
            }
            auto* Texture=UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8,NAME_None,Texels);
            if(!Texture)return nullptr;
            Texture->SRGB=false;
            Texture->Filter=TF_Bilinear;
            Texture->UpdateResource();
            Cached=Texture;
            return Texture;
        }
        void Init(AActor& Owner,bool Mobile)
        {
            auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Roster.M_Roster"));
            if(!Material)return;
            auto* Mask=Density();
            if(!Mask)return;
            auto* Part=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCastShadow(false);
            auto* Vapor=UMaterialInstanceDynamic::Create(Material,Part);
            Vapor->SetTextureParameterValue(TEXT("Operator"),Mask);
            Part->SetMaterial(0,Vapor);
            Resize(*Part,Mobile);
            Part->SetVisibility(false);
            Part->RegisterComponent();
            Sheet=Part;
        }
        void Resize(UProceduralMeshComponent& Part,bool Mobile)
        {
            Capacity=CloudLimit(3,Mobile);
            while(Fumes.Num()>Capacity) Fumes.Pop(EAllowShrinking::No);
            P.Init(FVector::ZeroVector,Capacity*4);
            UV.Init(FVector2D::ZeroVector,Capacity*4);
            TArray<int32> Faces;
            for(int32 I=0;I<Capacity*4;I+=4)
                Faces.Append({I,I+1,I+2,I,I+2,I+3});
            Part.CreateMeshSection(0,P,Faces,{},UV,{},{},false);
        }
        void Advance(float Dt,int32 Quality,bool Mobile)
        {
            for(int32 I=Fumes.Num()-1;I>=0;--I)
            {
                auto& F=Fumes[I];
                F.Age+=Dt;
                if(F.Age>=F.Life || I>=CloudLimit(Quality,Mobile))
                    Fumes.RemoveAtSwap(I,1,EAllowShrinking::No);
            }
        }
        void Add(FFume Puff,int32 Limit)
        {
            if(!Sheet.IsValid())return;
            if(Fumes.Num()>=FMath::Min(Capacity,Limit))
            {
                int32 Oldest=0;
                for(int32 I=1;I<Fumes.Num();++I)
                    if(Fumes[I].Age>Fumes[Oldest].Age)Oldest=I;
                Fumes.RemoveAtSwap(Oldest,1,EAllowShrinking::No);
            }
            Fumes.Add(Puff);
        }
        void Draw(const FFrontierFrustum& Camera)
        {
            auto* Part=Sheet.Get();
            if(!Part)return;
            int32 Next=0;
            const FQuat Face=Camera.View.GetRotation();
            for(const auto& Puff:Fumes)
            {
                const double T=Puff.Age/Puff.Life;
                const FVector At=Puff.Origin+Puff.Drift*(T*(2.-T))+FVector(0,0,43.*T*T);
                if(T<.032 || FVector::DotProduct(Face.GetAxisX(),At-Camera.View.GetLocation())<36.)continue;
                const double Radius=Puff.Spread*(.4+T);
                const double Roll=T*Puff.Spin;
                const double S=FMath::Sin(Roll),C=FMath::Cos(Roll);
                const FVector R=(Face.GetAxisY()*C+Face.GetAxisZ()*S)*Radius;
                const FVector U=(Face.GetAxisZ()*C-Face.GetAxisY()*S)*Radius;
                const int32 Frame=FMath::Clamp(int32(16*T),0,15);
                const FVector2D Base((Frame%4)*.25,(Frame/4)*.25);
                P[Next]=At-R-U; UV[Next++]=Base;
                P[Next]=At+R-U; UV[Next++]=Base+FVector2D(.25,0);
                P[Next]=At+R+U; UV[Next++]=Base+FVector2D(.25,.25);
                P[Next]=At-R+U; UV[Next++]=Base+FVector2D(0,.25);
            }
            if(Part->IsVisible()!=(Next>0))Part->SetVisibility(Next>0);
            if(!Next)return;
            for(int32 I=Next;I<P.Num();++I)P[I]=P[0];
            Part->UpdateMeshSection(0,P,{},UV,{},{});
        }
    };

    struct FCase
    {
        FVector Origin, Side;
        double Ground, Lift, Age, Life, SpinRate, Roll;
    };

    struct FJets
    {
        TArray<FTransform>& Flame;
        TArray<FTransform>& Plasma;
        void Line(bool Blue,const FVector& A,const FVector& B,double Width) const
        {
            const FVector Dir=B-A;
            const double Length=Dir.Size();
            if(Width>.13 && Length>.6)
                (Blue?Plasma:Flame).Emplace(Dir.Rotation().Quaternion(),(A+B)*.5,
                    FVector(Length,Width,Width)*.01);
        }
    };

    // Cosmetic offsets only. A spinning barrel must never move the aim ray.
    struct FOutlet
    {
        FVector Offset=FVector::ZeroVector, Side=FVector::ZeroVector;
        double Reach=1., Width=1.;
    };

    inline FOutlet ModelOutlet(const FrontierArsenal::FDesign* Model,const FQuat& Gun,float BarrelAngle)
    {
        FOutlet Result;
        if(!Model)return Result;
        const auto Part=FrontierArms::PatternFor(Model->Kind,Model->Style);
        if(Model->Kind==5 && Part.front>0)
        {
            // Same angle as Pose[Rotor]. Choose the tube nearest the upper
            // firing position, including when a low frame rate skips a port.
            const int32 Index=FMath::RoundToInt(-BarrelAngle*Part.front/360.f);
            const auto Port=FrontierArms::RotorPort(Index,Part.front);
            Result.Offset=Gun.RotateVector(FRotator(0,0,BarrelAngle).RotateVector(FVector(0,Port.y,Port.z)));
        }
        else if(Model->Kind<=4)
        {
            if(Part.brake==2)
            {
                Result.Side=Gun.GetAxisY();
                Result.Reach=.74;
            }
            else if(Part.brake==3)
            {
                Result.Reach=.88;
                Result.Width=.81;
            }
            else if(Part.brake==1)Result.Width=1.09;
        }
        return Result;
    }

    // Both local and replicated poses use the same short gas jet. The thin
    // end of the instanced mesh is A. Keep the wide end at the pressure peak.
    inline void MuzzleBurst(const FJets& Jets,const FProfile& Shape,const FVector& Origin,
        const FVector& Bore,float Flame,float Roll,bool FirstPerson,int32 Vents,const FOutlet& Outlet={})
    {
        if(Flame<=0.f || Bore.IsNearlyZero())return;
        const bool Blue=Shape.Cold();
        const double Reach=Outlet.Reach*Flame*Shape.Flash*(FirstPerson?.73:1.)*(1.+.11*Roll);
        const double Width=Outlet.Width*Flame*Shape.Radius*(FirstPerson?.64:1.);
        const FVector Core=Origin+Bore*(Reach*.22);
        Jets.Line(Blue,Origin,Core,Width);
        Jets.Line(Blue,Origin+Bore*Reach,Core,Width);
        if(Blue || Vents<1)return;
        if(!Outlet.Side.IsNearlyZero())
        {
            // Slots on the sides of the rectangular cage, just behind the tip.
            for(double Sign:{-1.,1.})
            {
                const FVector Side=Outlet.Side*Sign;
                const FVector Slot=Origin-Bore*2.7+Side*2.;
                Jets.Line(false,Slot+Side*(Width*1.35)+Bore*(Reach*.18),Slot,Width*.48);
            }
            return;
        }
        const FQuat Angle=Bore.Rotation().Quaternion();
        for(int32 I=0;I<Vents;++I)
        {
            const double A=Roll+I*2.*PI/Vents;
            const FVector Side=Angle.GetAxisY()*FMath::Cos(A)+Angle.GetAxisZ()*FMath::Sin(A);
            const FVector Tip=Origin+Bore*Reach*(.36+.08*((3*I)%5))+Side*Width*(1.12+.18*FMath::Sin(3.*A));
            Jets.Line(false,Tip,Core,Width*.37);
        }
    }

    struct FStage
    {
        FTriggers Triggers;
        FOutlet Outlet;
        bool Mobile=false; // Reduced FX profile, also used by the automation probe.
        int32 Role=0, Detail=0;
        FClouds Clouds;
        TArray<FCase,TInlineAllocator<18>> Brass;
        FRandomStream Stream{0x439A372};
        TWeakObjectPtr<UPointLightComponent> Light;
        FVector Origin=FVector::ZeroVector, Bore=FVector::ForwardVector, Base=FVector::ZeroVector;
        float Age=1.f,Cast=1.f,Roll=0.f;
        bool Lit=false;

        // A mission can change role in the staging zone. Reuse the same
        // light and cloud sheet, changing only the current casing geometry.
        UStaticMesh* Init(AActor& Owner,int32 Pilot,int32 Rounds,UMaterialInterface* Material,bool Reduced)
        {
            Mobile=Reduced;
            Role=Pilot;
            Triggers.Rounds=Rounds;
            if(!Mobile && !Light.IsValid())
            {
                auto* Lamp=NewObject<UPointLightComponent>(&Owner,NAME_None,RF_Transient);
                Lamp->SetMobility(EComponentMobility::Movable);
                Lamp->SetIntensityUnits(ELightUnits::Candelas);
                Lamp->SetIntensity(0.f);
                Lamp->SetCastShadows(false);
                Lamp->RegisterComponent();
                Light=Lamp;
            }
            if(auto* Lamp=Light.Get())
            {
                if(Mobile && Lit){Lamp->SetIntensity(0.f);Lit=false;}
                Lamp->SetLightColor(Gear(Role).Cold()?FLinearColor(.07f,.5f,1.f):FLinearColor(1.f,.51f,.19f));
                Lamp->SetAttenuationRadius(Role==5?310.f:216.f);
            }
            if(auto* Sheet=Clouds.Sheet.Get())
            {
                if(Clouds.Capacity!=CloudLimit(3,Mobile))Clouds.Resize(*Sheet,Mobile);
            }
            if(!Gear(Pilot).Eject)return nullptr;
            if(!Clouds.Sheet.IsValid())Clouds.Init(Owner,Mobile);
            FrontierRigMesh::FBuilder Case;
            const int32 Steps=Mobile?6:10;
            const uint32 Body=Pilot==5?0xB6331B:0xBD8B40;
            Case.Tube({-50,0,0},{-43,0,0},55,55,0xF5CE80,Steps);
            Case.Tube({-43,0,0},{-23,0,0},46,50,0xDBA352,Steps);
            Case.Tube({-23,0,0},{44,0,0},50,48,Body,Steps);
            Case.Tube({44,0,0},{50,0,0},48,43,Body,Steps);
            Case.Tube({50,0,0},{50.25,0,0},34,34,0x271A10,Steps);
            if(!Mobile) Case.Tube({-50.01,0,0},{-51,0,0},16,16,0x78542A,8);
            Case.FitEquipmentUVs();
            return Case.Bake(Material);
        }
        void Reset(int32 Rounds)
        {
            Triggers={Rounds,false};
            Age=Cast=1.f;
            Brass.Reset();
            Clouds.Fumes.Reset();
        }
        void Advance(float Dt,int32 Quality)
        {
            Detail=Quality;
            Age=FMath::Min(Age+Dt,1.f);
            Cast=FMath::Min(Cast+Dt,1.f);
            for(int32 I=Brass.Num()-1;I>=0;--I)
            {
                auto& B=Brass[I];
                B.Age+=Dt;
                if(B.Age>=B.Life || I>=CaseLimit(Quality,Mobile))
                    Brass.RemoveAtSwap(I,1,EAllowShrinking::No);
            }
            Clouds.Advance(Dt,Quality,Mobile);
        }
        void Discharge(int32 Count,const FVector& Muzzle,const FVector& Ray,const FVector& Port,
            const FVector& Inertia,double Ground)
        {
            if(Count<1)return;
            Origin=Muzzle;
            Bore=Ray.GetSafeNormal();
            Age=0.f;
            Roll=float(Stream.FRandRange(-1.5f,1.5f));
            const auto Shape=Gear(Role);
            if(!Shape.Eject)return;
            const FVector Side=Bore.Rotation().Quaternion().GetAxisY();
            for(int32 N=0;N<Count;++N)
            {
                if(Brass.Num()>=CaseLimit(Detail,Mobile))
                {
                    int32 Oldest=0;
                    for(int32 I=1;I<Brass.Num();++I)
                        if(Brass[I].Age>Brass[Oldest].Age)Oldest=I;
                    Brass.RemoveAtSwap(Oldest,1,EAllowShrinking::No);
                }
                const FVector Drift=Side*Stream.FRandRange(166.f,258.f)
                    -Bore*Stream.FRandRange(22.f,84.f)+Inertia*.27;
                Brass.Add(FCase{Port,FVector(Drift.X,Drift.Y,0),Ground+.52*Shape.Width,
                    double(Stream.FRandRange(83.f,164.f)),0.,Mobile?1.32:2.24,
                    double(Stream.FRandRange(18.f,34.f)),double(Stream.FRandRange(-2.f,2.f))});
            }
            const int32 Vents=Mobile || Detail<2?1:Role==5?3:2;
            for(int32 I=0;I<Vents;++I)
            {
                const FVector Drift=Bore*(14.+I*8.)+Side*Stream.FRandRange(-13.f,15.f)+FVector(0,0,9.+I*4.);
                Clouds.Add({Origin+Bore*(8.+I*7.),Drift,0.f,.39f+.082f*I,Shape.Radius*1.95f,
                    float(Stream.FRandRange(-2.f,2.f))},CloudLimit(Detail,Mobile));
            }
        }
        void Flash(const FJets& Jets,bool FirstPerson)
        {
            const auto Shape=Gear(Role);
            const float Flame=1.f-FrontierReaction::Smooth(Age/Shape.FlashLife());
            if(auto* Lamp=Light.Get())
            {
                if(!Mobile && Detail>=2 && Flame>0.f)
                {
                    Lamp->SetWorldLocation(Origin+Bore*7.);
                    // Keep the operator readable above reflective ice and pale decking.
                    Lamp->SetIntensity(Flame*(Role==5?24.f:15.f)*(FirstPerson?.55f:1.f));
                    Lit=true;
                }
                else if(Lit){Lamp->SetIntensity(0.f);Lit=false;}
            }
            MuzzleBurst(Jets,Shape,Origin,Bore,Flame,Roll,FirstPerson,Mobile?2:3+Detail,Outlet);
        }
        void Ejected(TArray<FTransform>& Instances,const FFrontierFrustum& Camera)
        {
            const FProfile Shape=Gear(Role);
            for(const auto& B:Brass)
            {
                const auto Arc=Flight(B.Origin.Z-B.Ground,B.Lift,B.Age);
                const FVector At=B.Origin+B.Side*Arc.Drift+FVector(0,0,B.Ground-B.Origin.Z+Arc.Height);
                if(Camera.Outside(At))continue;
                const double Angular=Arc.Rotation*B.SpinRate+B.Roll;
                const double Tilt=FMath::Min(1.,Arc.Height/(.52*Shape.Length));
                const auto Spin=FRotator(74.*FMath::Sin(Angular)*Tilt,Angular*34.,Angular*68.).Quaternion();
                const double Scale=.01*Fade(float(B.Age),float(B.Life));
                Instances.Emplace(Spin,At,FVector(Shape.Length,Shape.Width,Shape.Width)*Scale);
            }
        }
        void Activate(const FJets& Jets,const FVector& Feet,const FVector& Heading,bool FirstPerson) const
        {
            if(Cast>=.68f)return;
            const float Peak=Gear(Role).Peak;
            const double Strength=Pulse(Cast,Peak);
            if(Strength<=.032)return;
            const double T=FMath::Min(1.,double(Cast)/(Peak+.32));
            const double Width=Strength*(FirstPerson?2.45:4.7);
            const FVector Ahead=Heading.GetSafeNormal2D();
            const FVector Lateral=FVector::CrossProduct(FVector::UpVector,Ahead);
            const FVector Up=FVector::UpVector;
            const int32 N=Mobile?8:12;
            auto Polar=[&](double A){return Ahead*FMath::Cos(A)+Lateral*FMath::Sin(A);};
            // Each gesture is keyed to the cast animation. Keep the centre
            // of the first-person sight line free of opaque geometry.
            switch(Role)
            {
            case 0: // Dissolving scan bands stay at the last visible location.
                for(int32 I=0;I<N;++I)
                {
                    const double A=2.*PI*I/N+Cast*3.;
                    const FVector Root=Base+Up*((FirstPerson?125.:195.)*T+4.);
                    const double Radius=59.-T*27.;
                    Jets.Line(true,Root+Polar(A)*Radius,Root+Polar(A+4.3/N)*Radius,Width*.62);
                }
                break;
            case 1: // Forward accelerators, three staggered chevrons.
                for(int32 I=0;I<3;++I)
                {
                    const FVector Nose=Feet+Ahead*(112.+72.*T-I*47.)+Up*(8.+I*3.);
                    for(double Side:{-1.,1.})
                        Jets.Line(false,Nose-Ahead*37.+Lateral*Side*42.,Nose,Width*1.65);
                }
                break;
            case 2: // Field anchored at the point of activation.
                for(int32 I=0;I<(Mobile?4:6);++I)
                {
                    const double A=2.*PI*I/(Mobile?4.:6.);
                    const FVector Centre=Base+Polar(A)*(74.+92.*T)+Up*(20.+76.*T);
                    const FVector Arm=Polar(A+PI*.5)*14.;
                    Jets.Line(true,Centre-Arm,Centre+Arm,Width*1.6);
                    Jets.Line(true,Centre-Up*14.,Centre+Up*14.,Width*1.6);
                }
                break;
            case 3: // Drone boot sequence. A cage of rising hexagonal cells.
                for(int32 I=0;I<6;++I)
                {
                    const double A=I*PI/3.+T*.52;
                    const FVector Point=Feet+Polar(A)*91.+Up*(10.+T*86.);
                    Jets.Line(true,Point,Point+Up*(24.+32.*Strength),Width);
                    Jets.Line(true,Point,Feet+Polar(A+PI/3.)*91.+Up*(10.+T*86.),Width);
                }
                break;
            case 4: // Twin ram exhausts. Follow the moving charge.
                for(double Side:{-1.,1.})
                for(int32 I=0;I<(Mobile?3:5);++I)
                {
                    const FVector At=Feet+Lateral*Side*(31.+8.*I)+Up*(13.+I*7.);
                    Jets.Line(false,At-Ahead*(95.+64.*Strength-13.*I),At,Width*1.72);
                }
                break;
            case 5: // Blast shutters open forward from the breacher's chest.
                for(int32 I=0;I<=N;++I)
                {
                    const double A=(double(I)/N-.5)*2.65;
                    const FVector At=Feet+Polar(A)*(62.+116.*T)+Up*14.;
                    const double Rise=(FirstPerson?71.:101.)*(1.-FMath::Abs(A)*.31);
                    Jets.Line(false,At+Up*Rise,At,Width*1.41);
                    if(I<N)Jets.Line(false,At,Feet+Polar(A+2.65/N)*(62.+116.*T)+Up*14.,Width);
                }
                break;
            default: break;
            }
        }
    };
}
