namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    const int RowsPerPage=4;
    static readonly ArmorWeight[] WeightFilters={ArmorWeight.Light,ArmorWeight.Medium,ArmorWeight.Heavy};
    int inventorySection, inventoryIndex, inventoryTier, inventoryFilter;
    bool pickingType, storageDetails;
    int deliveryPage;
    Storage.Slot incomingCargo,outgoingCargo;

    string LoadoutSuffix()
    {
        if(!progression || progression.Gear==null || progression.Gear.items.Count==0)return "";
        string name=progression.Gear.Current.id.ToUpperInvariant();
        return "   /   "+name;
    }

    // Section indices 0..2 are used by the home, stock and weapon shortcuts.
    const int Arms=0, Armor=1, Stores=2, Extras=3, Equipped=4;
    int armorSlot=-1;
    BenchItem? focusCopy;

    void OpenInventory(int section,int slot=-1,BenchItem? focus=null)
    {
        inventorySection=section;
        focusCopy=focus;
        if(tab!=5 || focus.HasValue)inventoryOptions=default;
        inventoryIndex=0;
        inventoryFilter=0;
        armorSlot=section==Armor ? slot : -1;
        pickingType=false;
        storageDetails=false;
        incomingCargo=outgoingCargo=null;
        deliveryPage=0;
        Draw(5);
    }

    static string ArmorLocation(int slot)=>slot switch {
        0=>T("Hełm","Helmet"),1=>T("Napierśnik","Chestplate"),2=>T("Buty","Boots"),
        3=>T("Rękawice","Gloves"),4=>T("Spodnie","Leggings"),5=>T("Plecak","Backpack"),
        _=>T("Pancerz","Armor")
    };
    static string StarLevel(int stars)=>stars>0 ? "   +" + stars : "";
    static string AttachmentName(GearSlot slot)=>slot switch {
        GearSlot.Sight=>T("Celownik","Sight"), GearSlot.Barrel=>T("Lufa","Barrel"),
        GearSlot.Magazine=>T("Magazynek","Magazine"), GearSlot.Grip=>T("Chwyt","Grip"),
        GearSlot.Silencer=>T("Tłumik","Silencer"), GearSlot.Support=>T("Podpórka","Support"),
        GearSlot.LaserSight=>T("Celownik laserowy","Laser sight"), GearSlot.Stock=>T("Kolba","Stock"),
        GearSlot.Light=>T("Latarka","Light"), GearSlot.Rail=>T("Szyna","Rail"),
        GearSlot.Blade=>T("Ostrze","Blade"), GearSlot.Payload=>T("Ładunek","Payload"),
        GearSlot.Cell=>T("Ogniwo","Cell"), GearSlot.Charm=>T("Zawieszka","Charm"),
        _=>T("Zapasy","Supplies")
    };

    // Index zero means all types. Show even empty categories so the player
    // can see the available families before earning the first chest.
    void TypePicker(bool armor,int[] totals)
    {
        string Name(int index)=>index==0?T("Wszystkie","All"):
            armor?LootRules.ArmorName(WeightFilters[index-1]):
            LootRules.WeaponName((GearKind)(index-1+(inventorySection==Extras?(int)GearKind.Module:0)));
        Press("Inventory.Filter","",-719,137,386,74,()=>{pickingType=!pickingType;Draw(5);},pickingType);
        Type(armorSlot<0 ? T("RODZAJ","TYPE") : ArmorLocation(armorSlot),-742,154,318,30,20,Pale,A.Center);
        Type(Name(inventoryFilter)+"   ("+totals[inventoryFilter]+")",-742,122,318,36,25,Aqua,A.Center);
        Mark(pickingType?S.Back:S.Forward,-555,137,34,34,White);
        if(!pickingType)return;
        for(int i=0;i<totals.Length;i++)
        {
            int choice=i;
            float x=-692+i%2*456, y=54-i/2*76;
            Press("Inventory.Filter."+choice,"",x,y,440,70,()=>{
                inventoryFilter=choice;
                inventoryIndex=0;
                pickingType=false;
                Draw(5);
            },choice==inventoryFilter);
            Type(Name(i),x-30,y,326,52,27,choice==inventoryFilter?Aqua:White);
            Type(totals[i].ToString(),x+164,y,68,52,25,Pale,A.MidlineRight);
        }
    }

    void Inventory()
    {
        if(!progression || progression.Gear==null || progression.Stock==null)return;
        var bag=progression.Gear;
        var stock=progression.Stock;
        string[] labels={T("BROŃ","WEAPONS"),T("PANCERZ","ARMOR"),T("MAGAZYN","STORAGE"),T("DODATKI","EXTRAS"),T("ZESTAW","LOADOUT")};
        int column=0;
        foreach(int target in new[]{Equipped,Arms,Armor,Extras,Stores})
        {
            Press("Inventory.Section."+target,labels[target],-800+234*column,244,224,94,()=>OpenInventory(target),target==inventorySection,false,27);
            column++;
        }
        PresetHeader(bag);
        if(inventorySection==Stores){InventoryMaterials(stock);return;}
        if(inventorySection==Equipped){LoadoutOverview(bag);return;}

        bool armor=inventorySection==Armor,extras=inventorySection==Extras;
        int[] totals=new int[1+(armor?WeightFilters.Length:extras?2:(int)GearKind.Module)];
        bool Include(int category)
        {
            totals[0]++;
            if(category>=0)totals[category+1]++;
            return inventoryFilter==0 || inventoryFilter==category+1;
        }
        var entries=new List<BenchItem>();
        if(armor)
        {
            foreach(var part in bag.Armor)
            {
                var entry=new BenchItem(part);
                if((armorSlot<0 || armorSlot==part.type) && inventoryOptions.Accept(bag,entry,Level)
                    && Include(System.Array.IndexOf(WeightFilters,part.weight)))entries.Add(entry);
            }
        }
        else
        {
            foreach(var item in bag.items)
            {
                var def=bag.library.Find(item.id);
                var entry=new BenchItem(item);
                if(def!=null && def.IsWeapon!=extras && inventoryOptions.Accept(bag,entry,Level)
                    && Include((int)def.category-(extras?(int)GearKind.Module:0)))entries.Add(entry);
            }
        }
        entries.Reverse();
        GearListing.Order(entries,bag,inventoryOptions.order);
        int count=entries.Count;
        if(focusCopy is BenchItem focus)
        {
            inventoryIndex=entries.FindIndex(x=>x.gun==focus.gun && x.part==focus.part);
            focusCopy=null;
        }
        TypePicker(armor,totals);
        GearControls(bag,inventoryOptions,armor,false);
        Mark(S.Panel,464,-59,896,458,Ink,Trim);
        if(count==0)
        {
            if(!pickingType)
            {
                Mark(S.Panel,-464,-99,896,378,Glass,Trim);
                Type(T("Brak przedmiotów","No items yet"),-464,-51,810,68,40,White,A.Center);
                Type(extras?T("Sprawdź zestaw i wybierz broń.","Open the loadout to choose a weapon."):T("Ukończ rundę, aby zdobyć skrzynię.","Finish a round to earn a chest."),-464,-116,810,55,30,Pale,A.Center);
                if(inventoryFilter!=0 || armorSlot>=0 || inventoryOptions.Active)Press("Inventory.Clear",T("POKAŻ WSZYSTKIE","SHOW ALL"),-464,-218,530,88,()=>{inventoryOptions=default;OpenInventory(inventorySection);});
                else if(extras)Press("Inventory.ViewSlots",T("ZOBACZ ZESTAW","VIEW LOADOUT"),-464,-218,530,88,()=>OpenInventory(Equipped));
            }
            if(extras)
            {
                Type(T("DODATKI","EXTRAS"),464,31,792,64,39,Aqua,A.Center);
                Type(T("Tu znajdziesz posiadane moduły i inne wyposażenie.","Your modules and utilities appear here."),464,-48,792,58,29,Pale,A.Center);
            }
            else if(armor)
            {
                Type(T("ZESTAW PANCERZA","ARMOR SET"),464,96,760,66,34,Aqua,A.Center);
                ArmorSetHelp();
            }
            else
            {
                Type(inventoryFilter==0?T("BROŃ","WEAPONS"):LootRules.WeaponName((GearKind)(inventoryFilter-1)),464,31,792,64,39,Aqua,A.Center);
                Type(T("Wybierz inny rodzaj lub zdobądź nową broń.","Choose another type or collect a new weapon."),464,-48,792,58,29,Pale,A.Center);
            }
            return;
        }
        inventoryIndex=Mathf.Clamp(inventoryIndex,0,count-1);
        int page=inventoryIndex/RowsPerPage, pages=(count+RowsPerPage-1)/RowsPerPage;
        var selected=entries[inventoryIndex];
        if(armor)InventoryArmor(bag,selected.part);
        else if(extras)InventoryAttachment(bag,selected.gun);
        else InventoryWeapon(bag,selected.gun);
        if(pickingType)return;
        // Only the detached listing is sorted. Assignment masks keep their copy identity.
        for(int row=0;row<RowsPerPage;row++)
        {
            int index=page*RowsPerPage+row;
            if(index>=count)break;
            var entry=entries[index];
            var part=entry.part;
            var gun=entry.gun;
            bool equipped=armor?bag.Worn(part.type)==part:extras?gun.mounted:gun==bag.Current || gun==bag.Side;
            var grade=armor?(Grade)part.grade:gun.grade;
            int required=armor?part.RequiredLevel:bag.RequiredLevel(gun);
            float y=54-row*76;
            bool wrong=WrongClass(bag,entry);
            bool blocked=wrong || required>Level;
            var button=Press("Inventory.Item."+index,"",-464,y,896,68,()=>{
                inventoryIndex=index;
                CompareGear(bag,entry);
            },inventoryIndex==index);
            FrameItem(button,grade,blocked,inventoryIndex==index);
            var tint=BaseStock.Colors[(int)grade];
            if(entry.Favorite)Mark(S.Favorite,-886,y,33,33,Gold);
            else if(inventoryIndex==index)Mark(S.Forward,-890,y,24,24,White);
            var def=armor?null:bag.library.Find(gun.id);
            if(armor)PilotArt.Draw(Node("Armor",-825,y,62,62),24+part.type*6+part.grade);
            else if(!GearThumbnail.Draw(Node("Weapon",-825,y,94,58),def))Mark(S.Spark,-825,y,44,44,tint);
            Type((armor?PilotArt.Piece(part.type,part.grade):LootRules.WeaponLabel(gun.id))+StarLevel(armor?part.stars:gun.stars),-602,y+13,328,36,27,White);
            Type(armor?LootRules.ArmorName(part.weight):extras?AttachmentName(def.slot):LootRules.WeaponName(def.category),-602,y-16,328,29,21,blocked?White:Pale);
            Type(RoundChest.GradeName(grade),-330,y,205,54,26,blocked?White:tint,A.Center);
            if(equipped) Type(armor||extras?T("ZAŁOŻONO","EQUIPPED"):gun==bag.Current?T("GŁÓWNA","PRIMARY"):T("DODATKOWA","SECONDARY"),-128,y,177,49,22,Aqua,A.Center);
            else if(wrong)
                Type(T("INNA KLASA","CLASS LOCK"),-128,y,177,49,22,White,A.Center);
            else if(required>Level)Type(T("POZ. ","LV. ")+required,-128,y,177,49,23,Gold,A.Center);
        }
        if(pages>1)
        {
            void Turn(int d){inventoryIndex=((page+d+pages)%pages)*RowsPerPage;Draw(5);}
            Press("Inventory.Previous","",-815,-248,192,79,()=>Turn(-1));
            Mark(S.Back,-815,-248,38,38,White);
            Press("Inventory.Next","",-112,-248,192,79,()=>Turn(1));
            Mark(S.Forward,-112,-248,38,38,White);
        }
        InventorySalvage(bag,extras?null:selected.gun,selected.part,page,pages);
    }

    void SaveLoadout(int destination=5,bool refresh=true)
    {
        progression.SaveOutfit();
        if(refresh)
        {
            if(scout && scout.gameObject==progression.gameObject)scout.RefreshArmor();
            var gun=progression.GetComponentInChildren<WeaponShooting>(true);
            if(gun)gun.ApplyGear();
        }
        Draw(destination);
    }

    void ArmorSetHelp()
    {
        Type(T("2 części    +5% HP","2 pieces    +5% HP"),464,9,800,55,30,White,A.Center);
        Type(T("4 części    +5% ochrony","4 pieces    +5% protection"),464,-54,800,55,30,White,A.Center);
        Type(T("6 części    +10% obrażeń","6 pieces    +10% damage"),464,-117,800,55,30,White,A.Center);
        Type(T("Łącz części tej samej rzadkości.","Equip pieces of the same rarity."),464,-211,794,51,27,Pale,A.Center);
    }

    void InventoryArmor(GearBag bag,ArmorCopy part)
    {
        bool equipped=bag.Worn(part.type)==part;
        var tint=BaseStock.Colors[part.grade];
        PilotArt.Draw(Node("Armor preview",132,71,150,150),24+part.type*6+part.grade);
        Type(part.Name+StarLevel(part.stars),549,122,634,58,39,White);
        Type(RoundChest.GradeName((Grade)part.grade)+"    /    "+T("Poz. ","Lv. ")+part.RequiredLevel,549,67,634,43,29,tint);
        Type(T("Ochrona ","Defense ")+part.Defense.ToString("0.#")+"%    /    "+T("Odstęp strzałów ","Shot interval ")+part.ReloadPercent.ToString("+0;-0;0")+"%",549,21,634,40,26,Pale);
        Bar(464,-16,806,2,Trim);
        var now=bag.Bonuses();
        var next=bag.Bonuses(part);
        void Compare(string name,float x,string current,string result)
        {
            Type(name,x,-40,152,34,22,Pale,A.Center);
            Type(current,x,-75,152,34,25,White,A.Center);
            Type(result,x,-110,152,34,25,Aqua,A.Center);
        }
        Type(T("Teraz","Current"),151,-75,175,34,24,White);
        Type(equipped?T("Po zdjęciu","Removed"):T("Po założeniu","Equipped"),151,-110,175,34,24,Aqua);
        Compare(T("Ochrona","Defense"),321,$"{(1-now.incoming)*100:0.#}%",$"{(1-next.incoming)*100:0.#}%");
        Compare("HP",477,$"×{now.hp:0.##}",$"×{next.hp:0.##}");
        Compare(T("Obrażenia","Damage"),633,$"×{now.damage:0.##}",$"×{next.damage:0.##}");
        Compare(T("Odstęp","Interval"),789,$"×{now.reload:0.##}",$"×{next.reload:0.##}");
        Type(T("Zestaw","Set")+"   2  +5% HP     /     4  "+T("+5% ochrony","+5% defense")+"     /     6  "+T("+10% obrażeń","+10% damage"),464,-155,817,43,24,Pale,A.Center);
        bool compatible=bag.CanWear(part);
        bool locked=!equipped && (!compatible || part.RequiredLevel>Level);
        string label=equipped?T("ZDEJMIJ","REMOVE"):locked?T("WYMAGANY POZ. ","REQUIRES LV. ")+part.RequiredLevel:T("ZAŁÓŻ","EQUIP");
        if(!compatible)label=RoleName(bag.role)+"  /  "+T("Pancerz ","Armor · ")+LootRules.ArmorName(GearLibrary.ArmorClass(bag.role)).ToLowerInvariant();
        var spare=!locked?bag.Spare(part):null;
        Press("Inventory.Armor",label,spare==null?464:300,-229,spare==null?648:470,90,
            ()=>{bag.Wear(part,Level);SaveLoadout();},false,!equipped&&!locked).interactable=!locked;
        if(spare!=null)
            Press("Inventory.Upgrade",T("POŁĄCZ","FUSE"),718,-229,318,90,
                ()=>ConfirmFusion(part.Name,part.stars,new BenchItem(part),
                    ()=>bag.Spare(part)==spare && bag.Upgrade(part)));
    }

    void InventoryWeapon(GearBag bag,GearCopy gun)
    {
        var definition=bag.library.Find(gun.id);
        var tint=BaseStock.Colors[(int)gun.grade];
        int required=bag.RequiredLevel(gun);
        Type(LootRules.WeaponLabel(gun.id)+StarLevel(gun.stars),266,121,406,60,43,White);
        Type(LootRules.WeaponName(definition.category)+"   /   "+bag.Stats(gun).range.ToString("0.#")+" m",266,66,406,43,28,Pale);
        Type(RoundChest.GradeName(gun.grade)+"    /    "+T("Poz. ","Lv. ")+required,266,21,406,40,28,tint);
        GearThumbnail.Draw(Node("Weapon preview",678,73,356,146),definition);
        Bar(464,-16,806,2,Trim);
        var now=WeaponShooting.Profile(bag,bag.Current);
        var preview=WeaponShooting.Profile(bag,gun);
        void Stat(string label,float y,float a,float b)
        {
            Type(label,244,y,364,55,29,Pale);
            Type($"{a:0.##}×",532,y,198,55,31,White,A.Center);
            Mark(S.Forward,650,y,24,24,Trim);
            Type($"{b:0.##}×",771,y,190,55,31,Aqua,A.Center);
        }
        Stat(T("Siła strzału","Shot power"),-66,now.power,preview.power);
        Stat(T("Szybkostrzelność","Fire rate"),-127,now.cadence,preview.cadence);
        if(!bag.CanWield(gun))
        {
            string hint=GearLibrary.Playable(definition.category)
                ? RoleName(bag.role)+"  /  "+LootRules.WeaponName(GearLibrary.Specialty(bag.role))
                : T("Broń archiwalna  ·  Możesz ją rozłożyć","Legacy weapon  ·  Available for recycling");
            Type(hint,464,-223,776,68,31,Gold,A.Center);
            return;
        }
        if(required>Level)
        {
            Type(T("WYMAGANY POZ. ","REQUIRES LV. ")+required,464,-223,776,68,31,Gold,A.Center);
            return;
        }
        bool main=gun==bag.Current,side=gun==bag.Side;
        bool fuse=bag.Duplicate(gun)!=null;
        float width=fuse?264:402;
        Press("Inventory.Weapon",T("GŁÓWNA","PRIMARY"),fuse?184:254,-228,width,90,
            ()=>{bag.Assign(gun,false,Level);SaveLoadout();},main,!main,27).interactable=!main;
        string sideLabel=side?T("ZDEJMIJ II","REMOVE II"):main&&bag.Side!=null?T("ZAMIEŃ I / II","SWAP I / II"):T("DODATKOWA","SECONDARY");
        Press("Inventory.Side",sideLabel,fuse?464:674,-228,width,90,()=>{
            if(main)bag.Assign(bag.Side,false,Level);
            else bag.Assign(side?null:gun,true,Level);
            SaveLoadout();
        },side,false,26).interactable=!main || bag.Side!=null;
        if(fuse)FusionAction(bag,gun,744,width);
    }

    void FusionAction(GearBag bag,GearCopy item,int x,float width)
    {
        var spare=bag.Duplicate(item);
        if(spare==null)return;
        Press("Inventory.Fuse",T("POŁĄCZ","FUSE"),x,-228,width,90,
            ()=>ConfirmFusion(item.id,item.stars,new BenchItem(item),
                ()=>bag.Duplicate(item)==spare && bag.Merge(item)),false,false,27);
    }

    // Only the spare that was shown at confirmation can be consumed. A rebuilt
    // stage cancels the dialog along with the rest of the selected inventory.
    void ConfirmFusion(string name,int stars,BenchItem kept,System.Func<bool> apply)
    {
        var cover=Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,224));
        cover.raycastTarget=true;
        Mark(S.Panel,0,0,1130,512,Ink,Trim);
        Type(T("POŁĄCZ PRZEDMIOTY","FUSE ITEMS"),0,165,1020,66,42,White,A.Center);
        Type(name+"    +"+stars+"    >    +"+(stars+1),0,68,1020,62,38,Aqua,A.Center);
        Type(T("Drugi egzemplarz zostanie zużyty. Tej operacji nie można cofnąć.",
            "The duplicate will be consumed. This cannot be undone."),0,-20,1020,62,29,Pale,A.Center,false);
        Press("Inventory.Cancel",T("ANULUJ","CANCEL"),-245,-147,448,106,()=>Draw(5));
        Press("Inventory.Confirm",T("POTWIERDŹ","CONFIRM"),245,-147,448,106,()=>{
            if(!cover || !cover.gameObject.activeInHierarchy)return;
            if(!apply()){Draw(5);return;}
            focusCopy=kept;
            SaveLoadout();
        },false,true);
    }

    // Compare weapon stats using a detached view of the selected slot. The live
    // bag and other class masks stay intact until the player taps Attach.
    string ModuleComparison(GearBag bag,GearCopy item)
    {
        var preview=WithAttachment(bag,item);
        var now=WeaponShooting.Profile(bag,bag.Current);
        var next=WeaponShooting.Profile(preview,preview.Current);
        string Field(string label,float a,float b)=>label+$"   {a:0.###}×  >  {b:0.###}×";
        if(!Mathf.Approximately(now.power,next.power))return Field(T("Siła strzału","Shot power"),now.power,next.power);
        if(!Mathf.Approximately(now.cadence,next.cadence))return Field(T("Szybkostrzelność","Fire rate"),now.cadence,next.cadence);
        return T("Parametry broni bez zmian","Weapon stats unchanged");
    }

    void InventoryAttachment(GearBag bag,GearCopy item)
    {
        var def=bag.library.Find(item.id);
        int required=bag.RequiredLevel(item);
        Type(item.id+StarLevel(item.stars),266,121,406,60,41,White);
        Type(AttachmentName(def.slot),266,66,406,43,28,Pale);
        Type(RoundChest.GradeName(item.grade)+"    /    "+T("Poz. ","Lv. ")+required,266,21,406,40,28,BaseStock.Colors[(int)item.grade]);
        GearThumbnail.Draw(Node("Attachment preview",678,73,356,146),def);
        Bar(464,-16,806,2,Trim);
        bool module=def.category==GearKind.Module,locked=required>Level;
        var current=bag.items.Find(g=>g.mounted && bag.library.Find(g.id)?.slot==def.slot);
        Type(module?ModuleComparison(bag,item):T("Wyposażenie w magazynie","Utility in storage"),464,-63,805,58,30,Aqua,A.Center);
        Type(!module?T("Przedmiot bez miejsca montażowego.","This item has no attachment slot."):
            T("Zamontowano   /   ","Mounted   /   ")+(current==null?T("Brak","None"):current.id+StarLevel(current.stars)),464,-126,805,54,29,Pale,A.Center);
        if(locked)
        {
            Type(T("WYMAGANY POZ. ","REQUIRES LV. ")+required,464,-223,776,68,31,Gold,A.Center);
            return;
        }
        bool fuse=bag.Duplicate(item)!=null;
        if(module)
            Press("Inventory.Module",item.mounted?T("ZDEJMIJ","REMOVE"):current==null?T("ZAMONTUJ","ATTACH"):T("ZASTĄP","REPLACE"),
                fuse?255:464,-228,402,90,()=>{bag.Select(item,Level);SaveLoadout();},false,!item.mounted,29);
        if(fuse)FusionAction(bag,item,module?673:464,402);
    }

    void LoadoutOverview(GearBag bag)
    {
        // Each tile opens the corresponding list at the equipped copy.
        void ShowSlot(int slot)
        {
            if(slot<6)
            {
                var worn=bag.Worn(slot);
                OpenInventory(Armor,slot,new BenchItem(worn));
                return;
            }
            if(slot==8){OpenInventory(Extras);return;}
            var guns=bag.items.FindAll(item=>bag.library.Find(item.id)?.IsWeapon==true);
            var focus=slot==6?bag.Current:bag.Side??guns.FindLast(g=>g!=bag.Current);
            OpenInventory(Arms,-1,new BenchItem(focus));
        }
        for(int i=0;i<9;i++)
        {
            int slot=i;
            float x=-616+616*(i/3),y=112-130*(i%3);
            var part=slot<6?bag.Worn(slot):null;
            var gun=slot==6?bag.Current:slot==7?bag.Side:null;
            string title=slot<6?ArmorLocation(slot):slot==6?T("Broń główna","Primary weapon"):
                slot==7?T("Broń dodatkowa","Secondary weapon"):T("Moduły","Modules");
            string item=part!=null?part.Name+StarLevel(part.stars):gun!=null?LootRules.WeaponLabel(gun.id)+StarLevel(gun.stars):
                slot==8?T("Zamontowano   ","Mounted   ")+bag.items.FindAll(g=>g.mounted).Count:T("Puste","Empty");
            var tile=Press("Inventory.Slot."+slot,"",x,y,592,116,()=>ShowSlot(slot));
            if(part!=null || gun!=null)FrameItem(tile,part!=null?(Grade)part.grade:gun.grade,false);
            var color=part!=null?BaseStock.Colors[part.grade]:gun!=null?BaseStock.Colors[(int)gun.grade]:Pale;
            if(part!=null)PilotArt.Draw(Node("Plate",x-216,y,89,89),24+slot*6+part.grade);
            else if(gun!=null)
            {
                if(!GearThumbnail.Draw(Node("Arm",x-216,y,126,78),bag.library.Find(gun.id)))Mark(S.Spark,x-216,y,53,53,color);
            }
            else if(slot==8)Mark(S.Gear,x-216,y,53,53,Aqua);
            else Type("+",x-216,y,90,82,47,Trim,A.Center);
            Type(title,x+45,y+25,367,41,26,Aqua);
            Type(item,x+45,y-19,367,44,28,color);
            Mark(S.Forward,x+254,y,28,28,Pale);
            if(part?.favorite==true || gun?.favorite==true)Mark(S.Favorite,x-258,y+33,34,34,Gold);
        }
        var stats=bag.Bonuses();
        Mark(S.Panel,0,-253,1824,68,Ink,Trim);
        void Value(int i,string title,string value)
        {
            float x=-684+456*i;
            if(i>0)Bar(x-228,-253,2,39,Trim);
            Type(title+"    "+value,x,-253,412,49,26,White,A.Center);
        }
        var profile=WeaponShooting.Profile(bag,bag.Current);
        float incoming=stats.incoming*(1f-HeavyPilot.Spec(bag.role).armor*.01f);
        Value(0,T("Ochrona","Defense"),$"{(1-incoming)*100:0.#}%");
        Value(1,T("Zdrowie","Health"),scout?$"{scout.MaxHealth:0.#} HP":$"×{stats.hp:0.##}");
        Value(2,T("Siła strzału","Shot power"),$"×{profile.power:0.##}");
        Value(3,T("Szybkostrzelność","Fire rate"),$"×{profile.cadence:0.##}");
    }

    void InventoryMaterials(BaseStock stock)
    {
        var bag=progression.Gear;
        int level=Outpost.Level(stock,Facility.Warehouse);
        int occupied=Storage.Used(bag), capacity=Storage.Capacity(stock), waiting=Storage.Waiting(stock);
        var tint=occupied>=capacity ? Gold : Aqua;
        Mark(S.Panel,-230,136,1364,76,Ink,Trim);
        Type(level==0 ? T("PLECAK","BACKPACK") : T("MAGAZYN  /  POZ. ","WAREHOUSE  /  LV. ")+level,
            -701,136,355,53,27,White);
        Type(T("SLOTY   ","SLOTS   ")+occupied+" / "+capacity,-365,136,285,53,28,tint,A.Center);
        Bar(101,136,610,13,Trim);
        float width=610*Mathf.Clamp01((float)occupied/capacity);
        if(width>0)Bar(-204+width*.5f,136,width,13,tint);
        string title=storageDetails ? T("MATERIAŁY","MATERIALS") : T("DOSTAWA   /   ","DELIVERY   /   ")+waiting;
        Press("Storage.Queue",title,690,136,444,76,()=>{
            storageDetails=!storageDetails;
            incomingCargo=outgoingCargo=null;
            Draw(5);
        },waiting>0,false,28);
        if(storageDetails){DeliveryDetails(bag,waiting,occupied>capacity);return;}

        for(int tier=0;tier<6;tier++)
        {
            int grade=tier;
            float x=-760+304*tier;
            Press("Inventory.Grade."+tier,"",x,43,292,82,()=>{inventoryTier=grade;Draw(5);},tier==inventoryTier);
            Type(RoundChest.GradeName((Grade)tier),x,60,255,37,26,BaseStock.Colors[tier],A.Center);
            Type("×"+stock.materials[tier],x,24,251,35,24,White,A.Center);
        }
        for(int i=0;i<StockIcons.Count(inventoryTier);i++)
        {
            int slot=inventoryTier*8+i;
            int pending=stock.cargo?.pending?[slot] ?? 0;
            float x=-684+456*(i%4), y=-76-146*(i/4);
            Mark(S.Panel,x,y,441,132,Ink,Trim);
            StockIcons.Draw(Node("Material "+slot,x-137,y,106,106),slot);
            Type(StockIcons.Name(slot),x+61,y+31,278,41,27,White,A.Center);
            Type("×"+stock.quantities[slot],x+61,y-(pending>0?5:21),278,39,30,BaseStock.Colors[inventoryTier],A.Center);
            if(pending>0)Type(T("W dostawie   +","In delivery   +")+pending,x+61,y-39,278,31,23,Gold,A.Center);
        }
    }

    void DeliveryDetails(GearBag bag,int waiting,bool overLimit)
    {
        bool swapping=incomingCargo!=null;
        var choices=Storage.Options(bag,swapping);
        int count=choices.Count;
        Mark(S.Panel,-510,-101,804,374,Ink,Trim);
        if(swapping)ExchangeDetails(bag);
        else DeliveryHelp(waiting-count,overLimit,count>0);

        if(count==0)
        {
            Mark(S.Panel,408,-101,1008,374,Ink,Trim);
            Type(swapping ? T("Brak wolnego sprzętu poza zestawami","No spare items outside loadouts") :
                T("Brak sprzętu w dostawie","No gear awaiting delivery"),408,-101,942,75,34,White,A.Center);
            return;
        }
        const int perPage=6;
        int pages=(count+perPage-1)/perPage;
        deliveryPage=Mathf.Clamp(deliveryPage,0,pages-1);
        for(int i=0;i<perPage;i++)
        {
            int index=deliveryPage*perPage+i;
            if(index>=count)break;
            var slot=choices[index];
            var color=BaseStock.Colors[(int)slot.Grade];
            float x=72+i%3*336,y=14-i/3*141;
            Press("Storage.Slot."+index,"",x,y,320,131,()=>{
                if(swapping)outgoingCargo=slot;
                else {incomingCargo=slot;deliveryPage=0;}
                Draw(5);
            });
            if(slot.material>=0)StockIcons.Draw(Node("Cargo stack",x,y+21,66,66),slot.material);
            else if(slot.armor!=null)PilotArt.Draw(Node("Cargo armor",x,y+21,66,66),24+slot.armor.type*6+slot.armor.grade);
            else if(!GearThumbnail.Draw(Node("Cargo item",x,y+21,130,68),bag.library.Find(slot.gear.id)))
                Mark(S.Spark,x,y+21,54,54,color);
            int stars=slot.gear?.stars ?? slot.armor?.stars ?? 0;
            Type(slot.Name+StarLevel(stars),x,y-37,294,40,24,color,A.Center);
        }
        if(pages>1)
        {
            void Turn(int step){deliveryPage=(deliveryPage+step+pages)%pages;Draw(5);}
            Press("Storage.Previous","",106,-247,184,78,()=>Turn(-1));
            Mark(S.Back,106,-247,38,38,White);
            Press("Storage.Next","",710,-247,184,78,()=>Turn(1));
            Mark(S.Forward,710,-247,38,38,White);
        }
        Type((swapping?T("Magazyn   ","Storage   "):T("Dostawa   ","Delivery   "))+(deliveryPage+1)+" / "+pages,408,-247,396,60,27,Pale,A.Center);
    }

    void DeliveryHelp(int materials,bool overLimit,bool hasGear)
    {
        Type(T("JEDEN SLOT","ONE SLOT"),-510,44,728,45,28,Aqua,A.Center);
        Type(T("1 przedmiot lub do 50 szt. jednego materiału","1 item or up to 50 units of one material"),-510,1,744,41,27,White,A.Center);
        Type(T("Nadwyżka trafia do magazynu po zwolnieniu miejsca.","Deliveries arrive automatically as slots open."),-510,-48,744,41,25,Pale,A.Center);
        Type(T("Materiały w dostawie możesz od razu wydać.","Materials in delivery are available to spend now."),-510,-87,744,41,25,Pale,A.Center);
        Type(hasGear ? T("Wybierz sprzęt z dostawy, aby zamienić go miejscami.","Select gear from the delivery to swap it into storage.") :
            overLimit ? T("Twój wcześniejszy ekwipunek pozostaje dostępny.","Your existing gear is still available.") :
            T("Materiały w dostawie   /   ","Pending materials   /   ")+materials,-510,-133,744,42,25,Gold,A.Center);
        Press("Storage.Base",T("PRZEJDŹ DO BAZY","GO TO BASE"),-510,-221,698,83,()=>Draw(7),true,false,28);
    }

    void ExchangeDetails(GearBag bag)
    {
        void Clear(){incomingCargo=outgoingCargo=null;deliveryPage=0;Draw(5);}
        Type(T("DO MAGAZYNU","INTO STORAGE"),-510,48,744,42,25,Aqua,A.Center);
        Type(incomingCargo.Name,-510,2,744,51,32,BaseStock.Colors[(int)incomingCargo.Grade],A.Center);
        Type(T("Wybierz przedmiot lub stos do odłożenia w dostawie.","Choose an item or stack to return to the delivery."),-510,-57,744,46,26,Pale,A.Center);
        Press("Storage.Cancel",T("ANULUJ","CANCEL"),-697,-221,340,83,Clear,false,false,27);
        if(outgoingCargo==null)return;
        Type(outgoingCargo.Name,-510,-114,744,53,32,BaseStock.Colors[(int)outgoingCargo.Grade],A.Center);
        Press("Storage.Swap",T("ZAMIEŃ","SWAP"),-323,-221,340,83,()=>{
            if(incomingCargo!=null && outgoingCargo!=null && Storage.Exchange(bag,incomingCargo,outgoingCargo))
                progression.SaveOutfit();
            Clear();
        },false,true,27);
    }
}
}
