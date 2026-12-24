#pragma once
#include "CoreMinimal.h"
#include "FrontierMenuSave.h"
#include "FrontierMotion.h"

// Physical control geometry is shared by the HUD, desktop mouse and individual fingers.
// Lengths from HangarHudSkin in Unity (reference resolution 1920 x 1080).
namespace FrontierTouch
{
    enum class EControl : uint8 { None, Left, Right, Jump, Dodge, Power, Swap, Camera, Menu, Settings, Fire, Weapon };
    // Keep this order stable. Additional controls must not renumber old saves.
    constexpr int32 ButtonCount=9;
    constexpr EControl Buttons[ButtonCount]={EControl::Jump,EControl::Dodge,EControl::Power,
        EControl::Swap,EControl::Camera,EControl::Menu,EControl::Settings,EControl::Fire,EControl::Weapon};
    // Pivot the response around the existing dead zone. Both endpoints stay
    // fixed so a very low gain never reduces the character's maximum speed.
    inline FVector2D Response(const FVector2D& Stick,int32 Sensitivity)
    {
        if (Sensitivity==100) return Stick;
        const double Radius=Stick.Size();
        if (Radius<=.12 || Radius>=1.) return Stick;
        const double Gain=FMath::Clamp(Sensitivity,50,200)*.01;
        const double Travel=(Radius-.12)/.88;
        const double Output=.12+.88*Travel*Gain/(1.+(Gain-1.)*Travel);
        return Stick*(Output/Radius);
    }
    struct FStickConfig
    {
        static constexpr float MinSize=.75f, MaxSize=2.f;
        // Physical left/right always retain their own sizes, even after swapping roles.
        float Size[2]={1.5f,1.f};
        FVector2D Center[2]={{-1,-1},{-1,-1}};
        int32 MoveSensitivity=100, AimSensitivity=100, StickOpacity=100, ButtonOpacity=100;
        FVector2D Custom[ButtonCount];
        bool bCustom=false;
        bool bManualFire=true;
        explicit FStickConfig(const UFrontierMenuSave* Preferences=nullptr)
        {
            for (auto& V:Custom) V={-1,-1};
            if (!Preferences) return;
            bManualFire=!Preferences->bAutoAim;
            Size[0]=Preferences->StickLSize;
            Size[1]=Preferences->StickRSize;
            Center[0]={Preferences->StickLX,Preferences->StickLY};
            Center[1]={Preferences->StickRX,Preferences->StickRY};
            MoveSensitivity=Preferences->MoveSensitivity;
            AimSensitivity=Preferences->AimSensitivity;
            StickOpacity=Preferences->StickOpacity;
            ButtonOpacity=Preferences->ButtonOpacity;
            if (Preferences->HudCenters.Num()==ButtonCount)
                for (int32 I=0;I<ButtonCount;++I)
                {
                    Custom[I]=Preferences->HudCenters[I];
                    bCustom|=Custom[I].X>=0.;
                }
        }
    };

