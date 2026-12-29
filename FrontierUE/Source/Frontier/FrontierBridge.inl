#pragma once

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "FrontierOrbits.inl"

// The sky plates and the bridge use the same local, cooked unlit shader.
// No post process, render target, Slate widget, scene capture or timer.
namespace FrontierCanopy
{
enum class Plate { Nebula, Ocean, Tail };

inline UTexture2D* TrailTexture()
{
    // One white-hot nucleus feeding a straight ion tail and a softer,
    // curving dust plume. Feather all four sides before bilinear sampling.
    constexpr int W=256,H=64;
    TArray64<uint8> Bytes;
    Bytes.SetNumUninitialized(W*H*4);
    for(int y=0;y<H;++y)
    for(int x=0;x<W;++x)
    {
        const double u=x/double(W-1),v=y/double(H-1)-.5,p=.94-u;
        const double r2=16.*p*p+v*v;
        const double h=FMath::Max(0.,p);
        const double ion=v/(.017+.04*h),dust=(v+.15*h*h)/(.056+.205*h);
        const double fade=FMath::Min(1.,u*6.)*FMath::Min(1.,(.5-FMath::Abs(v))*12.)*
            FMath::Exp(-FMath::Max(0.,-p)*180.-h*3.1);
        const double line=FMath::Exp(-ion*ion),fan=FMath::Exp(-dust*dust);
        const double core=FMath::Exp(-680.*r2),light=core+.65*FMath::Exp(-93.*r2);
        FLinearColor tint(.38f,.34f,.84f);
        tint+=FLinearColor(.35f,.48f,.12f)*float(line);
        tint+=FLinearColor(.52f,.58f,.37f)*float(light);
        tint.A=float(FMath::Min(1.,light+fade*(.9*line+.54*fan)));
        const FColor pixel=tint.ToFColor(false);
        FMemory::Memcpy(Bytes.GetData()+4*(y*W+x),&pixel,4);
    }
    auto* out=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,Bytes);
    if(out)
    {
        out->SRGB=false;
        out->Filter=TF_Bilinear;
        out->AddressX=TA_Clamp;
        out->AddressY=TA_Clamp;
        out->UpdateResource();
    }
    return out;
}

