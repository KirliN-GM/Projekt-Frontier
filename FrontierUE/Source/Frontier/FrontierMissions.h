#pragma once

// Keep the authored data indices intact. Mission 16 is a legacy verification
// fixture, not an available campaign destination.
namespace FrontierMissions
{
    constexpr int Retired=16;
    constexpr int Last=21;
    constexpr int Count=Last-1;
    constexpr bool Playable(int Map) { return Map>=1 && Map<=Last && Map!=Retired; }
    constexpr bool Voyage(int Map) { return Map>Retired && Map<=Last; }
    // One-based carousel positions only. Persistence, rewards and network IDs stay sparse.
    constexpr int Ordinal(int Map) { return Playable(Map) ? Map-(Map>Retired ? 1 : 0) : 0; }
    constexpr int Id(int Position) { return Position>=1 && Position<=Count ? Position+(Position>=Retired ? 1 : 0) : 0; }
    constexpr int Next(int Map) { return Map==Last ? 1 : Map==Retired ? Retired+1 : Id(Ordinal(Map)+1); }
    constexpr int Prev(int Map) { return Map==Retired ? Retired-1 : Ordinal(Map)<=1 ? Last : Id(Ordinal(Map)-1); }
    constexpr int FromSave(int Map) { return Map==Retired ? Retired-1 : Map; }
    // Fixed bestiary slots 42+ belong to other species. New encounters reuse existing bosses.
    constexpr int BossPage(int Map)
    {
        switch (Map)
        {
            case 17: return 33;
            case 18: return 36;
            case 19: return 38;
            case 20: return 35;
            case 21: return 39;
            default: return Map>=1 && Map<=Retired ? Map+25 : -1;
        }
    }
    static_assert(Next(15)==17 && Prev(17)==15 && Id(Count)==Last && Ordinal(Retired)==0);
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
        return Requested>=2 && Playable(Requested) ? Requested : Retired-1;
    }
}
