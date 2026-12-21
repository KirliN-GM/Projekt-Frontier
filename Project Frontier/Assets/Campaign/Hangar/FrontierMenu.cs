namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;
using TMPro;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    static bool shown;
    // The base is a page of the launch deck. A fresh scene clears enemies and
    // mission-only buffs, keeping the already committed chest and class XP.
    static int returnDestination;
    static readonly Color32 Ink=new(5,16,29,235), Glass=new(7,22,34,218), White=new(246,250,255,255),
        Pale=new(191,216,229,255), Trim=new(136,194,221,108), Aqua=new(96,249,234,255),
        Gold=new(255,195,82,255), Faint=new(8,20,34,2), Shadow=new(2,10,19,250);
    RectTransform deckRoot,stage;
    RawImage back,art;
    int tab,selectedMap,prefs,kit,focusMap,quality;
    static string EquipmentArt => HeavyPilot.Selected?"heavyKit":"kitArt";
    bool launching;
    PlayerHealth scout;
    float savedAt;
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot(){shown=false;returnDestination=0;}

    public static bool Launch(PlayerHealth player)
    {
        if(shown || MissionTravel.Busy)return false;
        shown=true;
        var menu=FindAnyObjectByType<SoloMenu>();
        if(!menu)return false;
        menu.scout=player;menu.launching=true;menu.Open();
        return true;
    }

    void Resume()
    {
        bool debut=launching;
        launching=false;
        Close();
        if(!debut)return;
        if(focusMap!=MissionTravel.Map)MissionTravel.StartMap(focusMap);
        else ShuttleFlight.Arrive(scout);
    }

    int Level=>progression?progression.Level:1;
    float XP=>!progression?0:progression.IsMaxLevel?1:progression.Experience/(float)progression.ExperienceToNextLevel;
    void StartDeck()
    {
        if(!scout)scout=FindAnyObjectByType<PlayerHealth>();
        if(!progression && scout)progression=scout.GetComponent<PlayerProgression>();
        focusMap=launching && !Application.isEditor ? Mathf.Clamp(PlayerPrefs.GetInt("Frontier_LastLanding",1),1,MissionTravel.MapCount):MissionTravel.Map;
        bool homecoming=launching && returnDestination>0;
        if(homecoming)
        {
            focusMap=returnDestination;
            returnDestination=0;
        }
        selectedMap=focusMap;prefs=0;kit=0;quality=FrontierQuality.Level;
        back=Box("Flight deck",overlay).gameObject.AddComponent<RawImage>();
        back.transform.SetAsFirstSibling();Stretch(back.rectTransform);
        back.texture=Resources.Load<Texture2D>("menuArt");back.raycastTarget=false;
        deckRoot=Box("Frontier",safeRoot);
        deckRoot.sizeDelta=new Vector2(1880,904);
        Draw(homecoming?7:0);
        FitDeck();
    }
    void FitDeck()
    {
        if(savedAt>0 && savedAt<Time.unscaledTime){savedAt=0;if(tab==4 && deckRoot.gameObject.activeSelf){Draw(4);return;}}
        Rect safe=Screen.safeArea;
        float w=safe.width*920f/Screen.height;
        float h=safe.height*920f/Screen.height;
        float scale=Mathf.Min(w/1880,h/904);
        deckRoot.localScale=new Vector3(scale,scale,1);
        // Keep the entire height of the scout on ultrawide phones and avoid the camera cutout.
        float ratio=Screen.width/(float)Screen.height;
        float uvWidth=Mathf.Min(1,ratio/2.1f);
        if(tab==0 || tab==1)
            back.uvRect=Crop(Tile(0,5),ratio,2);
        else back.uvRect=new Rect(.5f-.5f*uvWidth,.012f,uvWidth,.988f);
        if(art)art.uvRect=Crop(MapTile(selectedMap),ratio,2);
    }

    static Texture2D MapArt(int map)=>map==16?Resources.Load<Texture2D>("RedArsenal"):map==15?Resources.Load<Texture2D>("PolarStation"):map==14?Resources.Load<Texture2D>("NeonArcade"):map==13?FerrumPreview.Texture:map==12?HeliosPreview.Texture:map==11?RusthavenPreview.Texture:Resources.Load<Texture2D>("planetAtlas");
    static Rect MapTile(int map)=>map>=11?new Rect(0,0,1,1):Tile(map-1,5);
    static Rect Tile(int k,int rows=2)
    {
        const float gap=.0025f;
        return new Rect(k%2*.5f+gap,1-(k/2+1f)/rows+gap,.5f-2*gap,1f/rows-2*gap);
    }
    static Rect Crop(Rect tile,float aspect,float natural)
    {
        if(aspect<natural){float cut=tile.width*(1-aspect/natural);tile.x+=cut*.5f;tile.width-=cut;}
        else{float cut=tile.height*(1-natural/aspect);tile.y+=cut*.5f;tile.height-=cut;}
        return tile;
    }

    RectTransform Node(string id,float x,float y,float w,float h,Transform parent=null)
    {
        var r=Box(id,parent?parent:stage);
        r.anchoredPosition=new Vector2(x,y);r.sizeDelta=new Vector2(w,h);
        return r;
    }
    OrbitGraphic Mark(S s,float x,float y,float w,float h,Color32 col,Color32 line=default,string id="Detail")
    {
        var graphic=Node(id,x,y,w,h).gameObject.AddComponent<OrbitGraphic>();
        graphic.shape=s;graphic.color=col;graphic.edge=line;graphic.raycastTarget=false;
        return graphic;
    }
    void Bar(float x,float y,float w,float h,Color32 color) => Plate(Node("Line",x,y,w,h),color,false);
    RawImage Paint(string resource,int index,float x,float y,float w,float h,bool fit=true)
    {
        var pic=Node(resource,x,y,w,h).gameObject.AddComponent<RawImage>();
        bool maps=resource=="planetAtlas";
        pic.texture=maps?MapArt(index+1):Resources.Load<Texture2D>(resource);
        var tile=maps?MapTile(index+1):Tile(index);
        pic.uvRect=fit?Crop(tile,w/h,maps?2:1):tile;
        pic.raycastTarget=false;return pic;
    }
    TextMeshProUGUI Type(string text,float x,float y,float width,float height,float size,
        Color32 color,A align=A.MidlineLeft,bool bold=true,float spacing=0)
    {
        var label=Node("Type",x,y,width,height).gameObject.AddComponent<TextMeshProUGUI>();
        label.raycastTarget=false;label.enableAutoSizing=true;
        label.textWrappingMode=TextWrappingModes.NoWrap;
        label.fontSizeMax=size;label.fontSizeMin=size*.56f;
        label.fontSize=size;label.fontStyle=bold?FontStyles.Bold:FontStyles.Normal;
        label.characterSpacing=spacing;label.alignment=align;label.color=color;label.text=text;
        return label;
    }
    Button Press(string id,string name,float x,float y,float w,float h,UnityEngine.Events.UnityAction run,
        bool selected=false,bool primary=false,float font=32)
    {
        var fill=primary?Gold:selected?new Color32(9,65,75,238):Glass;
        var line=primary?new Color32(255,234,166,255):selected?Aqua:Trim;
        var face=Mark(primary?S.Play:S.Panel,x,y,w,h,fill,line,id);
        face.raycastTarget=true;
        var b=face.gameObject.AddComponent<Button>();
        b.navigation=new Navigation{mode=Navigation.Mode.None};b.targetGraphic=face;
        b.onClick.AddListener(()=>{
            if(!LocalGameSettings.EffectsMuted)HangarSignals.Flight(HangarSignals.Cue.Uplink);
            run();
        });
        if(name.Length>0)Type(name,x,y,w-34,h*.86f,font,primary?Shadow:selected?Aqua:White,A.Center,true,2);
        return b;
    }
    void Draw(int next)
    {
        if(!deckRoot)return;
        if(next==1 && tab!=1 && tab!=11){preview=HeavyPilot.Role;ResetRack();}
        if(next==7 && tab!=7)ChooseFacility(tab);
        if(next!=7)ClearSurvey();
        page=null;
        tab=next;
        back.texture=Resources.Load<Texture2D>(HeavyPilot.Selected?"heavyArt":"menuArt");
        if(stage){stage.gameObject.SetActive(false);Destroy(stage.gameObject);}
        if(art){art.gameObject.SetActive(false);Destroy(art.gameObject);art=null;}
        stage=Box("Page "+tab,deckRoot);stage.sizeDelta=deckRoot.sizeDelta;
        bool clean=tab==0 || tab==1;
        if(clean)
        {
            back.texture=Resources.Load<Texture2D>("planetAtlas");
            back.uvRect=Crop(Tile(0,5),Screen.width/(float)Screen.height,2);
        }
        back.color=tab>=3 || clean?new Color(.23f,.31f,.39f):Color.white;
        if(tab==2){
            art=Box("Destination",overlay).gameObject.AddComponent<RawImage>();Stretch(art.rectTransform);
            art.transform.SetSiblingIndex(1);
            art.texture=MapArt(selectedMap);art.raycastTarget=false;
            Mark(S.Fade,-480,0,1800,1500,Shadow,Faint);
            Mark(S.Shade,0,-391,3200,615,Shadow,Faint);
        }
        Mark(S.Shade,0,443,3200,362,Faint,Shadow);
        Mark(S.Shade,0,-430,3200,354,Shadow,Faint);
        if(tab==7){ColonyPage();FitDeck();return;}
        if(tab==13){RangePage();FitDeck();return;}
        Header();
        switch(tab){
            case 0:Home();break;case 1:Pilot();break;case 2:Destinations();break;
            case 3:Equipment();break;case 4:Preferences();break;case 5:Inventory();break;
            case 6:AccountPage();break;case 8:GuildPage();break;case 9:Services();break;
            case 14:ArmoryPage();break;case 15:ResearchPage();break;
            case 10:Bestiary();break;case 11:TalentTree();break;case 12:KestrelHangar();break;
        }
        Nav();FitDeck();
    }

    void Destinations()
    {
        int begin=selectedMap>10?11:selectedMap>5?6:1;
        int count=begin==11?MissionTravel.MapCount-10:5;
        float step=500f/count;
        for(int k=0;k<count;k++){
            int id=begin+k;
            float y=302f-(k+.5f)*step;
            bool sel=id==selectedMap;
            string name=MissionTravel.Name(id).ToUpperInvariant();
            Press($"{id:00}   {name}","",-601,y,616,step-8,()=>{selectedMap=id;Draw(2);},sel);
            Paint("planetAtlas",id-1,-804,y,187,Mathf.Min(78,step-16));
            Type($"{id:00}",-645,y,80,54,30,sel?Aqua:Pale,A.Center);
            Type(name,-449,y,290,60,35,White,A.MidlineLeft,true,1);
        }
        Press("Maps.First","01  –  05",-812,-250,194,84,()=>{selectedMap=1;Draw(2);},begin==1);
        Press("Maps.Next","06  –  10",-601,-250,194,84,()=>{selectedMap=6;Draw(2);},begin==6);
        Press("Maps.Last",$"11  –  {MissionTravel.MapCount:00}",-390,-250,194,84,()=>{selectedMap=11;Draw(2);},begin==11);
        Mark(S.Fade,516,61,1200,535,Faint,new Color32(4,15,24,243));
        string map=MissionTravel.Name(selectedMap).ToUpperInvariant();
        Type(map,461,181,852,107,90,White,A.MidlineRight,true,3);
        Type(MissionTravel.Description(selectedMap).ToUpperInvariant(),500,103,766,48,31,White,A.MidlineRight,true,2);
        int n=ColonyPath.SectorCount(selectedMap);
        Type(CampaignRules.Indoor(selectedMap)?T("ROBOTY 80%    STWORY 20%","ROBOTS 80%    CREATURES 20%"):T("STWORY 70%    ROBOTY 30%","CREATURES 70%    ROBOTS 30%"),458,264,850,42,28,Aqua,A.MidlineRight,true,3);
        string info=T("Sektory","Sectors")+"  "+n+"    /    "+ColonyPath.BossName(selectedMap);
        Type(info,445,55,878,40,29,White,A.MidlineRight);

        // A live quote for the two contracts, independent of the pilot's gear.
        Mark(S.Panel,322,-56,1155,144,Ink,Trim,"Map.Contracts");
        Bar(322,-56,1103,2,Trim);
        void Order(bool side,float y)
        {
            Color32 tint=side?Gold:Aqua;
            Bar(-231,y,5,39,tint);
            Type(side?T("POBOCZNE","SIDE"):T("GŁÓWNE","MAIN"),-119,y,179,42,25,tint,A.MidlineLeft,true,1);
            Type(MissionContracts.Title(selectedMap,side),306,y,645,48,31,White);
            Type(MissionContracts.Prize(selectedMap,side),752,y,237,42,27,tint,A.MidlineRight);
        }
        Order(false,-21);
        Order(true,-91);
        // Show only the tiers this pilot can actually roll at the current level.
        Grade limit=LootRules.MaxGrade(selectedMap,Level);
        Grade mapLimit=LootRules.MaxGrade(selectedMap,int.MaxValue);
        string available="";
        for(int i=0;i<=(int)limit;i++)
            if(LootRules.Allowed((Grade)i,selectedMap,Level))
                available+=(available.Length==0?"":", ")+RoundChest.GradeName((Grade)i);
        string caption=T("RZADKOŚĆ SPRZĘTU","GEAR RARITY");
        if(limit<mapLimit)
        {
            Grade next=(Grade)((int)limit+1);
            caption+="   /   "+RoundChest.GradeName(next)+T(" od poz. "," at lv. ")+LootRules.MinimumLevel(next);
        }
        Mark(S.Panel,78,-210,665,118,Ink,Trim);
        Type(caption,78,-187,618,44,23,Pale,A.Center);
        Type(available,78,-233,618,50,27,BaseStock.Colors[(int)limit],A.Center);
        Press("Map.Start",T("ROZPOCZNIJ","START"),675,-210,449,118,()=>{if(launching)BeginMap();else Confirm();},false,true,40);
    }
    void BeginMap()
    {
        if(launching && selectedMap==MissionTravel.Map){focusMap=selectedMap;Resume();return;}
        bool protect=false;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        protect=scout && scout.TestImmortal;
#endif
        launching=false;Close();MissionTravel.StartMap(selectedMap,false,protect);
    }
    void Confirm()
    {
        var bg=Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,192));bg.raycastTarget=true;
        Mark(S.Panel,0,0,1100,526,Ink,Trim);
        Type(MissionTravel.Name(selectedMap).ToUpperInvariant(),0,154,926,89,61,White,A.Center);
        Type(T("Rozpocząć misję od początku?","Start this mission from the beginning?"),0,50,960,78,40,White,A.Center);
        Type(T("Utracisz niezapisany postęp tej misji.","Unsaved progress in the current mission will be lost."),0,-20,975,63,29,Pale,A.Center,false);
        Press("Map.Cancel",T("WRÓĆ","BACK"),-244,-147,436,108,()=>Draw(2));
        Press("Map.Confirm",T("ROZPOCZNIJ","START"),244,-147,436,108,BeginMap,false,true);
    }
    void Equipment()
    {
        string[] names={"AURORA",T("FALA","WAVE"),T("KULA","ORB")};
        string[] role={T("OGIEŃ AUTOMATYCZNY","AUTOMATIC FIRE"),T("ODRZUT I OBRAŻENIA","PUSH AND DAMAGE"),T("WYBUCH OBSZAROWY","AREA BLAST")};
        string[] details={T("Rozpoczyna ostrzał po namierzeniu celu.","Fires when an enemy is in your sights."),
            T("Zasięg 22 m    /    60 obrażeń    /    8 s","Range 22 m    /    60 damage    /    8 s"),
            T("Eksploduje przy trafieniu. Odnowienie 18 s.","Explodes on impact. Recharges in 18 s.")};
        if(HeavyPilot.Selected){
            names=new[]{"CYKLON",T("TARAN","RAM"),T("NOCNA ZMIANA","NIGHT SHIFT")};
            role=new[]{T("BROŃ CIĘŻKA","HEAVY WEAPONS"),T("SZARŻA BARKIEM","SHOULDER CHARGE"),T("PRZECIĄŻENIE","OVERDRIVE")};
            details=new[]{T("Automatyczny ostrzał po namierzeniu celu.","Fires rapid bursts on target lock."),
                T($"10 m    /    {HeavyPilot.Power*PilotTalents.Rush:0.#} obrażeń    /    odrzut    /    8 s",$"10 m    /    {HeavyPilot.Power*PilotTalents.Rush:0.#} damage    /    knockback    /    8 s"),
                T("6 s    /    ogień +50%    /    przebicie    /    ochrona 60%","6 s    /    fire rate +50%    /    pierce    /    60% protection")};
        }
        names[0]=LootRules.WeaponLabel(progression.Gear.Current.id).ToUpperInvariant();
        details[0]=T("Broń główna   /   Zmień ją w ekwipunku","Primary weapon   /   Change in inventory");
        role[0]=LootRules.WeaponName(progression.Gear.Definition.category).ToUpperInvariant();
        Mark(S.Panel,-456,0,908,568,Ink,Trim);
        if(kit!=0 || !GearThumbnail.Draw(Node("Arsenal.Gun",-456,-12,796,290),progression.Gear.Definition))
            Paint(EquipmentArt,kit,-456,-7,886,541);
        if(kit==0)Press("Arsenal.Gear",T("EKWIPUNEK","INVENTORY"),-456,-139,342,59,()=>OpenInventory(4),true,false,23);
        Mark(S.Shade,-456,168,888,218,Faint,Shadow);
        Mark(S.Shade,-456,-206,888,137,Shadow,Faint);
        Type(names[kit],-448,218,822,86,66,White,A.MidlineLeft,true,3);
        Mark(S.Panel,-650,151,459,53,new Color32(2,15,28,232));
        Type(role[kit],-646,151,417,41,23,Aqua,A.MidlineLeft,true,4);
        Type(details[kit],-456,-228,840,58,30,White,A.Center);
        for(int i=1;i<=2;i++){
            int current=kit==i?0:i;
            float x=237+455*(i-1);
            Press("Kit."+current,"",x,0,421,568,()=>{kit=current;Draw(3);});
            if(current!=0 || !GearThumbnail.Draw(Node("Arsenal.Gun",x,71,381,215),progression.Gear.Definition))
                Paint(EquipmentArt,current,x,71,408,411);
            Mark(S.Shade,x,-76,408,123,Ink,Faint);
            Type(names[current],x,-140,384,74,45,White,A.Center,true,3);
            Bar(x,-187,276,2,Trim);
            string wait=current==1?WeaponShooting.WaveCooldown+" s":current==2?WeaponShooting.OrbCooldown+" s":T("Podstawowa","Primary");
            Type(wait,x,-226,350,55,35,current==2?new Color32(219,181,255,255):Aqua,A.Center);
        }
    }

    void Preferences()
    {
        string[] sections={T("GRAFIKA","GRAPHICS"),T("STEROWANIE","CONTROLS"),T("DŹWIĘK","AUDIO"),T("JĘZYK","LANGUAGE"),T("KONTO I POMOC","ACCOUNT & HELP")};
        for(int i=0;i<sections.Length;i++){
            int k=i;
            Press("Options."+i,"",-673,236-i*114,466,102,()=>{if(k==4){Account(0);return;}if(k==1)tuningLook=false;prefs=k;Draw(4);},prefs==k);
            Type(sections[i],-663,236-i*114,406,67,32,i==prefs?Aqua:White);
            if(i==prefs)Bar(-900,236-i*114,8,90,Aqua);
        }
        Mark(S.Panel,256,7,1300,564,Glass,Trim);
        string OnOff(bool on)=>on?T("WŁ.","ON"):T("WYŁ.","OFF");
        void Option(string id,string name,string value,float y,System.Action<int> adjust){
            Type(name,-28,y,624,66,36,White);
            Press(id+".Down","",385,y,121,103,()=>{adjust(-1);Draw(4);});
            Mark(S.Back,385,y,53,53,Pale);
            Type(value,596,y,286,85,31,Aqua,A.Center);
            Press(id+".Up","",803,y,121,103,()=>{adjust(1);Draw(4);});
            Mark(S.Forward,803,y,53,53,Pale);
        }
        if(prefs==0){
            Paint("planetAtlas",1,256,73,1274,410);
            Mark(S.Shade,256,-52,1274,164,Shadow,Faint);
            Type(T("JAKOŚĆ GRAFIKI","GRAPHICS QUALITY"),40,-53,748,53,31,White,A.MidlineLeft,true,4);
            Type(FrontierQuality.Summary(quality),40,-100,748,40,25,Aqua,A.MidlineLeft,false);
            bool monitor=FieldMonitor.Enabled;
            Press("Quality.Meter",T("POMIAR FPS","FPS METER")+"   "+(monitor?T("WŁ.","ON"):T("WYŁ.","OFF")),
                655,-74,381,84,()=>{FieldMonitor.Toggle(scout);Draw(4);},monitor,false,26);
            for(int i=0;i<FrontierQuality.Count;i++){
                int level=i;
                Press("Quality."+i,FrontierQuality.Name(i).ToUpperInvariant(),-232+i*226,-201,214,103,
                    ()=>{quality=level;savedAt=0;Draw(4);},quality==i,false,29);
            }
            Press("Quality.Apply",savedAt>Time.unscaledTime?T("ZAPISANO","SAVED"):T("ZASTOSUJ","APPLY"),717,-201,297,103,
                ()=>{FrontierQuality.Select(quality);savedAt=Time.unscaledTime+1.4f;Draw(4);},false,true);
        } else if(prefs==1){
            ControlOptions();
        } else if(prefs==2){
            Option("Volume",T("Głośność ogólna","Master volume"),LocalGameSettings.Volume+"%",186,d=>{
                LocalGameSettings.Set("Volume",Mathf.Clamp(LocalGameSettings.Volume+10*d,0,100));LocalGameSettings.ApplyVolume();});
            Option("Music",T("Muzyka","Music"),OnOff(!LocalGameSettings.MusicMuted),65,
                d=>LocalGameSettings.Set("MusicMuted",LocalGameSettings.MusicMuted?0:1));
            Option("Sfx",T("Efekty","Effects"),OnOff(!LocalGameSettings.EffectsMuted),-56,
                d=>LocalGameSettings.Set("EffectsMuted",LocalGameSettings.EffectsMuted?0:1));
            Option("Pilot.Voices",T("Dialogi klas","Class dialogue"),OnOff(!LocalGameSettings.VoicesMuted),-177,
                d=>LocalGameSettings.Set("VoicesMuted",LocalGameSettings.VoicesMuted?0:1));
        } else {
            Type(T("JĘZYK GRY","GAME LANGUAGE"),251,122,1070,87,48,White,A.Center,true,4);
            for(int i=0;i<2;i++){
                int lang=i;
                Press("Language."+i,lang==0?"POLSKI":"ENGLISH",-32+572*i,-55,517,132,
                    ()=>{LocalGameSettings.Set("English",lang);ApplyLanguage();Draw(4);},LocalGameSettings.English==(i==1),false,39);
            }
        }
    }
}
}
