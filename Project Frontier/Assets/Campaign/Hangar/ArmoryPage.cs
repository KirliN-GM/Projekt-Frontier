namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    bool benchArmor;
    int benchIndex,benchChoice=-1;
    BenchAction benchAction;

    void ArmoryPage()
    {
        var bag=progression.Gear;
        int level=Outpost.Level(bag.stock,Facility.Armory);
        var items=new List<BenchItem>();
        if(benchArmor)
        {
            foreach(var part in bag.Armor)items.Add(new BenchItem(part));
        }
        else
        {
            foreach(var gun in bag.items)
                if(bag.library.Find(gun.id)?.IsWeapon==true)items.Add(new BenchItem(gun));
        }
        void SelectItem(int index,bool armor)
        {
            benchIndex=index;
            benchArmor=armor;
            benchChoice=-1;
            Draw(14);
        }
        Press("Armory.Weapons",T("BROŃ","WEAPONS"),-744,246,312,77,()=>SelectItem(0,false),!benchArmor);
        Press("Armory.Armor",T("PANCERZ","ARMOR"),-418,246,312,77,()=>SelectItem(0,true),benchArmor);
        benchIndex=Mathf.Clamp(benchIndex,0,Mathf.Max(0,items.Count-1));
        int page=benchIndex/4;
        for(int i=4*page;i<Mathf.Min(items.Count,4*page+4);i++)
        {
            int index=i;
            var piece=items[i];
            float y=154-94*(i%4);
            var tint=BaseStock.Colors[(int)piece.Grade];
            var button=Press("Armory.Item."+index,"",-581,y,638,85,()=>SelectItem(index,benchArmor),index==benchIndex);
            FrameItem(button,piece.Grade,WrongClass(bag,piece) || NeedsLevel(bag,piece)>Level,index==benchIndex);
            Bar(-879,y,6,56,tint);
            BenchIcon(piece,piece.Work.livery,-802,y,112,71);
            if(piece.Favorite)Mark(S.Favorite,-858,y+21,33,33,Gold);
            Type(piece.Name+StarLevel(piece.Stars),-553,y+15,339,41,28,White);
            Type(RoundChest.GradeName(piece.Grade)+(piece.Equipped(bag)?T("   /   Założono","   /   Equipped"):""),
                -539,y-17,368,32,21,tint);
            Type("+"+piece.Work.rank,-321,y,76,45,29,Aqua,A.Center);
        }
        int pages=Mathf.Max(1,(items.Count+3)/4);
        void Turn(int by)=>SelectItem(((page+pages+by)%pages)*4,benchArmor);
        Press("Armory.Previous","",-816,-237,168,85,()=>Turn(-1)).interactable=pages>1;
        Press("Armory.Next","",-346,-237,168,85,()=>Turn(1)).interactable=pages>1;
        Mark(S.Back,-816,-237,38,38,pages>1?White:Trim);
        Mark(S.Forward,-346,-237,38,38,pages>1?White:Trim);
        Type((page+1)+"  /  "+pages,-581,-237,260,55,32,White,A.Center);

        Mark(S.Panel,332,0,1136,568,Ink,Trim);
        Press("Armory.Back",T("BAZA","BASE"),-103,230,202,67,()=>Draw(7),false,false,27);
        Type(T("Zbrojownia   /   Poz. ","Armory   /   Lv. ")+level,218,230,386,59,32,Aqua);
        Type(T("Materiały   ","Materials   ")+bag.stock.TotalMaterials,652,230,404,58,31,Gold,A.MidlineRight);
        Bar(332,183,1050,2,Trim);
        if(level==0 || items.Count==0)
        {
            Type(level==0 ? T("Najpierw wybuduj zbrojownię.","Build the armory first.") :
                T("W skrzyniach po misjach znajdziesz części pancerza.","Look for armor in mission chests."),
                332,0,1010,95,34,White,A.Center);
            return;
        }
        BenchDetails(items[benchIndex],level);
    }

    void BenchIcon(BenchItem item,int paint,float x,float y,float w,float h)
    {
        var area=Node("Armory.Preview",x,y,item.IsArmor?h:w,h);
        if(item.IsArmor)PilotArt.Draw(area,24+item.part.type*6+item.part.grade);
        else if(!GearThumbnail.Draw(area,progression.Gear.library.Find(item.gun.id)))
            Mark(S.Spark,x,y,h*.7f,h*.7f,ArmoryBench.Paint(paint));
        if(paint!=0 && area.TryGetComponent<UnityEngine.UI.RawImage>(out var image))
            image.color=Color.Lerp(Color.white,ArmoryBench.Paint(paint),.8f);
    }

    static string FinishName(int option)=>option switch {
        1=>T("Laguna","Lagoon"),2=>T("Magma","Magma"),3=>T("Mech","Moss"),
        4=>T("Ametyst","Amethyst"),5=>T("Złoto","Gold"),_=>T("Fabryczna","Factory")
    };

    static string FittingName(bool armor,int option) => option switch {
        1=>armor ? T("Płyta","Plating") : T("Wzmacniacz","Amplifier"),
        2=>armor ? T("Biowkład","Bio liner") : T("Regulator","Governor"),
        3=>armor ? T("Serwa","Servos") : T("Hybryda","Hybrid"),
        _=>T("Brak","None")
    };

    static string FittingInfo(bool armor,int option) => option switch {
        1=>armor ? T("Ochrona +0,8 pkt proc.","Defense +0.8 percentage points") : T("Obrażenia +7,5%","Damage +7.5%"),
        2=>armor ? T("Zdrowie +2%","Health +2%") : T("Szybkostrzelność +9%","Fire rate +9%"),
        3=>armor ? T("Odstęp strzałów −1%","Shot interval −1%") : T("Obrażenia +4%   /   Szybkostrzelność +4%","Damage +4%   /   Fire rate +4%"),
        _=>T("Bez dodatku. Moduły pozostają na miejscu.","No accessory. Existing modules stay in place.")
    };

    void BenchDetails(BenchItem piece,int level)
    {
        var work=piece.Work;
        bool armor=piece.IsArmor;
        int active=ArmoryBench.Value(work,benchAction);
        int desired=benchAction==BenchAction.Improve ? active+1 : benchChoice<0 ? active : benchChoice;
        BenchIcon(piece,benchAction==BenchAction.Paint?desired:work.livery,-79,122,238,93);
        Type(piece.Name+StarLevel(piece.Stars)+"   /   +"+work.rank,451,144,790,53,35,White);
        Type(T("Dodatek  ","Accessory  ")+FittingName(armor,work.fitting)+T("     /     Skórka  ","     /     Finish  ")+FinishName(work.livery),
            451,99,790,42,26,Pale);

        void Mode(BenchAction action,float x,string label)
        {
            Press("Armory."+action,label,x,29,342,66,()=>{benchAction=action;benchChoice=-1;Draw(14);},benchAction==action,false,27);
        }
        Mode(BenchAction.Improve,-24,T("ULEPSZENIA","UPGRADES"));
        Mode(BenchAction.Fit,332,T("DODATKI","ACCESSORIES"));
        Mode(BenchAction.Paint,688,T("SKÓRKI","FINISHES"));
        bool maxed=benchAction==BenchAction.Improve && active==ArmoryWork.Limit;
        string order,detail;
        if(benchAction==BenchAction.Improve)
        {
            for(int i=0;i<ArmoryWork.Limit;i++) Bar(-162+52*i,-55,45,22,i<active?Aqua:i<level?Gold:Trim);
            var next=work;
            if(!maxed)next.rank++;
            string Delta(float a,float b)=>a.ToString("0.#")+"%"+(maxed?"":"   →   "+b.ToString("0.#")+"%");
            detail=armor?T("Ochrona   ","Defense   ")+Delta(piece.part.Defense,piece.part.Defense+next.Defense-work.Defense)
                :T("Obrażenia bazowe   ","Base damage   ")+Delta(100*work.Power,100*next.Power);
            order=T("ULEPSZ","UPGRADE");
        }
        else
        {
            bool paint=benchAction==BenchAction.Paint;
            int count=paint?6:4;
            float width=1068f/count;
            for(int i=0;i<count;i++)
            {
                int choice=i;
                float x=332+(i-(count-1)*.5f)*width;
                int unlock=ArmoryBench.Required(benchAction,i);
                Press("Armory.Option."+i,"",x,-61,width-11,86,()=>{benchChoice=choice;Draw(14);},i==desired);
                if(paint)Bar(x,-30,width-44,8,ArmoryBench.Paint(i));
                Type(paint?FinishName(i):FittingName(armor,i),x,-52,width-23,34,25,i==desired?Aqua:White,A.Center);
                Type(i==active?T("Aktywne","Active"):T("Poz. ","Lv. ")+unlock,x,-83,width-24,28,20,i==active?Aqua:level<unlock?Gold:Pale,A.Center);
            }
            detail=paint ? T("Skórka zmienia wygląd bez wpływu na statystyki.","A finish changes appearance only.") : FittingInfo(armor,desired);
            order=paint?T("ZASTOSUJ","APPLY"):desired==0?T("ZDEJMIJ","REMOVE"):active==0?T("ZAMONTUJ","INSTALL"):T("ZASTĄP","REPLACE");
        }
        Type(detail,332,-141,1034,60,30,White,A.Center);
        Bar(332,-176,1050,2,Trim);
        int cost=ArmoryBench.Price(benchAction,desired);
        int required=ArmoryBench.Required(benchAction,desired);
        int lacking=cost-progression.Stock.TotalMaterials;
        string quote=maxed ? T("Maksymalny poziom","Maximum rank") :
            desired==active?T("Już zastosowano","Already applied"):
            level<required?T("Wymagana zbrojownia poz. ","Requires armory lv. ")+required :
            lacking>0?T("Brakuje materiałów   ","Missing materials   ")+lacking :
            cost==0?T("Bezpłatnie","Free"):T("Koszt w materiałach   ","Material cost   ")+cost;
        bool enabled=!maxed && desired!=active && level>=required && lacking<=0;
        Type(quote,98,-226,584,57,28,enabled?Aqua:Pale);
        var currentStage=stage;
        var quotedAction=benchAction;
        Press("Armory.Apply",order,634,-226,438,75,()=>{
            if(!currentStage || currentStage!=stage)return;
            if(piece.Apply(progression.Gear,quotedAction,active,desired))
            {
                progression.SaveOutfit();
                if(scout)scout.RefreshArmor();
                var gun=progression.GetComponentInChildren<WeaponShooting>(true);
                if(gun)gun.ApplyGear();
            }
            benchChoice=-1;
            Draw(14);
        },false,enabled,29).interactable=enabled;
    }
}
}
