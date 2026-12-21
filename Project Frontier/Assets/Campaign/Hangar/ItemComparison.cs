namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    // Simulate replacing exactly one module. The firing preview must include
    // all other current attachments, armor bonuses and class talent ranks.
    internal static GearBag WithAttachment(GearBag bag,GearCopy candidate)
    {
        var fit=new GearBag{role=bag.role,stock=bag.stock,library=bag.library};
        fit.items.Add(bag.Current);
        var slot=bag.library.Find(candidate.id).slot;
        foreach(var g in bag.items)
            if(g.mounted && bag.library.Find(g.id).slot!=slot)fit.items.Add(g);
        if(!candidate.mounted)fit.items.Add(new GearCopy {id=candidate.id,grade=candidate.grade,
            stars=candidate.stars,work=candidate.work,mounted=true});
        return fit;
    }

    void CompareGear(GearBag view,BenchItem choice,bool secondary=false)
    {
        var owner=progression.Gear;
        int level=progression.LevelFor(view.role);
        bool armor=choice.IsArmor;
        var def=armor?null:view.library.Find(choice.gun.id);
        bool module=def?.category==GearKind.Module, utility=def?.category==GearKind.Utility;
        bool weapon=def?.IsWeapon==true;
        var previous=armor?new BenchItem(view.Worn(choice.part.type)):
            new BenchItem(weapon?(secondary?view.Side:view.Current):module?
                view.items.Find(g=>g.mounted && view.library.Find(g.id).slot==def.slot):null);
        bool empty=previous.part==null && previous.gun==null;
        bool same=!empty && (armor?previous.part==choice.part:previous.gun==choice.gun);
        bool wrong=WrongClass(view,choice);
        int required=NeedsLevel(view,choice);
        bool locked=wrong || required>level;
        int index=armor?view.Armor.IndexOf(choice.part):view.items.IndexOf(choice.gun);
        var part=armor && (uint)index<owner.Armor.Count?owner.Armor[index]:null;
        var gun=!armor && (uint)index<owner.items.Count?owner.items[index]:null;
        bool starter=weapon && gun==null;
        bool canSwitch=weapon && view.active<owner.items.Count && !starter && choice.gun!=view.Current;
        bool removing=same && (armor || secondary || module);
        bool enabled=!locked && !utility && !starter && (!same || removing) && (!secondary || canSwitch);
        int origin=tab;
        var shown=stage;
        var cover=Mark(S.Panel,0,0,4300,2300,new Color32(4,12,23,255),default,"Compare.Shield");
        cover.raycastTarget=true;
        void CloseComparison()=>Draw(origin);
        Press("Compare.Back",T("WRÓĆ","BACK"),-737,389,257,82,CloseComparison);
        string context=armor?ArmorLocation(choice.part.type):weapon?
            (secondary?T("Broń dodatkowa","Secondary weapon"):T("Broń główna","Primary weapon")):ItemType(view,choice);
        Type((RoleName(view.role)+"   /   "+T("Poz. ","Lv. ")+level+"     •     "+context).ToUpperInvariant(),
            0,388,956,65,33,White,A.Center,true,2);
        if(canSwitch)
            Press("Compare.Target",secondary?T("PORÓWNAJ Z I","COMPARE WITH I"):T("PORÓWNAJ Z II","COMPARE WITH II"),696,389,344,82,()=>{
                if(!shown || shown!=stage)return;
                Draw(origin);CompareGear(view,choice,!secondary);
            },secondary,false,26);

        const float span=439;
        void Card(float x,bool current,BenchItem item)
        {
            bool missing=current && empty;
            Color32 tint=missing?Trim:BaseStock.Colors[(int)item.Grade];
            string id=current?"Compare.Current":"Compare.Chosen";
            var panel=Mark(S.Panel,x,16,854,617,new Color32(7,18,30,255),tint,id);
            panel.borderWidth=4;
            Mark(S.Shade,x,201,790,222,Faint,new Color32(tint.r,tint.g,tint.b,45));
            string caption=current?T("ZAŁOŻONO","EQUIPPED"):removing?T("PO ZDJĘCIU","AFTER REMOVAL"):T("WYBRANY PRZEDMIOT","SELECTED ITEM");
            Mark(S.Panel,x,284,763,54,!current && locked?Denied:new Color32(19,43,59,255));
            Type(caption,x,284,728,45,26,White,A.Center,true,4);
            if(missing)
            {
                Mark(armor?S.Shield:weapon?S.Spark:S.Gear,x+266,170,89,89,Trim);
                Type(T("Puste miejsce","Empty slot"),x-118,192,525,75,42,Pale);
                Type(context,x-118,132,525,54,30,Pale);
            }
            else
            {
                Type(ItemTitle(item).ToUpperInvariant(),x-112,213,532,60,41,tint,A.MidlineLeft,true,1);
                Type(RoundChest.GradeName(item.Grade)+"    /    "+ItemType(view,item),x-112,160,532,41,28,White);
                string stats=T("Poz. ","Lv. ")+NeedsLevel(view,item)+"    •    "+T("Ulepszenia ","Upgrades ")+item.Work.rank+" / "+ArmoryWork.Limit;
                Type(stats,x-112,119,532,40,26,Pale);
                if(weapon || armor)BenchIcon(item,item.Work.livery,x+269,175,226,137);
                else ItemImage(view,item,x+269,175,226,132);
            }
            Bar(x,86,763,2,tint);
            Bar(x,-215,763,2,Trim);
            string footer=missing?T("Brak założonego przedmiotu","No equipped item"):
                module || utility?AttachmentName(def.slot):
                T("Dodatek  ","Fitting  ")+FittingName(armor,item.Work.fitting)+
                T("     /     Skórka  ","     /     Finish  ")+FinishName(item.Work.livery);
            Type(footer,x,-252,752,48,26,Pale,A.Center);
        }
        Card(-span,true,previous);Card(span,false,choice);

        void Row(int indexRow,string label,float a,float b,string units="",bool reverse=false,bool hideResult=false)
        {
            float y=53-indexRow*48;
            float size=indexRow==0?32:27;
            bool absent=empty && weapon;
            float d=Mathf.Round(b*100)*.01f-Mathf.Round(a*100)*.01f;
            bool different=!hideResult && !absent && Mathf.Abs(d)>.004f;
            string unitChange=units=="%"?T(" p.p."," pp"):units;
            string change=different?"("+d.ToString("+0.##;-0.##;0")+unitChange+")":"";
            var accent=(d>0)!=reverse?Gain:Loss;
            for(int i=0;i<2;i++)
            {
                float x=i==0?-span:span;
                if(indexRow%2==0)Mark(S.Panel,x,y,786,45,new Color32(25,49,66,156));
                Type(label,x-193,y,351,42,size,indexRow==0?White:Pale);
                var value=(i==0 && absent || i==1 && hideResult)?"—":(i==0?a:b).ToString("0.##")+units;
                Type(value,x+(i==0?245:76),y,i==0?246:216,43,size,White,A.MidlineRight);
                if(i==1 && different)Type(change,x+283,y,181,43,size-1,accent,A.MidlineRight);
            }
        }
        if(armor)
        {
            var now=view.Bonuses();var next=view.Bonuses(choice.part);
            var stat=HeavyPilot.Spec(view.role);
            float Protect(float m)=>(1-Mathf.Clamp01(m)*(1-stat.armor*.01f))*100;
            float hp=(scout?scout.maxHealth:100)*Mathf.Pow(1.02f,level-1)*stat.hp*.01f;
            Row(0,T("Ochrona części","Piece defense"),previous.part?.Defense??0,removing?0:choice.part.Defense,"%");
            Row(1,T("Ochrona łącznie","Total defense"),Protect(now.incoming),Protect(next.incoming),"%",false,wrong);
            Row(2,T("Maksymalne HP","Max health"),hp*now.hp,hp*next.hp,"",false,wrong);
            Row(3,T("Bonus obrażeń","Damage bonus"),(now.damage-1)*100,(next.damage-1)*100,"%",false,wrong);
            Row(4,T("Odstęp strzałów","Shot interval"),now.reload*100,next.reload*100,"%",true,wrong);
            Row(5,T("Premie zestawu","Set bonuses"),now.pairs+now.fours+now.sixes,next.pairs+next.fours+next.sixes,"",false,wrong);
        }
        else if(utility)
        {
            Type(T("Przedmiot magazynowy","Storage item"),span,-42,703,73,36,Aqua,A.Center);
            Type(T("Nie zajmuje miejsca na broń ani pancerz.","Does not use a weapon or armor slot."),span,-107,741,58,27,Pale,A.Center);
        }
        else
        {
            var before=module?view.Current:previous.gun;
            var after=module?view.Current:choice.gun;
            var target=module?WithAttachment(view,choice.gun):view;
            var a=before==null?default:view.Stats(before);
            var b=target.Stats(after);
            var fire=scout?scout.GetComponentInChildren<WeaponShooting>(true):null;
            if(fire)
            {
                var old=before!=null?fire.BaseFire(view,before):default;
                var proposed=fire.BaseFire(target,after);
                Row(0,T("Obrażenia / s","Damage / s"),old.hit*old.rate,proposed.hit*proposed.rate);
                Row(1,T("Obrażenia trafienia","Damage per hit"),old.hit,proposed.hit);
                Row(2,T("Strzały / s","Shots / s"),old.rate,proposed.rate);
            }
            else
            {
                Row(0,T("Siła strzału","Shot power"),a.damage,b.damage);
                Row(1,T("Tempo broni","Fire rate"),a.rate,b.rate);
                Row(2,T("Celność","Accuracy"),a.accuracy,b.accuracy,"%");
            }
            Row(3,T("Zasięg","Range"),a.range,b.range," m");
            Row(4,T("Magazynek","Magazine"),a.capacity,b.capacity);
            Row(5,T("Przeładowanie","Reload"),a.reload,b.reload," s",true);
        }

        string allowed=armor?T("Pancerz","Armor")+"  /  "+LootRules.ArmorName(GearLibrary.ArmorClass(view.role)):
            LootRules.WeaponName(GearLibrary.Specialty(view.role))+(view.role==FrontierRole.Heavy?"  +  "+LootRules.WeaponName(GearKind.Laser):"");
        string hint=wrong?weapon && !GearLibrary.Playable(def.category)?T("Ta broń archiwalna nadaje się do recyklingu.","This legacy weapon can be recycled."):T("Ta klasa może założyć","This class can equip")+"   /   "+allowed:
            locked?T("Wymagany poziom klasy   ","Required class level   ")+required:
            starter?T("Broń startowa tej klasy","Starter weapon for this class"):
            utility?T("Dostępne w magazynie","In storage"):
            removing?T("Prawa karta pokazuje wynik po zdjęciu.","Right card shows stats after removal."):
            same?T("To jest aktualnie używana broń.","This is the current primary weapon."):
            armor?T("Uwzględniono premie za 2, 4 i 6 części.","Includes bonuses for 2, 4 and 6 pieces."):
            T("Parametry bez tymczasowych wzmocnień.","Temporary boosts excluded.");
        Type(hint,-479,-374,764,75,28,locked?Loss:Pale);
        if(!starter)
        {
            bool favorite=armor?part.favorite:gun.favorite;
            Press("Compare.Favorite","",105,-374,337,104,()=>{
                if(!shown || shown!=stage || !shown.gameObject.activeInHierarchy || owner!=progression.Gear)return;
                if(armor)
                {
                    if(!owner.Armor.Contains(part))return;
                    part.favorite=choice.part.favorite=!favorite;
                }
                else
                {
                    if(!owner.items.Contains(gun))return;
                    gun.favorite=choice.gun.favorite=!favorite;
                }
                progression.SaveOutfit();
                Draw(origin);CompareGear(view,choice,secondary);
            },favorite);
            Mark(S.Favorite,-16,-374,47,47,favorite?Gold:Pale);
            Type(favorite?T("ULUBIONY","FAVORITE"):T("DO ULUBIONYCH","FAVORITE"),135,-354,240,41,26,favorite?Gold:White,A.Center);
            Type(favorite?T("Usuń ochronę","Remove lock"):T("Chroń przed utratą","Protect item"),135,-396,246,39,22,Pale,A.Center);
        }
        string action=locked?T("ZABLOKOWANO","LOCKED"):utility?T("MAGAZYN","STORAGE"):removing?T("ZDEJMIJ","REMOVE"):
            same||starter?T("ZAŁOŻONO","EQUIPPED"):module?T("ZAMONTUJ","ATTACH"):armor?T("ZAŁÓŻ","EQUIP"):
            secondary?T("ZAŁÓŻ JAKO DODATKOWĄ","EQUIP AS SECONDARY"):T("ZAŁÓŻ JAKO GŁÓWNĄ","EQUIP AS PRIMARY");
        Press("Compare.Equip",action,589,-374,549,104,()=>{
            if(!enabled || !shown || shown!=stage || !shown.gameObject.activeInHierarchy ||
                owner!=progression.Gear || level!=progression.LevelFor(view.role))return;
            bool applied;
            if(armor)applied=owner.FitArmor(view.role,part,level);
            else if(module)
            {
                if(owner!=view || !owner.items.Contains(gun) || owner.RequiredLevel(gun)>level)return;
                owner.Select(gun,level);applied=true;
            }
            else applied=owner.FitWeapon(view.role,gun,secondary,level);
            if(applied)SaveLoadout(origin,view.role==owner.role);
            else CloseComparison();
        },false,enabled,34).interactable=enabled;
    }
}
}