inline UMaterialInstanceDynamic* PlateMaterial(UObject& owner,Plate which,FLinearColor tint)
{
    static TWeakObjectPtr<UTexture2D> Cache[3];
    auto& entry=Cache[int(which)];
    if(!entry.IsValid())
    {
        if(which==Plate::Tail)entry=TrailTexture();
        else
        {
            const FString path=FPaths::ProjectContentDir()/TEXT("FrontierData")/
                (which==Plate::Ocean?TEXT("Pelagos.png"):TEXT("Kepler.png"));
            TArray<uint8> data;
            if(FFileHelper::LoadFileToArray(data,*path) && data.Num()<12*1024*1024)
                entry=FImageUtils::ImportBufferAsTexture2D(data);
        }
    }
    if(!entry.IsValid())return nullptr;
    auto* base=LoadObject<UMaterialInterface>(nullptr,which==Plate::Tail?
        TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"):
        TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Opaque.Widget3DPassThrough_Opaque"));
    if(!base)return nullptr;
    auto* mat=UMaterialInstanceDynamic::Create(base,&owner);
    if(!mat)return nullptr;
    mat->SetTextureParameterValue(TEXT("SlateUI"),entry.Get());
    mat->SetVectorParameterValue(TEXT("BackColor"),FLinearColor::Transparent);
    mat->SetVectorParameterValue(TEXT("TintColorAndOpacity"),tint);
    mat->SetScalarParameterValue(TEXT("OpacityFromTexture"),1.f);
    return mat;
}

// World dimensions are in metres until the call to Mesh::Add.
struct Plane
{
    FVector origin,up,normal;
    FVector PointAt(double x,double y,double z=0.) const
    {
        return origin+FVector(0,x,0)+up*y+normal*z;
    }
    void Glass(Mesh& mesh,double w,double h,double depth)
    {
        for(int i=0;i<4;++i)
        {
            const bool right=(i&1)!=0,top=(i&2)!=0;
            const int k=mesh.Add(PointAt(right?w:-w,top?h:-h,depth),normal,FLinearColor::White);
            mesh.section.ProcVertexBuffer[k].UV0=FVector2D(right?1.:0.,top?0.:1.);
            if(i==3)mesh.Grid(k,2);
        }
    }
};

inline void TrailMesh(Mesh& surface)
{
    Plane tail{FVector(0,-95.,0),FVector(0,0,1),FVector(-1,0,0)};
    tail.Glass(surface,108.,27.,0.);
}

// FProcMeshSection::Reset releases both allocations. Keep the two small
// scratch buffers alive between uploads at the maximum tick rate.
inline void ClearInk(Mesh& m)
{
    m.section.ProcVertexBuffer.Reset();
    m.section.ProcIndexBuffer.Reset();
    m.section.SectionLocalBox.Init();
}

// Reuse the telemetry apertures of SM_Dock_Telemetry instead of making
// HUD overlays. Each 3.0 x 1.65 m screen has a local origin at its centre.
// All constant marks share one upload, the moving marks one small buffer.
struct Instruments
{
    Plane panel{};
    Mesh ink;
    static constexpr uint32 Cyan=0x5EEDFF,IceBlue=0xD6FCFF,Amber=0xFFB559;
    static constexpr uint32 Line=0x29889F,Grid=0x154255;

    void Bar(FVector2D mid,FVector2D axis,FVector2D rise,uint32 rgb,double z=0.,float gain=1.f)
    {
        const FLinearColor tint=Hue(rgb)*gain;
        for(int i=0;i<4;++i)
        {
            const auto v=mid+((i&1)?axis:-axis)+((i&2)?rise:-rise);
            const int k=ink.Add(panel.PointAt(v.X,v.Y,z),panel.normal,tint);
            if(i==3)ink.Grid(k,2);
        }
    }
    void Box(double x,double y,double w,double h,uint32 color,double z=0.,float gain=1.f)
    {
        Bar({x,y},{w*.5,0},{0,h*.5},color,z,gain);
    }
    void Stroke(FVector2D a,FVector2D b,double w,uint32 color,double z=0.,float gain=1.f)
    {
        const auto axis=(b-a)*.5;
        Bar((a+b)*.5,axis,FVector2D(-axis.Y,axis.X).GetSafeNormal()*(w*.5),color,z,gain);
    }
    void OrbitLine(double x,double y,double rx,double ry,uint32 color,double tilt=0.)
    {
        FVector2D previous=FVector2D::ZeroVector;
        for(int i=0;i<=52;++i)
        {
            const double a=i*(Tau/52.);
            const double dx=rx*FMath::Cos(a);
            const FVector2D p(x+dx,y+ry*FMath::Sin(a)+dx*tilt);
            if(i)Stroke(previous,p,.012,color,.003);
            previous=p;
        }
    }
    void Lamp(double x,double y,double radius,uint32 color,double z,float gain)
    {
        const FLinearColor tint=Hue(color);
        const int centre=ink.Add(panel.PointAt(x,y,z),panel.normal,tint*gain);
        for(int i=0;i<=10;++i)
        {
            const double a=i*Tau/10.;
            const int k=ink.Add(panel.PointAt(x+radius*FMath::Cos(a),y+radius*FMath::Sin(a),z),
                panel.normal,tint*(.48f*gain));
            if(i)ink.Face(centre,k-1,k);
        }
    }

    // Pixel fonts remain sharp with the camera almost touching the panel.
    void Label(int n)
    {
        // NAV, SCAN, LINK, left-to-right 3 x 5 blocks.
        static constexpr uint16 labels[3][4]={
            {0b101111111111101,0b010101111101101,0b101101101101010,0},
            {0b111100111001111,0b111100100100111,0b010101111101101,0b101111111111101},
            {0b100100100100111,0b111010010010111,0b101111111111101,0b101101110101101}};
        for(int c=0;c<4;++c)
        for(int i=0;i<15;++i)
            if(labels[n][c]&(1<<(14-i)))
                Box(-1.413+.023*(4*c+i%3),.777-.023*(i/3),.0231,.0231,IceBlue);
    }
    void Border(int n)
    {
        Box(0.,0.,3.022,1.688,0x071A2C,-.006);
        Box(0.,0.,2.948,1.596,0x092236,-.004);
        for(int side:{-1,1})
        {
            Box(1.485*side,0.,.016,1.622,Line);
            Box(0.,.807*side,2.978,.016,Line);
            Box(0.,.642*side,2.886,.012,Line);
        }
        Label(n);
        Box(-.22,.72,1.53,.022,Cyan);
        for(int j=0;j<12;++j)Box(.715+j*.061,.72,.041,.065,j<9?Line:Amber);
        for(int j=0;j<30;++j)Box(-1.399+j*.061,-.724,.049,.043,j<15+n*4?Cyan:Grid);
        for(int j=0;j<9;++j)Box(.68+j*.088,-.724,.055,.064,j%3?Line:IceBlue);
        for(int j=-7;j<=7;++j)Box(.186*j,0.,.006,1.22,Grid,-.002);
        for(int j=-3;j<=3;++j)Box(0.,.17*j,2.875,.006,Grid,-.002);
    }
    void Print()
    {
        for(int n=0;n<3;++n)
        {
            Select(n);
            Border(n);
            if(n==0)
            {
                for(int j=1;j<=4;++j)OrbitLine(-.18,0.,.273*j,.112*j,j%2?Line:Cyan,.18);
                Lamp(-.18,0.,.106,Amber,.007,2.f);
                Stroke({-1.3,-.48},{.92,.427},.009,Amber,.005);
                for(int j=0;j<7;++j)
                    Box(1.22,.43-.139*j,.14+(j%3)*.06,.044,j==3?Amber:Line);
            }
            if(n==1)
            {
                for(int j=1;j<=4;++j)OrbitLine(0.,0.,.143*j,.143*j,j==4?Cyan:Line);
                for(int j=0;j<48;++j)
                {
                    const FVector2D d(FMath::Cos(j*Tau/48.),FMath::Sin(j*Tau/48.));
                    Stroke(d*.595,d*(j%4?.612:.632),.013,Cyan,.003);
                }
                for(int side:{-1,1})
                {
                    Box(side*1.065,.47,.609,.048,Cyan);
                    for(int j=0;j<6;++j)
                    {
                        Box(side*1.06,.307-j*.145,.572,.016,Line);
                        Box(side*.765,.307-j*.145,.045,.055,j==2?Amber:Cyan);
                    }
                }
            }
            if(n==2)
            {
                // A long-range relay seen from above with outboard engines.
                for(int side:{-1,1})
                {
                    const double s=side;
                    Stroke({-.75,.56},{-.75+s*.14,.16},.024,IceBlue);
                    Stroke({-.75+s*.14,.16},{-.75+s*.49,-.19},.033,Cyan);
                    Stroke({-.75+s*.49,-.19},{-.75+s*.108,-.28},.028,IceBlue);
                    Box(-.75+s*.19,-.25,.069,.32,Line);
                    Box(-.75+s*.19,-.415,.075,.06,Amber);
                    Box(-.75+s*.32,-.148,.084,.226,Cyan);
                    Box(.66,s*.45,1.4,.025,Line);
                }
                Box(-.75,.024,.153,.65,Line);
                Box(-.75,.196,.08,.23,Cyan,.003);
                Box(-.75,-.345,.153,.06,Amber);
                Box(-.124,0.,.016,1.18,Cyan);
            }
        }
    }
    void Select(int n)
    {
        panel={FVector(29.897,3.45*(n-1),2.791),FVector(-.469,0,.883),FVector(-.883,0,-.469)};
        panel.origin+=panel.normal*.021;
    }

    void Tick(double t)
    {
        ClearInk(ink);
        Select(0);
        for(int j=1;j<=4;++j)
        {
            const double a=1.97*j+t*1.6/j,dx=.273*j*FMath::Cos(a);
            Lamp(-.18+dx,.112*j*FMath::Sin(a)+.18*dx,.044+j*.012,
                j==2?Amber:j==4?0x71B7FF:IceBlue,.015,2.f);
        }
        Select(1);
        const double angle=-t*1.83;
        for(int j=0;j<17;++j)
        {
            const double a=angle+j*.034;
            Stroke({0.,0.},{.566*FMath::Cos(a),.566*FMath::Sin(a)},.022,j?Line:IceBlue,.008,float(17-j)/15.f);
        }
        for(int j=0;j<5;++j)
        {
            const double a=j*1.82+.19*t,r=.13+.072*j;
            const float echo=float(.68+.86*FMath::Pow(.5+.5*FMath::Cos(a-angle),12.));
            Lamp(r*FMath::Cos(a),r*FMath::Sin(a),.041,j==1?0xFF7044:Amber,.014,echo);
        }
        for(int side:{-1,1})
            for(int j=0;j<6;++j)
            {
                const double w=.29+.183*FMath::Sin(.92*t+side*2.7+j*3.);
                Box(side*(.826+.5*w),.307-j*.145,w,.043,j==2?Amber:Cyan,.006);
            }
        Select(2);
        Lamp(-.75,.04,.055,Amber,.01,1.f+.77f*float(FMath::Sin(4.*t)));
        FVector2D before=FVector2D::ZeroVector;
        for(int j=0;j<=36;++j)
        {
            const double x=.039*j-.04,p=6.9*x-2.8*t;
            const FVector2D next(x,.12+.12*FMath::Sin(p)+.053*FMath::Cos(4.*p));
            if(j)Stroke(before,next,.024,Cyan,.01);
            before=next;
        }
        for(int j=0;j<18;++j)
        {
            const double h=.183+.12*FMath::Cos(3.*t+j*.93);
            Box(j*.078,-.404+h*.5,.047,h,j<14?Line:Amber,.007);
        }
    }
};

// The forward bulkhead is inclined 17.45 degrees. Project onto its glass,
// clipping the ocean to the actual frame. Camera parallax is independent
// for the stars, horizon and direction of the comet. No gameplay collision
// is changed. The 3D instrument and window remain in the room in top view.
struct Bridge
{
    enum Section { Bezel,Live,Field,Horizon,Streak,Count };
    TWeakObjectPtr<UProceduralMeshComponent> deck;
    Instruments marks;
    Mesh pane[3];
    TArray<FVector> xyz;
    TArray<FVector2D> uv;
    TArray<FColor> rgb;
    double next=0.;
    bool textured=false;
    const Plane wall{FVector(35.90,0,6.50),FVector(.30,0,.95394),FVector(-.95394,0,.30)};

    void Framing()
    {
        marks.panel=wall;
        for(int side:{-1,1})
        {
            marks.Box(0.,3.377*side,32.45,.31,0x0B1825,.175);
            marks.Box(0.,3.281*side,32.40,.065,0x49859D,.180);
            marks.Box(16.062*side,0.,.36,6.80,0x172836,.180);
            marks.Box(15.959*side,0.,.04,6.80,0x528698,.185);
            for(double x:{5.94,12.41})
            {
                marks.Box(side*x,0.,.23,6.65,0x07121E,.178);
                marks.Box(side*x,0.,.103,6.63,0x234052,.185);
                for(double y:{-3.,3.})marks.Box(side*x,y,.058,.307,0x62D4FF,.19);
            }
            for(int j=0;j<6;++j)marks.Box((6.41+.36*j)*side,-3.376,.23,.069,0xFEB660,.192);
        }
    }

    void Scene(double t,FVector eye)
    {
        const double dx=FMath::Clamp(eye.Y*.01,-12.,12.);
        const double dy=FMath::Clamp(eye.Z*.01-1.6,-2.,8.);
        auto& stars=pane[0];
        ClearInk(stars);
        Plane background=wall;
        background.Glass(stars,16.,3.31,.071);
        for(auto& v:stars.section.ProcVertexBuffer)
            v.UV0=FVector2D(.323+v.UV0.X*.604-.032*FMath::Sin(.061*t)-dx*.001,
                .238+.249*v.UV0.Y-.019*FMath::Sin(.071*t)+dy*.004);
        auto& ocean=pane[1];
        ClearInk(ocean);
        constexpr double R=19.2,bottom=-3.305;
        const double centre=4.4+1.23*FMath::Sin(.066*t)+dx*.166;
        const double level=-R+.056+.34*FMath::Sin(.046*t)+dy*.115;
        const double span=FMath::Sqrt(R*R-FMath::Square(bottom-level));
        for(int i=0;i<=72;++i)
        {
            const double x=FMath::Lerp(FMath::Max(-16.,centre-span+.002),FMath::Min(16.,centre+span-.002),i/72.);
            const double top=level+FMath::Sqrt(R*R-FMath::Square(x-centre));
            for(int p=0;p<2;++p)
            {
                const double y=p?top:bottom;
                const int k=ocean.Add(wall.PointAt(x,y,.111),wall.normal,FLinearColor::White);
                ocean.section.ProcVertexBuffer[k].UV0=FVector2D(.496+.465*(x-centre)/R,.50-.465*(y-level)/R);
                if(p && i)ocean.Grid(k,2);
            }
        }
        auto& streak=pane[2];
        ClearInk(streak);
        // Keep the entire footprint inside the frame. The tail is to
        // the right of the core. It fades while the comet is off screen.
        const double progress=FMath::Fmod(t+2.,16.)/16.;
        const double cx=FMath::Lerp(12.8,-12.8,progress),cy=2.04-1.42*progress;
        for(int i=0;i<4;++i)
        {
            const double x=i&1?-2.64:2.64;
            const double y=i&2?.66:-.66;
            const int k=streak.Add(wall.PointAt(cx+x,cy+y+.215*x,.144),wall.normal,FLinearColor::White);
            streak.section.ProcVertexBuffer[k].UV0=FVector2D(i&1?1.:0.,i&2?0.:1.);
            if(i==3)streak.Grid(k,2);
        }
        if(auto* part=deck.Get())
            if(auto* mat=Cast<UMaterialInstanceDynamic>(part->GetMaterial(Streak)))
            {
                const float opacity=float(FMath::Min(1.,9.*FMath::Min(progress,1.-progress)));
                mat->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor(3.2f,3.8f,5.f,opacity));
            }
    }

    void Stage(AFrontierPilot& pilot)
    {
        auto* glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/MapOne/M_Dock.M_Dock"));
        if(!glow)return;
        auto* part=NewObject<UProceduralMeshComponent>(&pilot,NAME_None,RF_Transient);
        part->SetMobility(EComponentMobility::Movable);
        part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        part->SetGenerateOverlapEvents(false);
        part->SetCanEverAffectNavigation(false);
        part->SetCastShadow(false);
        deck=part;
        auto* nebula=PlateMaterial(*part,Plate::Nebula,FLinearColor(1.7f,1.7f,1.7f));
        auto* ocean=PlateMaterial(*part,Plate::Ocean,FLinearColor(1.15f,1.15f,1.15f));
        auto* tail=PlateMaterial(*part,Plate::Tail,FLinearColor::White);
        textured=nebula && ocean && tail;
        if(textured)
        {
            Framing();
            part->SetMaterial(Field,nebula);
            part->SetMaterial(Horizon,ocean);
            part->SetMaterial(Streak,tail);
            Scene(0.,FVector::ZeroVector);
            for(int i=Field;i<Count;++i)part->SetProcMeshSection(i,pane[i-Field].section);
        }
        marks.Print();
        part->SetMaterial(Bezel,glow);
        part->SetProcMeshSection(Bezel,marks.ink.section);
        marks.ink.section.Reset(); // release the large, one-time print
        marks.Tick(0.);
        part->SetMaterial(Live,glow);
        part->SetProcMeshSection(Live,marks.ink.section);
        part->RegisterComponent();
    }

    void Upload(UProceduralMeshComponent& part,int index,const Mesh& mesh)
    {
        xyz.Reset(); uv.Reset(); rgb.Reset();
        for(const auto& v:mesh.section.ProcVertexBuffer)
        {
            xyz.Add(v.Position);
            if(index==Live)rgb.Add(v.Color);
            else uv.Add(v.UV0);
        }
        part.UpdateMeshSection(index,xyz,{},uv,rgb,{});
    }
    void Present(AFrontierPilot& pilot,double t,const FVector& eye,bool enabled)
    {
        const bool active=enabled && FMath::Abs(eye.Y)<5300.;
        if(active && !deck.IsValid())Stage(pilot);
        auto* part=deck.Get();
        if(!part)return;
        if(part->IsVisible()!=active)part->SetVisibility(active);
        if(!active || t+1.e-6<next)return;
        next=t+1./30.;
        marks.Tick(t);
        Upload(*part,Live,marks.ink);
        if(textured)
        {
            Scene(t,eye);
            for(int i=Field;i<Count;++i)Upload(*part,i,pane[i-Field]);
        }
    }
};
}
