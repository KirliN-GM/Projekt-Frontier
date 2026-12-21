namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using Sort=GearListing.Sort;

public sealed partial class SoloMenu
{
    GearListing.Options rackOptions,inventoryOptions;

    static string OrderLabel(Sort sort,bool armor)=>sort switch {
        Sort.Power=>armor?T("Ochrona","Defense"):T("Obrażenia / s","Damage / s"),
        Sort.Hit=>armor?T("Ochrona","Defense"):T("Trafienie","Per hit"),
        Sort.Level=>T("Poziom","Level"),Sort.Rarity=>T("Rzadkość","Rarity"),
        _=>T("Najnowsze","Newest")
    };

    void GearControls(GearBag view,GearListing.Options options,bool armor,bool rack)
    {
        float x=rack?116:-390, y=rack?-247:137, w=rack?282:246, h=rack?94:74;
        Press("Gear.Filters","",x,y,w,h,()=>GearFilters(options,armor,rack),options.Active);
        string title=T("SORTUJ I FILTRUJ","SORT & FILTER");
        Type(title,x,y+h*.2f,w-24,35,23,options.Active?Aqua:White,A.Center);
        string summary=OrderLabel(options.order,armor);
        if(options.usable)summary+="  /  "+T("Dostępne","Usable");
        Type(summary,x+(options.favorites?14:0),y-h*.22f,w-(options.favorites?50:20),31,21,Pale,A.Center);
        if(options.favorites)Mark(S.Favorite,x-w*.5f+26,y-h*.22f,26,26,Gold);
        Press("Gear.Suggest",T("DOBIERZ","SUGGEST"),rack?402:-135,y,rack?258:238,h,
            ()=>Suggestion(view),true,false,27);
    }

    void GearFilters(GearListing.Options draft,bool armor,bool rack)
    {
        int origin=tab;
        Mark(S.Panel,0,0,4300,2300,new Color32(1,8,18,238),default,"Filters.Shield").raycastTarget=true;
        Mark(S.Panel,0,0,1350,749,Shadow,Trim);
        Type(T("SORTUJ I FILTRUJ","SORT & FILTER"),0,301,1178,65,41,White,A.Center,true,3);
        Type(T("Sortowanie malejąco","Highest first"),0,222,1074,45,28,Pale,A.Center);
        int orders=armor?4:5;
        float step=1210f/orders;
        if(armor && draft.order==Sort.Hit)draft.order=Sort.Power;
        var buttons=new OrbitGraphic[orders+2];
        var labels=new TMPro.TextMeshProUGUI[orders+2];
        void PaintOptions()
        {
            for(int i=0;i<buttons.Length;i++)
            {
                bool on=i==orders?draft.usable:i==orders+1?draft.favorites:(int)draft.order==i;
                var face=buttons[i];
                face.edge=on?Aqua:Trim;
                face.color=on?new Color32(9,65,75,255):Glass;
                face.SetVerticesDirty();
                labels[i].color=on?Aqua:White;
            }
        }
        for(int i=0;i<buttons.Length;i++)
        {
            int id=i;
            bool usable=i==orders,favorites=i==orders+1,toggle=usable||favorites;
            float x=toggle?(usable?-308:308):step*(i-(orders-1)*.5f),y=toggle?-64:136,w=toggle?591:step-14;
            var button=Press("Filters."+(usable?"Usable":favorites?"Favorites":i.ToString()),"",x,y,w,93,()=>{
                if(usable)draft.usable=!draft.usable;
                else if(favorites)draft.favorites=!draft.favorites;
                else draft.order=(Sort)id;
                PaintOptions();
            });
            buttons[i]=(OrbitGraphic)button.targetGraphic;
            string label=usable?T("Tylko do założenia","Usable only"):favorites?T("Tylko ulubione","Favorites only"):OrderLabel((Sort)i,armor);
            labels[i]=Type(label,x,y,w-40,72,31,White,A.Center);
            if(favorites)Mark(S.Favorite,x-240,y,42,42,Gold);
        }
        PaintOptions();
        Type(T("Filtry można łączyć","Combine filters"),0,23,1100,45,28,Pale,A.Center);
        Type(T("Ulubione są chronione przed recyklingiem i zużyciem jako duplikat.",
            "Favorites cannot be recycled or consumed as duplicates."),0,-166,1200,55,27,Gold,A.Center,false);
        Press("Filters.Back",T("WRÓĆ","BACK"),-425,-272,360,104,()=>Draw(origin),false,false,29);
        Press("Filters.Reset",T("WYCZYŚĆ","CLEAR"),-30,-272,387,104,()=>{draft=default;PaintOptions();},false,false,29);
        Press("Filters.Apply",T("ZASTOSUJ","APPLY"),394,-272,418,104,()=>{
            if(rack){rackOptions=draft;rackPage=0;rackPicker=false;}
            else {inventoryOptions=draft;inventoryIndex=0;pickingType=false;}
            Draw(origin);
        },false,true,31);
    }

