#include "../Source/Frontier/FrontierFlight.h"
#include "../Source/Frontier/FrontierScore.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace FrontierFlight;
    assert(Pitch(40,1,1,false,false,.1f)==0.f);
    assert(Pitch(-37,-1,1,true,true,.1f)==0.f);
    assert(Pitch(10,.09f,0,false,true,.05f)==10.f);
    for (int FPS : {30,60,120})
    {
        float Angle=0.f;
        for (int N=0;N<FPS/2;++N) Angle=Pitch(Angle,1,0,false,true,1.f/FPS);
        assert(std::abs(Angle-35.f)<.001f);
        for (int N=0;N<FPS;++N) Angle=Pitch(Angle,0,1,false,true,1.f/FPS);
        assert(Angle==55.f);
        for (int N=0;N<2*FPS;++N) Angle=Pitch(Angle,0,-1,false,true,1.f/FPS);
        assert(Angle==-50.f);
    }
    assert(BossHit(-500,0,123,1,0,0,1000)==370);
    assert(BossHit(-500,0,123,1,0,0,369)<0);
    assert(BossHit(-500,131,123,1,0,0,1000)<0);
    assert(BossHit(-500,0,500,1,0,0,1000)<0);
    assert(BossHit(-500,0,500,.8,0,-.6,1000)>0);
    assert(BossHit(-500,0,123,.8,0,.6,1000)<0);
    assert(BossHit(500,0,123,1,0,0,1000)<0);
    int Peak=0;
    double Energy=0.;
    for(int I=0;I<FrontierScore::Length;++I)
    {
        const int V=FrontierScore::Sample(I);
        Energy+=V*V;
        Peak=std::max(Peak,std::abs(V));
        if (I%FrontierScore::Bar==0) assert(V==0);
    }
    assert(std::abs(FrontierScore::Sample(FrontierScore::Length-1))<10);
    assert(Peak<30000 && Peak>5000 && Energy>1.e10);
    std::printf("PASS: aim 30/60/120 fps, range, barriers, 24 s score (peak %d, RMS %.1f)\n",
        Peak,std::sqrt(Energy/FrontierScore::Length));
}
