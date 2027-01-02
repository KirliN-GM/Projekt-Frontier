// Run from FrontierUE. Build with c++ -std=c++20 Tools/Glacier.test.cpp -lz.
// Reads the original map without writing any files. No Unity or UE needed.
#include "../Source/Frontier/FrontierGlacier.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include <zlib.h>

using namespace FrontierGlacier;

struct TestVertex {Point pos,normal; double u,v;};
struct Field
{
    std::vector<unsigned char> data;
    size_t cursor=0;
    template<class T> T take()
    {
        assert(cursor+sizeof(T)<=data.size());
        T value;
        std::memcpy(&value,data.data()+cursor,sizeof(T));
        cursor+=sizeof(T);
        return value;
    }
    void skip(size_t n) {cursor+=n;assert(cursor<=data.size());}
};

int main()
{
    std::ifstream in("Content/FrontierData/Colony06.bin",std::ios::binary);
    const std::vector<unsigned char> file((std::istreambuf_iterator<char>(in)),{});
    assert(file.size()>12 && std::memcmp(file.data(),"FCO5\6\0\0\0",8)==0);
    uint32_t inflated=0;
    std::memcpy(&inflated,file.data()+8,4);
    assert(inflated<48*1024*1024);
    Field f;
    f.data.resize(inflated);
    uLongf length=inflated;
    const auto status=uncompress(f.data.data(),&length,file.data()+12,static_cast<uLong>(file.size()-12));
    assert(status==Z_OK && length==inflated);
    f.skip(f.take<uint32_t>()*36u);
    const auto chunks=f.take<uint32_t>();
    int total=0,triangles=0,vertices=0,unchanged=0,flipped=0,sectorMask=0;
    double area=0.,minCos=1.;
    for(unsigned chunk=0;chunk<chunks;++chunk)
    {
        const int sector=f.take<uint8_t>(),cut=f.take<uint8_t>(),light=f.take<uint8_t>();
        f.skip(1);
        const auto nv=f.take<uint32_t>(),ni=f.take<uint32_t>();
        if(cut||light){f.skip(nv*18u+ni*2u);unchanged+=int(ni/3);continue;}
        std::vector<Point> positions(nv);
        for(auto& p:positions)
        {
            p={.1*f.take<int32_t>(),.1*f.take<int32_t>(),.1*f.take<int32_t>()};
            f.skip(6);
        }
        std::vector<uint16_t> indices(ni);
        for(auto& index:indices)index=f.take<uint16_t>();
        int refined=0;
        for(unsigned j=0;j<ni;)
        {
            Spire s;
            const auto at=[&](int k){return positions.at(indices.at(j+unsigned(k)));};
            if(j+SourceIndices>ni || !Identify(at,s)){j+=3;++unchanged;continue;}
            // Reject a split ring even if all the points lie at the correct heights.
            Spire broken;
            assert(!Identify([&](int k){return k==14?at(k)+Point{1.,0.,0.}:at(k);},broken));
            ++refined;
            assert(refined<=64);
            sectorMask|=1<<sector;
            j+=SourceIndices;
            std::vector<TestVertex> mesh;
            Carve(s,[&](Point p,Point n,Point t,double u,double v,unsigned color)
            {
                assert(std::isfinite(p.x+p.y+p.z+u+v));
                assert(std::abs(Dot(n,n)-1.)<1e-8 && std::abs(Dot(t,t)-1.)<1e-8);
                assert(std::abs(Dot(t,n))<1e-8 && color>0 && color<=0xffffff);
                mesh.push_back({p,n,u,v});
                ++vertices;
            },[&](int i,int k,int l)
            {
                const auto& a=mesh.at(size_t(i));
                const auto& b=mesh.at(size_t(k));
                const auto& c=mesh.at(size_t(l));
                const auto norm=Cross(c.pos-a.pos,b.pos-a.pos);
                const double size=std::sqrt(Dot(norm,norm));
                assert(size>1e-5);
                assert((c.u-a.u)*(b.v-a.v)-(c.v-a.v)*(b.u-a.u)>1e-9);
                const double cosine=Dot(Unit(norm),Unit(a.normal+b.normal+c.normal));
                if(cosine<=0.)++flipped;
                if(cosine<minCos)minCos=cosine;
                area+=size*.00005;
                ++triangles;
            });
            constexpr int side=(Rows+1)*(Columns+1)+Columns+2;
            assert(mesh.size()==Sides*side);
            for(int i=0;i<Sides;++i)
            {
                for(int y=0;y<=Rows;++y)
                    assert(mesh[i*side+y*(Columns+1)+Columns].pos==mesh[((i+1)%Sides)*side+y*(Columns+1)].pos);
                for(int x=0;x<=Columns;++x)
                    assert(mesh[i*side+Rows*(Columns+1)+x].pos==mesh[i*side+(Rows+1)*(Columns+1)+1+x].pos);
            }
        }
        total+=refined;
    }
    assert(f.cursor==f.data.size());
    std::printf("spires=%d sectors=%x vertices=%d triangles=%d kept=%d area=%.2f flipped=%d minCos=%.4f\n",
                total,sectorMask,vertices,triangles,unchanged,area,flipped,minCos);
    std::fflush(stdout);
    assert(total==172 && sectorMask==255 && flipped==0);
}
