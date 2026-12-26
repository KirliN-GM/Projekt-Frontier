#pragma once

#include "CoreMinimal.h"

// Camera targets only. These IDs must never be treated as input recipients.
namespace FrontierWatch
{
    struct FCandidate
    {
        int32 Account;
        int32 Team;
        bool Alive;
        bool Connected;
    };

    // The local room and the network may enumerate the roster in different
    // orders. Stable account ordering also survives a death or a reconnect.
    inline int32 Select(TConstArrayView<FCandidate> Candidates,int32 OwnId,int32 OwnTeam,
                        int32 Watched,int32 Direction=0)
    {
        if (OwnId<0 || OwnTeam<0) return INDEX_NONE;
        const bool Reverse=Direction<0;
        int32 First=INDEX_NONE, Next=INDEX_NONE;
        for (const FCandidate& Candidate:Candidates)
        {
            const int32 Id=Candidate.Account;
            if (Id<0 || Id==OwnId || Candidate.Team!=OwnTeam || !Candidate.Alive || !Candidate.Connected)
                continue;
            // Inconsistent snapshots never permit a camera to resolve to an
            // opposing team member through a second occurrence of the ID.
            bool Unique=true;
            for (const FCandidate& Other:Candidates)
                if (&Candidate!=&Other && Id==Other.Account) { Unique=false; break; }
            if (!Unique) continue;
            if (!Direction && Id==Watched) return Id;
            if (First==INDEX_NONE || (Reverse?Id>First:Id<First)) First=Id;
            if ((Reverse?Id<Watched:Id>Watched) && (Next==INDEX_NONE || (Reverse?Id>Next:Id<Next))) Next=Id;
        }
        return Next==INDEX_NONE ? First : Next;
    }

    constexpr float ButtonOffset=274.f,ButtonY=45.f,HalfWidth=43.f,HalfHeight=27.f;
    // Coordinates in 1280x720 HUD units, horizontal origin at viewport centre.
    inline int32 TapDirection(float X,float Y)
    {
        if (!FMath::IsFinite(X) || !FMath::IsFinite(Y) || FMath::Abs(Y-ButtonY)>HalfHeight ||
            FMath::Abs(FMath::Abs(X)-ButtonOffset)>HalfWidth) return 0;
        return X<0 ? -1 : 1;
    }
}
