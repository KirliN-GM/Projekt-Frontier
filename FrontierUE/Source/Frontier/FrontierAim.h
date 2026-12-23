#pragma once

#include <algorithm>
#include <cmath>
#include "FrontierRangeRules.h"

// Indices identify individual spawns, including enemies of the same species.
// The active mission has either a ship patrol or a field, never both.
namespace FrontierAim
{
    constexpr int None=-1, Device=-2, Boss=-3;

    template<class TVector>
    struct TTarget
    {
        TVector Base{};
        double Radius=0., Height=0.;
        double Contact(const TVector& From,const TVector& Ray,double Limit) const
        {
            if (Radius<=0. || Height<=0. || Limit<=0.) return -1.;
            return FrontierRangeRules::Intersect(From,Ray,Limit,Base,Radius,Height,
                [](double X){ return std::sqrt(X); });
        }
    };

    struct FSelection
    {
        explicit FSelection(int Previous) : Old(Previous) {}
        int Old, Target=None;
        double Cost=0.;

        // Favour a nearby threat in front. Keep a valid lock until a significantly
        // better target appears. Never spend a trace on an inferior candidate.
        template<class TVisible>
        bool Consider(int Id, bool Alive, double Distance, double Reach, double Facing, TVisible Visible)
        {
            if (!Alive || Id==None || Reach<=0. || Distance<0. || Distance>Reach) return false;
            if (Id==Device && Target!=None) return false;
            const double Score=Distance*(1.+.32*(1.-std::clamp(Facing,-1.,1.)))*(Id==Old?.65:1.);
            if (Target!=None && Target!=Device && (Score>Cost || (Score==Cost && Id>=Target))) return false;
            if (!Visible()) return false;
            Cost=Score;
            Target=Id;
            return true;
        }
    };

    inline double Turn(double DeltaDegrees,double Dt)
    {
        const double Limit=300.*std::clamp(Dt,0.,.1);
        const double Delta=std::remainder(DeltaDegrees,360.);
        return std::clamp(Delta,-Limit,Limit);
    }

    // Intercept the moving range plates with a finite-speed round. Lanes
    // move more slowly than the projectile, so this iteration converges.
    template<class TVector,class TPosition>
    TVector Lead(const TVector& From,double Speed,TPosition AtTime)
    {
        auto Point=AtTime(0.);
        if (Speed>0.)
            for (int I=0;I<5;++I) Point=AtTime((Point-From).Size()/Speed);
        return Point;
    }
}
