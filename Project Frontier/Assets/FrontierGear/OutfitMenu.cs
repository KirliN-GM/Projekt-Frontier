using UnityEngine;
using UnityEngine.UI;
using TMPro;
using System.Linq;
using UnityEngine.Events;

public sealed partial class SoloMenu
{
    RectTransform wardrobe,board;
    GearBag Bag=>progression.Gear;
    static readonly Color32 Mint=new(83,227,201,255);
    static readonly Color32 Night=new(10,22,34,255);

    RectTransform Block(Transform parent,string name,float x,float y,float w,float h,Color color)
    {
        var rect=Box(name,parent);
        rect.sizeDelta=new Vector2(w,h);rect.anchoredPosition=new Vector2(x,y);
        Plate(rect,color);
        return rect;
    }

    void Line(RectTransform parent,string text,float y,int size,Color color)
    {
        var label=Label(parent,text,size,y,size+12);
        label.color=color;label.enableAutoSizing=true;
        label.fontSizeMin=12;label.fontSizeMax=size;
    }
    void HideOutfit()
    {
        if(wardrobe){wardrobe.gameObject.SetActive(false);Destroy(wardrobe.gameObject);}
        menuFrame.gameObject.SetActive(true);
    }

    void Outfit()
    {
        HideOutfit();
        menuFrame.gameObject.SetActive(false);
        wardrobe=Box("Outfit backdrop",safeRoot);
        Stretch(wardrobe); Plate(wardrobe,Night);
        board=Box("Loadout",wardrobe);board.sizeDelta=new Vector2(1120,650);
        var title=Block(board,"Title",0,277,1080,68,PanelColor);
        string[] names={T("Zwiadowca","Scout"),T("Szturmowiec","Assault"),T("Medyk","Medic"),T("Technik","Technician"),T("Tytan","Titan")};
        Line(title,T("EKWIPUNEK","LOADOUT")+"    /    "+names[(int)Bag.role]+"    •    "+T("Poz. ","Lv. ")+progression.Level,0,26,Mint);
        AddButton(title,T("Wróć","Back"),-449,0,149,()=>{HideOutfit();Profile();},20,45);
        AddButton(title,T("Biblioteka","Library"),449,0,149,()=>{HideOutfit();GearPage(Bag.active);},20,45);
        var view=Box("3D",board);
        view.sizeDelta=new Vector2(278,417);view.anchoredPosition=new Vector2(0,22);
        view.gameObject.AddComponent<RawImage>();
        view.gameObject.AddComponent<OutfitPreview>().Show(progression.GetComponentInChildren<ScoutMotion>(),board);
        var empty=T("Puste","Empty");
        string[] slots={T("Hełm","Helmet"),T("Napierśnik","Chestplate"),T("Rękawice","Gloves"),T("Spodnie","Leggings"),T("Buty","Boots"),T("Plecak","Backpack")};
        int[] order={0,1,3,4,2,5};
        for(int i=0;i<8;i++){
            int slot=i<6?order[i]:i;
            var cell=Block(board,"Slot "+slot,(i%2==0?-1:1)*350,178-104*(i/2),365,92,PanelColor);
            var btn=cell.gameObject.AddComponent<Button>();
            btn.targetGraphic=cell.GetComponent<Image>();
            btn.onClick.AddListener(()=>Pick(slot,0));
            var item=slot<6?Bag.Worn(slot):null;
            var gun=slot==6?Bag.Current:slot==7?Bag.Side:null;
            string name=slot<6?slots[i]:slot==6?T("Broń główna","Primary"):T("Broń dodatkowa","Secondary");
            var icon=Block(cell,"Slot icon",-134,0,75,75,Night);
            if(item!=null){
                var art=Box("Item",icon);
                art.sizeDelta=new Vector2(73,73);
                PilotArt.Draw(art,24+slot*6+item.grade);
            }
            else Line(icon,gun==null?"+":slot==6?"I":"II",0,21,Mint);
            var desc=Box("Details",cell);desc.sizeDelta=new Vector2(257,84);desc.anchoredPosition=new Vector2(43,0);
            Line(desc,gun==null?name:name+"  /  "+LootRules.WeaponName(Bag.library.Find(gun.id).category),18,17,Mint);
            int grade=item?.grade??(int)(gun?.grade??Grade.Common);
            Line(desc,item!=null?item.Name+Stars(item.stars):gun!=null?LootRules.WeaponLabel(gun.id)+"  "+gun.grade+Stars(gun.stars):empty,-13,22,Tints[grade]);
        }
        var stats=Block(board,"Stats",0,-253,1080,110,PanelColor);
        var fx=Bag.Bonuses();
        var weapon=Bag.Stats(Bag.Current);
        Line(stats,Defense(fx)+"    /    "+T("Obrażenia ","Damage ")+weapon.damage.ToString("0.#")+
            "    /    "+T("Przeład. ","Reload ")+weapon.reload.ToString("0.##")+" s",23,20,Color.white);
        Line(stats,$"2 ×  +5% HP ({fx.pairs})     4 ×  "+T("ochrona","defense")+$" +5% ({fx.fours})     6 ×  "+T("obrażenia","damage")+$" +10% ({fx.sixes})",-17,17,Mint);
        AddButton(stats,T("Moduły","Modules"),-447,0,156,()=>Pick(8,0),20,56);
        AddButton(stats,T("Magazyn","Storage"),447,0,156,()=>{HideOutfit();Storage();},20,56);
    }

