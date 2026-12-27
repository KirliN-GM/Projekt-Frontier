#pragma once
#include "CoreMinimal.h"
#include "FrontierEncounterRules.h"

// Field enemies keep one authoritative pool in world snapshots. The upper segment
// is ablative armour. Don't add armour to Integrity a second time.
struct FFrontierVitals
{
    int32 Id=INDEX_NONE;
    float Life=0,MaxLife=0,Armor=0,MaxArmor=0;
    static FFrontierVitals Field(int32 Record,int32 Map,float Scale,float Pool)
    {
        const auto& T=FrontierEncounters::Levels[FrontierEncounters::BaseId(Record)][Map-1];
        const float Top=T.Integrity*Scale,Plating=T.Armor*Scale,Body=Top-Plating;
        const float Current=FMath::Clamp(Pool,0.f,Top);
        return {Record,FMath::Min(Current,Body),Body,FMath::Clamp(Current-Body,0.f,Plating),Plating};
    }
    static float Priority(bool Auto,bool Alert,float SinceHit,float Range)
    {
        if (Auto) return 10.f;
        if (SinceHit>=0 && SinceHit<2.5f) return 6.f-SinceHit;
        return Alert?1.f/(1.f+Range*.001f):0.f;
    }
    bool Active() const {return Id>=0 && Id<FrontierEncounters::CatalogCount && Life>0 && MaxLife>0;}
};
