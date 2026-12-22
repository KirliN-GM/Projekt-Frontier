// Standalone C++17/20. Does not link Unreal, create a window or touch saves.
#include "../Source/Frontier/FrontierAvatarTitan.h"
#include "../Source/Frontier/FrontierAvatarMotion.h"
#include "../Source/Frontier/FrontierRigIK.h"
#include <cassert>
#include <cstdio>

int main()
{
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
    int Cycles=0;
    for (int I=0;I<5;++I)
    {
        // Sweep conservative end points of the helmet, soles, backpack and
        // lowered barrel. This checks camera maths, not the rendered image.
        const auto Lens=PortraitLens(I);
        const double Rad=FrontierAvatarTitan::FSculpt::Pi/180.;
        const double Cp=std::cos(Rad*Lens.Pitch),Sp=std::sin(Rad*Lens.Pitch);
        const double Tip[]={114,95,80,97,102};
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
    std::printf("PASS: 1800 portrait angles, 5 idle tracks at 30/60/120 fps, %d feed cycles, cartridge and palm lock\n",Cycles);
}
