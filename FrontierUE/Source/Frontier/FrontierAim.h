#pragma once

#include <algorithm>
#include <cmath>
#include "FrontierRangeRules.h"

// Indices identify individual spawns, including enemies of the same species.
// The active mission has either a ship patrol or a field, never both.
namespace FrontierAim
{
    constexpr int None=-1, Device=-2, Boss=-3;
    enum EPriority : int { Balanced, Nearest, LowestHealth, HighestThreat };

    // UCanvas::Project maps NDC to ClipX/Y (the safe zone), whereas the scene
    // fills the unscaled view rectangle. Undo that scaling and the drawing
    // translation only for world markers. Touch controls remain in safe space.
    struct FProjection
    {
        double ScaleX=1., ScaleY=1., ShiftX=0., ShiftY=0.;
        constexpr double X(double CanvasX) const { return CanvasX*ScaleX+ShiftX; }
        constexpr double Y(double CanvasY) const { return CanvasY*ScaleY+ShiftY; }
        static constexpr FProjection From(double ClipWidth,double ClipHeight,
            double ViewWidth,double ViewHeight,double ViewX,double ViewY,double DrawX,double DrawY)
        {
            if (ClipWidth<=0. || ClipHeight<=0. || ViewWidth<=0. || ViewHeight<=0.) return {};
            return {ViewWidth/ClipWidth,ViewHeight/ClipHeight,ViewX-DrawX,ViewY-DrawY};
        }
    };

    // Shot correction only. A held look input tightens the window so that the
    // player can pass over targets and still fire while tracking deliberately.
    constexpr double AssistAngle(bool Steering) { return Steering ? 6. : 12.; }
    inline bool InCone(double Facing,bool Steering=false)
    {
        return Facing>=std::cos(AssistAngle(Steering)*0.017453292519943295);
    }

    // Roster threat spans 0..8. A telegraphed attack always outranks an idle
    // foe, then the roster score and the ordinary facing/distance lock decide.
    inline double ThreatScore(int RosterThreat,bool Telegraph)
    {
        return RosterThreat+(Telegraph ? 10. : 0.);
    }

    template<class TVector>
    struct TTarget
    {
        TVector Base{};
        double Radius=0., Height=0.;
        double LifeFraction=1., Threat=0.;
        double Contact(const TVector& From,const TVector& Ray,double Limit) const
        {
            if (Radius<=0. || Height<=0. || Limit<=0.) return -1.;
            return FrontierRangeRules::Intersect(From,Ray,Limit,Base,Radius,Height,
                [](double X){ return std::sqrt(X); });
        }

        bool InFrontOf(const TVector& From,const TVector& Ray,double Depth) const
        {
            if (Height<=0. || Depth<=0.) return false;
            const auto Gap=Base-From;
            const double Reach=Depth+Radius;
            if (Gap.X*Gap.X+Gap.Y*Gap.Y>Reach*Reach) return false;
            const double Hit=Contact(From,Ray,Depth);
            return Hit>=0. && Hit<Depth;
        }
    };

    // Movement uses a square footprint. Aim on the round shell, raised bands,
    // shoulder and cap instead. Heights are relative to the foot of the tank.
    constexpr double TankBody=54., TankRim=59.;
    inline constexpr double TankBands[]={3.,45.,152.,196.};
    template<class TVector>
    inline double TankContact(const TVector& From,const TVector& Ray,double Limit,const TVector& Base)
    {
        double Best=-1.;
        auto Layer=[&](double Bottom,double Top,double Radius)
        {
            const double End=From.Z+Ray.Z*Limit;
            if (std::min(From.Z,End)>Base.Z+Top || std::max(From.Z,End)<Base.Z+Bottom) return;
            TVector Foot=Base;
            Foot.Z+=Bottom;
            const double At=TTarget<TVector>{Foot,Radius,Top-Bottom}.Contact(From,Ray,Limit);
            if (At>=0. && (Best<0. || At<Best)) Best=At;
        };
        Layer(1.,208.,TankBody);
        for (const double Z:TankBands) Layer(Z,Z+12.,TankRim);
        Layer(208.,213.,43.);
        Layer(213.,219.,34.);
        Layer(219.,225.,21.);
        return Best;
    }

    struct FSelection
    {
        explicit FSelection(int Previous,int Mode=Balanced) : Old(Previous),Priority(Mode) {}
        int Old, Priority, Target=None;
        double Primary=0., Cost=0.;

        // Favour a nearby threat in front. Keep a valid lock until a significantly
        // better target appears. Never spend a trace on an inferior candidate.
        template<class TVisible>
        bool Consider(int Id, bool Alive, double Distance, double Reach, double Facing, TVisible Visible,
                      double LifeFraction=1.,double Threat=0.)
        {
            if (!Alive || Id==None || Reach<=0. || Distance<0. || Distance>Reach || !InCone(Facing)) return false;
            if (Id==Device && Target!=None) return false;
            // Explicit preferences take precedence over lock hysteresis.
            // Equal values and unrecognised settings use the balanced rule.
            const double Key=Priority==Nearest ? Distance :
                Priority==LowestHealth ? std::clamp(LifeFraction,0.,1.) :
                Priority==HighestThreat ? -Threat : 0.;
            const double Score=Distance*(1.+40.*(1.-std::clamp(Facing,-1.,1.)))*(Id==Old?.9:1.);
            if (Target!=None && Target!=Device && (Key>Primary ||
                (Key==Primary && (Score>Cost || (Score==Cost && Id>=Target))))) return false;
            if (!Visible()) return false;
            Primary=Key;
            Cost=Score;
            Target=Id;
            return true;
        }
    };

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
