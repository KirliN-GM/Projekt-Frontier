#include "../Source/Frontier/FrontierPracticalLights.h"
#include <array>
#include <cassert>
#include <cstdio>

int main()
{
    using namespace FrontierPracticalLights;
    FSurveyLights Blank;
    Blank.Offer({100.,12.,16.,1000.,0,0},0.,0.);
    Blank.Offer({100.,12.,16.,1000.,1,-1},0.,0.);
    Blank.Offer({100.,12.,16.,1000.,1,SectorCount},0.,0.);
    Blank.Offer({100.,12.,16.,249.999,1,1},0.,0.);
    Blank.Offer({100.,12.,16.,85000.001,1,1},0.,0.);
    Blank.Offer({100.,3200.01,16.,340.,1,1},0.,0.);
    Blank.Offer({100.,-3200.01,16.,340.,1,1},0.,0.);
    Blank.Offer({100.,12.,1850.01,340.,1,1},0.,0.);
    Blank.Offer({100.,12.,-900.01,340.,1,1},0.,0.);
    assert(Blank.Select().empty());

    // Duplicate faces and neighbouring sectors share a single clearance test.
    FSurveyLights Seam;
    Seam.Offer({4990.,0.,0.,500.,1,0},0.,0.);
    Seam.Offer({4990.,0.,0.,500.,1,0},0.,0.);
    Seam.Offer({5480.,0.,0.,500.,1,1},0.,0.);
    Seam.Offer({5500.,0.,0.,500.,1,1},0.,0.);
    const auto Pair=Seam.Select();
    assert(Pair.size()==2 && Pair[0].X==4990. && Pair[1].X==5500.);
    FSurveyLights Fallback;
    Fallback.Offer({2500.,0.,0.,272.,1,0},0.,0.);
    Fallback.Offer({2600.,0.,0.,300.,1,0},0.,0.);
    Fallback.Offer({3800.,0.,0.,250.,1,0},0.,0.);
    const auto Choice=Fallback.Select();
    assert(Choice.size()==2 && Choice[0].X==2600. && Choice[1].X==3800.);

    // Reversed file order must not starve the far end of the route.
    for(int Rows=1;Rows<=2;++Rows)
    {
        FSurveyLights Dense;
        for(int Sector=SectorCount-1;Sector>=0;--Sector)
        for(int J=0;J<Rows;++J)
        for(int I=0;I<1000;++I)
            Dense.Offer({Sector*5000.+5.*I,J*610.,0.,300.,1,Sector},0.,0.);
        const auto Groups=Dense.Select();
        assert(Groups.size()<=Budget);
        if(Rows==2)assert(Groups.size()==Budget);
        std::array<int,SectorCount> Counts={};
        for(const auto& P:Groups)
        {
            for(const auto& Q:Groups)
                if(&P!=&Q)assert(std::hypot(P.X-Q.X,P.Y-Q.Y,P.Z-Q.Z)>=Separation);
            ++Counts[static_cast<unsigned>(P.Sector)];
        }
        for(const int N:Counts)assert(N==6 || N==7);
    }
    puts("PASS: filtering, fallback emitters, cap, duplicate removal, 510 cm seam, fair sector distribution");
}
