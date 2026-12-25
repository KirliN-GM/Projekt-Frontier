#pragma once

// Keep the authored data indices intact. Mission 16 is a legacy verification
// fixture, not an available campaign destination.
namespace FrontierMissions
{
    constexpr int Last=15;
    constexpr int Retired=16;
    constexpr bool Playable(int Id) { return Id>=1 && Id<=Last; }
    constexpr int FromSave(int Id) { return Id==Retired ? Last : Id; }
    // At x=11.15 m these first landings have a bulkhead ending at |y|=4.60 m.
    // From x=6 m a 50 degree heading clears its edge by 1.54 m. Spawn only.
    constexpr int LandingYaw(int Id, bool Checkpoint)
    {
        if (Checkpoint) return 0;
        switch (Id)
        {
            case 3: case 6: case 9: return 50;
            case 5: case 10: return -50;
            default: return 0;
        }
    }
    constexpr int Resolve(bool Ship,int Requested,bool Verification)
    {
        if (Ship) return 1;
        if (Verification && Requested==Retired) return Retired;
        return Requested>=2 && Playable(Requested) ? Requested : Last;
    }
}
