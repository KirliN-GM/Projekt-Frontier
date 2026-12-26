#pragma once

#include <cmath>
#include <limits>

// Mission-local totals belong to account IDs, not class IDs or seat indices.
// A handover changes the controlled character, not the owner of previous work.
namespace FrontierMVP
{
    struct FEntry
    {
        int Id=0;
        double Damage=0, Objectives=0, Team=0;
        bool Eligible=true;
    };

    struct FResult
    {
        int Id=0;
        double Score=0; // 0..100. The following three values are raw totals.
        double Damage=0, Objectives=0, Team=0;
    };

    namespace Detail
    {
        inline double Positive(double Value)
        {
            return Value>0. && std::isfinite(Value) ? Value : 0.;
        }

        inline double Add(double A,double B)
        {
            constexpr double Limit=(std::numeric_limits<double>::max)();
            return A>Limit-B ? Limit : A+B;
        }

        // Quantize only for tie-breaking, retaining the actual score for display.
        // A strict ordering avoids picking a different player after a seat swap.
        inline bool Better(const FResult& Candidate,const FResult& Best)
        {
            if (!Best.Id) return true;
            const auto Key=[](double Score) { return std::round(Score*1.e8); };
            if (Key(Candidate.Score)!=Key(Best.Score)) return Key(Candidate.Score)>Key(Best.Score);
            if (Candidate.Team!=Best.Team) return Candidate.Team>Best.Team;
            if (Candidate.Objectives!=Best.Objectives) return Candidate.Objectives>Best.Objectives;
            if (Candidate.Damage!=Best.Damage) return Candidate.Damage>Best.Damage;
            return Candidate.Id<Best.Id;
        }
    }

    // Only the loss of real, non-negative pools counts. A shield conversion,
    // a heal or the remainder of an oversized finishing hit earns no extra DMG.
    inline double EffectiveDamage(double BeforeHP,double BeforeArmor,double AfterHP,double AfterArmor)
    {
        if (!std::isfinite(BeforeHP) || !std::isfinite(BeforeArmor) ||
            !std::isfinite(AfterHP) || !std::isfinite(AfterArmor)) return 0.;
        const double Before=Detail::Add(Detail::Positive(BeforeHP),Detail::Positive(BeforeArmor));
        const double After=Detail::Add(Detail::Positive(AfterHP),Detail::Positive(AfterArmor));
        return Detail::Positive(Before-After);
    }

    inline void AddDamage(FEntry& Row,double BeforeHP,double BeforeArmor,double AfterHP,double AfterArmor)
    {
        if (Row.Eligible && Row.Id>0)
            Row.Damage=Detail::Add(Detail::Positive(Row.Damage),
                EffectiveDamage(BeforeHP,BeforeArmor,AfterHP,AfterArmor));
    }

    inline FResult Select(const FEntry* Entries,int Count)
    {
        if (!Entries || Count<1 || Count>3) return {};
        FEntry Players[3];
        int N=0;
        for (int I=0; I<Count; ++I)
        {
            const FEntry& Source=Entries[I];
            if (Source.Id<=0) continue;
            int Slot=0;
            while (Slot<N && Players[Slot].Id!=Source.Id) ++Slot;
            if (Slot==N) Players[N++].Id=Source.Id;
            FEntry& Row=Players[Slot];
            // If one fragment records a forfeit, exclude that entire account.
            Row.Eligible=Row.Eligible && Source.Eligible;
            Row.Damage=Detail::Add(Row.Damage,Detail::Positive(Source.Damage));
            Row.Objectives=Detail::Add(Row.Objectives,Detail::Positive(Source.Objectives));
            Row.Team=Detail::Add(Row.Team,Detail::Positive(Source.Team));
        }

        // Share of the team's total in each active category. Rescale before
        // summing to prevent even very large finite counters from overflowing.
        double Points[3]={};
        double Weight=0.;
        const auto Category=[&](double FEntry::*Metric,double Value)
        {
            double Peak=0.;
            for (int I=0; I<N; ++I)
                if (Players[I].Eligible && Players[I].*Metric>Peak) Peak=Players[I].*Metric;
            if (Peak<=0.) return;
            Weight+=Value;
            double Total=0.;
            for (int I=0; I<N; ++I)
                if (Players[I].Eligible) Total+=(Players[I].*Metric)/Peak;
            for (int I=0; I<N; ++I)
                if (Players[I].Eligible) Points[I]+=Value*((Players[I].*Metric)/Peak)/Total;
        };
        Category(&FEntry::Damage,45.);
        Category(&FEntry::Objectives,30.);
        Category(&FEntry::Team,25.);

        FResult Best;
        for (int I=0; I<N; ++I)
        {
            const FEntry& Row=Players[I];
            if (!Row.Eligible) continue;
            const double Score=Weight>0. ? 100.*(Points[I]/Weight) : 0.;
            const FResult Candidate{Row.Id,Score,Row.Damage,Row.Objectives,Row.Team};
            if (Detail::Better(Candidate,Best)) Best=Candidate;
        }
        return Best;
    }
}
