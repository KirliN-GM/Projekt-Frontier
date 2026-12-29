#pragma once
#include "FrontierCanopy.h"
#include "FrontierLanding.inl"
#include "ProceduralMeshComponent.h"

namespace FrontierCanopy
{
// Reuse the cooked dock emissive shader. Its vertex RGB is linear, alpha
// weights the emissive channel, and the atlas sample stays at one texel.
inline FLinearColor Hue(uint32 code)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(code>>16),uint8(code>>8),uint8(code)));
}

struct Mesh
{
    FProcMeshSection section;
    explicit Mesh(int32 vertices=0)
    {
        section.ProcVertexBuffer.Reserve(vertices);
        section.ProcIndexBuffer.Reserve(vertices*5);
    }
    int32 Add(FVector at,FVector normal,FLinearColor light)
    {
        auto& v=section.ProcVertexBuffer.AddDefaulted_GetRef();
        v.Position=at*100.;
        v.Normal=normal;
        FVector tangent,bitangent;
        normal.FindBestAxisVectors(tangent,bitangent);
        v.Tangent=FProcMeshTangent(tangent,false);
        v.UV0=FVector2D(.5,.5);
        v.Color=(light*.48f).ToFColor(false);
        v.Color.A=255;
        section.SectionLocalBox+=v.Position;
        return section.ProcVertexBuffer.Num()-1;
    }
    void Face(int32 a,int32 b,int32 c)
    {
        const auto& v=section.ProcVertexBuffer;
        const FVector normal=FVector::CrossProduct(v[b].Position-v[a].Position,v[c].Position-v[a].Position);
        if (normal.SizeSquared()<.0001) return;
        if (normal.Dot(v[a].Normal)>0) Swap(b,c);
        section.ProcIndexBuffer.Add(a);
        section.ProcIndexBuffer.Add(b);
        section.ProcIndexBuffer.Add(c);
    }
    void Grid(int32 current,int32 width)
    {
        Face(current,current-1,current-width);
        Face(current-1,current-width-1,current-width);
    }

    // A slowly rotating star field on a second sphere. Feather the largest
    // stars with a coloured halo in the same opaque draw as the pinpoint stars.
    void Starfield(int32 map,bool fine)
    {
        FRandomStream random(5740+map);
        constexpr uint32 colors[]={0xFFC391,0xF5EEEF,0xC4EAFF,0x98B8FF,0x78E3FC};
        for(int i=0;i<(fine?3100:1950);++i)
        {
            FVector dir=random.VRand();
            dir.Z=FMath::Abs(dir.Z);
            if(dir.Z<.075)continue;
            FVector u,w;
            dir.FindBestAxisVectors(u,w);
            const FVector at=dir*1620.;
            const float size=random.FRand();
            const auto color=Hue(colors[random.RandRange(0,4)]);
            const double radius=1.38+2.16*size*size*size;
            const auto core=color*(.49f+1.65f*size);
            if(size>.945f)
            {
                const int32 start=Add(at,-dir,core*1.25f);
                const auto edge=color*.12f;
                Add(at+u*radius*3.,-dir,edge);
                Add(at-w*radius,-dir,edge);
                Add(at-u*radius*3.,-dir,edge);
                Add(at+w*radius,-dir,edge);
                for(int j=0;j<4;++j)Face(start,start+j+1,start+(j+1)%4+1);
            }
            else
            {
                int32 a=Add(at+u*radius,-dir,core);
                Add(at+w*radius,-dir,core);
                Add(at-u*radius,-dir,core);
                Add(at-w*radius,-dir,core);
                Face(a,a+1,a+2);
                Face(a,a+2,a+3);
            }
        }
    }

    void Skydome(int32 map,bool fine)
    {
        const auto& site=FrontierLanding::Profiles[map-1];
        const auto tint=Hue(site.Horizon);
        const auto deep=Hue(site.Zenith);
        const auto gas=Hue(site.Lamp);
        const FVector sun=FRotator(5.,-61.+map*.9,0.).Vector();
        const int rows=fine?52:39,cols=fine?128:92;
        for(int i=0;i<=rows;++i)
        for(int j=0;j<=cols;++j)
        {
            // Reserve most vertices for the horizon and upper hemisphere.
            const double v=i/double(rows);
            const FVector dir=FRotator(v<.18?-90.+v*500.:(v-.18)*90./.82,360.*j/cols,0.).Vector();
            const float x=float(dir.X),y=float(dir.Y),z=float(dir.Z);
            const float air=FMath::Exp(-5.3f*FMath::Abs(z));
            const float solar=FMath::Max(0.f,float(dir.Dot(sun)));
            const float cloud=z-.57f+.31f*y+.077f*FMath::Sin(5*x+3*y);
            const float dust=.56f+.26f*FMath::Sin(17*x+12*y+6*z)+.14f*FMath::Cos(31*x-12*y+24*z);
            const float mist=FMath::Exp(-FMath::Abs(cloud)*8.f)*dust;
            auto color=Hue(0x121A36)+deep*(.095f+.33f*air)+tint*(.55f*air)
                +(gas*.085f+tint*.16f)*mist
                +Hue(0xFFE2BE)*(.34f*FMath::Pow(solar,30.f)+1.4f*FMath::Pow(solar,730.f));
            if(map==6 || map==15 || map==14)
            {
                const float arc=z-.46f-.13f*FMath::Sin(8*x+7*y);
                color+=gas*(.23f*FMath::Exp(-FMath::Abs(arc)*19.f)*dust);
            }
            const int32 k=Add(dir*1750.,-dir,color);
            section.ProcVertexBuffer[k].UV0=FVector2D(double(j)/cols,.5-FMath::Asin(dir.Z)/PI*.998);
            if(i && j)Grid(k,cols+1);
        }
    }

