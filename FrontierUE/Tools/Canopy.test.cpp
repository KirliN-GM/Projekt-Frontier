// Standalone C++17 geometry and orbit tests. UE render checks in CheckSkies.ps1.
#include "../Source/Frontier/FrontierCanopy.h"
#include <cassert>
#include <cstdio>

namespace
{
using namespace FrontierCanopy;

struct Audit
{
    int triangles=0,lights=0;
    double bottom=1000.,top=-1000.,left=1000.,right=-1000.;
    void tri(Point a,Point b,Point c,Tone paint)
    {
        assert(paint<=Bulb);
        const Point n=Cross(b-a,c-a);
        assert(Dot(n,n)>1.e-12);
        for(Point p:{a,b,c})
        {
            assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
            left=std::min(left,p.y);
            right=std::max(right,p.y);
            bottom=std::min(bottom,p.z);
            top=std::max(top,p.z);
        }
        ++triangles;
        if(paint==Bulb)++lights;
    }
    void quad(Point a,Point b,Point c,Point d,Tone paint)
    {
        tri(a,b,c,paint);
        tri(a,c,d,paint);
    }
};

void CheckRoof(int map,int count,bool fine)
{
    const Roof design(map,count);
    Audit shell;
    design.Shell(shell);
    assert(shell.triangles==10 && shell.left==-design.halfWidth && shell.right==design.halfWidth);
    int total=shell.triangles;
    for(int sector=-1;sector*50.<design.end;++sector)
    {
        Audit cell;
        design.Cell(cell,sector,fine);
        if(FrontierMissions::Voyage(map))
        {
            // The follow camera is highest with a -25 degree aim at the
            // apex of a 3 m jump from a 4.5 m deck. Include a near-plane margin.
            const double angle=25.*3.141592653589793/180.;
            const double maxEye=4.5+3.+.98+.71+3.05*std::sin(angle)+.53*std::cos(angle);
            assert(cell.bottom>maxEye+.25);
            assert(cell.left>=-design.halfWidth-.001 && cell.right<=design.halfWidth+.001);
        }
        else assert(cell.bottom>(map==1?11.:8.+3.+2.8));
        assert(cell.top<=design.level+.01 && cell.lights>0);
        assert(cell.triangles<6400);
        total+=cell.triangles;
    }
    std::printf("roof %d fine=%d triangles=%d\n",map,int(fine),total);
}

void CheckOrbits(int map)
{
    Audit carrier;
    Carrier(carrier,map);
    assert(carrier.top>55. && carrier.bottom< -30. && carrier.lights>=60);
    assert(carrier.triangles<3000);
    for(int layer=Dusk;layer<Layers;++layer)
    {
        const Layer part=Layer(layer);
        const auto initial=Resolve(part,map,0.);
        const auto moved=Resolve(part,map,1.);
        assert(moved.pitch!=initial.pitch || moved.roll!=initial.roll || moved.yaw!=initial.yaw);
        for(int i=0;i<3600;++i)
        {
            const auto o=Resolve(part,map,double(i));
            assert(std::isfinite(o.pitch) && std::isfinite(o.yaw) && std::isfinite(o.roll));
            if(part!=Stars && part!=Dusk)
            {
                // Fog ends at 680 m. Account for the carrier's elongated
                // profile, the full width of the rings and the long trails.
                const double extent=part==Ark?198.:part==Giant?351.:part==Moon?137.:part==FarWorld?161.:0.;
                assert(o.radius-extent>680.);
                if(part==Ice || part==Ember)assert(o.radius>680.); // tangential trails
                assert(o.pitch>10. && o.pitch<53.);
            }
        }
    }
}
}
int main()
{
    const int sectors[]={5,5,10,6,6,8,9,10,11,12,12,12,12,12,12};
    for(int map:{1,3,7,8,10,12,13})
        for(bool fine:{false,true})CheckRoof(map,sectors[map-1],fine);
    for(int map:{18,19,20,21})
        for(bool fine:{false,true})CheckRoof(map,12,fine);
    for(int map:{2,4,5,6,9,11,14,15,17})CheckOrbits(map);
    std::puts("PASS 11 sealed venues (detail + mobile), 9 open skies, 1 h of precise orbital samples per map");
}
