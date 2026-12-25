// Standalone C++17/20. Does not link Unreal, create a window or touch saves.
#include "../Source/Frontier/FrontierAvatarTitan.h"
#include "../Source/Frontier/FrontierAvatarBreacher.h"
#include "../Source/Frontier/FrontierAvatarMotion.h"
#include "../Source/Frontier/FrontierRigIK.h"
#include "../Source/Frontier/FrontierShowcase.h"
#include <cassert>
#include <cstdio>
#include <vector>

struct BreacherMesh
{
    using P=FrontierBreacher::P;
    std::vector<P> points;
    std::vector<P> normals;
    std::vector<FrontierBreacher::Paint> paint;
    std::vector<std::size_t> indices;
    int faces=0;
    int slitFaces=0;
    bool lens=false;
    void visor(bool active) {assert(active!=lens); lens=active;}
    static double lengthSquared(P v) { return v.x*v.x+v.y*v.y+v.z*v.z; }
    std::size_t vertex(P p,P n,FrontierBreacher::Paint c)
    {
        assert(lengthSquared(p)<70.*70. && std::abs(lengthSquared(n)-1.)<.003);
        assert(c>0 && c<=0xffffff);
        points.push_back(p);
        normals.push_back(n);
        paint.push_back(c);
        return points.size()-1;
    }
    void tri(std::size_t i,std::size_t j,std::size_t k)
    {
        const auto a=points.at(i),b=points.at(j),c=points.at(k);
        const P normal=(b-a).cross(c-a);
        assert(lengthSquared(normal)>1.e-11);
        for(const auto corner:{i,j,k})
        {
            assert(normal.dot(normals[corner])>0.);
            indices.push_back(corner);
        }
        if(lens) ++slitFaces;
        ++faces;
    }
    // Sample the foremost surface along the local forward axis. The
    // backing plate or the shoulder harness must not bury the cartridges.
    bool shellVisible(double y,double z,std::size_t begin) const
    {
        double depth=0.;
        FrontierBreacher::Paint c=0;
        const P sample{0.,y,z};
        for(std::size_t i=begin;i<indices.size();i+=3)
        {
            const P a=points[indices[i]],b=points[indices[i+1]],d=points[indices[i+2]];
            const double area=(b-a).cross(d-a).x;
            if(area<=1.e-9) continue;
            const double u=(b-sample).cross(d-sample).x/area;
            const double v=(d-sample).cross(a-sample).x/area;
            const double w=1.-u-v;
            const double x=a.x*u+b.x*v+d.x*w;
            if(u<0. || v<0. || w<0. || x<=depth) continue;
            depth=x;
            c=paint[indices[i]];
        }
        return (c>>16)>3*((c>>8)&255);
    }
};

static void checkBreacher(bool detailed)
{
    BreacherMesh mesh;
    FrontierBreacher::Paints kit;
    FrontierBreacher::Suit<BreacherMesh> rig{mesh,kit,detailed};
    int ambient=0;
    for(int i=0;i<19;++i)
    {
        const auto start=mesh.points.size();
        const auto firstIndex=mesh.indices.size();
        rig.joint(i);
        assert(rig.shade.count<FrontierBreacher::Shelter::Capacity);
        for(std::size_t j=start;j<mesh.points.size();++j)
        {
            const double k=rig.shade.light(mesh.points[j],mesh.normals[j]);
            assert(k>=.25 && k<=1.);
            if(k<.9) ++ambient;
        }
        assert(mesh.points.size()>start+50);
        if(i==1)
            for(int j=-2;j<=2;++j)
                assert(mesh.shellVisible(-11.5+4.05*j-.276*2.7,23.5+1.16*j+.961*2.7,firstIndex));
        if(i==5 || i==13)
        {
            bool heel=false,toe=false;
            for(std::size_t j=start;j<mesh.points.size();++j)
            {
                const auto p=mesh.points[j];
                assert(p.z>=-16.26 && p.x>=-11.75 && p.x<=24.55);
                if(p.z> -16.1) continue;
                heel|=std::abs(p.x-FrontierRigIK::Heel)<2.5;
                toe|=std::abs(p.x-FrontierRigIK::Toe)<2.5;
            }
            assert(heel && toe);
        }
    }
    const int body=mesh.faces;
    assert(ambient>100);
    std::printf("Plate contact shadow: %d / %zu vertices with >10%% occlusion\n",ambient,mesh.points.size());
    rig.shade.count=0;
    FrontierBreacher::Shelter shadow{};
    shadow.add({0,0,0},FrontierBreacher::X,FrontierBreacher::Y,FrontierBreacher::Z,{4.,4.,4.});
    assert(shadow.light({4,0,0},{1,0,0})==1.);
    assert(shadow.light({5,0,0},{1,0,0})==1.);
    assert(shadow.light({5,0,0},{-1,0,0})<shadow.light({8,0,0},{-1,0,0}));
    assert(shadow.light({5,0,0},{0,1,0})<1.);
    assert(shadow.light({15,0,0},{-1,0,0})==1.);
    assert(!mesh.lens && mesh.slitFaces==8);
    rig.hand(-1.,true);
    assert(body<50000 && body>7500 && mesh.faces>body+330);
    if(!detailed) assert(body<20000);
    std::printf("Breacher %s: %d body triangles, %d first person glove triangles, 19 joints\n",
        detailed?"high":"mobile",body,mesh.faces-body);
    // The game uses a cutaway glove when separate moving fingers are bound.
    // A palm must remain behind the fingers in both views without duplicating
    // the static trigger or baking the left fingers back into the wrist.
    for(int view=0;view<3;++view)
    {
        const double side=view==2 ? 1.:-1.;
        const int before=mesh.faces;
        rig.shade.count=0;
        rig.hand(side,view==0,true);
        const int palm=mesh.faces-before;
        rig.shade.count=0;
        rig.hand(side,view==0,false);
        const int whole=mesh.faces-before-palm;
        assert(palm>100 && palm<whole);
    }
}

