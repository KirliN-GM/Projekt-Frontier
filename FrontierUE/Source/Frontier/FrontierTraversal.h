#pragma once
#include "FrontierMotion.h"

// Centimetres. Weapons and cameras use the real hull. Only a character sees
// the guard above structural walls, so a jump cannot turn one into a step.
namespace FrontierTraversal
{
    constexpr double CoverHeight=150.;
    constexpr double GuardHeight=800.;
    constexpr double Overlap=2.;
    constexpr double NaturalWall=500.;
    constexpr double MaxRise=FFrontierMotion::JumpHeightCm;
    // Include a descending jump from the highest (720 cm) route, both
    // capsule edges and the 35% sprint. Only used at map construction.
    constexpr double JumpReach=900.;

    constexpr bool NeedsGuard(double Top,double Floor,bool Walkable=false)
    {
        // Movable props. Their own module removes the guard with the hull.
        return (!Walkable || Top-Floor>MaxRise) && Top-Floor>CoverHeight+.01 && Top-Floor<NaturalWall;
    }

    enum class ESurface { Ground, LowObstacle, Fixed, RaisedDeck, DeckSupport };

    // A thin elevated deck at Z=450 is walkable. A 450 cm tall block is
    // never a platform, even if its metadata or local route height is wrong.
    constexpr ESurface Surface(ESurface Authored,double Top,double Floor,bool Slope,double Height)
    {
        // A support still needs a matching deck directly above it, otherwise
        // its caller treats it like a wall.
        if (Authored==ESurface::DeckSupport && !Slope && Height>0) return ESurface::DeckSupport;
        if (!(Height>0 && Height<=MaxRise)) return ESurface::Fixed;
        if (Authored==ESurface::Ground || Authored==ESurface::RaisedDeck) return Authored;
        if (Authored==ESurface::LowObstacle && !Slope && Height<=CoverHeight+.01 && Top-Floor<=CoverHeight+.01)
            return ESurface::LowObstacle;
        return ESurface::Fixed;
    }

    // Horizontal gaps between the world AABBs of a wall and a launch
    // surface may be negative if their projections overlap.
    constexpr bool ReachableFromDeck(double WallTop,double DeckTop,double GapX,double GapY)
    {
        if (WallTop-DeckTop>=NaturalWall) return false;
        const double X=GapX>0 ? GapX : 0.;
        const double Y=GapY>0 ? GapY : 0.;
        return X*X+Y*Y<=JumpReach*JumpReach;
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
