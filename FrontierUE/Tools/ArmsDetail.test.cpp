// Standalone C++17. Also run ExportArms --verify-rig and ArmsConnectivity.test.cpp.
#include "../Source/Frontier/FrontierArms.h"
#include <cstdio>
#include <cstdlib>

namespace
{
using namespace FrontierArms;
const char* model=nullptr;
void expect(bool success,const char* failure)
{
    if(success)return;
    std::fprintf(stderr,"%s: %s\n",model,failure);
    std::exit(1);
}

bool equalVertex(const V& a,const V& b)
{
    return a.x==b.x && a.y==b.y && a.z==b.z &&
        a.nx==b.nx && a.ny==b.ny && a.nz==b.nz && a.rgb==b.rgb;
}

// Rebuild just the finish in isolation. Its triangles must be present in the
// correct live rigid part, otherwise an ornament can follow the wrong joint
// during rotation or remain suspended on screen during an ammo swap.
void checkFinish(const Mesh& live,unsigned begin,unsigned end,const Mesh& finish)
{
    expect(begin<=end && end<=live.indices.size(),"part outside index buffer");
    expect(!finish.indices.empty() && finish.indices.size()<end-begin,"missing detail");
    const auto offset=end-finish.indices.size();
    for(unsigned i=0;i<finish.indices.size();++i)
    {
        const auto& a=finish.vertices.at(finish.indices[i]);
        const auto& b=live.vertices.at(live.indices[offset+i]);
        expect(equalVertex(a,b),"finish outside its joint or non-deterministic build");
        expect(b.x<live.tip-.01,"ornament displaced the effects socket");
    }
}

void checkSections(const Mesh& live,bool rotary,bool mag)
{
    expect(live.rotorStart>0 && live.feedStart>=live.rotorStart &&
           live.feedStart<=live.indices.size(),"invalid topology");
    expect(live.rotorStart%3==0 && live.feedStart%3==0 && live.indices.size()%3==0,
           "face straddles a joint");
    expect((live.rotorStart<live.feedStart)==rotary,"unexpected rotating assembly");
    expect((live.feedStart<live.indices.size())==mag,"unexpected feed");
    std::vector<unsigned char> owner(live.vertices.size(),0);
    for(unsigned i=0;i<live.indices.size();++i)
    {
        const unsigned char joint=i<live.rotorStart?1:i<live.feedStart?2:3;
        auto& tag=owner.at(live.indices[i]);
        expect(!tag || tag==joint,"vertex shared by two moving parts");
        tag=joint;
    }
    expect(std::find(owner.begin(),owner.end(),0)==owner.end(),"orphan vertex");
}
}

int main()
{
    using namespace FrontierArms;
    unsigned builds=0,total=0,designs=0,bodies=0,rotors=0,feeds=0;
    for(const auto& d:FrontierArsenal::Designs)
    {
        model=d.Id;
        ++designs;
        const bool heavy=d.Kind==5,mag=d.Kind!=4 && d.Kind!=6;
        for(int grade=0;grade<6;++grade)for(bool high:{false,true})
        {
            const int livery=(d.Style+grade)%6;
            const auto live=Build(d.Id,d.Kind,grade,high,livery,5);
            ++builds;
            checkSections(live,heavy,mag);
            Sculpt pass(d.Kind,d.Style,grade,high,livery,5);
            pass.housingFinish();
            checkFinish(live,0,live.rotorStart,pass.out);
            ++bodies;
            if(heavy)
            {
                pass.out={};
                pass.rotorFinish();
                checkFinish(live,live.rotorStart,live.feedStart,pass.out);
                for(const auto& v:pass.out.vertices)
                {
                    const double radius=std::hypot(double(v.y),v.z+18.);
                    expect(radius<15.2 && v.x>29.5,"rotating ornament outside swept space");
                }
                ++rotors;
            }
            if(mag)
            {
                pass.out={};
                pass.feedFinish();
                checkFinish(live,live.feedStart,unsigned(live.indices.size()),pass.out);
                ++feeds;
            }
        }
        total+=unsigned(Build(d.Id,d.Kind,d.Grade,true).indices.size()/3);
    }
    std::printf("PASS: %u designs, %u builds, %u housings, %u rotors, %u feeds, "
        "%u triangles across default high-detail catalogue.\n",
        designs,builds,bodies,rotors,feeds,total);
}
