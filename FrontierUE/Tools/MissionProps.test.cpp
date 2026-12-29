// MSVC /std:c++17 /EHsc /W4 /WX MissionProps.test.cpp
#include "../Source/Frontier/FrontierMissionProps.h"
#include "../Source/Frontier/FrontierMissions.h"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <set>

using namespace FrontierMissionProps;
using FrontierHabitat::Point;
struct Geometry
{
    int triangles=0,light=0;
    double bottom=999.,top=-999.,width=0.;
    std::set<unsigned> colors;
    void tri(Point a,Point b,Point c,unsigned color)
    {
        const Point n=Cross(b-a,c-a);
        assert(Dot(n,n)>1e-14);
        ++triangles;
        light+=color==FrontierHabitat::Bulb;
        colors.insert(color);
        for(Point p:{a,b,c})
        {
            assert(std::abs(p.x)<1.17&&std::abs(p.y)<1.17&&std::abs(p.z)<2.78);
            bottom=std::min(bottom,p.z);
            top=std::max(top,p.z);
            width=std::max(width,std::abs(p.y));
        }
    }
    void quad(Point a,Point b,Point c,Point d,unsigned color)
    {
        tri(a,b,c,color);
        tri(a,c,d,color);
        assert(Dot(Cross(b-a,c-a),Cross(c-a,d-a))>0.);
    }
};
static Geometry build(int level,K kind,bool side,bool fine)
{
    Geometry mesh;
    Model(mesh,level,kind,side,fine);
    if(kind==K::Empty)
    {
        assert(!mesh.triangles);
        return mesh;
    }
    assert(mesh.triangles>=28 && mesh.light>=6 && mesh.light<mesh.triangles);
    if(kind==K::Pin)assert(mesh.top<.37&&mesh.bottom>-.22);
    else
    {
        assert(mesh.colors.size()>=4 && mesh.bottom>=0. && mesh.bottom<.025);
        assert(mesh.top>1.55 && mesh.width>.48);
    }
    if(kind==K::Jammer||kind==K::Press)
    {
        assert(mesh.top>2.12&&mesh.width>.60);
    }
    return mesh;
}

int main()
{
    int high=0,low=0,largest=0,mobile=0,primary=0,secondary=0;
    constexpr int counts[]={1,1,1,2,3,4,5,6,7,8,9,10,11,12,13,0,14,14,14,14,14};
    constexpr int sideCounts[]={1,5,2,3,3,3,3,4,4,4,4,4,4,4,4,0,4,4,4,4,4};
    std::set<K> distinct;
    for(int position=1;position<=FrontierMissions::Count;++position)
    {
        const int id=FrontierMissions::Id(position);
        const auto inspect=[&](K item,bool side)
        {
            distinct.insert(item);
            const int a=build(id,item,side,true).triangles,b=build(id,item,side,false).triangles;
            assert(a>=b);
            largest=std::max(largest,a);
            mobile=std::max(mobile,b);
            high+=a;low+=b;
        };
        for(int i=0;i<counts[id-1];++i)
        {
            const K item=Resolve(id,i,false);
            assert(item!=K::Empty);
            inspect(item,false);
            ++primary;
        }
        assert(Resolve(id,counts[id-1],false)==K::Empty);
        for(int i=0;i<sideCounts[id-1];++i)
        {
            const K item=Resolve(id,i,true);
            if(id==2&&(i==0||i==2||i==4)){assert(item==K::Empty);continue;}
            assert(item!=K::Empty);
            inspect(item,true);
            ++secondary;
        }
        assert(Resolve(id,sideCounts[id-1],true)==K::Empty);
        inspect(K::Evac,false);
    }
    assert(Resolve(4,0,true)==K::Transmitter&&Resolve(4,0,false)==K::Cell);
    assert(Resolve(0,0,false)==K::Empty&&Resolve(16,0,true)==K::Empty&&Resolve(16,0,false)==K::Empty&&Resolve(22,0,true)==K::Empty&&Resolve(3,-1,false)==K::Empty);
    assert(distinct.size()==std::size_t(K::Count)-1);
    std::cout<<"Primary "<<primary<<" side "<<secondary<<" distinct "<<distinct.size()
             <<" peak triangles "<<largest<<" mobile "<<mobile
             <<" total "<<high<<" mobile "<<low<<'\n'<<std::flush;
    assert(largest<1400&&mobile<840&&low*10<high*9);
}
