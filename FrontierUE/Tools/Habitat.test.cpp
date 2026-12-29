// Standalone C++17 mesh regression. To exercise the shipped route packets,
// pass this executable to "node Tools/Habitat.test.cjs <executable>".
#include "../Source/Frontier/FrontierHabitat.h"
#include "../Source/Frontier/FrontierMissions.h"
#include "../Source/Frontier/FrontierMotion.h"
#include "../Source/Frontier/FrontierTraversal.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <set>
#include <vector>

using namespace FrontierHabitat;

struct Audit
{
    std::ostream* mesh=nullptr;
    const ShieldSite* test=nullptr;
    unsigned corners=0;
    int level=0;
    int triangles=0,bulbs=0,vertices=0;
    double tallest=-100.;
    std::set<Tone> palette;
    void tri(Point a,Point b,Point c,Tone paint)
    {
        assert(paint<=Bulb);
        for(Point p:{a,b,c})
        {
            assert(std::abs(p.x)<690 && std::abs(p.y)<250 && std::abs(p.z)<56);
            tallest=std::max(tallest,p.z);
            if(test)
            {
                const Point local=p-test->Centre(),h=test->Span()*.5;
                const double dx=std::abs(local.x)-h.x,dy=std::abs(local.y)-h.y,dz=std::abs(local.z)-h.z;
                if(std::abs(dx)<.001 && std::abs(dy)<.001 && std::abs(dz)<.001)
                    corners|=1u<<((local.x>0?1:0)+(local.y>0?2:0)+(local.z>0?4:0));
                assert(dz<.035);
                // Ignore flush paint around the foot of the obstacle.
                if(local.z+h.z>.06)assert(dx<.069 && dy<.069);
            }
        }
        const Point n=Cross(b-a,c-a);
        assert(Dot(n,n)>1e-14);
        if(mesh)
        {
            const std::uint32_t color=paint==Bulb?Scheme[level-1].lamp|Bulb:paint;
            const std::uint32_t header[]={std::uint32_t(level),color};
            const float points[]={float(a.x),float(a.y),float(a.z),float(b.x),float(b.y),float(b.z),
                                  float(c.x),float(c.y),float(c.z)};
            mesh->write(reinterpret_cast<const char*>(header),sizeof(header));
            mesh->write(reinterpret_cast<const char*>(points),sizeof(points));
        }
        if(paint==Bulb)++bulbs;
        palette.insert(paint);
        ++triangles;
        vertices+=3;
    }
    void quad(Point a,Point b,Point c,Point d,Tone paint)
    {
        tri(a,b,c,paint);
        tri(a,c,d,paint);
        vertices-=2;
        const Point n=Cross(b-a,c-a),m=Cross(c-a,d-a);
        if(!(Dot(n,m)>0))
        {
            std::cerr<<"folded face "<<a.x<<' '<<a.y<<' '<<a.z<<'\n';
            std::abort();
        }
    }
};

// Check the physical effect with the same dimensions as InstallShields.
// Flat 112 cm fire comes from FrontierField; the pilot capsule has radius 48.
static void ValidateBarriers(int id,int count,const std::vector<double>& speeds)
{
    int sites=0;
    for(const auto& site:Shields)
    {
        if(site.level!=id)continue;
        ++sites;
        assert(site.district>=0 && site.district<count-1);
        assert(site.height>42 && !FrontierTraversal::NeedsGuard(site.base+site.height,site.base));
        const Point c=site.Centre(),half=site.Span()*.5;
        const double forward=(id==1?half.y:half.x)*100.,side=(id==1?half.x:half.y)*100.;
        assert(std::abs(forward*2.-site.depth)<1e-6 && std::abs(side*2.-site.width)<1e-6);
        assert(std::abs(c.z-half.z-site.base*.01)<1.e-6);
        const auto blocked=[=](double x,double y,double z,double radius)
        {
            return z<=2.*half.z*100. && std::abs(x)<forward+radius && std::abs(y)<side+radius;
        };
        assert(blocked(0.,0.,0.,48.) && blocked(0.,0.,112.,0.));
        assert(!blocked(0.,0.,150.,0.));
        for(double direction:{-1.,1.})for(int step=-175;step<=175;step+=5)
            assert(!blocked(step,direction*(side+82.),0.,48.));
        for(double speed:speeds)
        {
            // Centre the jump over the case; both the UI arc and the UE
            // ballistic trajectory must clear it, including capsule radius.
            const double flight=FFrontierMotion::JumpSeconds;
            assert(speed*flight*.5>forward+48.);
            for(int i=0;i<=700;i++)
            {
                const double t=flight*i/700.,x=speed*(t-flight*.5);
                const double z=FFrontierMotion::JumpSpeedCm*t-490.*FFrontierMotion::GravityScale*t*t;
                assert(!blocked(x,0.,z,48.));
                assert(!blocked(x,0.,FFrontierMotion::JumpHeight(float(t)),48.));
            }
        }
        for(bool fine:{true,false})
        {
            Audit proof;
            proof.test=&site;
            Studio<Audit> art(proof,id,fine);
            art.Shelter(site);
            assert(proof.triangles>=90 && proof.palette.size()>=4);
            assert(proof.corners==255);
        }
    }
    assert(sites>0);
}

