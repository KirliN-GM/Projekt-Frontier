#pragma once

#include "CoreMinimal.h"
#include "FrontierReaction.h"

// All feedback is local to this sortie. It never writes to the controller,
// combat state, random encounter stream or saved profile.
namespace FrontierCombatFX
{
    struct FBearing
    {
        FVector2D Axis=FVector2D::ZeroVector;
        float Age=1.f, Force=0;
        static constexpr float Duration=.88f;
        bool Active() const { return Age<Duration; }
        float Alpha() const { return 1.f-FrontierReaction::Smooth((Age-.12f)/(Duration-.12f)); }
        FVector2D Screen(const FVector& Right) const
        {
            // Orthogonal horizontal basis from the current camera, including
            // the small yaw offset of the over-the-shoulder view. Camera pitch
            // cannot reverse the indication for a source behind the player.
            return {Axis.X*Right.X+Axis.Y*Right.Y,Axis.Y*Right.X-Axis.X*Right.Y};
        }
    };

    struct FIndicators
    {
        FBearing Arcs[4];
        float Underfoot=1.f;
        void Hit(const FVector& Delta,float Damage)
        {
            if(!(Damage>0.f))return;
            if(Delta.SizeSquared2D()<16.*16.) { Underfoot=0.f; return; }
            const FVector2D Unit=FVector2D(Delta.X,Delta.Y).GetSafeNormal();
            FBearing* Slot=Arcs;
            for(auto& B:Arcs)
            {
                // Repeated bullets on the same bearing refresh a single arc.
                if(B.Active() && FVector2D::DotProduct(B.Axis,Unit)>.91) { Slot=&B; break; }
                if(B.Age>Slot->Age)Slot=&B;
            }
            *Slot=FBearing{Unit,0.f,FrontierReaction::Unit(Damage/35.f)};
        }
        void Advance(float Dt)
        {
            for(auto& B:Arcs)if(B.Active())B.Age+=Dt;
            if(Underfoot<.54f)Underfoot+=Dt;
        }
    };

    enum class EConfirm : uint8 { Impact, Plate, Breach, Defeat };
    struct FContact
    {
        FVector Point=FVector::ZeroVector;
        EConfirm Kind=EConfirm::Impact;
        float Age=1.f;
        float Duration() const { return Kind==EConfirm::Defeat?.40f:Kind==EConfirm::Breach?.30f:.16f; }
        void Register(const FVector& At,EConfirm Type)
        {
            if(Kind>Type && Age<.14f)return;
            Point=At;
            Kind=Type;
            Age=0;
        }
    };

    enum class EWave : uint8 { Breach, Defeat, Blast };
    struct FWave
    {
        FVector Base;
        float Radius,Age;
        EWave Kind;
        bool Cold;
        float Duration() const { return Kind==EWave::Blast?.54f:Kind==EWave::Defeat?.43f:.28f; }
    };
    struct FWaves
    {
        TArray<FWave,TInlineAllocator<4>> Active;
        int32 Capacity=2;
        void Advance(float Dt,int32 Quality,bool Mobile)
        {
            Capacity=Mobile?2:2+FMath::Min(2,FrontierReaction::Quality(Quality));
            for(int32 I=Active.Num()-1;I>=0;--I)
            {
                auto& Wave=Active[I];
                Wave.Age+=Dt;
                if(Wave.Age>=Wave.Duration() || I>=Capacity)
                    Active.RemoveAtSwap(I,1,EAllowShrinking::No);
            }
        }
        void Add(const FVector& Base,float Radius,EWave Kind,bool Cold)
        {
            // When several enemies fall together, keep primary explosions.
            if(Active.Num()>=Capacity)
            {
                int32 Oldest=0;
                for(int32 I=1;I<Active.Num();++I)
                {
                    if(Active[I].Kind<Active[Oldest].Kind ||
                       (Active[I].Kind==Active[Oldest].Kind && Active[I].Age>Active[Oldest].Age))
                        Oldest=I;
                }
                if(Kind<Active[Oldest].Kind)return;
                Active.RemoveAtSwap(Oldest,1,EAllowShrinking::No);
            }
            Active.Add(FWave{Base,Radius,0.f,Kind,Cold});
        }
    };
}
