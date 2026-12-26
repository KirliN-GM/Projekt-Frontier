#pragma once
#include "FrontierTraversal.h"

// Sparse typed hulls, compiled alongside movement code. This keeps shipped
// MapOne and FCO5 packages usable without recooking them or loading a loose file.
namespace FrontierTerrain
{
    using FrontierTraversal::ESurface;
    struct FEntry
    {
        int Map,X,Y,Z;
        ESurface Kind;
    };
    #include "FrontierTerrain.inl"

    // A changed FCO5 collision prefix must be re-exported before it can
    // inherit an old hull's walkability. Ignore the visual geometry stream.
    inline bool MatchesSurvey(int Map,const unsigned char* Bytes,int Size)
    {
        if (Map<2 || Map>15 || !Bytes || Size<4) return false;
        unsigned int Hash=2166136261u;
        for (int I=0;I<Size;++I) Hash=(Hash^Bytes[I])*16777619u;
        return Hash==SurveySignatures[Map];
    }

    constexpr int Centimetres(double V) { return int(V<0. ? V-.5 : V+.5); }

    constexpr ESurface Lookup(int Map,double X,double Y,double Z,bool Ground=false)
    {
        const int A=Centimetres(X), B=Centimetres(Y), C=Centimetres(Z);
        int First=0,End=int(sizeof(Entries)/sizeof(FEntry));
        while (First<End)
        {
            const int Mid=(First+End)/2;
            const auto& R=Entries[Mid];
            if (Map==R.Map && A==R.X && B==R.Y && C==R.Z) return R.Kind;
            const bool Before=Map!=R.Map ? Map<R.Map : A!=R.X ? A<R.X : B!=R.Y ? B<R.Y : C<R.Z;
            if (Before) End=Mid;
            else First=Mid+1;
        }
        // Unmarked ship cubes and unknown non-ground scenery stay fixed.
        return Ground && Map>=2 && Map<=15 ? ESurface::Ground : ESurface::Fixed;
    }
}
