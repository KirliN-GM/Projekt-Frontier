#pragma once

#include <cmath>
#include <vector>

// The survey is sorted by sector and then by colour. Registering lights in
// that order would spend the entire budget on the first few blocks of a map.
namespace FrontierPracticalLights
{
    constexpr int SectorCount=12;
    constexpr int Budget=80;
    constexpr double Separation=510.; // centimetres, also across sector seams
    constexpr double MinArea=250.,MaxArea=85000.; // square centimetres

    struct FSource
    {
        double X,Y,Z,Area;
        int Signal,Sector;
    };

    // Candidate storage is local to level construction. No state survives a
    // restart, and headless worlds and the lightweight path allocate nothing.
    class FSurveyLights
    {
        struct FCandidate
        {
            FSource Source;
            double Priority;
            double GapSquared;
        };
        std::vector<FCandidate> Groups[SectorCount];

        // Prefer useful spill near the route, but keep the emitter anchored
        // to the measured face. More distant fixtures can light side paths.
        static double Square(double Value) { return Value*Value; }

    public:
        void Offer(const FSource& Source,double RouteY,double FloorZ)
        {
            if(Source.Sector<0 || Source.Sector>=SectorCount || Source.Signal<=0 ||
               Source.Area<MinArea || Source.Area>MaxArea || Source.Z>1850. ||
               Source.Z< -900. || std::abs(Source.Y)>3200.)return;
            const double Offset=Square(Source.Y-RouteY)+Square(Source.Z-FloorZ-110.);
            const double Priority=(1.+.001*std::sqrt(Source.Area))/(1.+Offset/Square(700.));
            // Seed each 50 m sector from the middle. The offset at the edge
            // keeps fixtures on boundaries eligible, even in sparse sectors.
            const double Edge=2500.-std::abs(Source.X-(Source.Sector*5000.+2500.));
            const double Gap=550.+(Edge>0.?Edge:0.)*2.;
            Groups[Source.Sector].push_back({Source,Priority,Square(Gap)});
        }

        // Every nonempty sector gets one turn per pass. A chosen source
        // clears its own neighbourhood and reduces the score of candidates
        // sharing its longitudinal position. Unused turns go to other sectors.
        std::vector<FSource> Select()
        {
            std::vector<FSource> Chosen;
            for(;;)
            {
                const auto Before=Chosen.size();
                for(const auto& Group:Groups)
                {
                    const FCandidate* Best=nullptr;
                    double BestScore=0.;
                    bool BestPreferred=false;
                    for(const auto& Option:Group)
                    {
                        if(Option.GapSquared==0.)continue;
                        // Small panel lamps (e.g. the 272 cm² faces at the
                        // Rusthaven exit) fill otherwise empty turns only.
                        const bool Preferred=Option.Source.Area>=300.;
                        const double Score=Option.GapSquared*Option.Priority;
                        if(!Best || (Preferred!=BestPreferred ? Preferred : Score>BestScore))
                        {
                            Best=&Option;
                            BestScore=Score;
                            BestPreferred=Preferred;
                        }
                    }
                    if(!Best)continue;
                    const FSource& Pick=Best->Source;
                    Chosen.push_back(Pick);
                    if(Chosen.size()==Budget)return Chosen;
                    for(auto& Neighbours:Groups)
                    for(auto& Option:Neighbours)
                    {
                        if(Option.GapSquared==0.)continue;
                        const FSource& Other=Option.Source;
                        const double Along=Square(Other.X-Pick.X);
                        const double Across=Square(Other.Y-Pick.Y)+Square(Other.Z-Pick.Z);
                        if(Along+Across<Square(Separation))Option.GapSquared=0.;
                        else
                        {
                            const double Gap=Along+.08*Across;
                            if(Gap<Option.GapSquared)Option.GapSquared=Gap;
                        }
                    }
                }
                if(Chosen.size()==Before)return Chosen;
            }
        }
    };
}
