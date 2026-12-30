// Standalone C++17 mesh and collision regression. Also run node Tools/RuinsLayout.cjs.
#include "../Source/Frontier/FrontierRuins.h"
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierTraversal.h"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <array>
#include <set>
#include <vector>

using namespace FrontierRuins;
using FrontierHabitat::Dot;

struct Audit
{
    std::array<int,12> counts{};
    int faces=0;
    int bad=0;
    Point low{},high{};
    std::set<Tone> palette;
    std::vector<Point> vertices;
    void tri(Point a,Point b,Point c,Tone paint)
    {
        const Point n=Cross(b-a,c-a);
        if(Dot(n,n)<1.e-16||!std::isfinite(Dot(n,n)))++bad;
        for(Point p:{a,b,c})
        {
            assert(std::abs(p.x)<690 && std::abs(p.y)<250 && std::abs(p.z)<56);
            low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
            high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
            vertices.push_back(p);
        }
        assert(paint<=0xffffff);
        palette.insert(paint);
        ++faces;
    }
    void quad(Point a,Point b,Point c,Point d,Tone paint)
    {
        if(Dot(Cross(b-a,c-a),Cross(c-a,d-a))<=0.)++bad;
        tri(a,b,c,paint);tri(a,c,d,paint);
    }
};

int main()
{
    int solids=0,sites=0,maps=0,fail=0;
    int maxFaces[2]{},peak[2]{},all[2]{};
    for(int id=1;id<=FrontierMissions::Last;++id)
    {
        if(!FrontierMissions::Playable(id))continue;
        int represented[5]{};
        std::vector<Point> wrecks;
        ++maps;
        for(const Site& site:Sites)
        {
            if(site.level!=id)continue;
            ++sites;
            ++represented[int(site.kind)];
            assert(site.scale>=75&&site.scale<=100);
            if(site.kind==Type::Rover)
            {
                const Point loc=site.Engine();
                for(Point p:wrecks)assert(Dot(loc-p,loc-p)>110.*110.);
                wrecks.push_back(loc);
            }
            Hulls(site,[&](Point p,Point span,double yaw)
            {
                assert(p.z-span.z*.5>=site.z*.01-.001);
                assert(span.x>0&&span.y>0&&span.z>0&&std::isfinite(yaw));
                assert((p.z+span.z*.5-site.z*.01)*100<=FrontierTraversal::CoverHeight);
                ++solids;
            });
        }
        for(const int v:represented)assert(v>=1);
        for(int detail:{0,1})
        {
            int sum=0;
            for(int district=0;district<12;++district)
            {
                Audit check;
                Build(check,id,district,detail!=0);
                if(check.bad)std::cerr<<"Folded or empty faces: "<<id<<" sector "<<district<<" detail "<<detail<<" count "<<check.bad<<'\n';
                fail+=check.bad;
                assert(check.vertices.size()==size_t(check.faces)*3);
                if(check.faces)assert(check.palette.size()>=4&&check.faces>100);
                if(id>=17&&district==11)assert(!check.faces);
                sum+=check.faces;
                peak[detail]=std::max(peak[detail],check.faces);
            }
            all[detail]+=sum;
            maxFaces[detail]=std::max(maxFaces[detail],sum);
        }
    }
    assert(maps==20&&sites==sizeof(Sites)/sizeof(Sites[0]));
    std::cout<<"Maps "<<maps<<", sites "<<sites<<", hulls "<<solids<<", bad faces "<<fail<<"\n";
    for(int detail:{0,1})
        std::cout<<"Detail "<<detail<<", total triangles "<<all[detail]<<", max per map "<<maxFaces[detail]<<", peak per district "<<peak[detail]<<'\n';
    assert(maxFaces[0]<33000&&peak[0]<4000);
    return fail?1:0;
}