    // A lit sphere with a darker hemisphere, turbulence around the
    // equatorial bands, grazing blue scattering and gaps in the ice rings.
    void World(int32 map,Layer item,bool fine)
    {
        const auto& site=FrontierLanding::Profiles[map-1];
        const bool ringed=item==Giant;
        const double radius=ringed?222.:item==Moon?137.:161.;
        const FLinearColor mineral=Hue(item==Moon?site.Beacon:item==FarWorld?site.Lamp:site.Horizon);
        const auto base=Hue(0x25314D);
        const auto belt=Hue(item==Moon?0xB58E73:site.Trim);
        const auto light=FVector(-.27,-.78,.57).GetSafeNormal();
        const int cols=ringed?(fine?104:76):48,rows=ringed?(fine?68:50):29;
        for(int i=0;i<=rows;++i)
        for(int j=0;j<=cols;++j)
        {
            const FVector dir=FRotator(180.*i/rows-90.,360.*j/cols,0.).Vector();
            const float x=float(dir.X),y=float(dir.Y),z=float(dir.Z);
            const float rays=FMath::Max(0.f,float(dir.Dot(light)));
            const float rim=FMath::Clamp(1.f+float(dir.X)+float(radius/1300.),0.f,1.f);
            const float spiral=z+.026f*FMath::Sin(12*y+4*x)+.016f*FMath::Sin(19*y-22*z+6*x);
            const float noise=FMath::Sin(37*z+8*x)*FMath::Sin(28*y+15*z);
            const float layer=ringed?(.47f+.25f*FMath::Cos(16*spiral)+.17f*FMath::Sin(44*spiral)+.11f*noise):
                (.53f+.14f*noise+.23f*FMath::Cos(9*y+8*x)*FMath::Sin(13*z+8*y));
            const auto albedo=mineral*layer+belt*((1.f-layer)*.63f)+Hue(0xD6E4ED)*(.089f+.12f*layer);
            const auto halo=Hue(0x86D6FF)*(.11f+.65f*rays)+mineral*.11f;
            const auto tint=base*.42f+albedo*(.035f+1.06f*rays)+halo*(rim*rim*rim*rim*rim);
            const int32 k=Add(dir*radius,dir,tint);
            // Orthographic plate on the visible hemisphere. The projected
            // limb is just inside the equator at this orbital distance.
            if(item==Moon)section.ProcVertexBuffer[k].UV0=FVector2D(.496+.466*dir.Y,.5-.466*dir.Z);
            if(i && j)Grid(k,cols+1);
        }
        if(!ringed)return;
        const FVector u(0,1,0),w=FVector(-1.,0,.236).GetSafeNormal();
        const FVector normal=w.Cross(u);
        constexpr float width[]={1.21f,1.235f,1.26f,1.29f,1.30f,1.44f,1.45f,1.51f,1.56f,1.575f};
        for(int ring=0;ring<5;++ring)
        {
            for(int j=0;j<=88;++j)
            {
                const double angle=Tau*j/88.;
                const FVector a=u*FMath::Cos(angle)+w*FMath::Sin(angle);
                const float illuminate=a.Dot(light)<-.68?.12f:1.f;
                const auto color=(Hue(0xC6D9F9)*.58f+mineral*.31f)*illuminate;
                Add(a*(radius*width[2*ring]),normal,color*(ring==2?.27f:.49f));
                const int32 k=Add(a*(radius*width[2*ring+1]),normal,color*(ring==1?.38f:.89f));
                if(j)Grid(k,2);
            }
        }
    }

    void Comet(bool hot)
    {
        const auto color=Hue(hot?0xFFAB67:0x74D7FF);
        const FVector normal(-1,0,0);
        const auto core=Hue(0xF9FEFF)*1.95f;
        const int32 centre=Add({},normal,core);
        for(int i=0;i<=10;++i)
        {
            const int32 k=Add(FVector(0,3.8*FMath::Cos(i*Tau/10.),3.8*FMath::Sin(i*Tau/10.)),normal,color);
            if(i)Face(centre,k-1,k);
        }
        for(int strand=0;strand<3;++strand)
        for(int i=0;i<=9;++i)
        {
            const double p=i/9.,w=(strand?.76:2.86)*(1.-p);
            const FVector at(.3+strand,-p*(strand?96.:163.),(strand==1?-8.:strand==2?15.:6.)*p*p);
            const auto tint=(i==0?core:color)*float((1.-.86*p)*(strand?.64:1.));
            Add(at+FVector(0,0,w),normal,tint);
            const int32 k=Add(at-FVector(0,0,w),normal,tint);
            if(i)Grid(k,2);
        }
    }
};
}
