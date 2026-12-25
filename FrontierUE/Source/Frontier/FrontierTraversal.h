#pragma once

// Centimetres. Weapons and cameras use the real hull. Only a character sees
// the guard above structural walls, so a jump cannot turn one into a step.
namespace FrontierTraversal
{
    constexpr double CoverHeight=150.;
    constexpr double GuardHeight=800.;
    constexpr double Overlap=2.;
    constexpr double NaturalWall=500.;
    // At 7.7625 m/s, a 0.7 s jump and the capsule radius fit under 6 m.
    constexpr double JumpReach=600.;

    constexpr bool NeedsGuard(double Top,double Floor,bool Walkable=false)
    {
        // Movable props. Their own module removes the guard with the hull.
        return !Walkable && Top-Floor>CoverHeight+.01 && Top-Floor<NaturalWall;
    }

    enum class ESurface { Ground, LowObstacle, Fixed };

    // FCO5 retained the Unity Ground layer but stripped the individual names
    // of the other colliders. Identify *vaultable* footprints in centimetres
    // in the source local frame (before yaw). New structures default to fixed.
    constexpr ESurface Surface(int Map,double Depth,double Width,double Height,double Top,
                               double Floor,bool Ground=false,bool Slope=false)
    {
        if (Ground || (Map==1 && Slope)) return ESurface::Ground;
        const auto Matches=[=](int D,int W,int H)
        {
            return int(Depth+.5)==D && int(Width+.5)==W && int(Height+.5)==H;
        };
        // Ship floors, the 90 cm boarding dais and raised 180 cm cargo deck.
        // Do not treat the five thin 100/110 cm rails as part of the floor.
        if (Map==1 && (Top<=.01 || Matches(600,1200,90) || Matches(1200,2800,14)))
            return ESurface::Ground;
        if (Top-Floor>CoverHeight+.01 || Slope) return ESurface::Fixed;
        switch (Map)
        {
        case 11: // RusthavenRooms: cots, cargo, tyres, tables and rubble
            if (Matches(210,104,69) || Matches(103,104,64) || Matches(103,104,128) ||
                Matches(86,86,79) || Matches(103,105,86) || Matches(176,104,74))
                return ESurface::LowObstacle;
            break;
        case 12: // HeliosFurnishings: beds, parcels, tables and stools
            if (Matches(240,122,102) || Matches(258,225,96) || Matches(251,226,102) ||
                Matches(225,224,100) || Matches(54,50,98))
                return ESurface::LowObstacle;
            break;
        case 14: // NeonShops: cafe tables, not fixed counters or bollards
            if (Matches(106,106,96)) return ESurface::LowObstacle;
            break;
        case 15: // PolarStation: snow barriers, not machinery or shelter wings
            if (Matches(102,314,130)) return ESurface::LowObstacle;
            break;
        }
        return ESurface::Fixed;
    }

    // A six-metre wall above its midpoint may be reachable from an uphill
    // launch. Check all 50 cm stations in reach of the rotated footprint.
    // Do this only during construction, never during the movement tick.
    template<typename Sample>
    inline bool ReachableFromSlope(double Top,double X,double HalfX,int Count,Sample Elevation)
    {
        const int First=int((X-HalfX-JumpReach)/50.);
        const int Last=int((X+HalfX+JumpReach)/50.)+1;
        for (int I=First<0 ? 0 : First;I<=Last && I<Count;++I)
            if (Top-Elevation(I)<NaturalWall) return true;
        return false;
    }

    constexpr bool SupportsDeck(double Top,double DeckBottom,double LocalX,double LocalY,
                                double HalfDepth,double HalfWidth)
    {
        const double Gap=DeckBottom-Top;
        return Gap>=-Overlap && Gap<=10. && LocalX>=-HalfDepth && LocalX<=HalfDepth &&
               LocalY>=-HalfWidth && LocalY<=HalfWidth;
    }
}
