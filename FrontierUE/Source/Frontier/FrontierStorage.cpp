#include "FrontierCareer.h"
#include "FrontierCargo.h"

int32 UFrontierCareer::StorageUsed() const
{
    int32 Used=0;
    for (const auto& Item:Items) if (!Item.bPending && !Item.OnRack()) ++Used;
    for (int32 Quantity:Shelves) Used+=FrontierCargo::Slots(Quantity);
    return Used;
}

bool UFrontierCareer::ExchangeCargo(int32 Incoming,int32 Outgoing,int64 Expected)
{
    if (bReadOnly || Revision!=Expected || !Items.IsValidIndex(Incoming) || !Items[Incoming].bPending) return false;
    const auto Before=Shelves;
    if (Outgoing<0)
    {
        if (Outgoing<-6 || !OnShelf(-1-Outgoing) || StorageUsed()>FrontierBase::Capacity(GetColony().Levels[1])) return false;
        int32& Amount=Shelves[-1-Outgoing];
        Amount-=1+(Amount-1)%50;
    }
    else
    {
        if (!Items.IsValidIndex(Outgoing)) return false;
        auto& Hold=Items[Outgoing];
        if (Hold.OnRack() || Hold.bPending || Hold.bFavorite || Hold.RoleMask || Hold.SideMask || InBuild(Outgoing)) return false;
        Hold.bPending=true;
    }
    Items[Incoming].bPending=false;
    if (Store()) return true;
    Items[Incoming].bPending=true;
    if (Outgoing>=0) Items[Outgoing].bPending=false;
    Shelves=Before;
    return false;
}
