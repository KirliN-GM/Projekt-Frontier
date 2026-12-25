#include "../Source/Frontier/FrontierArms.h"
#include "../Source/Frontier/FrontierLoadoutRules.h"
#include <cstdio>
#include <map>
#include <numeric>
#include <unordered_map>
#include <cstdlib>

struct Bounds
{
    float l[3]={1e7f,1e7f,1e7f},h[3]={-1e7f,-1e7f,-1e7f};
    unsigned n=0, rgb=0;
    void add(const FrontierArms::V& p)
    {
        float v[]={p.x,p.y,p.z};
        for(int i=0;i<3;++i){l[i]=std::min(l[i],v[i]);h[i]=std::max(h[i],v[i]);}
        ++n;rgb=p.rgb;
    }
    void merge(const Bounds& b)
    {
        for(int i=0;i<3;++i){l[i]=std::min(l[i],b.l[i]);h[i]=std::max(h[i],b.h[i]);}
        n+=b.n;rgb=b.rgb;
    }
    double gap(const Bounds& b)const
    {
        double g=0.;
        for(int i=0;i<3;++i){double d=std::max(0.f,std::max(b.l[i]-h[i],l[i]-b.h[i]));g+=d*d;}
        return std::sqrt(g);
    }
};
struct Groups
{
    std::vector<unsigned> p;
    explicit Groups(size_t n):p(n){std::iota(p.begin(),p.end(),0u);}
    unsigned root(unsigned a){while(a!=p[a]){p[a]=p[p[a]];a=p[a];}return a;}
    void join(unsigned a,unsigned b){p[root(a)]=root(b);}
};
// Weld only coincident positions across flat/smooth normal and material seams.
// AABB overlap is conservative: disjoint bounds prove a gap but overlap alone
// cannot establish contact between e.g. two diagonal braces.
int check(const char* id,int kind,int grade,bool detail,int stars,int slot=-1)
{
    FrontierArms::Rack rack{};
    for(int s=1;s<FrontierArms::Rack::Count;++s)
        if(slot==0 || slot==s) rack.mounts[s]={grade,0,s,stars};
    auto m=FrontierArms::Build(id,kind,grade,detail,0,stars,slot<0?nullptr:&rack);
    if(m.indices.empty() || m.indices.size()%3 ||
        *std::max_element(m.indices.begin(),m.indices.end())>=m.vertices.size())
    {
        std::fprintf(stderr,"%s missing geometry or invalid indices\n",id);
        return 1;
    }
    Groups g(m.vertices.size());
    std::unordered_map<unsigned long long,unsigned> slots;
    auto q=[](float v){return (unsigned long long)(std::llround(v*1000.)+500000);};
    for(unsigned i=0;i<m.vertices.size();i++)
    {
        auto& v=m.vertices[i];
        auto e=slots.emplace((q(v.x)<<42)|(q(v.y)<<21)|q(v.z),i);
        if(!e.second)g.join(i,e.first->second);
    }
    for(unsigned i=0;i<m.indices.size();i+=3)
    {
        g.join(m.indices[i],m.indices[i+1]);
        g.join(m.indices[i],m.indices[i+2]);
    }
    std::map<unsigned,Bounds> parts;
    for(unsigned i=0;i<m.vertices.size();++i)parts[g.root(i)].add(m.vertices[i]);
    std::vector<Bounds> flat;
    for(auto& it:parts)flat.push_back(it.second);
    Groups b(flat.size());
    for(unsigned i=0;i<flat.size();++i)
        for(unsigned j=0;j<i;++j)
            if(flat[i].gap(flat[j])<=.001)b.join(i,j);
    std::map<unsigned,Bounds> clusters;
    for(unsigned i=0;i<flat.size();++i)clusters[b.root(i)].merge(flat[i]);
    if(clusters.size()==1)return 0;
    auto main=std::max_element(clusters.begin(),clusters.end(),[](auto& a,auto& c){return a.second.n<c.second.n;});
    for(auto& c:clusters)
    {
        if(c.first==main->first)continue;
        const auto& box=c.second;
        double gap=1e7;
        for(unsigned i=0;i<flat.size();++i)if(b.root(i)==c.first)
            for(unsigned j=0;j<flat.size();++j)if(b.root(j)==main->first)gap=std::min(gap,flat[i].gap(flat[j]));
        std::printf("%d %s %d %d %06X %.3f %.3f %.3f %.3f %.3f %.3f %.3f %u stars=%d slot=%d\n",kind,id,grade,int(detail),box.rgb,
            .5*(box.l[0]+box.h[0]),.5*(box.l[1]+box.h[1]),.5*(box.l[2]+box.h[2]),
            box.h[0]-box.l[0],box.h[1]-box.l[1],box.h[2]-box.l[2],gap,box.n,stars,slot);
    }
    return int(clusters.size())-1;
}
// No arguments checks every model and finish, both levels of detail, with
// and without all upgrade pips. Optional arguments: grade detail stars.
int main(int argc,char** argv)
{
    int bad=0,total=0;
    for(auto& d:FrontierArsenal::Designs)
        for(int grade=0;grade<6;++grade)
            for(bool detail:{true,false})
            {
                if(argc>1&&std::atoi(argv[1])!=grade)continue;
                if(argc>2&&std::atoi(argv[2])!=int(detail))continue;
                bad+=check(d.Id,d.Kind,grade,detail,argc>3?std::atoi(argv[3]):0);
                ++total;
                if(argc<=3){bad+=check(d.Id,d.Kind,grade,detail,5);++total;}
                // Include every standalone attachment and a fully populated
                // rack on the factory finish of each playable weapon.
                if(argc==1 && grade==d.Grade && FrontierStash::PlayableKind(d.Kind))
                    for(int slot=0;slot<FrontierArms::Rack::Count;++slot)
                    {
                        bad+=check(d.Id,d.Kind,grade,detail,3,slot);
                        ++total;
                    }
            }
    std::fprintf(stderr,"%d disconnected groups found in %d meshes\n",bad,total);
    return bad?1:0;
}
