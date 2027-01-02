// Build with C++17 and assertions enabled. Habitat.test.cpp additionally
// verifies actual jumps and traversal clearances against authored dimensions.
#include "../Source/Frontier/FrontierHabitat.h"
#include "../Source/Frontier/FrontierMissions.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <set>

namespace
{
using namespace FrontierHabitat;

struct Inspection
{
    const ShieldSite* anchor=nullptr;
    unsigned triangles=0;
    std::uint64_t digest=14695981039346656037ull;
    Point low{1000.,1000.,1000.},high{-1000.,-1000.,-1000.};

    void hash(std::uint64_t n)
    {
        digest=(digest^n)*1099511628211ull;
    }

    void tri(Point a,Point b,Point c,Tone paint)
    {
        const Point n=Cross(b-a,c-a);
        assert(Dot(n,n)>1.e-14 && paint<=Bulb);
        hash(paint);
        ++triangles;
        for(Point p:{a,b,c})
        {
            for(double d:{p.x,p.y,p.z})
            {
                assert(std::isfinite(d));
                hash(std::uint64_t(std::llround(d*100000.)));
            }
            if(anchor)
            {
                const Point local=p-anchor->Centre(),h=anchor->Span()*.5;
                const double margin=(local.z+h.z>.06)?.069:.48;
                assert(std::abs(local.x)<h.x+margin && std::abs(local.y)<h.y+margin);
                assert(std::abs(local.z)<h.z+.035);
            }
            low={std::fmin(low.x,p.x),std::fmin(low.y,p.y),std::fmin(low.z,p.z)};
            high={std::fmax(high.x,p.x),std::fmax(high.y,p.y),std::fmax(high.z,p.z)};
        }
    }

    void quad(Point a,Point b,Point c,Point d,Tone paint)
    {
        assert(Dot(Cross(b-a,c-a),Cross(c-a,d-a))>0.);
        tri(a,b,c,paint);
        tri(a,c,d,paint);
    }
};

Inspection dress(const ShieldSite& site)
{
    Inspection pass;
    pass.anchor=&site;
    Studio<Inspection> art(pass,site.level,true);
    const Point forward=site.level==1?Y:X;
    art.CaseDetail(site,forward,Cross(Z,forward),site.depth*.005,site.width*.005,site.height*.01);
    return pass;
}
}

int main()
{
    using namespace FrontierHabitat;
    int checked=0,patches=0;
    std::set<int> levels;
    std::set<std::uint64_t> distinct;
    for(const auto& site:Shields)
    {
        const Inspection before=dress(site);
        assert(before.triangles>=500);
        Inspection full,low;
        Studio<Inspection>(full,site.level,true).Shelter(site);
        Studio<Inspection>(low,site.level,false).Shelter(site);
        assert(full.triangles>=low.triangles+before.triangles);
        assert(dress(site).digest==before.digest);
        assert(distinct.insert(before.digest).second);
        levels.insert(site.level);
        ++checked;
    }
    assert(levels.size()==FrontierMissions::Count);
    for(int id:levels)
    {
        assert(FrontierMissions::Playable(id));
        if(id==1 || FrontierMissions::Voyage(id))continue;
        for(int i=2;i<120;++i)
        {
            Inspection patch;
            Studio<Inspection> art(patch,id,true);
            const Point origin={i*5.+2.5,i%2?3.96:-3.96,.052};
            art.GroundFringe(origin,i);
            if(id==2 && origin.x>=42. && origin.x<112.)
            {
                assert(!patch.triangles);
                continue;
            }
            ++patches;
            assert(patch.triangles>=40 && patch.low.z<=0. && patch.high.z<.3);
            assert(patch.low.x>origin.x-1.6 && patch.high.x<origin.x+1.6);
            assert(patch.low.y>origin.y-.65 && patch.high.y<origin.y+.65);
        }
    }
    std::printf("PASS: %d cases, %zu missions, %d ground samples, no escort overlap\n",checked,levels.size(),patches);
}
