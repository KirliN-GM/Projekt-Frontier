#pragma once
#include "FrontierMissions.h"
#include "FrontierLoadoutRules.h"

// Only the solo campaign opts in. Base armour, class defences, cover and dodges
// still resolve normally. Plates absorb *only* the extra force of later attacks.
// The same attack never checks level, deaths, inventory size or previous wins.
namespace FrontierCampaignPressure
{
    constexpr float Plate(int Grade)
    {
        constexpr float Guard[]={.42f,.82f,.91f,.94f,.96f,.98f};
        return Grade>=0 && Grade<6 ? Guard[Grade]/6.f : 0.f;
    }

    template<class TCareer>
    float Coverage(const TCareer& Career,int Role)
    {
        const auto& Items=Career.GetItems();
        float Result=0.f;
        for(int Type=0;Type<6;++Type)
        {
            const int Index=Career.EquippedAt(Role,FrontierStash::ArmorBase+Type);
            if(Items.IsValidIndex(Index)) Result+=Plate(Items[Index].Grade);
        }
        return Result;
    }

    struct FPressure
    {
        float Force=1.f, Recovery=1.f, AlertCm=1550.f;

        // A single amplified heavy hit cannot kill an uninjured light pilot.
        // Overlapping blasts, separate pellets and combos stay dangerous.
        constexpr float Impact(float Raw) const
        {
            return Raw>=72.f || Raw<=0.f ? Raw : Raw*Force>72.f ? 72.f : Raw*Force;
        }
    };

    constexpr FPressure Solo(int Map,float CoverageFraction)
    {
        const int Position=FrontierMissions::Ordinal(Map);
        if(Position<=2) return {};
        // Ease in before the first full suit, then steepen toward Nexus.
        // The last five patrols already have substantially larger health pools.
        const float Extra=Position<=5 ? .12f*(Position-2) :
            Position<=10 ? .36f+.26f*(Position-5) : 1.66f+.14f*(Position-10);
        const float Guard=CoverageFraction<0.f?0.f:CoverageFraction>.98f?.98f:CoverageFraction;
        const float Stage=(Position-2)/18.f;
        return {1.f+Extra*(1.f-Guard),1.f-.20f*Stage,1550.f+650.f*Stage};
    }

    template<class TCareer>
    FPressure Resolve(int Map,const TCareer& Career,int Role,int CrewSize,bool Survival)
    {
        return CrewSize || Survival || FrontierMissions::Ordinal(Map)<=2 ?
            FPressure{} : Solo(Map,Coverage(Career,Role));
    }
}
