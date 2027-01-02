#include "../Source/Frontier/FrontierFinishAtlas.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
using namespace FrontierFinishAtlas;
int main(int argc,char** argv)
{
    const int n=Resolution;
    std::vector<Pixel> texels(n*n);
    for(int t=0;t<int(Finish::Count);++t)
    {
        const auto material=Finish(t);
        const auto check=[](Sample a,Sample b){
            assert(std::abs(a.height-b.height)<1.e-7);
            assert(std::abs(a.albedo-b.albedo)<1.e-7);
            assert(std::abs(a.wear-b.wear)<1.e-7);
        };
        for(int i=0;i<=n;++i)
        {
            const double v=double(i)/n;
            check(Relief(material,0.,v),Relief(material,1.,v));
            check(Relief(material,v,0.),Relief(material,v,1.));
        }
        Bake(material,n,texels.data());
        double norm=0.,tone=0.,rough=0.,squared=0.;
        for(auto p:texels)
        {
            const double x=p.r/127.5-1.,y=p.g/127.5-1.;
            assert(x*x+y*y<1.01);
            norm+=x*x+y*y;
            tone+=p.b; rough+=p.a; squared+=p.b*p.b;
        }
        const double count=double(texels.size());
        const double deviation=std::sqrt(squared/count-std::pow(tone/count,2));
        std::printf("map %d, %d pixels, slope RMS %.4f, albedo deviation %.2f, wear %.3f\n",t,n*n,
            std::sqrt(norm/count),deviation,rough/count/255.);
        assert(deviation>5. && norm/count>.0001 && norm/count<.36 && rough/count>10. && rough/count<238.);
        if(argc==2)
        {
            std::ofstream out(std::string(argv[1])+std::to_string(t)+".bgra",std::ios::binary);
            out.write(reinterpret_cast<const char*>(texels.data()),std::streamsize(texels.size()*4));
            assert(out.good());
        }
    }
}
