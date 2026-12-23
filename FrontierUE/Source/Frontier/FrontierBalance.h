#pragma once

// Applied once to freshly validated campaign data. Never rescale a character on
// respawn, weapon switch or loading a save. Original Unity stats remain intact.
namespace FrontierBalance
{
    constexpr float MedicHealPerSecond=.03f; // fraction of maximum HP while inside the field
    constexpr float TechnicianHP=125.f;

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
        constexpr float Weight[5]={3.10f,1.f,.91f,1.065f,1.52f};
        return Role>=0 && Role<5 ? Base*Weight[Role] : Base;
    }

    // Cap the total pool for solo campaign encounters. Later bosses retain more
    // armor relative to life. Smaller custom encounters are never made harder.
    constexpr void SoloBoss(int Map,float& Life,float& Armor)
    {
        const float Pool=Life+Armor;
        const float Budget=12700.f+1540.f*(Map-1);
        if (Map<1 || Map>16 || Pool<=Budget) return;
        Life=static_cast<float>(static_cast<int>(Budget*(Life/Pool)+.5f));
        Armor=Budget-Life;
    }
}