    struct FLayout
    {
        float Scale;
        float Radius, StickRadius[2], StickReach[2];
        bool bManualFire;
        int32 MoveSensitivity, AimSensitivity;
        FVector2D Hat[2], Trigger, Jump, Dodge, Power, Menu, Swap, Camera, Settings, Weapon;
        explicit FLayout(float W, float H, const UFrontierMenuSave* Preferences=nullptr)
            : FLayout(W,H,FStickConfig(Preferences)) {}
        FLayout(float W, float H, const FStickConfig& Config)
        {
            bManualFire=Config.bManualFire;
            MoveSensitivity=Config.MoveSensitivity;
            AimSensitivity=Config.AimSensitivity;
            Scale=FMath::Max(.01f,FMath::Min(W/1920.f,H/1080.f));
            Radius=144*Scale;
            const float X=FMath::Max(197*Scale,.0875f*W);
#if PLATFORM_ANDROID || PLATFORM_IOS
            const float Floor=H-22*Scale;
#else
            const float Floor=H-82*Scale;
#endif
            const float Right=W-X;
            for (int32 I=0;I<2;++I)
            {
                const float R=Radius*FMath::Clamp(Config.Size[I],FStickConfig::MinSize,FStickConfig::MaxSize);
                StickRadius[I]=R;
                // Cap only the visual overhang at very large sizes. At 200% the
                // thumb stays just inside the ring at full deflection.
                const float Reach=FMath::Min(R*156.f/144.f,288*Scale);
                StickReach[I]=Reach;
                const float MinX=R+36*Scale;
                const float MaxX=.5f*W-120*Scale-Reach;
                // Only the left pad sits below the edit panel and weapon key.
                const float MinY=(I?146:312)*Scale+Reach;
                const float MaxY=Floor-R-40*Scale;
                const auto& P=Config.Center[I];
                const float DefaultX=FMath::Max(X,R+40*Scale);
                Hat[I].X=FMath::Clamp(P.X>=0?float(P.X)*W:(I?W-DefaultX:DefaultX),I?W-MaxX:MinX,I?W-MinX:MaxX);
                Hat[I].Y=FMath::Clamp(P.Y>=0?float(P.Y)*H:MaxY,MinY,MaxY);
            }
            Trigger={Right-487*Scale,Floor-295*Scale};
            Jump={Right-310*Scale,Floor-171*Scale};
            Dodge={Right-257*Scale,Floor-434*Scale};
            Power={Right+10*Scale,Floor-487*Scale};
            FitActions(W,Floor);
            // Right-aligned hit regions are also the centres used by the renderer.
            Settings={W-80*Scale,76*Scale};
            Menu={W-192*Scale,76*Scale};
            Camera={W-304*Scale,76*Scale};
            Swap={W-416*Scale,76*Scale};
            Weapon={258*Scale,263*Scale};
            if (Config.bCustom) PlaceButtons(W,H,Floor,Config);
        }
        FVector2D Position(int32 I) const
        {
            switch (Buttons[I])
            {
                case EControl::Jump:return Jump;
                case EControl::Dodge:return Dodge;
                case EControl::Power:return Power;
                case EControl::Swap:return Swap;
                case EControl::Camera:return Camera;
                case EControl::Menu:return Menu;
                case EControl::Settings:return Settings;
                case EControl::Fire:return Trigger;
                default:return Weapon;
            }
        }
        void PlaceButtons(float W,float H,float Floor,const FStickConfig& Config);
        void FitActions(float W, float Floor)
        {
            // Preserve the familiar cluster until a custom stick would cover a button.
            const auto ClearOfStick=[&](FVector2D Point)
            {
                const FVector2D Delta=Point-Hat[1];
                if (Delta.SizeSquared()<FMath::Square(StickReach[1]+96*Scale)) return false;
                return FMath::Abs(Delta.X)>160*Scale ||
                    FMath::Abs(Delta.Y-StickRadius[1]-20*Scale)>120*Scale;
            };
            if (ClearOfStick(Jump) && ClearOfStick(Dodge) && ClearOfStick(Power) &&
                (!bManualFire || ClearOfStick(Trigger))) return;
            // The 224 x 210 (minimum) spacing leaves at least four cells clear
            // even at 200%. Pick the nearest free cell to each original action.
            FVector2D* Actions[]={&Jump,&Dodge,&Power,&Trigger};
            uint32 Taken=0;
            for (int32 I=0;I<(bManualFire?4:3);++I)
            {
                int32 Best=INDEX_NONE;
                double Distance=MAX_dbl;
                FVector2D Choice=*Actions[I];
                for (int32 Cell=0;Cell<16;++Cell)
                {
                    if (Taken&(1u<<Cell)) continue;
                    const FVector2D Point(W-(104+224*(Cell%4))*Scale,
                        264*Scale+(Cell/4)*(Floor-368*Scale)/3.f);
                    // Prefer not to cover the radio panel on short screens.
                    const bool Radio=Point.X<W*.5+440*Scale && Point.Y>Floor-295*Scale;
                    const double D=(*Actions[I]-Point).SizeSquared()+(Radio?FMath::Square(1600*Scale):0.);
                    if (D>=Distance || !ClearOfStick(Point)) continue;
                    Distance=D;
                    Best=Cell;
                    Choice=Point;
                }
                if (Best!=INDEX_NONE) Taken|=1u<<Best;
                *Actions[I]=Choice;
            }
        }
        bool WeaponKey=false;
        EControl Hit(FVector2D Pos) const
        {
            auto Near=[&](FVector2D C,float R){ return (C-Pos).SizeSquared() <= FMath::Square(R); };
            if (Near(Hat[0],StickRadius[0])) return EControl::Left;
            if (Near(Hat[1],StickRadius[1])) return EControl::Right;
            if (bManualFire && Near(Trigger,85*Scale)) return EControl::Fire;
            if (Near(Jump,83*Scale)) return EControl::Jump;
            if (Near(Dodge,83*Scale)) return EControl::Dodge;
            if (Near(Power,91*Scale)) return EControl::Power;
            auto InKey=[&](FVector2D C) {return FMath::Abs(Pos.X-C.X)<=50*Scale && FMath::Abs(Pos.Y-C.Y)<=50*Scale;};
            if (WeaponKey && FMath::Abs(Pos.X-Weapon.X)<=234*Scale && FMath::Abs(Pos.Y-Weapon.Y)<=34*Scale)
                return EControl::Weapon;
            if (InKey(Settings)) return EControl::Settings;
            if (InKey(Camera)) return EControl::Camera;
            if (InKey(Menu)) return EControl::Menu;
            if (InKey(Swap)) return EControl::Swap;
            return EControl::None;
        }
    };
    enum class EStickResult : uint8 { None, Cancel, Apply };
    // Both touch and drawing use actual viewport pixels, including ultrawide margins.
    struct FStickPanel
    {
        float Width, Scale;
        FBox2D Rect(float X,float Y,float W,float H) const
        {
            return FBox2D(FVector2D(X,Y)*Scale,FVector2D(X+W,Y+H)*Scale);
        }
        FBox2D Tab(int32 I) const { return Rect(24+208*I,24,198,92); }
        FBox2D Command(int32 Index) const { return Rect(Width/Scale-1058+190*Index,24,180,92); }
        FBox2D Card(int32 I) const { return Rect(24+516*I,150,500,150); }
        FBox2D Step(int32 I,bool Plus) const { return Rect((Plus?422:36)+516*I,201,90,88); }
        FBox2D Slider(int32 I) const { return Rect(126+516*I,201,296,88); }
    };
    struct FStickEditor
    {
        FStickConfig Draft;
        int32 Page=0; // layout, size, sensitivity, opacity
        int32 Drag=INDEX_NONE; // 0/1 move pads, 2/3 sliders, 4+ draggable buttons
        bool Blocked=false;
        FVector2D Ghost=FVector2D::ZeroVector;
        FVector2D Offset=FVector2D::ZeroVector;
        int32 Value(int32 I) const;
        int32 Minimum() const { return Page==1?75:Page==2?50:25; }
        int32 Maximum() const { return Page==3?100:200; }
        void SetValue(int32 I,int32 Percent);
        void Begin(const UFrontierMenuSave* Preferences);
        EStickResult Input(float W,float H,FVector2D Point,bool Pressed,bool Down);
        void Apply(UFrontierMenuSave* Preferences) const;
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
        float LookY=0;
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
            LookY=0;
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
                    else if (Layout.bManualFire && I==FSample::Mouse && Key==EControl::None) Owner=EControl::Fire;
                    Motion.bJump |= Owner==EControl::Jump;
                    Motion.bDodge |= Owner==EControl::Dodge;
                    Ability |= Owner==EControl::Power;
                    Swap |= Owner==EControl::Swap;
                    WeaponPressed |= Owner==EControl::Weapon;
                    Menu |= Owner==EControl::Menu;
                    Camera |= Owner==EControl::Camera;
                    Settings |= Owner==EControl::Settings;
                }
                Fire |= Layout.bManualFire && Owner==EControl::Fire;
                if (Owner!=EControl::Left && Owner!=EControl::Right) continue;
                const int32 Index=Owner==EControl::Left ? 0 : 1;
                // Preserve ownership even when dragged out of the ring or across the other stick.
                const FVector2D Raw=(Sample.Point-Layout.Hat[Index])/Layout.StickRadius[Index];
                Stick[Index]=Raw/FMath::Max(1.,Raw.Size());
                if ((Index==0)!=Swapped)
                {
                    Motion.bMoveHeld=true;
                    const auto Movement=Response(Stick[Index],Layout.MoveSensitivity);
                    Motion.StickForward=-Movement.Y;
                    Motion.StickRight=Movement.X;
                }
                else
                {
                    Motion.bLookHeld=true;
                    // Preserve the original horizontal overtravel for Pro and
                    // independent vertical camera pitch in shoulder/FPS views.
                    Motion.StickTurn=Response({FMath::Clamp(Raw.X,-1.,1.),0},Layout.AimSensitivity).X;
                    LookY=float(Response({0,Stick[Index].Y},Layout.AimSensitivity).Y);
                    Fire|=Layout.bManualFire && AutoFire && Raw.SizeSquared()>.0256;
                }
            }
        }
    };
}
