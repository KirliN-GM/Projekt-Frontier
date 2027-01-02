#include "../Source/Frontier/FrontierMissionProps.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

namespace
{
    using namespace FrontierHabitat;
    using namespace FrontierMissionProps;
    struct Probe
    {
        int count=0,vertical=0;
        double minimum=1.;
        void check(Point a,Point b,Point c,const PanelFrame& grain)
        {
            const Point area=Cross(b-a,c-a);
            const double size=std::sqrt(Dot(area,area));
            assert(size>1.e-11);
            const double uv=(grain.U(b)-grain.U(a))*(grain.V(c)-grain.V(a))-
                            (grain.V(b)-grain.V(a))*(grain.U(c)-grain.U(a));
            const double ratio=uv*.37*.37/size;
            assert(std::isfinite(ratio) && ratio>.95 && ratio<1.00001);
            minimum=std::min(minimum,ratio);
            if(std::abs(area.z)<size*1.e-6)++vertical;
            ++count;
        }
        void tri(Point a,Point b,Point c,Tone paint)
        {
            if(paint!=Bulb)check(a,b,c,PanelFrame(Unit(Cross(b-a,c-a))));
        }
        void quad(Point a,Point b,Point c,Point d,Tone paint)
        {
            if(paint==Bulb)return;
            const PanelFrame grain(Unit(Cross(b-a,c-a)));
            check(a,b,c,grain);
            check(a,c,d,grain);
        }
    };
    Probe evaluate(bool fine)
    {
        Probe out;
        for(int level=1;level<=21;++level)if(level!=16)for(bool side:{false,true})
        {
            for(int j=0;j<(side?5:14);++j)
            {
                const auto kind=Resolve(level,j,side);
                if(kind!=K::Empty)Model(out,level,kind,side,fine);
            }
            if(!side)Model(out,level,K::Evac,false,fine);
            if(level==1)Model(out,level,K::Pin,side,fine);
        }
        assert(out.vertical>0);
        std::printf("Mission panels %s, triangles %d, vertical %d, minimum relative UV area %.6f\n",
            fine?"full":"reduced",out.count,out.vertical,out.minimum);
        return out;
    }
}
int main()
{
    const auto reduced=evaluate(false);
    const auto full=evaluate(true);
    assert(full.count>reduced.count);
}
