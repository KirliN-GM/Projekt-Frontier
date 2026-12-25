// Standalone test of the exact fixed-step dynamics used by the game.
#include "../Source/Frontier/FrontierRagdoll.h"
#include "../Source/Frontier/FrontierDeathMotion.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

namespace
{
using namespace FrontierRagdoll;
struct V
{
    double X=0,Y=0,Z=0;
    V()=default;
    V(double A,double B,double C):X(A),Y(B),Z(C) {}
    V operator+(V B)const {return {X+B.X,Y+B.Y,Z+B.Z};}
    V operator-(V B)const {return {X-B.X,Y-B.Y,Z-B.Z};}
    V operator*(double Scale)const {return {X*Scale,Y*Scale,Z*Scale};}
};
TBody<V> Make(int Role,V Away,int Scene)
{
    const bool Heavy=Role>=4;
    TBody<V> Body{};
    V* P=Body.P;
    P[Belt]={0,0,110};
    P[Chest]={0,0,161};
    P[Helmet]={2,0,185};
    for(int J=0;J<=Stride;J+=Stride)
    {
        const double Side=J?1.:-1.;
        P[HipL+J]={0,Side*14.,109};
        P[LegL+J]={12,Side*16.,62};
        P[BootL+J]={0,Side*18.,16};
        P[ArmL+J]={0,Side*30.,161};
        P[ForearmL+J]={12,Side*36.,128};
        P[HandL+J]={39,Side*24.,139};
    }
    P[Handle]={39,24,139};
    P[Barrel]={Heavy?140.:110.,24,140};
    const V Floor=Scene==2?Unit(V(.2,-.12,1),V(0,0,1)):V(0,0,1);
    Body.Plane(Floor,V(0,0,Scene==1?-530.:0.));
    if(Scene==3)
    {
        Body.Plane(V(0,-1,0),V(0,49,0));
        Body.Plane(V(-1,0,0),V(55,0,0));
    }
    const V Velocity=Scene==1 ? V(288,-136,471) : V(0,0,0);
    Body.Start(Role,Away,Velocity,.7);
    return Body;
}
}

int main()
{
    int Enemies=0;
    for(int Model=0;Model<42;++Model)
    for(float Force : {0.f,.67f,1.f,1.4f})
    for(int Hz : {15,30,60,144})
    {
        const double H=Model>=26?355.:Model==12?82.:Model==23?115.:194.;
        double Prior=0.;
        for(int I=0;I<=Hz;++I)
        {
            const FrontierDeathMotion::FThrow D(double(I)/Hz,H,Force,Model>=26);
            assert(D.Slide>=Prior && D.Slide<=H*.23 && D.Height>=0 && D.Height<=H*.1);
            assert(std::isfinite(D.Bend) && std::abs(D.Bend)<.4f);
            if(!I)assert(!D.Slide && !D.Height);
            if(I==Hz)assert(!D.Height);
            Prior=D.Slide;
        }
        ++Enemies;
    }
    std::printf("PASS: %d enemy recoil and landing trajectories across 42 model IDs\n",Enemies);
    int Cases=0;
    double MaxError=0,MaxOffset=0,MaxMotion=0;
    for(int Role=0;Role<6;++Role)
    for(int D=0;D<12;++D)
    for(int Scene=0;Scene<4;++Scene)
    {
        const V Away(std::cos(D*.523598775598),std::sin(D*.523598775598),0);
        auto Body=Make(Role,Away,Scene);
        assert(Body.Constraints==38 && Body.Steps==0);
        for(int Step=1;Step<=int(Duration*Rate);++Step)
        {
            Body.Advance(Step*Dt);
            assert(Body.Steps==Step);
            for(int I=0;I<Points;++I)
            {
                const auto P=Body.P[I];
                assert(std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z));
                for(int K=0;K<Body.Surfaces;++K)
                {
                    const auto& S=Body.Planes[K];
                    assert(Dot(P,S.N)-S.H-Body.Radius[I]>-.001);
                }
                if(Step==int(Duration*Rate))
                    MaxMotion=std::max(MaxMotion,Length(P-Body.Prev[I]));
            }
            if(Scene==0 && Step==18)
                assert(Dot(Away,Body.P[Chest])>7.);
            if(Step>8) for(int K=0;K<Body.Constraints;++K)
            {
                const auto& L=Body.Links[K];
                if(L.Min!=L.Max)continue;
                const auto Error=std::abs(Length(Body.P[L.A]-Body.P[L.B])-L.Max);
                MaxError=std::max(MaxError,Error);
            }
        }
        const V End=Body.P[Chest];
        const auto& Ground=Body.Planes[0];
        MaxOffset=std::max(MaxOffset,Dot(End,Ground.N)-Ground.H);
        Body.Advance(10.);
        assert(Length(End-Body.P[Chest])==0.);
        for(int Hz:{15,30,60,144})
        {
            auto Other=Make(Role,Away,Scene);
            for(int Frame=0;Frame<=Hz*3;++Frame)
                Other.Advance(double(Frame)/Hz);
            assert(Other.Steps==Body.Steps);
            for(int I=0;I<Points;++I)
                assert(Length(Other.P[I]-Body.P[I])==0.);
            ++Cases;
        }
    }
    std::printf("worst constraint error %.3f cm, chest height %.3f cm, terminal motion %.3f cm/step\n",
        MaxError,MaxOffset,MaxMotion);
    std::fflush(stdout);
    assert(MaxError<3. && MaxOffset<64. && MaxMotion<.75);
    std::printf("PASS: %d trajectories, six roles, twelve impact directions, four scenes, four frame rates\n",Cases);
}
