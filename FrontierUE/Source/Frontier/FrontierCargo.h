#pragma once
// The existing UE career tracks materials by six grades. A stack occupies one
// slot per 50 units. Deferred quantities are still spendable at the base.
namespace FrontierCargo
{
constexpr int Slots(int Amount) { return Amount<=0?0:1+(Amount-1)/50; }
template<class Bag,class Row,class Released>
void Settle(Bag& Gear,int Count,Row& Shelf,const Row& Total,bool& ArmorNext,int Limit,Released OnRelease)
{
    int Free=Limit;
    for (const auto& Item:Gear) if (!Item.bPending) --Free;
    if (Free<0) Free=0; // Legacy items are never demoted.
    for (int I=0;I<6;++I)
    {
        if (Shelf[I]>Total[I]) Shelf[I]=Total[I];
        if (Shelf[I]>Free*50) Shelf[I]=Free*50;
        Free-=Slots(Shelf[I]);
    }
    int Weapon=0, Armor=0;
    while (Free>0)
    {
        while (Weapon<Count && (!Gear[Weapon].bPending || Gear[Weapon].ArmorType>=0)) ++Weapon;
        while (Armor<Count && (!Gear[Armor].bPending || Gear[Armor].ArmorType<0)) ++Armor;
        if (Weapon==Count && Armor==Count) break;
        const bool Part=Armor<Count && (ArmorNext || Weapon==Count);
        const int Pick=Part?Armor++:Weapon++;
        Gear[Pick].bPending=false;
        ArmorNext=!Part;
        OnRelease(Pick);
        --Free;
    }
    for (int I=0;I<6;++I)
    {
        const int Before=Slots(Shelf[I]);
        const int Max=(Before+Free)*50;
        Shelf[I]=Total[I]<Max?Total[I]:Max;
        Free-=Slots(Shelf[I])-Before;
    }
}
}
