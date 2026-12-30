#pragma once

// Server simulation time only. Neither frustum culling nor a local menu,
// packet count, frame count or wall-clock time may advance this timer.
namespace FrontierDisengage
{
    constexpr double GraceSeconds=5.;
    constexpr double AlertCm=2600., BossCm=3200., ShipCm=1900.;

    struct FClock
    {
        double Idle=0.;
        bool Struck=false;

        constexpr void Contact() { Idle=0.; Struck=true; }
        constexpr bool Expired(double Seconds,bool LivingParty,bool Targetable)
        {
            // Damage received from outside the usual search radius (marksman,
            // turret, environmental damage) is still part of the encounter.
            if (!LivingParty) { *this={}; return true; }
            if (!(Seconds>0. && Seconds<=.5)) return false;
            if (Struck || Targetable) { *this={}; return false; }
            Idle+=Seconds;
            if (Idle+1.e-6<GraceSeconds) return false;
            *this={};
            return true;
        }

        // Full health and armour are the *scaled* original amounts. Never
        // rebuild a dead target or invent plating for an unarmoured species.
        constexpr bool Restore(float& Life,float& Armor,float FullLife,float FullArmor,
            double Seconds,bool LivingParty,bool Targetable)
        {
            if (!(Life>0 && Life<=FullLife && Armor>=0 && Armor<=FullArmor &&
                (Life<FullLife || Armor<FullArmor))) { *this={}; return false; }
            if (!Expired(Seconds,LivingParty,Targetable)) return false;
            Life=FullLife;
            Armor=FullArmor;
            return true;
        }
    };

    // The part above the previous low-water mark already earned damage and
    // assist credit. Repeating an earlier phase must not inflate MVP.
    constexpr double Credit(double Before,double After,double Lowest)
    {
        const double Start=Lowest>=0. && Lowest<Before ? Lowest:Before;
        return After>=0. && Start>After ? Start-After:0.;
    }
}
