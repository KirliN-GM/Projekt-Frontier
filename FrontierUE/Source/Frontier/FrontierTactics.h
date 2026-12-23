#pragma once

// Distances in centimetres. A squad only receives a contact point, never
// permission to fire. Each attacker still checks its own sight line.
namespace FrontierTactics
{
    constexpr bool CanRelay(int sector,int receiver,bool alive,bool boss,double distanceSquared,double height)
    {
        return alive && !boss && sector==receiver && distanceSquared<=1100.*1100. && height>=-145 && height<=145;
    }
    constexpr bool Cover(bool ranged,bool boss,float flash,float delay,bool found)
    {
        return !boss && ranged && found && flash>0 && delay>.65f;
    }
    constexpr int Lane(int index,int sector) {return (index+sector)%2?1:-1;}
    constexpr float UpdateInterval(double squared,bool boss,bool action,bool hurt)
    {
        return boss || action || hurt || squared<1900.*1900. ? 0.f :
               squared<3200.*3200. ? .066f:.124f;
    }
    constexpr int Limit(int map) { return map<5?2:map<11?3:4; }
    constexpr float Sleep(double squared,bool alert)
    {
        return !alert && squared>2600.*2600.?.095f:0.f;
    }
}
