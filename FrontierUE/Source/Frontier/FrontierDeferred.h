#pragma once

#include "CoreMinimal.h"
#include "FrontierPersonalLoot.h"

class UFrontierCareer;
struct FFrontierDebrief;

// Local C9 transport for processes on one machine. The authority owns the
// final result. Match and owner IDs identify records, not login credentials.
namespace FrontierDeferred
{
    struct FTicket
    {
        FGuid Owner, Run;
        int32 Map=0, Role=INDEX_NONE, TeamSize=0, Team=0;
        bool PvP=false;
    };

    struct FReport
    {
        int32 Granted=0, Already=0, Lost=0, Waiting=0, Failed=0;
    };

    bool Bind(UFrontierCareer& Career);
    bool Queue(UFrontierCareer& Career,const FTicket& Ticket,int32 BasicLivesLeft);
    bool QueueFinished(UFrontierCareer& Career,const FTicket& Ticket);
    bool Pending(const FTicket& Ticket);
    bool Publish(const FTicket& Ticket,bool Won,
        const FrontierPersonalLoot::FExtraction& Result={},const TArray<int32>& Defeated={},int32 Variant=0);
    FReport Collect(UFrontierCareer& Career,const FTicket* Visible=nullptr,FFrontierDebrief* Result=nullptr);
}
