#pragma once
#include "CoreMinimal.h"
#include "FrontierLoadoutRules.h"

namespace FrontierStash
{
// The imported pilot skeletons keep their original grip and muzzle transforms.
// The technician's mounted Atlas is replaced by the catalogue laser in UE.
inline constexpr const TCHAR* Starters[] = {TEXT("Horizon"),TEXT("Vektor"),TEXT("Mica"),TEXT("Spectra"),TEXT("Cyclone"),TEXT("Breach")};
inline constexpr const TCHAR* SourceWeapon(int Role) { return Role==3?TEXT("Atlas"):Starters[Role]; }
static_assert(UE_ARRAY_COUNT(Starters)==UE_ARRAY_COUNT(WeaponKinds));
}