    void Suggestion(GearBag view)
    {
        int origin=tab;
        var source=stage;
        var role=view.role;
        var proposal=new GearAdvice(progression.Gear,view,progression.LevelFor(role));
        Mark(S.Panel,0,0,4300,2300,new Color32(4,12,23,255),default,"Suggest.Shield").raycastTarget=true;
        Press("Suggest.Back",T("WRÓĆ","BACK"),-735,382,302,90,()=>Draw(origin),false,false,30);
        Type(T("PROPONOWANY ZESTAW","SUGGESTED LOADOUT")+"   /   "+RoleName(role).ToUpperInvariant(),
            136,393,1282,68,39,White,A.Center,true,2);
        Type(T("Cały ekwipunek klasy  •  Obrażenia na sekundę × efektywne HP",
            "All usable gear  •  Damage per second × effective HP"),136,334,1280,52,27,Pale,A.Center,false);
        Mark(S.Panel,-305,-29,1160,660,Ink,Trim);
        Type(T("MIEJSCE","SLOT"),-734,250,242,46,24,Aqua);
        Type(T("ZAŁOŻONO","EQUIPPED"),-369,250,404,46,24,Pale,A.Center);
        Type(T("PROPOZYCJA","SUGGESTION"),65,250,374,46,24,Aqua,A.Center);
        Bar(-305,217,1098,2,Trim);
        for(int i=0;i<7;i++)
        {
            float y=171-80*i;
            if((i&1)==0)Mark(S.Panel,-305,y,1130,74,new Color32(25,49,66,156));
            Type(i==0?T("Broń główna","Primary weapon"):ArmorLocation(i-1),-729,y,248,62,27,White);
            var prior=i==0?new BenchItem(view.Current):new BenchItem(view.Worn(i-1));
            var chosen=i==0?new BenchItem(proposal.primary):new BenchItem(proposal.armor[i-1]);
            bool change=prior.gun!=chosen.gun || prior.part!=chosen.part;
            void Item(BenchItem item,float x)
            {
                if(item.part==null && item.gun==null){Type("—",x,y,350,55,27,Trim,A.Center);return;}
                Type(ItemTitle(item),x,y+14,366,39,28,BaseStock.Colors[(int)item.Grade],A.Center);
                Type(RoundChest.GradeName(item.Grade)+"   /   +"+item.Work.rank,x,y-19,366,29,21,Pale,A.Center);
            }
            Item(prior,-369);
            if(change){Mark(S.Forward,-147,y,37,37,Gain);Item(chosen,65);}
            else Type(T("Bez zmian","Unchanged"),65,y,360,52,26,Pale,A.Center,false);
        }
        Mark(S.Panel,596,26,583,551,Ink,Trim);
        void Delta(string title,float y,float ratio)
        {
            float diff=(ratio-1)*100;
            Type(title,516,y,347,60,27,White);
            Type(diff.ToString("+0.##;-0.##;0")+"%",767,y,174,59,32,
                Mathf.Abs(diff)<.005f?Pale:diff>0?Gain:Loss,A.MidlineRight);
        }
        Delta(T("Obrażenia / s","Damage / s"),239,proposal.dpsRatio);
        Delta(T("Efektywne HP","Effective HP"),172,proposal.healthRatio);
        Bar(596,121,512,2,Trim);
        Type(T("PREMIE ZA CZĘŚCI","SET BONUSES"),596,78,496,45,24,Aqua,A.Center);
        void Bonus(string title,float y,int old,int proposed)
        {
            Type(title,530,y,369,46,25,White);
            Type(old+"  ->  "+proposed,778,y,143,46,26,old==proposed?Pale:proposed>old?Gain:Loss,A.Center);
        }
        var a=proposal.before;var b=proposal.after;
        Bonus("2     +5% HP",25,a.pairs,b.pairs);
        Bonus(T("4     +5% ochrony","4     +5% defense"),-28,a.fours,b.fours);
        Bonus(T("6     +10% obrażeń","6     +10% damage"),-81,a.sixes,b.sixes);
        Bar(596,-123,512,2,Trim);
        string note=proposal.primary==view.Side?T("Broń I i II zamienią się miejscami.","Primary and secondary will swap."):
            T("Zasięg poza oceną zestawu.","Range is not scored separately.");
        Type(note,596,-181,522,68,26,Pale,A.Center,false);
        bool changed=proposal.changes>0;
        string action=changed?T("ZAŁÓŻ ZESTAW","EQUIP LOADOUT")+"   ("+proposal.changes+")":
            T("JUŻ ZAŁOŻONO","ALREADY EQUIPPED");
        Press("Suggest.Equip",action,596,-317,583,93,()=>{
            if(!source || source!=stage || !source.gameObject.activeInHierarchy || !changed)return;
            if(proposal.Apply(progression.Gear,progression.LevelFor(role)))SaveLoadout(origin,role==progression.Gear.role);
            else Draw(origin);
        },false,changed,31).interactable=changed;
    }
}
}
