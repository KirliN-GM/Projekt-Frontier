#pragma once
#include "FrontierMissions.h"
#include "FrontierMilestone.h"
#include "FrontierTraining.h"

#include <cmath>

// Applied once to freshly validated campaign data. Never rescale a character on
// respawn, weapon switch or loading a save. Original Unity stats remain intact.
namespace FrontierBalance
{
    constexpr float MedicHealPerSecond=.03f; // fraction of maximum HP while inside the field
    constexpr float MedicSelfPerSecond=.06f; // eight seconds at most, independent of ally field coverage
    constexpr float TechnicianHP=140.f;
    // Both allied effects cover the same radius. The Medic's field is fixed
    // at the cast point, while the drone follows the Technician.
    constexpr int SupportMetres=10;
    constexpr float SupportRadius=SupportMetres*100.f; // Unreal centimetres

    constexpr float WeaponDamage(int Role,bool Active)
    {
        return !Active ? 1.f : Role==0 ? 1.20f : Role==1 ? 1.15f : 1.f;
    }
    constexpr float WeaponSpeed(int Role,bool Active) {return Active && Role==4 ? 1.5f : 1.f;}
    constexpr float Defence(int Role,bool Active,bool Protected)
    {
        // Strongest shield wins, never multiply overlapping fields.
        const float Personal=!Active ? 1.f : Role==5 ? .65f : Role==4 ? .4f : Role==3 ? .5f : Role==1 ? .75f : 1.f;
        return Protected && Personal>.75f ? .75f : Personal;
    }
    inline bool InsideField(int Role,double DistanceSq,double Height)
    {
        // Explicit validation is needed when optimized floating-point comparisons
        // are allowed to assume that both operands are ordered.
        return (Role==2 || Role==3) && std::isfinite(DistanceSq) && std::isfinite(Height) &&
            DistanceSq>=0 && DistanceSq<=SupportRadius*SupportRadius &&
            Height>=-145. && Height<=145.;
    }
    constexpr float Heal(float Life,float MaxHP,float Seconds)
    {
        if (Life<=0 || Life>=MaxHP || Seconds<=0) return Life;
        const float NewLife=Life+MaxHP*MedicHealPerSecond*Seconds;
        return NewLife<MaxHP ? NewLife : MaxHP;
    }

    constexpr float HealSelf(float Life,float MaxHP,float Seconds)
    {
        if (Life<=0 || Life>=MaxHP || Seconds<=0) return Life;
        const float Next=Life+MaxHP*MedicSelfPerSecond*Seconds;
        return Next<MaxHP?Next:MaxHP;
    }

    // Reload starts at the last shot, not a full shot interval later.
    constexpr float Sustained(float Hit,float Rate,int Capacity,float Reload)
    {
        return Hit*Capacity/(Reload+(Capacity-1)/Rate);
    }

    // Scout and Titan lose the most time reloading relative to their burst.
    // Keep distinct hits, fire rates, magazines and reload lengths. In particular
    // do not normalize the bonus from a better magazine or a faster reload away.
    constexpr float StarterHit(int Role,float Base)
    {
        constexpr float Weight[]={3.10f,1.f,.91f,.97f,1.64f,1.f};
        return Role>=0 && Role<6 ? Base*Weight[Role] : Base;
    }

    constexpr int Pellets=7;
    constexpr float Payload(int Index) { return Index==0 ? .28f : .12f; }
    constexpr float Breach(int Role,bool Active,double DistanceCm)
    {
        return Role==5 && Active && DistanceCm>=0. && DistanceCm<=500. ? 1.4f : 1.f;
    }

    // Final PvE encounters only. Keep the model, targeting and displacements
    // in the same units. The baseline differs for the compact network arena.
    constexpr float BossScale(int Map) { return FrontierMilestone::IsMap(Map)?2.f:1.f; }
    constexpr float BossRadius(int Map) { return 130.f*BossScale(Map); }
    constexpr float BossHeight(int Map) { return 355.f*BossScale(Map); }
    constexpr float BossTargetHeight(int Map) { return 380.f*BossScale(Map); }

    // The colossus resists weapon impacts and direct rushes. Every point
    // actually invested in either branch bypasses 5 percentage points. No
    // scaling by pilot level, unused points, deaths, or the host's abilities.
    constexpr int BossTraining(int Map) { return FrontierMilestone::IsMap(Map)?(Map==10?6:9):0; }
    constexpr float BossPenetration(int Map,int Talents)
    {
        const int Need=BossTraining(Map);
        if (!Need) return 1.f;
        int Learned=0;
        if (FrontierTraining::Valid(30,Talents))
            for(int Slot=0;Slot<6;++Slot) Learned+=FrontierTraining::Rank(Talents,Slot);
        return Learned>=Need?1.f:(20-(Need-Learned))/20.f;
    }

    // Cap against the authored solo budget, then double both rounded pools
    // on milestones. Co-op multipliers are applied later, once per mission.
    constexpr void SoloBoss(int Map,float& Life,float& Armor)
    {
        const float Pool=Life+Armor;
        const float Budget=12700.f+1000.f*(Map-1);
        if (Map<1 || Map>FrontierMissions::Last) return;
        if (Pool>Budget)
        {
            Life=static_cast<float>(static_cast<int>(Budget*(Life/Pool)+.5f));
            Armor=Budget-Life;
        }
        Life*=BossScale(Map);
        Armor*=BossScale(Map);
    }

    // Let a heavy pilot at 4.5 m sidestep or back out of a close attack.
    // Reach is the boss ability radius in metres, not the pilot's weapon
    // range. Do not change combo echoes, ranged timings or early encounters.
    constexpr float BossWindup(int Map,float Delay,float Reach)
    {
        const float Telegraph=Map>=13 && FrontierMissions::Playable(Map) ? Delay+.10f : Delay;
        return Map>=6 && FrontierMissions::Playable(Map) && Reach>0.f && Reach<=10.f ? Telegraph+.18f : Telegraph;
    }
    // The Commandant resolves separate projectiles. Scale once, after a hit.
    constexpr float BossDamage(int Map,float Power)
    {
        const float Baseline=Map==16 ? Power*.50f : Map>=13 && FrontierMissions::Playable(Map) ? Power*.95f : Power;
        return Baseline*BossScale(Map);
    }
}