int main(int argc,char** argv)
{
    const bool real=argc>=2;
    std::ofstream mesh;
    if(argc==3)
    {
        mesh.open(argv[2],std::ios::binary);
        if(!mesh)return 2;
    }
    constexpr int expected[]={5,5,10,6,6,8,9,10,11,12,12,12,12,12,12,0,12,12,12,12,12};
    std::vector<double> speeds{425.,575.};
    if(real)
    {
        int roles=0;
        std::cin>>roles;
        assert(roles>=6);
        speeds.resize(roles);
        for(double& speed:speeds)std::cin>>speed;
    }
    std::set<Tone> schemes;
    int total=0,handheld=0;
    for(int id=1;id<=21;++id)
    {
        if(id==16)continue;
        const int count=expected[id-1];
        ValidateBarriers(id,count,speeds);
        std::vector<Bed> axis;
        std::vector<BoxShape> boxes;
        if(real&&id>1)
        {
            int m=0,sectors=0,samples=0,solids=0;
            std::cin>>m>>sectors>>samples>>solids;
            assert(m==id&&sectors==count&&samples>=500&&solids>0);
            for(int j=0;j<samples;++j)
            {
                Bed b{};
                std::cin>>b.lateral>>b.altitude;
                axis.push_back(b);
            }
            for(int j=0;j<solids;++j)
            {
                BoxShape h{};
                std::cin>>h.center.x>>h.center.y>>h.center.z>>h.span.x>>h.span.y>>h.span.z>>h.yaw;
                boxes.push_back(h);
            }
            assert(std::cin.good());
        }
        const auto route=[&](double x)
        {
            if(axis.empty())return Bed{0.,0.};
            const double n=std::clamp(x*2.,0.,double(axis.size()-1));
            const int j=std::min(int(n),int(axis.size())-2);
            return Bed{axis[j].lateral+(axis[j+1].lateral-axis[j].lateral)*(n-j),
                       axis[j].altitude+(axis[j+1].altitude-axis[j].altitude)*(n-j)};
        };
        assert(schemes.insert(Scheme[id-1].coat).second);
        int high=0,low=0,peak=0,fitted=0;
        for(bool fine:{true,false})
        {
            for(int k=0;k<count;++k)
            {
                Audit scan;
                scan.level=id;
                if(fine&&mesh.is_open())scan.mesh=&mesh;
                Studio<Audit> art(scan,id,fine);
                // Match FrontierHabitatView. On Voyage the FCO5 packet itself contains
                // the architecture. Only tactical barriers use this second mesh pass.
                if(FrontierMissions::Voyage(id))
                {
                    int kept=0;
                    for(const auto& site:Shields)
                        if(site.level==id&&site.district==k){art.Shelter(site);++kept;}
                    assert(kept==int(k<count-1));
                    if(!kept){assert(!scan.triangles);continue;}
                    assert(scan.palette.size()>=4 && scan.triangles>=90 && scan.tallest>=1.25);
                }
                else
                {
                    art.District(k,count,route);
                    assert(scan.palette.size()>=5 && scan.bulbs>0 && scan.triangles>=90);
                    assert(scan.tallest>(id==1?4.:9.));
                }
                const int before=scan.triangles;
                if(!FrontierMissions::Voyage(id))for(auto box:boxes)
                {
                    const double x=box.center.x;
                    const int part=id==2?(x<44.?0:x<94.?1:x<155.?2:x<207.?3:4):
                        std::clamp(int(std::floor(x/50.)),0,count-1);
                    if(k==part)art.Cover(box,k);
                }
                assert(scan.vertices<65535);
                if(fine)
                {
                    high+=scan.triangles;
                    fitted+=scan.triangles-before;
                }
                else low+=scan.triangles;
                peak=std::max(scan.triangles,peak);
            }
        }
        std::cout<<"map "<<id<<" sectors "<<count<<" detailed "<<high<<" mobile "<<low
                 <<" max_sector "<<peak<<" wall_tris "<<fitted<<'\n'<<std::flush;
        assert(low<high);
        assert(high<50000 && low<20000);
        if(real&&id>1)assert(FrontierMissions::Voyage(id) ? fitted==0 : fitted>0);
        total+=high;handheld+=low;
    }
    assert(handheld*10<total*6);
    if(mesh.is_open()){mesh.close();if(!mesh)return 3;}
    std::cout<<"triangles "<<total<<" mobile "<<handheld<<'\n';
}
