#include "../Source/Frontier/FrontierServiceDrone.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

// Work on the exact streams consumed by FDroneSink, including the paint flags.
// Check each disconnected closed solid by its directed edges and signed volume.
namespace
{
using namespace FrontierServiceDrone;
using Key=std::array<long long,3>;
using Edge=std::pair<Key,Key>;
Key Quantize(Point P)
{
    return {std::llround(P.X*1.e5),std::llround(P.Y*1.e5),std::llround(P.Z*1.e5)};
}
struct Audit
{
    std::map<Edge,std::vector<int>> Directed;
    std::vector<std::vector<int>> Adjacency;
    std::vector<double> Volumes;
    std::set<unsigned> Colours;
    int Lit=0,Side=0;
    double MaxRadius=0.,Volume=0.;
    std::size_t Solids=0;
    double RearLight=0.,FrontLight=0.;
    void Triangle(Point A,Point B,Point C,unsigned Colour)
    {
        const Point Perp=Cross(B-A,C-A);
        assert(Dot(Perp,Perp)>1.e-7);
        const Point N=Unit(Perp);
        assert(std::abs(Dot(N,N)-1.)<1.e-9);
        // FBuilder::Face reverses this order for UE clockwise winding.
        assert(Dot(Cross(C-A,B-A),N)<0.);
        const auto U=Point{1.,.43,0.},V=Point{0.,-.73,1.};
        assert(std::abs(Dot(Cross(U,V),Perp))>1.e-7);
        for(Point P:{A,B,C})
        {
            assert(std::abs(P.X)<25. && std::abs(P.Y)<56.1 && std::abs(P.Z)<13.);
            if(Side)
            {
                const double R=std::hypot(P.X,P.Y);
                MaxRadius=std::max(R,MaxRadius);
                assert(R<13.45 && P.Z>=-1.47 && P.Z<=2.65);
                assert(Colour!=Lamp);
            }
        }
        assert(Colour<=Lamp);
        if(Colour==Lamp)
        {
            ++Lit;
            if(N.X<-.9)RearLight-=Perp.X*.5;
            if(N.X>.9)FrontLight+=Perp.X*.5;
        }
        Colours.insert(Colour);
        const int Face=int(Volumes.size());
        for(Edge E: {Edge{Quantize(A),Quantize(B)},Edge{Quantize(B),Quantize(C)},Edge{Quantize(C),Quantize(A)}})
        {
            assert(E.first!=E.second);
            Directed[E].push_back(Face);
        }
        Volumes.push_back(Dot(A,Cross(B,C))/6.);
    }
    void Check()
    {
        Adjacency.resize(Volumes.size());
        for(const auto& P:Directed)
        {
            const Edge Reverse{P.first.second,P.first.first};
            assert(Directed.count(Reverse)==1);
            const auto& R=Directed.at(Reverse);
            assert(P.second.size()==R.size());
            for(int I:P.second)for(int J:R)Adjacency[I].push_back(J);
        }
        std::vector<bool> Seen(Volumes.size());
        for(int I=0;I<int(Volumes.size());++I)
        {
            if(Seen[I])continue;
            std::vector<int> Pending{I};
            double V=0.;
            while(!Pending.empty())
            {
                int J=Pending.back();
                Pending.pop_back();
                if(Seen[J])continue;
                Seen[J]=true;
                V+=Volumes[J];
                for(int Next:Adjacency[J])Pending.push_back(Next);
            }
            assert(V>1.e-5);
            ++Solids;
            Volume+=V;
        }
    }
};
}

int main()
{
    Audit Hull,Left,Right;
    Left.Side=-1;
    Right.Side=1;
    Frame(Hull);
    Impeller(Left,-1);
    Impeller(Right,1);
    Hull.Check(); Left.Check(); Right.Check();
    assert(Hull.Lit>50 && Hull.Lit<int(Hull.Volumes.size()/6) && Hull.Colours.size()>=7);
    assert(Hull.RearLight>31. && Hull.FrontLight>20.);
    assert(Left.Solids==8 && Right.Solids==8 && Left.MaxRadius>12.);
    assert(std::abs(Left.Volume-Right.Volume)<1.e-7);
    // Verify clearance for a full turn of both impellers and world clocks.
    for(int I=0;I<=3600;++I)
    {
        const double T=I*.016;
        assert(Spin(-1,T)==-Spin(1,T));
        assert(Spin(0,T)==0.);
        assert(std::isfinite(Spin(1,T)) && std::abs(Spin(1,T))<=180.);
        const double A=I*Turn/3600.;
        const double Bore=13.6*std::cos(Turn/96.);
        assert(std::hypot(Left.MaxRadius*std::sin(A),Left.MaxRadius*std::cos(A))+.4<Bore);
    }
    std::printf("PASS: %zu frame + %zu + %zu rotor triangles, %zu closed solids, %d lamp triangles, %.2f mm radial clearance, 3601 samples\n",
        Hull.Volumes.size(),Left.Volumes.size(),Right.Volumes.size(),Hull.Solids+Left.Solids+Right.Solids,
        Hull.Lit,10.*(13.6*std::cos(Turn/96.)-Left.MaxRadius));
}
