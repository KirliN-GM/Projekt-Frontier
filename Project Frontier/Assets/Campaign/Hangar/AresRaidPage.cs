namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    bool raidOpen;

    void OpenDefense()
    {
        if(planning || raidOpen || Outpost.Level(progression.Stock,Facility.Walls)<1)return;
        raidOpen=true;
        siege=quote=panoramic=false;
        facility=Facility.Walls;
        Draw(7);
    }

    void DefensePage(AresRaid battle,int[] levels)
    {
        var panel=stage;
        var fort=battle.Fort;
        var view=Node("Base.View",-267,67,1310,620).gameObject.AddComponent<RawImage>();
        view.raycastTarget=false;
        var camera=view.gameObject.AddComponent<ColonyViewport>();
        var bearing=new AresOrbit();
        bearing.Place(new Vector3(-1,0,-1).normalized*33.5f,8.6f,45,46);
        camera.Build(view,levels,bearing,null,Facility.Walls,null);
        Mark(S.Panel,665,15,510,728,Glass,Trim);
        Type("ARES   /   "+T("NALOT ","RAID ")+battle.Number,-684,416,461,56,40,White,A.MidlineLeft,true,3);
        var phase=Type("",-251,417,360,54,33,Gold,A.Center,true,3);
        var integrity=Type("",155,417,453,54,32,Aqua,A.MidlineRight);
        Type(T("FORTYFIKACJE","FORTIFICATIONS")+"   /   "+battle.Walls,661,323,450,58,32,White,A.Center,true,3);
        Type(T("Pancerz  ","Armor  ")+fort.Armor+T("    Obrona  ","    Defense  ")+fort.Defense+"%",661,251,446,46,27,Pale,A.Center);
        Type(T("Działa  ","Guns  ")+fort.Guns+T("    Atak  ","    Attack  ")+fort.Attack,661,205,446,46,27,Pale,A.Center);
        bool started=false;
        bool Active()=>panel && panel==stage && raidOpen && !planning && !battle.Finished;
        void Leave()
        {
            if(!panel || panel!=stage)return;
            raidOpen=false;
            InspectSite(Facility.Walls);
        }
        Press("Base.RaidExit",T("WRÓĆ DO BAZY","RETURN TO BASE"),665,418,494,71,Leave,false,false,27);
        var laneNames=new[]{T("LEWA","LEFT"),T("ŚRODEK","CENTRE"),T("PRAWA","RIGHT")};
        var lanes=new Button[3];
        var captions=new TMP_Text[3];
        var moves=new Button[3];
        var abilities=new TMP_Text[3];

        System.Action update=null;
        for(int i=0;i<3;i++)
        {
            int lane=i;
            float x=-267+(i-1)*385;
            lanes[i]=Press("Base.Target."+i,"",x,-306,363,94,()=>{
                if(Active() && started && battle.Focus(lane))update();
            },true);
            captions[i]=Type("",x,-306,329,75,27,White,A.Center);
        }
        void Ability(int i,string title,string hint,System.Func<bool> trigger)
        {
            float y=91-i*155;
            moves[i]=Press("Base.Ability."+i,"",665,y,454,129,()=>{
                if(Active() && started && trigger())update();
            },true);
            abilities[i]=Type(title,665,y+20,414,53,30,Aqua,A.Center);
            Type(hint,665,y-27,415,41,22,Pale,A.Center);
        }
        string boost=T("SZYBKI OGIEŃ","RAPID FIRE");
        string shield=T("TARCZA","SHIELD");
        var repair=T("NAPRAWA","REPAIR");
        Ability(0,boost,T("Podwójna szybkostrzelność na 4 s","Double fire rate for 4 s"),battle.Overdrive);
        Ability(1,shield,T("Blokada trafień na 2,5 s","Block incoming fire for 2.5 s"),battle.Protect);
        Ability(2,repair,T("Jednorazowo odnów 25% HP muru","Restore 25% wall HP once"),battle.Repair);

        string prize="+"+battle.Credits+T(" KR    +"," CR    +")+battle.Materials+T(" MAT."," MAT.");
        var footer=Type("",0,-404,1790,64,28,Gold,A.Center);
        var banner=Mark(S.Panel,-267,69,1171,374,Ink,Trim,"Base.Briefing");
        var title=Type(T("OCHRONA BRAMY","GATE DEFENSE"),-267,183,1061,64,48,Aqua,A.Center,true,4);
        var help=Type(T("Wskaż cel działom. Osłoń mur przed ostrzałem.","Choose a target for your guns. Shield the wall before impact."),
            -267,105,1090,48,30,White,A.Center);
        var tip=Type(T("Wycofanie lub wyłom kończy obronę bez nagrody.","Withdraw or lose the wall and the raid ends without a reward."),
            -267,54,1080,44,26,Pale,A.Center);
        var start=Press("Base.RaidStart","",-267,-42,525,93,()=>{
            if(!panel || stage!=panel || !raidOpen || planning)return;
            if(battle.Finished){Draw(7);return;}
            if(started)return;
            started=true;
            camera.Defend(battle,update);
            update();
        },false,true);
        var startLabel=Type("",-267,-42,482,78,32,Shadow,A.Center);

        var briefing=new Component[]{banner,title,help,tip,start,startLabel};
        void Show()
        {
            if(!panel || stage!=panel || !raidOpen || planning)return;
            if(battle.Won && !battle.Paid && battle.Settle(progression.Gear))
                progression.SaveOutfit();
            bool playing=started && !battle.Finished;
            bool live=playing && battle.Fighting;
            foreach(var element in briefing)
                if(element.gameObject.activeSelf==playing)element.gameObject.SetActive(!playing);
            phase.text=T("FALA   ","WAVE   ")+battle.Wave+" / "+AresRaid.Waves;
            integrity.text=T("MUR    ","WALL    ")+battle.Health+" / "+fort.Health+" HP";
            integrity.color=battle.Health<fort.Health*.3f?BaseStock.Colors[5]:battle.Guarded?Gold:Aqua;
            for(int i=0;i<3;i++)
            {
                var target=battle.Front[i];
                bool enemy=target.Life>0;
                bool focus=battle.Target==i;
                lanes[i].interactable=live && enemy;
                captions[i].color=enemy?(focus?Gold:White):Trim;
                captions[i].text=(focus?T("CEL   ","AIM   "):"")+laneNames[i]+"   /   "+
                    (enemy?Mathf.CeilToInt(100f*target.Life/target.MaxLife)+"%":T("CZYSTO","CLEAR"));
            }
            void Timed(int index,string name,int wait,int active)
            {
                bool on=wait>active;
                int left=Mathf.CeilToInt((on?wait-active:wait)*AresRaid.Delta);
                moves[index].interactable=live && wait==0;
                abilities[index].text=name+(left==0?"":(on?"   •   ":"   /   ")+left+" s");
                abilities[index].color=on?Gold:wait>0?Pale:Aqua;
            }
            Timed(0,boost,battle.Boost,140);
            Timed(1,shield,battle.Shield,150);
            moves[2].interactable=playing && !battle.RepairUsed && battle.Health<fort.Health;
            abilities[2].text=repair+(battle.RepairUsed?"   /   0":"   /   1");
            abilities[2].color=battle.RepairUsed?Pale:Aqua;
            footer.text=battle.Paid?T("DODANO   ","ADDED   ")+prize:
                battle.Finished?T("Brak nagrody. Budynki pozostają nienaruszone.","No reward. Buildings are intact."):
                battle.Rest>0?T("Następna fala za ","Next wave in ")+Mathf.CeilToInt(battle.Rest*AresRaid.Delta)+" s":
                T("ZA OBRONĘ   ","DEFENSE REWARD   ")+prize+"      /      "+
                T("Zniszczono   ","Destroyed   ")+battle.Destroyed+" / 9";
            startLabel.text=battle.Won?T("KOLEJNY NALOT","NEXT RAID"):
                battle.Finished?T("SPRÓBUJ PONOWNIE","RETRY"):T("ROZPOCZNIJ OBRONĘ","START DEFENSE");
            if(!battle.Finished)return;
            title.text=battle.Won?T("OBRONA UDANA","DEFENSE HELD"):T("WYŁOM W MURZE","WALL BREACHED");
            title.color=battle.Won?Aqua:BaseStock.Colors[5];
            help.text=battle.Paid?prize:T("Nagrody nie przyznano","No reward issued");
            tip.text=battle.Paid?BaseStock.Name(0)+" +"+battle.Scrap+"    "+BaseStock.Name(1)+" +"+battle.Alloys+
                (battle.Circuits>0?"    "+BaseStock.Name(2)+" +"+battle.Circuits:""):
                T("Wzmocnij fortyfikacje lub zmień moment aktywacji tarczy.","Upgrade your walls or change shield timing.");
        }
        update=Show;
        Show();
    }
}
}
