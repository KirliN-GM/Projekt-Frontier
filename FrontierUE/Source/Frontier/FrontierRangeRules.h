#pragma once

// Measurements shared by the Unity training targets, the live ship and offline checks.
// Durability follows FoeCatalog.BaseDefense/RankHealth. Distances for traces are cm.
namespace FrontierRangeRules
{
    constexpr float Minimum(float A,float B) { return A<B ? A:B; }
    constexpr float Maximum(float A,float B) { return A>B ? A:B; }
    constexpr int Nearest(float V)
    {
        const int I=int(V);
        return I+((V-I>.5f || (V-I==.5f && (I&1))) ? 1:0);
    }
    struct FShield
    {
        float Life=0, Armor=0;
        constexpr float Hit(float Power)
        {
            if (Power<=0 || Life<=0) return 0;
            const float Block=Minimum(Armor,Power);
            const float Wound=Minimum(Life,Power-Block);
            Armor-=Block;
            Life-=Wound;
            return Block+Wound;
        }
    };
    constexpr FShield Guard(int Rank,int Weight,int Map=1)
    {
        const float Scalar=Rank==0 ? 1.f:Rank==1 ? 1.65f:2.45f;
        const float Grow=Rank==0 ? .085f:Rank==1 ? .10f:.115f;
        const int Base=Weight==0 ? 64:Weight==1 ? 92:145;
        const float Raw=float(Nearest(Base*Scalar*(1.f+Grow*(Map-1))));
        const float Factor=Rank==0 ? 1.f:Rank==1 ? 3.f:5.f;
        const float Armor=Nearest(Raw*(Rank==0 ? 0.f:Rank==1 ? .16f:.4f))*Factor;
        return {Rank==0 ? Raw:Raw*Factor*4.f/5.f, Armor};
    }

    struct FScore
    {
        int Shots=0, Hits=0, Destroyed=0;
        float Useful=0.f, First=-1.f;
        constexpr void Fire(float At)
        {
            if (Shots++==0) First=At;
        }
        constexpr float Record(float Power,FShield& Plate,FShield Full)
        {
            ++Hits;
            const float Applied=Full.Life>0 ? Plate.Hit(Power):Power;
            Useful+=Applied;
            if (Full.Life>0 && Plate.Life<=0) { ++Destroyed; Plate=Full; }
            return Applied;
        }
        constexpr float Accuracy() const { return Shots ? 100.f*Hits/Shots:0.f; }
        constexpr float Dps(float At,float Interval) const
        {
            return Shots>0 && Interval>0 ? Useful/Maximum(At-First,Shots*Interval):0.f;
        }
    };

    // An axial ray can still clip the cap of an upright target. The returned distance
    // must not exceed the first blocking hit in the caller's world trace.
    template<class TVector,class TSqrt>
    constexpr double Intersect(const TVector& A,const TVector& D,double Limit,const TVector& Base,
                     double Radius,double Height,TSqrt Root)
    {
        const auto V=A-Base;
        const double Radial=D.X*D.X+D.Y*D.Y;
        const double Dot=V.X*D.X+V.Y*D.Y;
        const double Side=V.X*V.X+V.Y*V.Y-Radius*Radius;
        double Near=0, Far=Limit;
        if (Radial>1.e-10)
        {
            const double Det=Dot*Dot-Radial*Side;
            if (Det<0) return -1;
            const double S=Root(Det);
            const double Start=(-Dot-S)/Radial, End=(-Dot+S)/Radial;
            if (Start>Near) Near=Start;
            if (End<Far) Far=End;
        }
        else if (Side>0) return -1;
        if (D.Z>1.e-8 || D.Z< -1.e-8)
        {
            const double Start=((D.Z>0 ? 0:Height)-V.Z)/D.Z;
            const double End=((D.Z>0 ? Height:0)-V.Z)/D.Z;
            if (Start>Near) Near=Start;
            if (End<Far) Far=End;
        }
        else if (V.Z<0 || V.Z>Height) return -1;
        return Near<=Far ? Near:-1;
    }

    // The reactor room contains a wide 1.8 m deck flanked by two 5 m ramps.
    // All five high patrol posts and the player use the same height profile.
    constexpr double DeckHeight(int Sector,double East)
    {
        if (Sector!=3 || East<=12900. || East>=15100.) return 0.;
        if (East<13400.) return (East-12900.)*.36;
        if (East>14600.) return (15100.-East)*.36;
        return 180.;
    }

    struct FPost { int Sector,Id,Team; int East,North; };
    // Hand-placed Unity AmbushLayout.Decks positions and FoeEncounters.Decks IDs.
    inline constexpr FPost Posts[]={
        {0,25,0,-648,1910},{0,23,0,495,2150},{0,25,0,1446,1669},
        {1,23,1,3900,1748},{1,24,1,4263,51},{1,25,1,5091,1562},{1,25,0,5275,48},{1,23,0,6102,1522},
        {2,25,2,8227,1607},{2,23,2,8474,-23},{2,21,2,9135,1801},{2,25,2,9621,6},
        {2,23,0,9331,1538},{2,25,0,10722,26},{2,19,0,10386,1567},
        {3,23,3,12887,1732},{3,25,3,12887,-132},{3,21,3,14153,2009},{3,23,3,14153,-409},
        {3,25,3,14405,1727},{3,25,4,14405,-126},{3,24,4,14405,1376},{3,23,4,15572,-44},
        {3,22,0,15572,1644},{4,20,0,20200,800}
    };
}
