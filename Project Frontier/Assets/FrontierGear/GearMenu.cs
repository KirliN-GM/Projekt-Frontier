using UnityEngine;

public sealed partial class SoloMenu
{
    static readonly Color32[] Tints = {
        new(220,227,232,255), new(120,230,142,255), new(108,186,255,255),
        new(212,154,255,255), new(255,195,82,255), new(255,113,127,255)
    };

    void GearPage(int index, bool confirm=false)
    {
        ClearPage();
        var bag=progression.Gear;
        int count=bag.items.Count;
        index=(index+count)%count;
        var item=bag.items[index];
        var def=bag.library.Find(item.id);
        bool worn=item==bag.Current || item.mounted;
        AddButton(page,T("Profil","Profile"),-245,126,126,Profile,18,40);
        Label(page,T("Ekwipunek","Gear")+"   "+(index+1)+" / "+count,22,126,35);
        AddButton(page,T("Najnowszy","Latest"),241,126,138,()=>GearPage(count-1),18,40);
        AddButton(page,"<",-269,66,60,()=>GearPage(index-1),26,60);
        AddButton(page,">",269,66,60,()=>GearPage(index+1),26,60);
        Label(page,item.id+"   "+item.grade+(item.stars>0 ? "   "+item.stars+"/5 *" : ""),24,77,34).color=Tints[(int)item.grade];
        Label(page,(def.IsWeapon?def.category.ToString():def.slot.ToString())+
            (worn?T("   •   Założono","   •   Equipped"):""),18,42,30);
        var s=bag.Stats(def.IsWeapon?item:bag.Current);
        Label(page,T("Obrażenia","Damage")+$" {s.damage:0.#}     "+T("Zasięg","Range")+$" {s.range:0.#}     "+
            T("Celność","Accuracy")+$" {s.accuracy:0.#}%",20,2,34);
        Label(page,T("Tempo","Rate")+$" {s.rate:0.##}/s     "+T("Magazynek","Capacity")+$" {s.capacity}     "+
            T("Przeład.","Reload")+$" {s.reload:0.##} s",20,-32,34);
        if(confirm)
        {
            Label(page,T("Połączenie zużyje drugą kopię.","Fusion will consume the other copy."),18,-75,32);
            AddButton(page,T("Anuluj","Cancel"),-130,-121,220,()=>GearPage(index),20,46);
            AddButton(page,T("Potwierdź","Confirm"),130,-121,220,()=>{
                if(bag.Merge(item)) SaveGear(bag);
                GearPage(bag.items.IndexOf(item));
            },20,46);
            return;
        }
        Label(page,T("Aktywna broń","Active weapon")+"  "+bag.Current.id+"   •   "+
            T("Dodatki","Modules")+"  "+bag.items.FindAll(x=>x.mounted).Count,18,-73,34);
        AddButton(page,T("Magazyn","Storage"),0,-121,176,Storage,19,46);
        if(item!=bag.Current)
            AddButton(page,worn?T("Zdejmij","Remove"):T("Załóż","Equip"),-200,-121,182,()=>{
                bag.Select(item,progression.Level);
                SaveGear(bag);
                GearPage(index);
            },20,46);
        if(bag.Duplicate(item)!=null)
            AddButton(page,T("Połącz","Fuse"),200,-121,182,()=>GearPage(index,true),20,46);
    }

    void Storage()
    {
        ClearPage();
        var stock=progression.Stock;
        Label(page,T($"Kredyty {stock.credits}   •   Premium {stock.premium}",$"Credits {stock.credits}   •   Premium {stock.premium}"),23,127,34);
        Label(page,T("Budowa i ulepszenia bazy     /     Części pancerza","Base construction and upgrades     /     Armor parts"),18,92,28);
        for(int i=0;i<6;i++)
            Label(page,$"{(Grade)i}   •   {BaseStock.Name(i)}  {stock.materials[i]}      /      {stock.armor[i]}",18,60-28*i,26).color=BaseStock.Colors[i];
        AddButton(page,T("Wróć","Back"),0,-125,224,()=>GearPage(progression.Gear.active),19,40);
    }

    void SaveGear(GearBag bag)
    {
        bag.Save();
        var action=progression.GetComponentInChildren<WeaponShooting>(true);
        if(action)action.ApplyGear();
    }
}
