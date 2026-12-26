#pragma once

#include "CoreTypes.h"

// Open names a nearby objective. Pick names a dial or tile. Cancel and Hint take no choice.
// The simulation derives the puzzle, its solution and the completion time.
enum class EFrontierConsoleAction : uint8
{
    Open,
    Cancel,
    Pick,
    Hint
};
