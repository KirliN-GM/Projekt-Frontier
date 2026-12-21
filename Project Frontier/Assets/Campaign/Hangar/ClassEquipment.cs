namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;
using System.Collections.Generic;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    const int RackSize=8;
    static readonly Color32 Denied=new(200,9,31,255),Loss=new(255,100,106,255),Gain=new(105,245,137,255);
    bool rackArmor, rackPicker, demonstrating;
    int rackFilter, rackPage;

    void ResetRack()
    {
        rackArmor=rackPicker=demonstrating=false;
        rackOptions=default;
        rackPage=rackFilter=0;
    }
    void Pilot()
    {
        for(int i=0;i<PlayerProgression.ClassCount;i++)
        {
            var role=(FrontierRole)i;
            bool chosen=role==preview;
            float y=238-119*i;
            Press("Pilot."+role,"",-723,y,385,106,()=>{
                preview=role;rackPage=0;rackPicker=false;Draw(1);
            },chosen);
            Type((i+1).ToString("00"),-871,y,55,50,27,chosen?Aqua:Pale,A.Center);
            Type(RoleName(role).ToUpperInvariant(),-690,y+17,280,47,29,chosen?Aqua:White);
            int level=progression.LevelFor(role);
            float progress=progression.IsMaxFor(role)?1f:Mathf.Clamp01(progression.ExperienceFor(role)/(float)Mathf.Max(1,progression.ThresholdFor(role)));
            Type(T("POZ. ","LV. ")+level,-773,y-23,113,35,23,Pale);
            Bar(-636,y-23,161,6,Trim);
            if(progress>0)Bar(-716.5f+80.5f*progress,y-23,161*progress,6,chosen?Aqua:White);
            if(role==progression.Gear.role)Bar(-907,y,7,70,Gold);
        }
        var stat=HeavyPilot.Spec(preview);
        var view=progression.Gear.FittingRoom(preview,progression.LevelFor(preview));
        if(demonstrating)
        {
            Mark(S.Panel,-107,0,800,586,Ink,Trim);
            PilotPreview.ShowAbility(Node("Ability model",-107,0,792,576),preview,view);
            Mark(S.Panel,615,0,600,586,Ink,Trim);
            Type(RoleName(preview).ToUpperInvariant(),615,227,526,51,30,Aqua,A.Center,true,3);
            Type(stat.Name,615,137,538,73,53,Gold,A.Center);
            Bar(615,80,503,2,Trim);
            var description=Type(SkillNote(preview),615,16,518,110,34,White,A.Center,false);
            description.textWrappingMode=TMPro.TextWrappingModes.Normal;
            Type(T("Czas","Duration")+"  "+stat.duration+" s     /     "+T("Odnowienie","Cooldown")+"  "+stat.cooldown+" s",615,-94,532,60,28,Pale,A.Center);
            Press("Pilot.StopDemo",T("WRÓĆ DO EKWIPUNKU","BACK TO GEAR"),615,-218,528,96,()=>{demonstrating=false;Draw(1);},true,false,29);
            return;
        }

        Mark(S.Panel,-277,90,456,406,Ink,Trim);
        PilotPreview.Show(Node("Class model",-277,114,444,350),preview,view);
        Mark(S.Shade,-277,-64,431,89,Shadow,Faint);
        Type(T("Baza","Base")+"    /    "+stat.hp+" HP     "+T("Ochr. ","Def. ")+stat.armor+"%     "+T("Ruch ","Speed ")+stat.speed+"%",-277,-77,422,46,24,Pale,A.Center);
        Press("Pilot.Demo","",-277,-169,456,80,()=>{demonstrating=true;Draw(1);},true);
        Mark(S.Forward,-469,-169,33,33,Aqua);
        Type(T("POKAZ","DEMO")+"   /   "+stat.Name.ToUpperInvariant(),-257,-169,370,60,26,Aqua,A.Center);
        TalentButton();
        Rack(view);
        bool same=progression.Gear.role==preview;
        bool blocked=!same && (HeavyPilot.Charging || !scout || scout.IsDead);
        GearControls(view,rackOptions,rackArmor,true);
        Press("Pilot.Active",blocked?T("POCZEKAJ","WAIT"):same?T("WYBRANO","SELECTED"):T("WYBIERZ KLASĘ","SELECT CLASS"),
            730,-247,368,94,()=>{if(blocked)return;HeavyPilot.Choose(preview,scout);kit=0;Draw(0);},same,!blocked&&!same,29).interactable=!blocked;
    }

    static bool WrongClass(GearBag bag,BenchItem item)=>item.IsArmor?!bag.CanWear(item.part):
        bag.library.Find(item.gun.id)?.IsWeapon==true && !bag.CanWield(item.gun);
    static int NeedsLevel(GearBag bag,BenchItem item)=>item.IsArmor?item.part.RequiredLevel:bag.RequiredLevel(item.gun);
    static string ItemTitle(BenchItem item)=>(item.IsArmor?PilotArt.Piece(item.part.type,item.part.grade):
        LootRules.WeaponLabel(item.gun.id))+StarLevel(item.Stars);
    static string ItemType(GearBag bag,BenchItem item)
    {
        if(item.IsArmor)return LootRules.ArmorName(item.part.weight);
        var def=bag.library.Find(item.gun.id);
        return def.category==GearKind.Module?AttachmentName(def.slot):LootRules.WeaponName(def.category);
    }
    static void FrameItem(Button button,Grade grade,bool blocked,bool selected=false)
    {
        var face=(OrbitGraphic)button.targetGraphic;
        face.edge=BaseStock.Colors[(int)grade];
        face.borderWidth=selected?5:3.5f;
        if(blocked)face.color=Denied;
        else if(selected)face.color=new Color32(9,65,75,255);
        face.SetVerticesDirty();
    }
    void ItemImage(GearBag bag,BenchItem item,float x,float y,float width,float height)
    {
        if(item.IsArmor)PilotArt.Draw(Node("Plate",x,y,height,height),24+item.part.type*6+item.part.grade);
        else if(!GearThumbnail.Draw(Node("Gun",x,y,width,height),bag.library.Find(item.gun.id)))
            Mark(S.Spark,x,y,height,height,BaseStock.Colors[(int)item.Grade]);
    }
    void Rack(GearBag view)
    {
        int worn=0;
        for(int i=0;i<6;i++)if(view.Worn(i)!=null)worn++;
        void SetSection(bool armor){rackArmor=armor;rackPage=rackFilter=0;rackPicker=false;Draw(1);}
        Press("Rack.Weapons","",202,252,455,82,()=>SetSection(false),!rackArmor);
        Mark(S.Spark,20,251,48,48,rackArmor?Pale:Aqua);
        string allowed=LootRules.WeaponName(GearLibrary.Specialty(view.role));
        if(view.role==FrontierRole.Heavy)allowed+=T(" + lasery"," + lasers");
        Type(T("BROŃ","WEAPONS")+"  /  "+allowed,228,269,342,36,26,rackArmor?White:Aqua);
        Type(LootRules.WeaponLabel(view.Current.id)+StarLevel(view.Current.stars),228,235,342,35,24,BaseStock.Colors[(int)view.Current.grade]);
        Press("Rack.Armor","",680,252,467,82,()=>SetSection(true),rackArmor);
        Mark(S.Shield,495,251,48,48,rackArmor?Aqua:Pale);
        Type(T("PANCERZ","ARMOR")+"     "+worn+" / 6",715,269,357,36,26,rackArmor?Aqua:White);
        Type(LootRules.ArmorName(GearLibrary.ArmorClass(view.role)),715,235,357,35,24,Pale);
        var entries=new List<BenchItem>();
        int level=progression.LevelFor(view.role);
        var totals=new int[1+(rackArmor?WeightFilters.Length:(int)GearKind.Module)];
        void Add(BenchItem entry,int type)
        {
            if(!rackOptions.Accept(view,entry,level))return;
            totals[0]++;totals[type]++;
            if(rackFilter==0 || rackFilter==type)entries.Add(entry);
        }
        if(rackArmor)
        {
            for(int i=view.Armor.Count-1;i>=0;i--)
                Add(new BenchItem(view.Armor[i]),1+System.Array.IndexOf(WeightFilters,view.Armor[i].weight));
        }
        else
        {
            Add(new BenchItem(view.Current),1+(int)view.Definition.category);
            for(int i=view.items.Count-1;i>=0;i--)
            {
                var g=view.items[i];var def=view.library.Find(g.id);
                if(g!=view.Current && def?.IsWeapon==true)Add(new BenchItem(g),1+(int)def.category);
            }
        }
        GearListing.Order(entries,view,rackOptions.order);
        int pages=Mathf.Max(1,(entries.Count+RackSize-1)/RackSize);
        rackPage=Mathf.Clamp(rackPage,0,pages-1);
        string Name(int i)=>i==0?T("Wszystkie rodzaje","All types"):rackArmor?
            LootRules.ArmorName(WeightFilters[i-1]):LootRules.WeaponName((GearKind)(i-1));
        Press("Rack.Types","",248,162,546,70,()=>{rackPicker=!rackPicker;Draw(1);},rackPicker);
        Type(Name(rackFilter)+"   ("+totals[rackFilter]+")",216,162,422,51,28,Aqua);
        Mark(rackPicker?S.Back:S.Forward,475,162,33,33,White);
        void Turn(int d){rackPage=(rackPage+pages+d)%pages;rackPicker=false;Draw(1);}
        Press("Rack.Prev","",590,162,105,70,()=>Turn(-1)).interactable=pages>1;
        Press("Rack.Next","",861,162,105,70,()=>Turn(1)).interactable=pages>1;
        Mark(S.Back,590,162,34,34,pages>1?White:Trim);
        Mark(S.Forward,861,162,34,34,pages>1?White:Trim);
        Type((rackPage+1)+"  /  "+pages,725,162,145,45,26,Pale,A.Center);
        if(rackPicker)
        {
            for(int i=0;i<totals.Length;i++)
            {
                int choice=i;
                float x=201+476*(i%2),y=85-60*(i/2);
                Press("Rack.Type."+i,Name(i)+"   ("+totals[i]+")",x,y,455,55,()=>{
                    rackFilter=choice;rackPage=0;rackPicker=false;Draw(1);
                },choice==rackFilter,false,25);
            }
            return;
        }
        if(entries.Count==0)
        {
            Mark(S.Panel,444,-35,937,288,Ink,Trim);
            Type(T("Brak przedmiotów tego rodzaju","No items of this type"),444,13,830,76,37,White,A.Center);
            if(rackFilter>0 || rackOptions.Active)Press("Rack.All",T("POKAŻ WSZYSTKIE","SHOW ALL"),444,-81,432,74,()=>{rackOptions=default;SetSection(rackArmor);},true,false,26);
            else Type(T("Ukończ misję i otwórz skrzynię.","Finish a mission and open a chest."),444,-63,850,57,29,Pale,A.Center);
        }
        var side=view.Side;
        for(int i=0;i<RackSize && rackPage*RackSize+i<entries.Count;i++)
        {
            var item=entries[rackPage*RackSize+i];
            int need=NeedsLevel(view,item);
            bool wrong=WrongClass(view,item), unavailable=wrong||need>progression.LevelFor(view.role);
            bool equipped=item.IsArmor?view.Worn(item.part.type)==item.part:item.gun==view.Current || item.gun==side;
            float x=85+239*(i%4),y=41-152*(i/4);
            var cell=Press("Rack.Item."+i,"",x,y,221,136,()=>CompareGear(view,item));
            FrameItem(cell,item.Grade,unavailable,equipped);
            ItemImage(view,item,x,y+10,189,63);
            Type(ItemTitle(item),x,y-44,202,39,23,White,A.Center);
            string top=wrong?T("INNA KLASA","CLASS LOCK"):unavailable?T("POZ. ","LV. ")+need:
                equipped?(item.IsArmor?T("ZAŁOŻONO","EQUIPPED"):item.gun==side?T("DODATKOWA","SECONDARY"):T("GŁÓWNA","PRIMARY")):ItemType(view,item);
            if(item.Favorite)Mark(S.Favorite,x-80,y+47,32,32,Gold);
            Type(top,x+(item.Favorite?17:0),y+50,item.Favorite?155:194,30,20,unavailable?White:equipped?Aqua:Pale,A.Center);
        }
    }
}
}
