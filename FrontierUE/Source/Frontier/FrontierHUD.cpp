#include "FrontierGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const FLinearColor Signal(.09f,1.f,.72f);
    const FLinearColor Danger(1.f,.21f,.06f);
    const FLinearColor Paper(.90f,.93f,.99f);
    const FLinearColor Panel(.009f,.018f,.035f,.88f);
    FVector Yard(float X, float Z) { return FVector(100.f*Z,100.f*X,14); }
}

void AFrontierHUD::GroundLine(const FVector& A, const FVector& B, FLinearColor Color, float Thickness)
{
    const FVector From = Project(A), To = Project(B);
    if (From.Z > 0 && To.Z > 0)
        DrawLine(From.X,From.Y,To.X,To.Y,Color,Thickness);
}

void AFrontierHUD::Arc(FVector Center, double Radius, double Start, double Sweep, FLinearColor Color)
{
    FVector Last = Center + Radius * FVector(FMath::Cos(Start),FMath::Sin(Start),0);
    for (int32 I=1; I<=36; ++I)
    {
        const double Angle = Start + Sweep*I/36;
        FVector Next = Center + Radius * FVector(FMath::Cos(Angle),FMath::Sin(Angle),0);
        GroundLine(Last,Next,Color);
        Last = Next;
    }
}

void AFrontierHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* P = Cast<AFrontierPilot>(GetOwningPawn());
    if (!P || !Canvas || !GEngine) return;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float Scale = FMath::Clamp(FMath::Min(W/1280.f,H/720.f),.60f,2.4f);
    auto Label = [&](const FString& Text, float X, float Y, FLinearColor Color, float Zoom = 1.f)
    {
        DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), Scale*Zoom, false);
    };
    if (!P->bReady)
    {
        Label(P->LoadError,20,20,Danger);
        return;
    }
    const auto& Data = P->Campaign;
    const auto& Duel = P->Duel;
    const auto& Kit = Data.Classes[P->RoleIndex];
    const auto& Arena = Data.Maps[15];
    const int32 Sector = FMath::Clamp(int32(P->Feet().X/5000),0,Arena.Sectors.Num()-1);
    const bool bJobs = Data.Jobs.IsValidIndex(P->JobIndex);
    const FVector Target = bJobs ? Data.Jobs[P->JobIndex].Point : Duel.HP <= 0 ? Data.Exit :
        (P->bCheckpoint ? P->BossPosition() : Data.Gate + FVector(350,0,0));
    const float Distance = FVector::Dist(Target,P->Feet())*.01;
    FString Order = bJobs ? Data.Jobs[P->JobIndex].Label : Duel.HP <= 0 ? TEXT("Dotrzyj do ewakuacji") :
        (P->bCheckpoint ? FString::Printf(TEXT("Komendant    /    faza %d"), Duel.Phase) : TEXT("Przejdź przez bramę"));
    if (bJobs && P->Hold > 0) Order += FString::Printf(TEXT("    %.1f s"),Data.Jobs[P->JobIndex].Hold-P->Hold);
    if (P->Hurt > 0) DrawRect(FLinearColor(1,0,0,.42f*P->Hurt),0,0,W,H);
    if (P->Flash > 0) GroundLine(P->GetActorLocation()+FVector(0,0,25),P->ShotEnd,Signal,3);
    const FLinearColor Alert = Duel.Transition > 0 ? (Duel.Phase == 2 ? Signal : FLinearColor(1,.1f,.85f)) : Danger;
    for (int32 I = 0; I < Duel.TellCount; ++I)
    {
        const auto& T = Duel.Tells[I];
        const FVector A = Yard(T.X,T.Z), B = Yard(T.EndX,T.EndZ);
        const double Radius = T.Radius * 100;
        if (T.Kind == FFrontierDuel::Circle) Arc(A,Radius,0,2*PI,Alert);
        else if (T.Kind == FFrontierDuel::Lane)
        {
            const FVector Side = FVector::CrossProduct((B-A).GetSafeNormal(),FVector::UpVector)*Radius;
            GroundLine(A+Side,B+Side,Alert);
            GroundLine(A-Side,B-Side,Alert);
            GroundLine(B-Side,B+Side,Alert);
        }
        else
        {
            const double Axis = FMath::Atan2(B.Y-A.Y,B.X-A.X);
            const double Half = FMath::DegreesToRadians(T.HalfAngle);
            Arc(A,Radius,Axis-Half,2*Half,Alert);
            for (double Angle : {Axis-Half,Axis+Half})
                GroundLine(A,A+Radius*FVector(FMath::Cos(Angle),FMath::Sin(Angle),0),Alert);
        }
    }
    for (int32 I=0; I<Duel.ShotCount; ++I)
    {
        const auto& S = Duel.Shots[I];
        Arc(Yard(S.X,S.Z)+FVector(0,0,80),S.Radius*100,0,2*PI,Danger);
    }
    const FVector Relative = P->GetActorTransform().InverseTransformPosition(Target);
    const FVector2D Dir = FVector2D(Relative.Y,-Relative.X).GetSafeNormal();
    const FVector2D Tip(W*.5 + 100*Scale*Dir.X,H*.5 + 100*Scale*Dir.Y);
    for (int32 Sign : {-1,1})
        DrawLine(Tip.X,Tip.Y,Tip.X+Scale*(-12*Dir.X+Sign*7*Dir.Y),Tip.Y+Scale*(-12*Dir.Y-Sign*7*Dir.X),Signal,3);

    DrawRect(Panel,0,0,W,84*Scale);
    DrawRect(Signal,0,0,5*Scale,84*Scale);
    Label(FString::Printf(TEXT("16    %s    /    %02d    %s"),*Arena.Name,Sector+1,*Arena.Sectors[Sector]),20*Scale,11*Scale,Paper,1.08f);
    Label(FString::Printf(TEXT("%s    ·    %.0f m"),*Order,Distance),20*Scale,43*Scale,Signal,1.24f);
    Label(FString::Printf(TEXT("%s   /   %s   %d"),*Kit.Name,*Kit.Weapon,P->Ammo),W-380*Scale,11*Scale,Paper);
    Label(P->Reload>0 ? TEXT("Przeładowanie") : FString::Printf(TEXT("Zgony  %d    /    Unik  %.1f"),P->Deaths,FMath::Max(0.f,P->Recovery)),W-380*Scale,44*Scale,Signal);
    if (P->Life <= 0 || P->bCleared)
    {
        DrawRect(Panel,0,H*.39f,W,H*.22f);
        Label(P->bCleared ? (P->bChest ? TEXT("Ewakuacja udana   /   Skrzynka") : TEXT("Ewakuacja udana")) :
              TEXT("Poległeś"),W*.32f,H*.43f,P->bCleared ? Signal : Danger,1.6f);
        Label(TEXT("R   /   Dotknij, aby ponowić"),W*.32f,H*.52f,Paper);
        return;
    }
#if PLATFORM_ANDROID || PLATFORM_IOS
    Label(TEXT("Zamień"),W-94*Scale,64*Scale,Signal);
    Label(P->bSwap ? TEXT("Obrót / ogień") : TEXT("Ruch"),W*.12f,H*.76f,Paper);
    Label(P->bSwap ? TEXT("Ruch") : TEXT("Obrót / ogień"),W*.80f,H*.76f,Paper);
    Label(TEXT("Skok"),W*.42f,H*.8f,Paper);
    Label(TEXT("Unik"),W*.53f,H*.8f,Paper);
#else
    DrawRect(Panel,0,H-46*Scale,W,46*Scale);
    const bool bStart = P->JobIndex == 0 && P->Feet().X < Data.Spawn.X+600;
    Label(bStart ? TEXT("Klasa przy starcie    1  Zwiadowca     2  Szturmowiec     3  Medyk     4  Technik     5  Tytan") :
         TEXT("WASD   ruch       Q / E   obrót       Spacja   ogień       F   skok       Shift   unik"),
         20*Scale,H-34*Scale,Paper,1.1f);
#endif
}