    string Stars(int count)=>count>0?"   "+count+"/5":"";
    string LevelHint(int required) => progression.Level<required
        ? T("Wymagany poziom ","Requires level ")+required
        : T("Poz. ","Lv. ")+required;

    void CategoryButton(RectTransform parent,string label,float x,float y,float width,UnityAction cycle)
    {
        var button=AddButton(parent,label+"   >",x,y,width,cycle,18,40);
        var text=button.GetComponentInChildren<TextMeshProUGUI>();
        text.enableAutoSizing=true;
        text.fontSizeMin=12;
        text.fontSizeMax=18;
        text.color=Mint;
    }

    string CategoryTitle(GearKind? kind) => kind.HasValue
        ? LootRules.WeaponName(kind.Value) : T("Wszystkie rodzaje","All types");

    // The weapon selector skips types the player doesn't own.
    GearKind? NextCategory(GearKind? current,System.Collections.Generic.List<GearCopy> items)
    {
        GearKind? next=null;
        foreach(var item in items){
            var kind=Bag.library.Find(item.id).category;
            if(current.HasValue && kind<=current.Value)continue;
            if(!next.HasValue || kind<next.Value)next=kind;
        }
        return next;
    }

    string WeightTitle(ArmorWeight? weight) => weight.HasValue
        ? LootRules.ArmorName(weight.Value) : T("Wszystkie rodzaje","All types");
    static ArmorWeight? NextWeight(ArmorWeight? weight) => weight switch {
        null=>ArmorWeight.Light, ArmorWeight.Light=>ArmorWeight.Medium,
        ArmorWeight.Medium=>ArmorWeight.Heavy, _=>null
    };

    string Defense(GearBag.Effects fx)
    {
        var spec=Frontier.Campaign.HeavyPilot.Spec(Bag.role);
        int hp=Mathf.RoundToInt(spec.hp*fx.hp*Mathf.Pow(1.02f,progression.Level-1));
        return $"HP {hp}    "+T("Pancerz ","Armor ")+(100-(100-spec.armor)*fx.incoming).ToString("0.#")+"%";
    }

