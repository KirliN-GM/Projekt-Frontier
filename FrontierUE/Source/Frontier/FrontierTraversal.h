#pragma once

// Centimetres. Weapons and cameras use the real hull. Only a character sees
// the guard above structural walls, so a jump cannot turn one into a step.
namespace FrontierTraversal
{
    constexpr double CoverHeight=150.;
    constexpr double GuardHeight=800.;
    constexpr double Overlap=2.;

    constexpr bool NeedsGuard(double Top,double Floor,bool Walkable=false)
    {
        // The tall outer shell already exceeds the highest accessible launch
        // point (low cover plus the jump). No extra bodies on perimeter tiles.
        return !Walkable && Top-Floor>CoverHeight+.01 && Top-Floor<500.;
    }

    constexpr bool SupportsDeck(double Top,double DeckBottom,double LocalX,double LocalY,
                                double HalfDepth,double HalfWidth)
    {
        const double Gap=DeckBottom-Top;
        return Gap>=-Overlap && Gap<=10. && LocalX>=-HalfDepth && LocalX<=HalfDepth &&
               LocalY>=-HalfWidth && LocalY<=HalfWidth;
    }
}
