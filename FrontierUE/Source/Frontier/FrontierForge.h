#pragma once
#include <climits>

// Independent of the renderer and save format. A quote never mutates stock or items.
namespace FrontierForge
{
enum ERecipe { Improve, Fit, Paint, Fuse, Recycle };
enum EReason { Ready, Invalid, Facility, Stock, Same, Maximum, Grade, Spare, Favorite, Worn, Starter, Level, Unsupported, Full, InPreset };
struct FQuote
{
    EReason Reason=Invalid;
    int Cost=0, Units=0, Need=0, Donor=-1, Desired=0;
    bool Available() const { return Reason==Ready; }
};
template<class Item>
bool SpareFor(const Item& Pick,const Item& Other)
{
    return !Other.bPending && Other.ArmorType==Pick.ArmorType && (Pick.ArmorType<0?Other.Id==Pick.Id:Other.Weight==Pick.Weight)
        && Other.Grade==Pick.Grade && Other.Stars==Pick.Stars && !Other.RoleMask && !Other.SideMask
        // Never auto-consume a higher map roll item. The selected copy keeps its own bonuses.
        && Other.SourceMap<=Pick.SourceMap
        && !Other.bFavorite && !Other.Rank && !Other.Fitting && !Other.Livery;
}
struct FNoPresets { constexpr bool operator()(int) const { return false; } };
template<class Items,class Protected=FNoPresets>
FQuote Evaluate(const Items& Bag,int Count,int Index,int Op,int Target,int Armory,long long Total,int SameGrade,int PilotLevel,bool IsStarter,
    Protected InBuild={})
{
    FQuote Q;
    if (Index<0 || Index>=Count || Op<Improve || Op>Recycle) return Q;
    const auto& Pick=Bag[Index];
    const int Slot=Pick.Slot();
    if (Pick.bPending || Pick.Grade<0 || Pick.Grade>5 || Slot<0 || Slot>21) return Q;
    if (Slot>0 && Slot<16 && Op!=Fuse) { Q.Reason=Unsupported; return Q; }
    Q.Desired=Target;
    if (Op==Fuse)
    {
        if (Pick.Stars>=5) Q.Reason=Maximum;
        else if (Pick.Grade<3 || Pick.Stars<1) Q.Reason=Grade;
        else
        {
            Q.Reason=Spare;
            for (int I=0;I<Count;++I) if (I!=Index && SpareFor(Pick,Bag[I]) && !InBuild(I))
            {
                Q.Reason=Ready;
                Q.Donor=I;
                Q.Desired=Pick.Stars+1;
                break;
            }
        }
        return Q;
    }
    if (Op==Recycle)
    {
        Q.Units=(Pick.Grade>=3?3:2)+(Pick.Stars>1?Pick.Stars-1:0);
        if (Pick.bFavorite) Q.Reason=Favorite;
        else if (Pick.RoleMask || Pick.SideMask) Q.Reason=Worn;
        else if (InBuild(Index)) Q.Reason=InPreset;
        else if (Pick.RequiredLevel>PilotLevel) Q.Reason=Level;
        else if (SameGrade>INT_MAX-Q.Units) Q.Reason=Full;
        else
        {
            Q.Reason=Ready;
            if (IsStarter && !Pick.Grade)
            {
                Q.Reason=Starter;
                for (int I=0;I<Count;++I) if (I!=Index && Bag[I].ArmorType<0 && !Bag[I].Grade && Bag[I].Id==Pick.Id)
                { Q.Reason=Ready; break; }
            }
        }
        return Q;
    }
    if (Op==Improve)
    {
        if (Pick.Rank>=20) { Q.Reason=Maximum; return Q; }
        Q.Need=Q.Desired=Pick.Rank+1;
        Q.Cost=1+2*Q.Desired;
    }
    else if (Op==Fit)
    {
        if (Target<0 || Target>3) return Q;
        if (Pick.Fitting==Target) { Q.Reason=Same; return Q; }
        Q.Need=Target==3?6:Target==2?3:1;
        Q.Cost=Target?3+2*Target:0;
    }
    else
    {
        if (Target<0 || Target>5) return Q;
        if (Pick.Livery==Target) { Q.Reason=Same; return Q; }
        Q.Need=Target<2?1:(Target-1)*4;
    }
    Q.Reason=Armory<Q.Need?Facility:Total<Q.Cost?Stock:Ready;
    return Q;
}
}
