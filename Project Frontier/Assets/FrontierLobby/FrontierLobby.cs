namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    FrontierRole preview;
    int accountTab;
    internal static string RoleName(FrontierRole r) => r switch {
        FrontierRole.Assault=>T("Szturmowiec","Assault"),
        FrontierRole.Medic=>T("Medyk","Medic"),
        FrontierRole.Technician=>T("Technik","Technician"),
        FrontierRole.Heavy=>T("Tytan","Titan"),
        _=>T("Zwiadowca","Scout")
    };
    static string SkillNote(FrontierRole r) => r switch {
        FrontierRole.Assault=>T("Ruch szybszy o 35%, obrażenia mniejsze o 25%.","35% more speed and 25% less damage taken."),
        FrontierRole.Medic=>T("W polu odzyskujesz 6% zdrowia na sekundę.","Restore 6% health per second within the field."),
        FrontierRole.Technician=>T("Dron pochłania połowę obrażeń.","The drone absorbs half of incoming damage."),
        FrontierRole.Heavy=>T("Ogień ×3, przebicie i 60% ochrony.","Triple fire rate, piercing and 60% protection."),
        _=>T("Wrogowie tracą cel i przerywają ostrzał.","Enemies lose sight of you and stop firing.")
    };

    internal static void OpenCampaign(int resumeMap=0)
    {
        Boot();
        returnDestination=Mathf.Clamp(resumeMap,0,MissionTravel.MapCount);
        MissionTravel.ResetDestination();
        Time.timeScale=1f;
        UnityEngine.SceneManagement.SceneManager.LoadScene("Mapa_2_Hangar");
    }

    void Header()
    {
        if(tab>0){
            Press("Deck.Back","",-861,375,112,96,()=>Draw(tab==11?1:tab==12 || tab==14 || tab==15 || (tab==8 && guildFromBase)?7:0));
            Mark(S.Back,-861,375,55,55,White);
        }
        float logo=tab==0?-721:-604;
        Mark(S.Orbit,logo-79,383,251,73,White);
        var title=Type("FRONTIER",logo+21,376,380,70,53,White,A.MidlineLeft,true,16);
        title.fontStyle=TMPro.FontStyles.Bold|TMPro.FontStyles.Italic;
        title.rectTransform.localScale=new Vector3(1.09f,.86f,1);
        var stock=progression?progression.Stock:null;
        if(stock!=null)
        {
            // Leave the pilot's face clear on the illustrated home screen.
            bool compact=tab==0 && (HeavyPilot.Selected || HeavyPilot.Role==FrontierRole.Scout);
            float mid=compact?179:36, step=compact?164:257;
            Press("Deck.Wallet","",mid,375,3*step+15,94,()=>OpenInventory(2));
            void Counter(float x,string label,long value,Color32 tint)
            {
                Type(label,x,397,step-15,35,22,Pale,A.Center,true,compact?1:3);
                Type(value.ToString("N0"),x,357,step-15,45,33,tint,A.Center,true);
            }
            Counter(mid-step,T("MATERIAŁY","MATERIALS"),stock.TotalMaterials,White);
            Counter(mid,T("KREDYTY","CREDITS"),stock.credits,Gold);
            Counter(mid+step,"PREMIUM",stock.premium,Aqua);
            Bar(mid-.5f*step,375,2,57,Trim);Bar(mid+.5f*step,375,2,57,Trim);
        }
        Press("Deck.Profile","",692,375,444,94,()=>Account(0));
        PilotArt.Draw(Node("Pilot portrait",522,375,77,77),PilotArt.Selected);
        string nick=PlayerPrefs.GetString(NickKey,"");
        var active=HeavyPilot.Role;
        Type(nick.Length>0?nick:T("Pilot","Pilot"),734,402,310,38,27,White,A.MidlineLeft,true,1).richText=false;
        Type(RoleName(active).ToUpperInvariant(),683,372,208,32,22,Aqua,A.MidlineLeft,true,1);
        Type(T("POZ. ","LV. ")+Level,837,372,108,32,22,White,A.MidlineRight);
        Bar(736,345,314,6,new Color32(85,109,127,255));
        if(XP>0)Bar(579+157*XP,345,314*XP,6,Aqua);
    }
    void Nav()
    {
        string[] labels={T("KLASY","CLASSES"),T("MAPY","MAPS"),T("UZBROJENIE","ARSENAL"),T("USTAWIENIA","SETTINGS")};
        S[] icons={S.Pilot,S.World,S.Spark,S.Gear};
        for(int i=0;i<4;i++){
            int next=i+1;float x=-690+i*460;
            bool select=tab==next || (tab==11 && next==1);
            Press("Deck."+next,"",x,-377,452,124,()=>Draw(next),select);
            var col=select?Aqua:White;
            Mark(icons[i],x-(i<2?103:139),-376,53,53,col);
            Type(labels[i],x+34,-377,311,58,33,col,A.Center,true,2.1f);
            if(select)Bar(x,-434,324,6,Aqua);
        }
    }

    void Home()
    {
        var role=HeavyPilot.Role;
        bool studio=role!=FrontierRole.Scout && role!=FrontierRole.Heavy;
        if(studio)
        {
            Mark(S.Panel,-34,1,674,597,Ink,Trim);
            PilotPreview.Show(Node("Operator",-34,19,651,536),role);
        }
        Mark(S.Fade,-783,0,878,636,new Color32(2,10,19,227),Faint);
        string[] links={T("Profil","Profile"),T("Ekwipunek","Inventory"),T("Magazyn","Storage"),
            T("Baza","Base"),T("Skrzynka","Inbox"),T("Gildia","Guild"),T("Sklep","Shop"),T("Wydarzenia","Events"),T("Bestiariusz","Bestiary")};
        S[] icons={S.Pilot,S.Case,S.Crate,S.Base,S.Mail,S.Shield,S.Tag,S.Calendar,S.Spark};
        UnityEngine.Events.UnityAction[] actions={ ()=>Account(0),()=>OpenInventory(4),()=>OpenInventory(2),
            ()=>Draw(7),()=>Account(1),()=>{guildFromBase=false;Draw(8);},()=>Draw(9),()=>Account(2),()=>Draw(10) };
        for(int i=0;i<links.Length;i++)
        {
            float y=268-i*67;
            Press("Home."+i,"",-694,y,438,61,actions[i]);
            Mark(icons[i],-859,y,40,40,i==1?Gold:Aqua);
            Type(links[i],-672,y,279,55,32,White,A.MidlineLeft,true,1);
            int mail=i==4?UnreadMailCount():0;
            if(mail>0)Type(mail.ToString(),-517,y,63,45,30,Gold,A.Center);
            else Mark(S.Forward,-516,y,28,28,Pale);
        }

        Press("Home.Class","",-34,-251,505,88,()=>Draw(1));
        Type(RoleName(role).ToUpperInvariant(),-51,-251,378,61,34,Aqua,A.Center,true,3);
        Mark(S.Forward,172,-251,36,36,White);

        Mark(S.Panel,629,72,566,449,Ink,Trim);
        Paint("planetAtlas",focusMap-1,629,186,550,207);
        Mark(S.Shade,629,149,552,144,Shadow,Faint);
        Type((launching?T("CEL LOTU","DESTINATION"):T("TRWA MISJA","CURRENT MISSION"))+"    /    "+focusMap.ToString("00"),625,113,480,46,25,Aqua,A.MidlineLeft,true,4);
        Type(MissionTravel.Name(focusMap).ToUpperInvariant(),629,46,490,82,57,White,A.MidlineLeft,true,2);
        Type(MissionTravel.Description(focusMap),629,-17,490,53,30,Pale,A.MidlineLeft,false);
        Bar(629,-55,490,1.8f,Trim);
        if(launching){
            Press("Home.Destination","",629,-99,517,74,()=>Draw(2));
            Type(T("Zmień mapę","Change map"),620,-99,457,48,29,White);
            Mark(S.Forward,850,-99,33,33,Aqua);
        }
        else{
            Press("Home.Restart",T("OD NOWA","RESTART"),498,-99,249,74,()=>{selectedMap=MissionTravel.Map;Confirm();},false,false,24);
            Press("Home.Leave",T("OPUŚĆ MISJĘ","LEAVE MISSION"),760,-99,249,74,ConfirmLeave,false,false,24);
        }
        Press("Deck.Play","",629,-233,566,122,Resume,false,true);
        Type(launching?T("ROZPOCZNIJ","PLAY"):T("KONTYNUUJ","RESUME"),603,-233,426,82,42,Shadow,A.Center,true,2);
        Mark(S.Forward,842,-233,47,47,Shadow);
    }
    void ConfirmLeave()
    {
        var shade=Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,192));shade.raycastTarget=true;
        Mark(S.Panel,0,0,1100,480,Ink,Trim);
        Type(T("Opuścić misję?","Leave this mission?"),0,119,981,91,57,White,A.Center);
        Type(T("Utracisz niezapisany postęp tej misji.","Unsaved progress in the current mission will be lost."),0,17,970,70,31,Pale,A.Center,false);
        Press("Leave.Back",T("WRÓĆ","BACK"),-245,-115,440,103,()=>Draw(0));
        Press("Leave.Confirm",T("OPUŚĆ","LEAVE"),245,-115,440,103,()=>{Close(); OpenCampaign();},false,true);
    }
    void Pilot()
    {
        for(int i=0;i<5;i++){
            var role=(FrontierRole)i;
            bool chosen=role==preview;
            float y=238-119*i;
            Press("Pilot."+role,"",-698,y,427,106,()=>{preview=role;Draw(1);},chosen);
            Type((i+1).ToString("00"),-860,y,65,56,28,chosen?Aqua:Pale,A.Center);
            Type(RoleName(role).ToUpperInvariant(),-660,y+17,302,49,29,chosen?Aqua:White,A.MidlineLeft,true,1);
            int level=progression.LevelFor(role);
            float progress=progression.IsMaxFor(role)?1f:Mathf.Clamp01(progression.ExperienceFor(role)/(float)Mathf.Max(1,progression.ThresholdFor(role)));
            Type(T("POZ. ","LV. ")+level,-750,y-23,121,34,22,Pale);
            Bar(-610,y-23,181,6,Trim);
            if(progress>0)Bar(-700.5f+90.5f*progress,y-23,181*progress,6,chosen?Aqua:White);
            if(role==HeavyPilot.Role)Bar(-898,y,7,70,Gold);
        }
        Mark(S.Panel,-141,0,632,589,Ink,Trim);
        PilotPreview.Show(Node("Class model",-141,48,618,474),preview);
        TalentButton();
        Mark(S.Panel,559,0,711,589,Glass,Trim);
        var stat=HeavyPilot.Spec(preview);
        var bag=progression.Gear;
        int bit=1<<(int)preview;
        var weapon=bag.items.Find(g=>(g.mainMask&bit)!=0 && bag.RequiredLevel(g)<=progression.LevelFor(preview) && GearLibrary.CanWield(preview,bag.library.Find(g.id)?.category));
        string name=weapon?.id??GearLibrary.Starter(preview);
        Type(RoleName(preview).ToUpperInvariant(),555,232,630,74,50,White,A.MidlineLeft,true,1);
        string score=progression.IsMaxFor(preview)?T("MAKS.","MAX"):progression.ExperienceFor(preview)+" / "+progression.ThresholdFor(preview)+" EXP";
        Type(T("Poziom ","Level ")+progression.LevelFor(preview)+"     /     "+score,555,171,630,49,28,Aqua);

        string[] labels={T("BAZOWE HP","BASE HP"),T("PANCERZ","ARMOR"),T("RUCH","SPEED")};
        string[] values={stat.hp+" HP",stat.armor+"%",stat.speed+"%"};
        for(int i=0;i<3;i++)
        {
            float x=346+i*213;
            Type(labels[i],x,110,191,37,22,Pale,A.Center,true,1);
            Type(values[i],x,68,191,51,34,Aqua,A.Center);
            if(i<2)Bar(x+106,88,2,62,Trim);
        }
        Bar(559,25,633,2,Trim);
        Type(stat.Name,442,-16,405,54,33,Gold);
        Type(stat.duration+" s   /   "+stat.cooldown+" s",765,-16,207,52,27,White,A.MidlineRight);
        Type(SkillNote(preview),555,-66,630,47,27,Pale,A.MidlineLeft,false);
        Type(LootRules.WeaponName(GearLibrary.Specialty(preview)),439,-107,398,39,26,Aqua);
        Type(LootRules.WeaponLabel(name),767,-107,208,39,25,White,A.MidlineRight);
        Type(T("Rodzaj pancerza","Armor type"),439,-146,398,36,24,Pale);
        Type(LootRules.ArmorName(GearLibrary.ArmorClass(preview)),767,-146,208,36,25,White,A.MidlineRight);
        bool same=HeavyPilot.Role==preview;
        bool blocked=!same && (HeavyPilot.Charging || !scout || scout.IsDead);
        Press("Pilot.Active",blocked?T("POCZEKAJ","WAIT"):same?T("WYBRANO","SELECTED"):T("WYBIERZ","SELECT"),559,-218,631,95,
            ()=>{if(blocked)return;HeavyPilot.Choose(preview,scout);kit=0;Draw(0);},same,!blocked&&!same).interactable=!blocked;
    }

    void Account(int section){accountTab=section;Draw(6);}
    void AccountPage()
    {
        string[] pages={T("Profil","Profile"),T("Skrzynka","Inbox"),T("Wydarzenia i alerty","Events & alerts"),
            T("Aktualizacje","Updates"),T("Prywatność","Privacy"),T("Wsparcie","Support"),T("Wyjdź z gry","Exit game")};
        for(int i=0;i<pages.Length;i++)
        {
            int id=i;
            Press("Account."+id,pages[i],-689,249-i*83,442,74,()=>{if(id==6)ExitGame();else Account(id);},i==accountTab,false,29);
        }
        Mark(S.Panel,235,0,1350,589,Ink,Trim);
        page=Node("Account content",235,0,650,310);
        page.localScale=Vector3.one*1.78f;
        switch(accountTab){
            case 0:Profile();break;case 1:Inbox();break;case 2:Notifications();break;
            case 3:Updates();break;case 4:Privacy();break;case 5:Support();break;
        }
    }
    void Services()
    {
        Mark(S.Panel,0,0,1140,469,Ink,Trim);
        Mark(S.Tag,0,135,81,81,Aqua);
        Type(T("SKLEP","SHOP"),0,30,955,88,58,White,A.Center,true,4);
        Type(T("Sklep jest w przygotowaniu.","The shop is in development."),0,-46,928,67,32,Pale,A.Center,false);
        Press("Service.Back",T("WRÓĆ","BACK"),0,-151,412,82,()=>Draw(0));
    }
}
}
