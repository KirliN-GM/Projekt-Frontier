#pragma once

// Campaign map numbers are one-based. Callers must also check the activity
// (campaign or co-op) and that this is the final encounter, not a checkpoint.
namespace FrontierMilestone
{
    constexpr bool IsMap(int MapNumber)
    {
        return MapNumber > 0 && MapNumber % 10 == 0;
    }
}