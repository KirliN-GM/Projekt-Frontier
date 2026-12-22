#pragma once
#include "CoreMinimal.h"
#include "FrontierMotion.h"

// Physical control geometry is shared by the HUD, desktop mouse and individual fingers.
// Lengths from HangarHudSkin in Unity (reference resolution 1920 x 1080).
namespace FrontierTouch
{
    enum class EControl : uint8 { None, Left, Right, Jump, Dodge, Power, Swap, Camera, Menu, Settings, Fire, Weapon };
    struct FLayout
    {
        float Scale;
        float Radius;
        FVector2D Hat[2], Trigger, Jump, Dodge, Power, Menu, Swap, Camera, Settings;
        explicit FLayout(float W, float H)
        {
            Scale=FMath::Max(.01f,FMath::Min(W/1920.f,H/1080.f));
            Radius=144*Scale;
            const float X=FMath::Max(197*Scale,.0875f*W);
#if PLATFORM_ANDROID || PLATFORM_IOS
            const float Floor=H-22*Scale;
#else
            const float Floor=H-82*Scale;
#endif
            const float Right=W-X;
            Hat[0]={X,Floor-184*Scale};
            Hat[1]={Right,Floor-184*Scale};
            Trigger={Right-487*Scale,Floor-295*Scale};
            Jump={Right-310*Scale,Floor-171*Scale};
            Dodge={Right-257*Scale,Floor-434*Scale};
            Power={Right+10*Scale,Floor-487*Scale};
            // Right-aligned hit regions are also the centres used by the renderer.
            Settings={W-80*Scale,76*Scale};
            Menu={W-192*Scale,76*Scale};
            Camera={W-304*Scale,76*Scale};
            Swap={W-416*Scale,76*Scale};
        }
        bool WeaponKey=false;
        EControl Hit(FVector2D Pos) const
        {
            auto Near=[&](FVector2D C,float R){ return (C-Pos).SizeSquared() <= FMath::Square(R); };
            if (Near(Hat[0],Radius)) return EControl::Left;
            if (Near(Hat[1],Radius)) return EControl::Right;
            if (Near(Trigger,85*Scale)) return EControl::Fire;
            if (Near(Jump,83*Scale)) return EControl::Jump;
            if (Near(Dodge,83*Scale)) return EControl::Dodge;
            if (Near(Power,91*Scale)) return EControl::Power;
            auto InKey=[&](FVector2D C) {return FMath::Abs(Pos.X-C.X)<=50*Scale && FMath::Abs(Pos.Y-C.Y)<=50*Scale;};
            if (WeaponKey && FMath::Abs(Pos.X-258*Scale)<=234*Scale && FMath::Abs(Pos.Y-263*Scale)<=34*Scale)
                return EControl::Weapon;
            if (InKey(Settings)) return EControl::Settings;
            if (InKey(Camera)) return EControl::Camera;
            if (InKey(Menu)) return EControl::Menu;
            if (InKey(Swap)) return EControl::Swap;
            return EControl::None;
        }
    };
    struct FContact
    {
        FVector2D Point = FVector2D::ZeroVector;
        bool Down = false, New = false;
    };
    struct FSample
    {
        static constexpr int32 Fingers = 10;
        static constexpr int32 Mouse = Fingers;
        FContact Contacts[Fingers+1];
    };

    struct FState
    {
        bool WeaponPressed=false;
        EControl Captured[FSample::Fingers+1] = {};
        FVector2D Stick[2] = {};
        bool Held(EControl Control) const
        {
            for (const auto Owner : Captured) if (Owner==Control) return true;
            return false;
        }
        void Clear() { *this=FState{}; }
        void Read(const FLayout& Layout, const FSample& Frame, bool Swapped,
                  FFrontierMotion::FInput& Motion, bool& Fire, bool& Ability, bool& Swap, bool& Menu, bool& Camera, bool& Settings, bool AutoFire=true)
        {
            WeaponPressed=false;
            // Release before acquisition so a second contact can take over on the same frame.
            for (int32 I=0;I<=FSample::Mouse;++I)
                if (!Frame.Contacts[I].Down || Frame.Contacts[I].New) Captured[I]=EControl::None;
            Stick[0]=Stick[1]=FVector2D::ZeroVector;
            for (int32 I=0;I<=FSample::Mouse;++I)
            {
                const auto& Sample=Frame.Contacts[I];
                if (!Sample.Down && !Sample.New) continue;
                auto& Owner=Captured[I];
                if (Sample.New)
                {
                    const EControl Key=Layout.Hit(Sample.Point);
                    if (Key!=EControl::None && !Held(Key)) Owner=Key;
                    else if (I==FSample::Mouse && Key==EControl::None) Owner=EControl::Fire;
                    Motion.bJump |= Owner==EControl::Jump;
                    Motion.bDodge |= Owner==EControl::Dodge;
                    Ability |= Owner==EControl::Power;
                    Swap |= Owner==EControl::Swap;
                    WeaponPressed |= Owner==EControl::Weapon;
                    Menu |= Owner==EControl::Menu;
                    Camera |= Owner==EControl::Camera;
                    Settings |= Owner==EControl::Settings;
                }
                Fire |= Owner==EControl::Fire;
                if (Owner!=EControl::Left && Owner!=EControl::Right) continue;
                const int32 Index=Owner==EControl::Left ? 0 : 1;
                // Preserve ownership even when dragged out of the ring or across the other stick.
                const FVector2D Raw=(Sample.Point-Layout.Hat[Index])/Layout.Radius;
                Stick[Index]=Raw/FMath::Max(1.,Raw.Size());
                if ((Index==0)!=Swapped)
                {
                    Motion.bMoveHeld=true;
                    Motion.StickForward=-Stick[Index].Y;
                    Motion.StickRight=Stick[Index].X;
                }
                else
                {
                    Motion.bLookHeld=true;
                    Motion.StickTurn=FMath::Clamp(Raw.X,-1.,1.);
                    Fire|=AutoFire && Raw.SizeSquared()>.0256;
                }
            }
        }
    };
}
