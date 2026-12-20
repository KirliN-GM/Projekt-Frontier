namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    Facility facility;
    bool guildFromBase, planning, quote, siege;
    int modelRank=20;
    readonly AresOrbit panorama=new();
    bool panoramic;
    static int[] Forecast(int level,Facility inspected)
    {
        int command=Mathf.Max((int)inspected,level);
        int[] model={command,0,0,0,0,0};
        for(int i=1;i<=5 && i<=command;i++)model[i]=level;
        return model;
    }

    void ChooseFacility(int origin)
    {
        ClearSurvey();
        facility=origin switch {
            5=>Facility.Warehouse, 14=>Facility.Armory, 15=>Facility.Technology,
            8=>Facility.Radar, 12 or 13=>facility,
            _=>Outpost.Level(progression.Stock,Facility.Warehouse)==0?Facility.Warehouse:Facility.Command
        };
    }
    void ClearSurvey()
    {
        raidOpen=planning=quote=siege=panoramic=false;
        panorama.Reset();
    }
    void InspectSite(Facility f)
    {
        quote=siege=false;
        if(panorama.Size<14 && facility!=f)panorama.Focus(f);
        facility=f;
        Draw(7);
    }

    void SurveyKeys(ColonyViewport view,bool expanded)
    {
        float right=expanded?842:209, bottom=expanded?-379:-238;
        bool rotate=panorama.Rotate;
        Press("Base.ZoomIn","+",right,bottom+182,88,84,()=>view.Magnify(.76f),false,false,46);
        Press("Base.ZoomOut","−",right,bottom+91,88,84,()=>view.Magnify(1/.76f),false,false,46);
        TMPro.TextMeshProUGUI hint=null;
        Press("Base.Orbit","",-799,bottom,180,76,()=>{panorama.Rotate=!panorama.Rotate;ShowDrag(panorama.Rotate);});
        hint=Type("",-799,bottom,163,62,23,Aqua,A.Center,true,2);
        void ShowDrag(bool on)
        {
            hint.text=on?T("OBRÓT","ORBIT"):T("PRZESUW","PAN");
            hint.color=on?Gold:Aqua;
        }
        ShowDrag(rotate);
        Press("Base.Centre","",right,bottom,88,84,()=>{view.Home();ShowDrag(false);});
        Mark(S.Base,right,bottom,48,48,Aqua);

        Press("Base.Airport",T("LOTNISKO","AIRPORT"),-600,bottom,200,76,view.Airport,false,false,24);
        if(expanded)
        {
            Press("Base.Focus",T("OBIEKT","FOCUS"),-411,bottom,159,76,()=>view.Inspect(facility),false,false,24);
            Press("Base.Collapse",T("WRÓĆ","BACK"),-797,378,185,83,()=>{panoramic=false;Draw(7);},false,false,26);
            Type(planning?T("PODGLĄD  /  ","PREVIEW  /  ")+modelRank:"ARES",0,383,396,60,29,White,A.Center,true,5);
        }
        else
            Press("Base.Expand",T("PEŁNY WIDOK","EXPAND"),115,247,264,75,
                ()=>{panoramic=true;Draw(7);},false,false,25);
    }

    void ColonyPage()
    {
        BaseStock stock=progression.Stock;
        var real=Outpost.Ensure(stock).levels;
        int[] levels=planning?Forecast(modelRank,facility):real;
        int level=levels[(int)facility];
        int hq=levels[0];
        Mark(S.Panel,0,0,1910,921,new Color32(5,16,27,249),Trim);
        if(raidOpen && !planning)
        {
            var attack=AresRaid.Begin(stock);
            if(attack!=null){DefensePage(attack,real);return;}
            raidOpen=false;
        }
        if(panoramic)
        {
            var full=Node("Base.View",0,0,1880,904).gameObject.AddComponent<RawImage>();
            var lens=full.gameObject.AddComponent<ColonyViewport>();
            lens.Build(full,levels,panorama,null,facility,null,true);
            Mark(S.Shade,0,-445,1880,291,Shadow,Faint);
            Mark(S.Shade,0,445,1880,258,Faint,Shadow);
            SurveyKeys(lens,true);
            return;
        }
        Press("Deck.Back","",-864,377,106,94,()=>Draw(0));
        Mark(S.Back,-864,377,52,52,White);
        Type(T("BAZA","BASE")+"   /   ARES",-590,395,362,59,46,White,A.MidlineLeft,true,3);
        Type(Outpost.Name(Facility.Command).ToUpperInvariant()+"   "+hq.ToString("00")+"  /  20",
            -590,348,360,35,23,Aqua,A.MidlineLeft,true,4);
        int waiting=Storage.Waiting(stock);
        Press("Base.Storage","",-117,377,540,95,()=>OpenInventory(2));
        Mark(S.Crate,-339,378,54,54,Gold);
        Type(T("Materiały   ","Materials   ")+stock.TotalMaterials,-168,391,272,48,30,White);
        Type(T("Miejsca   ","Slots   ")+Storage.Used(progression.Gear)+" / "+Storage.Capacity(stock),-171,352,266,38,24,Pale);
        Type(waiting>0?T("W drodze   ","Incoming   ")+waiting:T("ZAPASY","STOCK"),46,377,163,60,24,waiting>0?Gold:Aqua,A.MidlineRight);
        Press("Base.Range",T("STRZELNICA","RANGE"),310,377,266,95,()=>Draw(13),false,false,28);
        Press("Base.Hangar",T("HANGAR","HANGAR"),566,377,214,95,()=>Draw(12),false,false,28);
        Press("Base.Plan",planning?T("MOJA BAZA","MY BASE"):T("PODGLĄD 20","VIEW LV 20"),808,377,224,95,()=>{
            planning=!planning;
            quote=siege=false;
            panorama.Reset();
            if(planning){facility=Facility.Command;modelRank=20;}
            Draw(7);
        },planning,false,26);

        Mark(S.Panel,-318,0,1207,605,Glass,Trim);
        var map=Node("Base.View",-318,0,1192,594).gameObject.AddComponent<RawImage>();
        var status=Type("",-355,-250,970,56,28,White,A.Center);
        var viewport=map.gameObject.AddComponent<ColonyViewport>();
        viewport.Build(map,levels,panorama,InspectSite,facility,siege?status:null);
        if(siege)
        {
            Bar(-355,-250,986,68,Ink);
            status.transform.SetAsLastSibling();
        }
        else
        {
            if(planning)
            {
                void Step(int delta)
                {
                    modelRank=1+(modelRank+19+delta)%20;
                    InspectSite(facility);
                }
                Mark(S.Panel,-670,247,445,78,Ink,Trim);
                Press("Base.Lower","",-850,247,84,78,()=>Step(-1));
                Mark(S.Back,-850,247,40,40,Gold);
                Press("Base.Higher","",-490,247,84,78,()=>Step(1));
                Mark(S.Forward,-490,247,40,40,Gold);
                Type(T("PODGLĄD  ","PREVIEW  ")+modelRank.ToString("00"),-670,247,254,51,27,Gold,A.Center,true,2);
            }
            else if(real[5]>0 && facility!=Facility.Walls)
                Press("Base.Alert",T("OBRONA ARES","DEFEND ARES"),-693,247,399,79,OpenDefense,false,true,26);
            else
            {
                Mark(S.Panel,-663,247,461,62,Ink,Trim);
                Type(T("ZOOM  /  Kółko lub dwa palce","ZOOM  /  Scroll or pinch"),-663,247,430,48,24,White,A.Center,true,2);
            }
            SurveyKeys(viewport,false);
        }
        Mark(S.Panel,612,0,618,605,Glass,Trim);
        Type(planning?T("MODEL  /  BEZ ZAPISU","MODEL  /  NOT SAVED"):
            T("SEKTOR  ","SECTOR  ")+((int)facility+1).ToString("00"),521,250,352,40,23,planning?Gold:Aqua,A.MidlineLeft,true,4);
        Type(level.ToString("00")+"  /  20",783,241,192,64,36,White,A.MidlineRight);
        Type(Outpost.Name(facility).ToUpperInvariant(),612,192,538,79,49,White,A.MidlineLeft,true,2);
        for(int i=0;i<20;i++)Bar(356+i*27,143,22,8,i<level?Aqua:i==level && !planning?Gold:Trim);
        if(quote)ConstructionBill(stock,level);
        else FacilityDetails(stock,levels,level,hq);
        for(int i=0;i<6;i++)
        {
            var id=(Facility)i;
            bool on=id==facility;
            var need=Outpost.Requires(stock,id,out int gate);
            int rank=levels[i];
            if(rank==0 && i>hq){need=Facility.Command;gate=i;}
            float x=-770+i*308;
            Press("Base.Site."+i,"",x,-378,293,112,()=>InspectSite(id),on);
            Type(Outpost.Name(id),x,-358,255,52,32,on?White:Pale,A.Center);
            string hint=rank>0?T("POZ.  ","LV.  ")+rank.ToString("00"):
                !need.HasValue?T("BUDOWA","BUILD"):Outpost.Name(need.Value)+"   "+gate.ToString("00");
            Type(hint,x,-402,247,38,23,rank==0&&!need.HasValue?Gold:on?Aqua:Pale,A.Center,true,2);
        }
    }

    void ConstructionBill(BaseStock stock,int level)
    {
        var site=facility;
        var panel=stage;
        int target=planning?Mathf.Max(1,level):level+1;
        var bill=new Outpost.Bill(site,target);
        bool enough=bill.CanPay(stock);
        Type(T("POZ.  ","LV.  ")+target,442,109,194,35,23,Aqua,A.MidlineLeft,true,3);
        Type(T("MASZ","OWNED"),623,109,141,35,22,Pale,A.MidlineRight);
        Type(T("KOSZT","COST"),748,109,95,35,22,Pale,A.MidlineRight);
        Type(T("BRAK","NEED"),843,109,77,35,22,Pale,A.MidlineRight);
        Bar(612,89,538,2,Trim);
        void Line(int index,string name,long have,int cost,Color32 tone)
        {
            float y=68-index*36;
            Type(name,448,y,205,36,26,tone);
            Type(have.ToString(),623,y,141,36,25,White,A.MidlineRight);
            Type(cost.ToString(),748,y,95,36,26,White,A.MidlineRight);
            Type(have>=cost?"-":(cost-have).ToString(),843,y,77,36,26,have>=cost?Aqua:BaseStock.Colors[5],A.MidlineRight);
        }
        Line(0,T("Kredyty","Credits"),stock.credits,bill.Credits,Gold);
        int grades=0;
        for(int i=0;i<bill.Materials.Length;i++)
            if(bill.Materials[i]>0)
                Line(++grades,RoundChest.GradeName((Grade)i),stock.materials[i],bill.Materials[i],BaseStock.Colors[i]);
        if(grades<6)
            Type(T("Liczą się materiały tej samej rzadkości.","Any material of the listed grade counts."),612,-148,535,36,23,Pale,A.Center);
        Press("Base.Cancel",T("WRÓĆ","BACK"),438,-224,192,87,()=>InspectSite(site),false,false,28);
        if(planning)
        {
            Type(T("Tylko podgląd","Preview only"),715,-224,332,87,27,Gold,A.Center);
            return;
        }
        Press("Base.Confirm",enough?T("POTWIERDŹ","CONFIRM"):T("BRAK ZASOBÓW","INSUFFICIENT"),715,-224,332,87,()=>{
            if(!panel || panel!=stage || !quote || planning || !enough)return;
            quote=false;
            if(Outpost.Upgrade(stock,site,level))progression.SaveOutfit();
            Draw(7);
        },false,enough,29).interactable=enough;
    }

    void FacilityDetails(BaseStock stock,int[] levels,int level,int hq)
    {
        bool maxed=level==Outpost.Limit;
        int next=Mathf.Min(level+1,Outpost.Limit);
        void Row(int index,string label,string value)
        {
            float y=97-index*49;
            Type(label,481,y,269,48,27,Pale,A.MidlineLeft,false);
            Type(value,748,y,263,48,29,White,A.MidlineRight);
        }
        void Action(string text,int target)
        {
            if(level==0 || planning)return;
            Press("Base.Enter",text,611,-105,538,78,()=>{
                guildFromBase=target==8;
                if(target==5)OpenInventory(2);else Draw(target);
            },true,false,28);
        }
        switch(facility)
        {
            case Facility.Command:
                Row(0,T("Obwód murów","Outer walls"),T("Poziom ","Level ")+hq);
                Row(1,T("Limit budynków","Building cap"),hq+"  /  20");
                Row(2,T("Kolejna funkcja","Next facility"),hq<5?Outpost.Name((Facility)(hq+1)):T("Wszystkie dostępne","All unlocked"));
                Row(3,T("Budynki","Buildings"),System.Array.FindAll(levels,v=>v>0).Length+"  /  6");
                if(!planning)Type(T("Centrala nadaje murom kształt i wysokość.","Command sets wall design and height."),612,-111,532,54,24,Aqua,A.Center);
                break;
            case Facility.Warehouse:
                int current=level>0?Outpost.Slots(level):Storage.Capacity(stock);
                Row(0,level==0?T("Plecak","Backpack"):T("Pojemność","Capacity"),current+T(" miejsc"," slots"));
                Row(1,maxed?T("Limit","Limit"):T("Po rozbudowie","After expansion"),Outpost.Slots(next)+(maxed?"":"   (+"+(Outpost.Slots(next)-current)+")"));
                Row(2,T("Na 1 miejsce","Per slot"),T("1 sprzęt lub 50 szt.","1 item or 50 units"));
                if(level==0)Row(3,T("Poziom 20","Level 20"),T("600 miejsc","600 slots"));
                Action(T("PRZEJRZYJ ZAPASY","VIEW STOCK"),5);
                break;
            case Facility.Armory:
                Row(0,T("Broń i pancerze","Weapons & armor"),T("Ulepszanie","Upgrades"));
                Row(1,T("Dodatki","Attachments"),"1  /  3  /  6");
                Row(2,T("Skórki","Skins"),"1  /  4  /  8  /  12  /  16");
                Action(T("OTWÓRZ ZBROJOWNIĘ","OPEN ARMORY"),14);
                break;
            case Facility.Radar:
                Row(0,T("Gildia","Guild"),T("Załóż lub dołącz","Create or join"));
                Row(1,T("Członkowie","Members"),(Mathf.Max(level,1)+3).ToString());
                Row(2,T("Połączenie","Connection"),T("Lokalna sieć Wi-Fi","Local Wi-Fi"));
                Action(T("ŁĄCZNOŚĆ GILDII","GUILD COMMS"),8);
                break;
            case Facility.Technology:
                Row(0,T("Badania na klasę","Research per class"),"6");
                Row(1,T("Rangi badań","Research ranks"),"I  /  II  /  III");
                Row(2,T("Rozwój","Progress"),T("Osobno dla klas","Per class"));
                Action(T("DRZEWKO BADAŃ","RESEARCH TREE"),15);
                break;
            case Facility.Walls:
                var f=new FortStats(hq,Mathf.Max(level,1));
                var n=new FortStats(hq,next);
                string Stat(int a,int b,string suffix="")=>level==0||maxed?a+suffix:a+suffix+"   ›   "+b+suffix;
                Row(0,T("Mur ","Wall ")+hq+"   /   HP",Stat(f.Health,n.Health));
                Row(1,T("Pancerz / obrona","Armor / defense"),Stat(f.Armor,n.Armor)+"   /   "+Stat(f.Defense,n.Defense,"%"));
                Row(2,T("Działa / atak","Guns / attack"),Stat(f.Guns,n.Guns)+"   /   "+Stat(f.Attack,n.Attack));
                if(level>0)
                {
                    Press("Base.Drill",siege?T("ZAKOŃCZ PRÓBĘ","END DRILL"):T("PRÓBA OBRONY","DEFENSE DRILL"),
                        planning?612:474,-104,planning?538:258,80,()=>{siege=!siege;Draw(7);},true,false,27);
                    if(!planning)Press("Base.Raid",T("OBRONA ARES","DEFEND ARES"),750,-104,258,80,OpenDefense,false,true,26);
                }
                else Row(3,T("Projekt","Blueprint"),T("Poziom 1","Level 1"));
                break;
        }
        if(planning)
        {
            if(facility!=Facility.Command || level!=1)
                Press("Base.Forecast",T("KOSZT POZ. ","COST LV. ")+Mathf.Max(1,level),470,-220,250,92,
                    ()=>{quote=true;siege=false;Draw(7);},false,false,25);
            else Type(T("Poziom startowy","Starting level"),470,-220,250,92,25,Aqua,A.Center);
            Press("Base.ExitPlan",T("MOJA BAZA","MY BASE"),751,-220,261,92,()=>{planning=false;InspectSite(facility);},false,true,27);
            return;
        }
        if(maxed){Type(T("MAKSYMALNY POZIOM","MAXIMUM LEVEL"),612,-222,524,78,32,Aqua,A.Center);return;}
        var need=Outpost.Requires(stock,facility,out int gate);
        if((int)facility>hq && level==0){need=Facility.Command;gate=(int)facility;}
        var bill=new Outpost.Bill(facility,next);
        string cost=bill.Total+" MAT.   +   "+bill.Credits+T(" KR."," CR.");
        if(need.HasValue)
        {
            if(level==0)Type(T("Budowa   /   ","Build   /   ")+cost,612,-113,538,44,25,Gold,A.Center);
            Press("Base.Require",T("WYMAGA   /   ","REQUIRES   /   ")+Outpost.Name(need.Value)+"   "+gate,
                612,-220,540,92,()=>InspectSite(need.Value),false,false,29);
            return;
        }
        bool enough=bill.CanPay(stock);
        string order=enough?(level==0?T("BUDUJ","BUILD"):T("ULEPSZ","UPGRADE")):T("KOSZTY","COSTS");
        Press("Base.Upgrade",order+"   /   "+cost,612,-216,540,88,()=>{
            if(!planning){quote=true;siege=false;Draw(7);}
        },!enough,enough,28);
        if(!enough)Type(T("Sprawdź, czego brakuje","View missing supplies"),612,-278,530,37,23,Gold,A.Center);
    }
}
}
