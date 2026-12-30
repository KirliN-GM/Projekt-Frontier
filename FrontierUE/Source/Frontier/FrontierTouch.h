#pragma once
#include "CoreMinimal.h"
#include "FrontierMenuSave.h"
#include "FrontierMotion.h"
#include "FrontierMobile.h"

// Physical control geometry is shared by the HUD, desktop mouse and individual fingers.
// Lengths from HangarHudSkin in Unity (reference resolution 1920 x 1080).
namespace FrontierTouch
{
    enum class EControl : uint8 { None, Left, Right, Jump, Dodge, Power, Camera, Menu, Settings, Fire, Weapon,
        KitLeft,KitMiddle,KitRight,Reload };
    // The v1 profile has nine slots. The retired swap key at slot 3 must
    // neither occupy a hit area nor displace saved camera / fire positions.
    constexpr int32 ButtonCount=8, SavedCount=9;
    constexpr int32 SavedSlot(int32 I) { return I<3?I:I+1; }
    constexpr EControl Buttons[ButtonCount]={EControl::Jump,EControl::Dodge,EControl::Power,
        EControl::Camera,EControl::Menu,EControl::Settings,EControl::Fire,EControl::Weapon};
    constexpr int32 IndexOf(EControl Key)
    {
        for (int32 I=0;I<ButtonCount;++I) if (Buttons[I]==Key) return I;
        return INDEX_NONE;
    }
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
        int32 ButtonSize[ButtonCount];
        FVector2D Custom[ButtonCount];
        bool bCustom=false;
        bool bManualFire=true; // Pro stick mode. Physical trigger is available in both modes.
        explicit FStickConfig(const UFrontierMenuSave* Preferences=nullptr)
        {
            for (auto& V:Custom) V={-1,-1};
            for (auto& Percent:ButtonSize) Percent=100;
            if (!Preferences) return;
            bManualFire=!Preferences->bAutoAim;
            Load(*Preferences);
        }
        FStickConfig(const FFrontierHudProfile& Profile,bool Manual) : FStickConfig()
        {
            bManualFire=Manual;
            Load(Profile);
        }
        template<typename T>
        void Store(T& Out) const
        {
            Out.StickLX=Center[0].X; Out.StickLY=Center[0].Y;
            Out.StickRX=Center[1].X; Out.StickRY=Center[1].Y;
            Out.StickLSize=Size[0]; Out.StickRSize=Size[1];
            Out.MoveSensitivity=MoveSensitivity;
            Out.AimSensitivity=AimSensitivity;
            Out.StickOpacity=StickOpacity;
            Out.ButtonOpacity=ButtonOpacity;
            Out.HudCenters.Reset();
            if (bCustom)
            {
                Out.HudCenters.Init(FVector2D(-1.,-1.),SavedCount);
                for(int32 I=0;I<ButtonCount;++I) Out.HudCenters[SavedSlot(I)]=Custom[I];
            }
            Out.HudSizes.Reset();
            for (const int32 Percent:ButtonSize)
                if (Percent!=100)
                {
                    Out.HudSizes.Init(100,SavedCount);
                    for(int32 I=0;I<ButtonCount;++I) Out.HudSizes[SavedSlot(I)]=ButtonSize[I];
                    break;
                }
        }
    private:
        template<typename T>
        void Load(const T& In)
        {
            Size[0]=In.StickLSize;
            Size[1]=In.StickRSize;
            Center[0]={In.StickLX,In.StickLY};
            Center[1]={In.StickRX,In.StickRY};
            MoveSensitivity=In.MoveSensitivity;
            AimSensitivity=In.AimSensitivity;
            StickOpacity=In.StickOpacity;
            ButtonOpacity=In.ButtonOpacity;
            if (In.HudSizes.Num()==SavedCount)
                for (int32 I=0;I<ButtonCount;++I)
                    ButtonSize[I]=FMath::Clamp(In.HudSizes[SavedSlot(I)],75,150);
            if (In.HudCenters.Num()==SavedCount)
                for (int32 I=0;I<ButtonCount;++I)
                {
                    Custom[I]=In.HudCenters[SavedSlot(I)];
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
        FVector2D Hat[2], Trigger, Jump, Dodge, Power, Menu, Camera, Settings, Weapon;
        float Unit[ButtonCount];
        FVector2D AidCenter;
        FVector2D Pocket(int32 I) const { return AidCenter+FVector2D((I-1)*126*Scale,0); }
        bool InPocket(FVector2D P,int32 I) const
        {
            const auto D=P-Pocket(I);
            return FMath::Abs(D.X)<=60*Scale && FMath::Abs(D.Y)<=48*Scale;
        }
        float ButtonScale(EControl Key) const { return Unit[IndexOf(Key)]; }
        static float ToolbarReserve(const UFrontierMenuSave* Preferences)
        {
            float Width=380;
            if (Preferences && Preferences->HudSizes.Num()==SavedCount)
                for (int32 I=IndexOf(EControl::Camera);I<=IndexOf(EControl::Settings);++I)
                    Width+=FMath::Clamp(Preferences->HudSizes[SavedSlot(I)]-100,0,50);
            return Width;
        }
        // A circle for combat actions, a rectangular footprint for toolbar and
        // weapon keys. The very same shapes dispatch taps and reject collisions.
        struct FFootprint
        {
            FVector2D Center,Half;
            double Radius;
            bool Overlaps(const FFootprint& Other,double Gap) const;
            bool Contains(FVector2D Pos) const
            {
                const FVector2D D=Pos-Center;
                if (Radius>0.) return D.SizeSquared()<=Radius*Radius;
                return FMath::Abs(D.X)<=Half.X && FMath::Abs(D.Y)<=Half.Y;
            }
        };
        // Fixed magazine in the protected HUD strip, independent of the saved pad order.
        static FFootprint Magazine(float HudScale)
        {
            return {FVector2D(274,50)*HudScale,FVector2D(54,34)*HudScale,0};
        }
        FFootprint ReloadButton() const { return Magazine(1.5f*Scale); }
        FFootprint Bounds(int32 I,FVector2D Pos) const
        {
            const auto Key=Buttons[I];
            const double U=Unit[I];
            if (Key==EControl::Weapon) return {Pos,FVector2D(234,34)*U,0};
            if (Key>=EControl::Camera && Key<=EControl::Settings) return {Pos,FVector2D(50,50)*U,0};
            return {Pos,FVector2D::ZeroVector,(Key==EControl::Power?92:Key==EControl::Fire?85:83)*U};
        }
        explicit FLayout(float W, float H, const UFrontierMenuSave* Preferences=nullptr)
            : FLayout(W,H,FStickConfig(Preferences)) {}
        FLayout(float W, float H, const FStickConfig& Config)
        {
            bManualFire=Config.bManualFire;
            MoveSensitivity=Config.MoveSensitivity;
            AimSensitivity=Config.AimSensitivity;
            Scale=FMath::Max(.01f,FMath::Min(W/1920.f,H/1080.f));
            Radius=144*Scale;
            bool Enlarged=false;
            for (int32 I=0;I<ButtonCount;++I)
            {
                Unit[I]=Scale*(FMath::Clamp(Config.ButtonSize[I],75,150)*.01f);
                Enlarged|=Config.ButtonSize[I]>100;
            }
            // Grow the toolbar inward, leaving room for the objective bar.
            float Inset=30*Scale, Header=146*Scale;
            const auto PlaceKey=[&](EControl Key)
            {
                const float Half=50*FMath::Max(Scale,ButtonScale(Key));
                const FVector2D Pos(W-Inset-Half,26*Scale+Half);
                Inset+=2*Half+12*Scale;
                Header=FMath::Max(Header,46*Scale+2*Half);
                return Pos;
            };
            Settings=PlaceKey(EControl::Settings);
            Menu=PlaceKey(EControl::Menu);
            Camera=PlaceKey(EControl::Camera);
            const float Strip=ButtonScale(EControl::Weapon);
            Weapon={24*Scale+234*Strip,229*Scale+34*Strip};
            const float X=FMath::Max(197*Scale,.0875f*W);
#if PLATFORM_ANDROID || PLATFORM_IOS
            const float Floor=H-22*Scale;
#else
            const float Floor=H-(FrontierMobile::Enabled()?22:82)*Scale;
#endif
            const float Right=W-X;
            AidCenter={W*.5,Floor-50*Scale};
            for (int32 I=0;I<2;++I)
            {
                const float R=Radius*FMath::Clamp(Config.Size[I],FStickConfig::MinSize,FStickConfig::MaxSize);
                StickRadius[I]=R;
                // Cap only the visual overhang at very large sizes. At 200% the
                // thumb stays just inside the ring at full deflection.
                const float Reach=FMath::Min(R*156.f/144.f,288*Scale);
                StickReach[I]=Reach;
                const float MinX=R+36*Scale;
                // Large sticks sit higher. Only their lower arc reaches the belt.
                const float Reserve=FMath::Max(145*Scale,195*Scale-.43f*FMath::Max(0.f,Reach-172*Scale));
                const float MaxX=.5f*W-Reserve-Reach;
                const auto& P=Config.Center[I];
                const float DefaultX=FMath::Max(X,R+40*Scale);
                Hat[I].X=FMath::Clamp(P.X>=0?float(P.X)*W:(I?W-DefaultX:DefaultX),I?W-MaxX:MinX,I?W-MinX:MaxX);
                const float RightTop=Hat[I].X+Reach>W-228*Scale?225*Scale:Header;
                const float LeftTop=244*Scale+68*FMath::Max(Scale,Strip);
                const float MinY=(I?RightTop:LeftTop)+Reach;
                const float MaxY=Floor-R-40*Scale;
                Hat[I].Y=FMath::Clamp(P.Y>=0?float(P.Y)*H:MaxY,MinY,MaxY);
            }
            Trigger={Right-487*Scale,Floor-303*Scale};
            Jump={Right-310*Scale,Floor-171*Scale};
            Dodge={Right-257*Scale,Floor-434*Scale};
            Power={Right+10*Scale,Floor-487*Scale};
            FitActions(W,Floor);
            if (Config.bCustom || Enlarged) PlaceButtons(W,H,Floor,Config,Enlarged);
        }
        FVector2D Position(int32 I) const
        {
            switch (Buttons[I])
            {
                case EControl::Jump:return Jump;
                case EControl::Dodge:return Dodge;
                case EControl::Power:return Power;
                case EControl::Camera:return Camera;
                case EControl::Menu:return Menu;
                case EControl::Settings:return Settings;
                case EControl::Fire:return Trigger;
                default:return Weapon;
            }
        }
        void PlaceButtons(float W,float H,float Floor,const FStickConfig& Config,bool Enlarged);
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
                ClearOfStick(Trigger)) return;
            // Tighten the bottom row to keep all four cells outside the belt
            // even on a narrow phone with a fully enlarged aiming stick.
            FVector2D* Actions[]={&Jump,&Dodge,&Power,&Trigger};
            uint32 Taken=0;
            for (int32 I=0;I<4;++I)
            {
                int32 Best=INDEX_NONE;
                double Distance=MAX_dbl;
                FVector2D Choice=*Actions[I];
                for (int32 Cell=0;Cell<16;++Cell)
                {
                    if (Taken&(1u<<Cell)) continue;
                    const FVector2D Point(W-(96+(Cell>=12?192:226)*(Cell%4))*Scale,
                        233*Scale+(Cell/4)*(Floor-329*Scale)/3.f);
                    // Prefer not to cover the radio panel on short screens.
                    const bool Radio=Point.X<W*.5+440*Scale && Point.Y>Floor-295*Scale;
                    if(Point.X<W*.5+282*Scale && Point.Y>Floor-196*Scale) continue;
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
            for(int32 I=0;I<3;++I)
                if(InPocket(Pos,I)) return EControl(int32(EControl::KitLeft)+I);
            if (ReloadButton().Contains(Pos)) return EControl::Reload;
            auto Near=[&](FVector2D C,float R){ return (C-Pos).SizeSquared() <= FMath::Square(R); };
            if (Near(Hat[0],StickRadius[0])) return EControl::Left;
            if (Near(Hat[1],StickRadius[1])) return EControl::Right;
            for (int32 I=0;I<ButtonCount;++I)
            {
                if (!WeaponKey && Buttons[I]==EControl::Weapon) continue;
                if (Bounds(I,Position(I)).Contains(Pos)) return Buttons[I];
            }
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
        // The toolbar at maximum size begins 504 reference pixels from the
        // right. Expand labels on wider phones without moving into that area.
        float Extra() const { return FMath::Clamp((Width/Scale-1920)/250,0.f,1.f); }
        FBox2D Tab(int32 I) const
        {
            const float Pitch=138+34*Extra();
            return Rect(24+Pitch*I,20,Pitch-8,92);
        }
        FBox2D Profile(int32 Index) const { return Rect(582+136*Extra()+84*Index,20,78,92); }
        FBox2D Command(int32 Index) const
        {
            const float Pitch=122+38*Extra();
            return Rect(Width/Scale-712-Pitch*(3-Index),20,Pitch-8,92);
        }
        FBox2D Card(int32 I) const { return Rect(24+516*I,126,500,94); }
        FBox2D Step(int32 I,bool Plus) const { return Rect((Plus?430:30)+516*I,132,88,82); }
        FBox2D Slider(int32 I) const { return Rect(118+516*I,158,312,62); }
        FBox2D Select(bool Next) const { return Rect(Next?320:24,126,90,94); }
        FBox2D SizeStep(bool Plus) const { return Rect(Plus?772:426,126,90,94); }
        FBox2D SizeSlider() const { return Rect(516,126,256,94); }
    };
    struct FStickEditor
    {
        static constexpr int32 ProfileCount=3;
        // Switching banks only exchanges local drafts. Cancel never changes
        // the live layout, including edits made on a previously visited tab.
        int32 ActiveProfile=0;
        FStickConfig Profiles[ProfileCount];
        FStickConfig Draft;
        int32 Page=0; // layout, size, sensitivity, opacity
        int32 Selected=0; // size page: left, right, then Buttons[] in save order
        int32 Drag=INDEX_NONE; // 0/1 move pads, 2/3 sliders, 4+ draggable buttons
        bool Blocked=false;
        FVector2D Ghost=FVector2D::ZeroVector;
        FVector2D Offset=FVector2D::ZeroVector;
        int32 Value(int32 I) const;
        int32 Minimum() const { return Page==1?75:Page==2?50:25; }
        int32 Maximum() const { return Page==3?100:Page==1 && Selected>=2?150:200; }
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
        bool ReloadPressed=false;
        int32 AidPressed=INDEX_NONE;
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
                  FFrontierMotion::FInput& Motion, bool& Fire, bool& Ability, bool& Menu, bool& Camera, bool& Settings, bool AutoFire=true)
        {
            WeaponPressed=ReloadPressed=false;
            AidPressed=INDEX_NONE;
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
                    else if (I==FSample::Mouse && Key==EControl::None) Owner=EControl::Fire;
                    if(Owner>=EControl::KitLeft && Owner<=EControl::KitRight && AidPressed==INDEX_NONE)
                        AidPressed=int32(Owner)-int32(EControl::KitLeft);
                    Motion.bJump |= Owner==EControl::Jump;
                    Motion.bDodge |= Owner==EControl::Dodge;
                    Ability |= Owner==EControl::Power;
                    WeaponPressed |= Owner==EControl::Weapon;
                    ReloadPressed |= Owner==EControl::Reload;
                    Menu |= Owner==EControl::Menu;
                    Camera |= Owner==EControl::Camera;
                    Settings |= Owner==EControl::Settings;
                }
                Fire |= Owner==EControl::Fire;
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