int main()
{
    for (int role:{3,5})
    {
        int aiming=0;
        double previous=0.;
        for(int frame=0;frame<=18*120;++frame)
        {
            const auto pose=FrontierShowcase::Sample(role,double(frame)/120.);
            assert(pose.Raise>=0. && pose.Raise<=1.);
            assert(std::abs(pose.Raise-previous)<.026);
            if(pose.Raise>.80) ++aiming;
            previous=pose.Raise;
        }
        assert(aiming>=30 && aiming<120);
        for(double time:{0.,1.34,role==3?5.95:9.25})
        {
            const auto pose=FrontierShowcase::Sample(role,time);
            assert((role==5?-22.:-23.)+29.*pose.Raise<=-14.);
        }
    }
    using namespace FrontierAvatarMotion;
    using namespace FrontierRigIK;
    for (int I=0;I<360;++I)
    {
        const double Yaw=I*FrontierAvatarTitan::FSculpt::Pi/180.;
        const double S=.2*std::cos(Yaw)-.5*std::sin(Yaw),F=.5*std::cos(Yaw)+.2*std::sin(Yaw);
        const double Inv=1./std::sqrt(1.+S*S+F*F);
        const auto Sample=[&](double X){ return Contact(4.+X*F,-F*Inv,-S*Inv,Inv); };
        const auto Boot=FootPlane(Sample(Heel),Sample(Toe));
        assert(Boot.Valid && std::abs(Boot.Rise-4.)<1.e-6);
        assert(std::abs(Boot.Forward-F)<1.e-6 && std::abs(Boot.Side-S)<1.e-6);
    }
    const auto Flat=[](double Z){return Contact(Z,0.,0.,1.);};
    assert(!FootPlane(Flat(-420.),Flat(180.)).Valid);
    assert(!Contact(0.,-.8,0.,.6).Valid);
    assert(FootPlane(Flat(2.5),Flat(-450.)).Rise==2.5);
    assert(FootPlane(Flat(0.),Flat(16.)).Rise==16.);
    assert(FootPlane(Flat(0.),Flat(16.)).Forward==0.);
    std::printf("PASS: heel/toe contact in 360 orientations, bridge edge, lower deck, step and steep face\n");
    const FrontierAvatarTitan::FSculpt Suit;
    std::size_t Vertices=0,Triangles=0;
    for (int I=0;I<19;++I)
    {
        const auto& Part=Suit.Parts[I];
        assert(Part.Faces.empty()==(I==9 || I==10));
        for (const auto& Vertex:Part.Vertices)
        {
            assert(Vertex.Position.Dot(Vertex.Position)<.85);
            assert(std::abs(Vertex.Normal.Dot(Vertex.Normal)-1.)<1.e-6);
            assert(Vertex.Tint>0 && Vertex.Tint<=0xFFFFFFu);
        }
        for(const auto& Face:Part.Faces)
        {
            for(const auto Corner:{Face.A,Face.B,Face.C}) assert(Corner>=0 && std::size_t(Corner)<Part.Vertices.size());
            const auto A=Part.Vertices[Face.A].Position,B=Part.Vertices[Face.B].Position,C=Part.Vertices[Face.C].Position;
            const auto N=(B-A).Cross(C-A);
            assert(N.Dot(N)>1.e-23);
        }
        Vertices+=Part.Vertices.size(); Triangles+=Part.Faces.size();
    }
    assert(Vertices>10000 && Triangles>16000);
    std::printf("Titan: %zu joint-local vertices, %zu triangles on 17 of 19 bones\n",Vertices,Triangles);
    checkBreacher(false);
    checkBreacher(true);
    int Cycles=0;
    for (int I=0;I<6;++I)
    {
        // Sweep conservative end points of the helmet, soles, backpack and
        // lowered barrel. This checks camera maths, not the rendered image.
        const auto Lens=PortraitLens(I);
        const double Rad=FrontierAvatarTitan::FSculpt::Pi/180.;
        const double Cp=std::cos(Rad*Lens.Pitch),Sp=std::sin(Rad*Lens.Pitch);
        const double Tip[]={114,95,80,97,102,97};
        for(int Yaw=0;Yaw<360;++Yaw)
        {
            const double C=std::cos(Yaw*Rad),S=std::sin(Yaw*Rad);
            const auto Check=[&](double X,double Y,double Z)
            {
                X-=Lens.CentreX; Y-=Lens.CentreY;
                const double Forward=Lens.Distance-X*C+Y*S,Up=Z-Lens.Height;
                const double Depth=Forward*Cp+Up*Sp;
                const double HalfWidth=Depth*std::tan(Rad*Lens.HorizontalDegrees*.5);
                assert(std::abs(X*S+Y*C)<HalfWidth*.98);
                assert(std::abs(Up*Cp-Forward*Sp)<HalfWidth*Lens.PixelsHigh/Lens.Width*.98);
            };
            for(double Side:{-1.,1.})
            {
                Check(-18,30*Side,0); Check(31,30*Side,0);
                Check(23,20*Side,209); Check(-50,35*Side,180);
                if(I==5) { Check(23,24*Side,213); Check(21,57*Side,183); }
                Check(Tip[I],I==4?49.+Side*16.:14.5+Side*10.,82);
            }
        }
        for(int Fps:{30,60,120})
        {
            FIdle Prev=Idle(I,0,0);
            for (int Frame=1;Frame<=24*Fps;++Frame)
            {
                const double T=double(Frame)/Fps;
                const auto Current=Idle(I,T,T);
                if(I==5)
                {
                    const auto P=FrontierShowcase::Sample(I,T);
                    assert(P.Check+P.Wave+P.Vest<=1.);
                    assert(std::abs(P.Yaw)<=24 && std::abs(P.Pitch)<=27);
                }
                assert(std::abs(Current.Shift)<1.8 && std::abs(Current.HeadYaw)<=27.);
                assert(std::abs(Current.HeadYaw-Prev.HeadYaw)<99./Fps);
                assert(std::abs(Current.Breath-Prev.Breath)<3./Fps);
                Prev=Current;
            }
        }
        for (int Style=0;Style<=(I==4?1:0);++Style)
        {
            const bool Laser=Style!=0;
            const auto Fire=Stance(I,Laser);
            assert(Kick(0,Fire)==Fire.Strength && Kick(.3,Fire)==0);
            for (int W=0;W<=20;++W)
            {
                const double Length=W*.1-1.;
                const auto Rest=Reload(I,Laser,-1,Length);
                const auto Full=Reload(I,Laser,1,Length);
                assert(Rest.X==Full.X && Rest.Y==Full.Y && Rest.Z==Full.Z);
                assert(Rest.HandX==Full.HandX && Rest.HandY==Full.HandY && Rest.HandZ==Full.HandZ);
                assert(Phase(2,2)==0 && Phase(0,2)<0 && Phase(.5,2)==.75);
                for (int Step=0;Step<=1000;++Step)
                {
                    const double T=Step/1000.;
                    const auto P=Reload(I,Laser,T,Length);
                    if (T>=.2 && T<=.76) assert(P.HandX==P.X && P.HandY==P.Y && P.HandZ==P.Z);
                    assert(P.Drop>=0 && P.Drop<=1 && P.Scale>=0 && P.Scale<=1);
                    assert(P.Grasp>=0 && P.Grasp<=1 && P.Hold>=0 && P.Hold<=1);
                    if (T<.45 || T>=.69) assert(P.Scale==0.);
                }
                ++Cycles;
            }
        }
    }
    std::printf("PASS: 2160 portrait angles, 6 idle tracks at 30/60/120 fps, %d feed cycles, cartridge and palm lock\n",Cycles);
}
