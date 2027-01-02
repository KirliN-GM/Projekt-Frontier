#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

// All generated materials live alongside the existing cook root. Look them up
// only when assembling a mesh, never tick it to poll for editor content.
namespace FrontierRelief
{
    inline UMaterialInterface* Select(const TCHAR* Variant,UMaterialInterface* Original=nullptr)
    {
        const FString Name=FString::Printf(TEXT("M_PF_%s"),Variant);
        const FString Package=FString(TEXT("/Game/Frontier/Surfaces/Relief/"))+Name;
        if(FPackageName::DoesPackageExist(Package))
        {
            const FString Path=Package+TEXT(".")+Name;
            if(auto* Result=LoadObject<UMaterialInterface>(nullptr,*Path)) return Result;
        }
        return Original;
    }
    inline const TCHAR* Climate(int32 Level)
    {
        switch(Level)
        {
        case 6:case 15: return TEXT("Frost");
        case 2:case 3:case 5:case 7:case 9:case 11:case 13: return TEXT("Dry");
        default: return Level>16 ? TEXT("Orbital") : TEXT("Deck");
        }
    }
}
