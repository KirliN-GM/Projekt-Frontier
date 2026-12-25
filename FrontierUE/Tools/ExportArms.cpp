// Build and check the same surfaces used by the game. No Unreal runtime or SDK required.
// C++17: ExportArms [--all-grades] from an empty output directory. See ExportArms.ps1.
// --verify-rig runs the live geometry checks in memory without exporting GLBs.
#include "../Source/Frontier/FrontierArms.h"
#include "../Source/Frontier/FrontierLoadoutRules.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>

namespace
{
using FrontierArms::Mesh;
using FrontierArsenal::FDesign;
using namespace std;
constexpr const char* Types[]={"SMG","Rifle","Sniper","Shotgun","Pistol","Heavy","Launcher","Laser","Plasma"};
constexpr const char* Grades[]={"Common","Uncommon","Rare","Epic","Legendary","Mythic"};
struct Bounds
{
    array<float,3> lo{1e9f,1e9f,1e9f}, hi{-1e9f,-1e9f,-1e9f};
    void add(const array<float,3>& v)
    {
        for(int i=0;i<3;i++)
        {
            if(!isfinite(v[i])) throw runtime_error("invalid position");
            lo[i]=min(lo[i],v[i]);
            hi[i]=max(hi[i],v[i]);
        }
    }
};

void check(const Mesh& m)
{
    if(m.vertices.empty() || m.indices.empty() || m.indices.size()%3) throw runtime_error("invalid mesh size");
    Bounds bounds;
    for(const auto& v:m.vertices)
    {
        bounds.add({v.x,v.y,v.z});
        const float n=v.nx*v.nx+v.ny*v.ny+v.nz*v.nz;
        if(!isfinite(n) || abs(n-1)>.002f) throw runtime_error("invalid normal");
    }
    for(int k=0;k<3;k++)
        if(bounds.hi[k]-bounds.lo[k]<.1f || bounds.hi[k]-bounds.lo[k]>500.f) throw runtime_error("invalid 3D bounds");
    for(size_t i=0;i<m.indices.size();i+=3)
    {
        const auto& a=m.vertices.at(m.indices[i]);
        const auto& b=m.vertices.at(m.indices[i+1]);
        const auto& c=m.vertices.at(m.indices[i+2]);
        const double x=(b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y);
        const double y=(b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z);
        const double z=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if(x*x+y*y+z*z<1e-14) throw runtime_error("zero area at triangle "+to_string(i/3));
        if(x*(a.nx+b.nx+c.nx)+y*(a.ny+b.ny+c.ny)+z*(a.nz+b.nz+c.nz)<=0)
            throw runtime_error("inverted normals at triangle "+to_string(i/3));
    }
}

int roleFor(int kind)
{
    int role=-1;
    for(int r=0;r<FrontierStash::RoleCount;++r)
    {
        if(!FrontierStash::Fits(r,kind))continue;
        if(role!=-1)throw runtime_error("ambiguous weapon role");
        role=r;
    }
    return role;
}

// Active geometry uses cm in grip space, unlike the quantized FGP1 backup.
// The rotary emitter has multiple rims. Their centroid is the effects socket.
void checkLivePose(const Mesh& m,bool heavy)
{
    double front=-1.e6,y=0,z=0;
    size_t ends=0;
    for(const auto& v:m.vertices)
    {
        front=max(front,double(v.x));
        if(abs(v.x-m.tip)>.0001)continue;
        ++ends;
        y+=v.y;
        z+=v.z;
    }
    if(!isfinite(m.tip) || abs(front-m.tip)>.0001 || !ends ||
       abs(y/ends)>.001 || abs(z/ends-(heavy?-18.:10.7))>.001)
        throw runtime_error("misaligned visual muzzle");

    // Same first-person carry position as FFrontierRig::Solve. A rotary
    // support handle can cross the centre column below the crosshair. Check
    // both axes of a conservative reticle box over each complete triangle.
    vector<array<double,3>> camera(m.vertices.size());
    for(double deg:{-26.,0.,6.})
    {
        const double a=deg*FrontierArms::Circle/360.,s=sin(a),c=cos(a);
        for(size_t i=0;i<m.vertices.size();++i)
        {
            const auto& v=m.vertices[i];
            const double ahead=(heavy?50.:41.)+v.x*c-v.z*s-3.;
            if(ahead<=10.)throw runtime_error("weapon enters near clip plane");
            camera[i]={ahead+6.,(heavy?45.:21.)+v.y,(heavy?-31.:-29.)+v.x*s+v.z*c};
        }
        for(size_t i=0;i<m.indices.size();i+=3)
        {
            const auto& p=camera[m.indices[i]];
            const auto& q=camera[m.indices[i+1]];
            const auto& r=camera[m.indices[i+2]];
            const double pad=.05*max({p[0],q[0],r[0]});
            auto clear=[&](size_t k,double margin)
            {
                return min({p[k],q[k],r[k]})>margin+pad || max({p[k],q[k],r[k]})<-(margin+pad);
            };
            if(!clear(1,4.) && !clear(2,2.))throw runtime_error("reticle obstructed");
        }
    }
}

void verifyRig(string& context)
{
    for(int grade=0;grade<6;++grade)for(bool detailed:{false,true})
    {
        // Compare positions only so a recolor cannot masquerade as a design.
        set<vector<array<float,3>>> shapes;
        for(const auto& d:FrontierArsenal::Designs)
        {
            context=string(d.Id)+" "+Grades[grade]+(detailed?" desktop":" mobile");
            const int role=roleFor(d.Kind);
            const auto mesh=FrontierArms::Build(d.Id,d.Kind,grade,detailed);
            check(mesh);
            if(role>=0)
            {
                checkLivePose(mesh,d.Kind==5);
                vector<array<float,3>> positions;
                positions.reserve(mesh.vertices.size());
                for(const auto& v:mesh.vertices) positions.push_back({v.x,v.y,v.z});
                if(!shapes.insert(std::move(positions)).second)
                    throw runtime_error("duplicate playable geometry");
                FrontierArms::Rack rack{};
                for(int s=1;s<FrontierArms::Rack::Count;++s)
                    rack.mounts[s]={grade,0,s+role,5};
                const auto fitted=FrontierArms::Build(d.Id,d.Kind,grade,detailed,0,5,&rack);
                check(fitted);
                checkLivePose(fitted,d.Kind==5);
                if(fitted.tip!=mesh.tip || fitted.indices.size()<=mesh.indices.size())
                    throw runtime_error("missing attachments or displaced muzzle");
            }
            cout<<d.Id<<' '<<d.Kind<<' '<<int(d.IsNew)<<' '<<role<<' '<<grade<<' '<<int(detailed)<<'\n';
        }
    }
}

using Bytes=vector<unsigned char>;
template<class T> void put(Bytes& out, T n)
{
    const auto* p=reinterpret_cast<const unsigned char*>(&n);
    out.insert(out.end(),p,p+sizeof(T));
}
void put32(Bytes& out,size_t n){put(out,uint32_t(n));}
uint16_t linear(unsigned v)
{
    const double s=(v&255)/255.;
    return uint16_t(round(65535*(s<=.04045?s/12.92:pow((s+.055)/1.055,2.4))));
}
string tuple3(const array<float,3>& v)
{
    ostringstream s;
    s<<setprecision(numeric_limits<float>::max_digits10)<<'['<<v[0]<<','<<v[1]<<','<<v[2]<<']';
    return s.str();
}

void writeGlb(const FDesign& d,int g,const Mesh& m,const filesystem::path& out)
{
    // Geometry is metre-scaled, Y-up, +X forward. Rotate, never mirror, to retain CCW.
    // Interleaved position / normal / RGBA16 preserves dark lacquer shades in linear RGB.
    Bytes bin;
    Bounds bounds;
    for(const auto& v:m.vertices)
    {
        const array<float,3> p{v.x*.01f,v.z*.01f,-v.y*.01f};
        bounds.add(p);
        for(float c:p) put(bin,c);
        put(bin,v.nx); put(bin,v.nz); put(bin,-v.ny);
        for(unsigned shift:{16u,8u,0u}) put(bin,linear(v.rgb>>shift));
        put(bin,uint16_t(65535));
    }
    const size_t base=bin.size();
    for(auto i:m.indices) put32(bin,i);
    ostringstream js;
    js<<R"({"asset":{"version":"2.0","generator":"Project Frontier"},"scene":0,"scenes":[{"nodes":[0]}],)"
      <<R"("buffers":[{"byteLength":)"<<bin.size()<<R"(}],"bufferViews":[{"buffer":0,"byteLength":)"<<base
      <<R"(,"byteStride":32,"target":34962},{"buffer":0,"byteOffset":)"<<base<<R"(,"byteLength":)"<<bin.size()-base<<R"(,"target":34963}],)"
      <<R"("materials":[{"name":"Ceramic alloy","pbrMetallicRoughness":{"metallicFactor":0.42,"roughnessFactor":0.39}}],)"
      <<R"("accessors":[{"bufferView":0,"componentType":5126,"type":"VEC3","count":)"<<m.vertices.size()
      <<R"(,"min":)"<<tuple3(bounds.lo)<<R"(,"max":)"<<tuple3(bounds.hi)<<'}'
      <<R"(,{"bufferView":0,"byteOffset":12,"componentType":5126,"type":"VEC3","count":)"<<m.vertices.size()<<'}'
      <<R"(,{"bufferView":0,"byteOffset":24,"componentType":5123,"normalized":true,"type":"VEC4","count":)"<<m.vertices.size()<<'}';
    const auto n=m.indices.size();
    const size_t feed=m.feedStart?m.feedStart:n;
    const size_t rotor=m.rotorStart?m.rotorStart:feed;
    if(rotor>feed || feed>n || rotor%3 || feed%3) throw runtime_error("invalid part ranges");
    const size_t boundsIdx[]={0,rotor,feed,n};
    const char* names[]={"Housing","Rotor","Feed"};
    ostringstream children,nodes,meshes;
    unsigned parts=0;
    for(int k=0;k<3;k++)
    {
        const auto count=boundsIdx[k+1]-boundsIdx[k];
        if(!count) continue;
        js<<R"(,{"bufferView":1,"byteOffset":)"<<boundsIdx[k]*4<<R"(,"componentType":5125,"type":"SCALAR","count":)"<<count<<'}';
        if(parts){ children<<','; meshes<<','; }
        children<<(parts+1);
        nodes<<R"(,{"name":")"<<names[k]<<R"(","mesh":)"<<parts<<'}';
        meshes<<R"({"name":")"<<names[k]<<R"(","primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"COLOR_0":2},"material":0,"indices":)"<<parts+3<<"}]}";
        ++parts;
    }
    js<<R"(],"nodes":[{"name":")"<<d.Id<<R"(","children":[)"<<children.str()<<R"(],"extras":{"kind":")"<<Types[d.Kind]
      <<R"(","rarity":")"<<Grades[g]<<R"("}})"<<nodes.str()<<R"(],"meshes":[)"<<meshes.str()<<"]}";
    string meta=js.str();
    while(meta.size()%4) meta+=' ';
    Bytes hdr;
    put32(hdr,0x46546c67); put32(hdr,2); put32(hdr,28+meta.size()+bin.size());
    put32(hdr,meta.size()); put32(hdr,0x4e4f534a);
    hdr.insert(hdr.end(),meta.begin(),meta.end()); put32(hdr,bin.size()); put32(hdr,0x004e4942);
    filesystem::create_directories(out.parent_path());
    ofstream f(out,ios::binary);
    f.exceptions(ios::badbit|ios::failbit);
    f.write(reinterpret_cast<const char*>(hdr.data()),streamsize(hdr.size()));
    f.write(reinterpret_cast<const char*>(bin.data()),streamsize(bin.size()));
    f.close();
}
}
int main(int argc,char** argv)
{
    const bool all=argc==2 && string(argv[1])=="--all-grades";
    const bool verify=argc==2 && string(argv[1])=="--verify-rig";
    if(argc>1 && !all && !verify){cerr<<"Usage: ExportArms [--all-grades|--verify-rig]\n";return 1;}
    set<string> ids;
    size_t meshes=0,files=0;
    string context;
    try
    {
        if(verify){verifyRig(context);return 0;}
        ostringstream index;
        index<<"[\n";
        for(const auto& d:FrontierArsenal::Designs)
        {
            const string id=d.Id;
            context=id;
            if(id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos ||
               !ids.emplace(id).second || d.Kind<0 || d.Kind>8 || d.Grade<0 || d.Grade>5)
                throw runtime_error("invalid catalogue record");
            const int role=roleFor(d.Kind);
            for(int g=0;g<6;g++)
            {
                context=id+" "+Grades[g];
                const auto m=FrontierArms::Build(id,d.Kind,g,true);
                check(m);
                check(FrontierArms::Build(id,d.Kind,g,false));
                meshes+=2;
                if(g!=d.Grade && !all) continue;
                const string path=string("Models/")+Types[d.Kind]+"/"+Grades[g]+"/"+id+".glb";
                writeGlb(d,g,m,path);
                if(files++) index<<",\n";
                index<<R"({"id":")"<<id<<R"(","type":")"<<Types[d.Kind]<<R"(","kind":)"<<d.Kind<<R"(,"grade":)"<<g
                     <<R"(,"rarity":")"<<Grades[g]<<R"(","role":)"<<role<<R"(,"fresh":)"<<(d.IsNew?"true":"false")
                     <<R"(,"selected":)"<<(g==d.Grade?"true":"false")<<R"(,"file":")"<<path<<R"(","vertices":)"<<m.vertices.size()
                     <<R"(,"triangles":)"<<m.indices.size()/3<<"}";
            }
        }
        ofstream manifest("Catalog.json",ios::binary);
        manifest.exceptions(ios::badbit|ios::failbit);
        manifest<<index.str()<<"\n]\n";
        manifest.close();
        cout<<"Checked "<<meshes<<" meshes, "<<ids.size()<<" designs. Exported "<<files<<" GLBs.\n";
    }
    catch(const exception& e){ cerr<<context<<" - "<<e.what()<<'\n'; return 1;}
}