    RectTransform picker;
    void Pick(int slot,int index,bool confirm=false,ArmorWeight? weight=null,GearKind? kind=null)
    {
        if(picker){picker.gameObject.SetActive(false);Destroy(picker.gameObject);}
        picker=Block(board,"Compare",0,0,1120,650,new Color32(4,11,18,235));
        var panel=Block(picker,"Item",0,0,885,544,PanelColor);
        AddButton(panel,T("Wróć","Back"),0,-225,214,Outfit,20,50).name="Back to loadout";
        bool armor=slot<6;
        var parts=armor?Bag.Armor.Where(x=>x.type==slot && Bag.CanWear(x) && (!weight.HasValue || x.weight==weight.Value))
            .OrderByDescending(x=>x.grade).ThenByDescending(x=>x.stars).ToList():null;
        var guns=armor?null:Bag.items.Where(x=>slot==8?Bag.library.Find(x.id).category==GearKind.Module:Bag.CanWield(x))
            .OrderByDescending(x=>x.grade).ThenByDescending(x=>x.stars).ToList();
        if(!confirm && armor)
            CategoryButton(panel,WeightTitle(weight),258,232,305,()=>Pick(slot,0,false,NextWeight(weight)));
        else if(!confirm && slot!=8){
            var available=guns;
            CategoryButton(panel,CategoryTitle(kind),258,232,305,()=>Pick(slot,0,false,null,NextCategory(kind,available)));
        }
        if(kind.HasValue)guns=guns.FindAll(x=>Bag.library.Find(x.id).category==kind.Value);
        int count=armor?parts.Count:guns.Count;
        var header=Box("Item count",panel);
        header.sizeDelta=new Vector2(452,40);
        header.anchoredPosition=new Vector2(slot==8 || confirm?0:-180,232);
        Line(header,T("PORÓWNANIE","COMPARE")+"    /    "+(count==0?0:(index+count)%count+1)+"  •  "+count,0,20,Mint);
        if(count==0){
            Line(panel,T("Brak pasujących przedmiotów","No matching items"),30,28,Mint);
            Line(panel,T("Ukończ rundę, aby zdobyć skrzynię.","Complete a round to earn a chest."),-27,22,Color.white);
            return;
        }
        index=(index+count)%count;
        if(!confirm && count>1){
            AddButton(panel,"<",-385,70,78,()=>Pick(slot,index-1,false,weight,kind),32,100);
            AddButton(panel,">",385,70,78,()=>Pick(slot,index+1,false,weight,kind),32,100);
        }
        bool worn,canEquip=true,canFuse;
        UnityAction change,upgrade;
        int stars,required;
        if(armor){
            var part=parts[index];stars=part.stars;
            required=part.RequiredLevel;
            var icon=Box("Armor preview",panel);icon.sizeDelta=new Vector2(105,105);icon.anchoredPosition=new Vector2(0,152);
            PilotArt.Draw(icon,24+slot*6+part.grade);
            Line(panel,part.Name+"    "+(Grade)part.grade+Stars(stars)+"   /   "+LevelHint(required),72,22,Tints[part.grade]);
            worn=Bag.Worn(slot)==part;
            var next=Bag.Bonuses(part);
            Line(panel,Defense(Bag.Bonuses())+"     >     "+Defense(next),32,21,Color.white);
            int same=Bag.Armor.Count(x=>x.grade==part.grade && Bag.Worn(x.type)==x);
            Line(panel,T("Zestaw ","Set ")+same+"/6    >    "+(same+(worn?-1:Bag.Worn(slot)?.grade==part.grade?0:1))+"/6     •     "+T("Ochrona ","Defense ")+part.Defense.ToString("0.#")+"%",-5,20,Mint);
            Line(panel,T("Czas przeładowania ","Reload time ")+part.ReloadPercent.ToString("+0;-0;0")+"%",-39,19,Mint);
            change=()=>Bag.Wear(part,progression.Level);
            canFuse=Bag.Spare(part)!=null;
            upgrade=()=>Bag.Upgrade(part);
        }else{
            var item=guns[index];stars=item.stars;
            var def=Bag.library.Find(item.id);
            var current=slot==7?Bag.Side:Bag.Current;
            worn=slot==8?item.mounted:current==item;
            required=Bag.RequiredLevel(item);
            canEquip=!(slot==7 && item==Bag.Current) && !(slot==6 && worn);
            var a=Bag.Stats(current??Bag.Current);
            GearStats b;
            if(slot==8){
                var mods=Bag.items.Where(x=>x.mounted && Bag.library.Find(x.id).slot==def.slot).ToList();
                foreach(var mod in mods)mod.mounted=false;
                item.mounted=!worn;
                b=Bag.Stats(Bag.Current);
                item.mounted=false;
                foreach(var mod in mods)mod.mounted=true;
            }else b=Bag.Stats(item);
            Line(panel,LootRules.WeaponLabel(item.id)+"    "+item.grade+Stars(stars),176,30,Tints[(int)item.grade]);
            Line(panel,(slot==8?def.slot.ToString():LootRules.WeaponName(def.category))+"   /   "+LevelHint(required)+(worn?T("   •   Założono","   •   Equipped"):""),128,20,Mint);
            Line(panel,T("Obrażenia","Damage")+$"   {a.damage:0.#} > {b.damage:0.#}       "+T("Zasięg","Range")+$"   {a.range:0.#} > {b.range:0.#}",73,23,Color.white);
            Line(panel,T("Tempo","Rate")+$"   {a.rate:0.##} > {b.rate:0.##}       "+T("Magazynek","Capacity")+$"   {a.capacity} > {b.capacity}",25,23,Color.white);
            Line(panel,T("Celność","Accuracy")+$"   {a.accuracy:0.#} > {b.accuracy:0.#}%       "+T("Przeład.","Reload")+$"   {a.reload:0.##} > {b.reload:0.##} s",-22,22,Color.white);
            change=()=>{if(slot==8)Bag.Select(item,progression.Level);else Bag.Assign(worn?null:item,slot==7,progression.Level);};
            canFuse=Bag.Duplicate(item)!=null;
            upgrade=()=>Bag.Merge(item);
        }
        void Apply(UnityAction operation){
            operation();
            if(armor)progression.SaveOutfit();
            SaveGear(Bag);
            Outfit();
        }
        if(required>progression.Level){
            Line(panel,T("Zablokowano   •   Twój poziom ","Locked   •   Your level ")+progression.Level+" / "+required,-109,22,Tints[4]);
            return;
        }
        if(confirm){
            Line(panel,T("Połączenie zużyje drugi egzemplarz.","Fusion consumes the second copy.")+$"   {stars} > {stars+1}/5",-83,21,Tints[4]);
            AddButton(panel,T("Potwierdź","Confirm"),0,-150,300,()=>Apply(upgrade),22,55);
            return;
        }
        Line(panel,stars==5?T("Maksymalna liczba gwiazdek","Maximum stars"):T("Od Epic  •  2 identyczne egzemplarze tej samej rangi","Epic and above  •  2 matching copies with equal stars"),-82,18,Mint);
        if(canEquip)AddButton(panel,worn?T("Zdejmij","Remove"):T("Załóż","Equip"),canFuse?-150:0,-146,246,()=>Apply(change),21,55);
        if(canFuse)AddButton(panel,T("Połącz","Fuse"),canEquip?150:0,-146,246,()=>Pick(slot,index,true,weight,kind),21,55);
    }
}
