using UnityEngine;
using UnityEngine.UI;
using TMPro;

public sealed partial class SoloMenu
{
    public void OpenLobbyPage(int tab)
    {
        Open();
        overlay.SetAsLastSibling();
        var resume=menuContent.Find(T("Wróć do gry","Resume"));
        if(resume) resume.GetComponentInChildren<TextMeshProUGUI>().text=T("Wróć do menu","Back to menu");
        if(tab==1) GearPage(progression.Gear.active);
        if(tab==2) Storage();
        if(tab==3) Profile();
        if(tab==4) Inbox();
    }
}

public sealed partial class SoloRound
{
    const string Hangar="Mapa_2_Hangar";
    string mission=Hangar;
    ScoutMotion rig;
    Mesh original;
    Material uniform;
    SoloMenu settings;
    RectTransform lobbySafe,info;
    bool english;
    readonly Color32 cyan=new(95,234,217,255), ink=new(9,22,32,237), slate=new(27,48,62,243), gold=new(255,182,72,255);

    void PrepareOperator()
    {
        var p=progression.transform;
        rig=p.GetComponentInChildren<ScoutMotion>();
        if(!rig)
        {
            var model=Instantiate(Resources.Load<GameObject>("FrontierRig"),p,false);
            model.transform.localPosition=Vector3.zero;
            model.transform.localRotation=Quaternion.identity;
            model.transform.localScale=Vector3.one;
            rig=model.GetComponent<ScoutMotion>();
            rig.health=spawner.player;
            rig.movement=p.GetComponent<PlayerMovement>();
            rig.action=p.GetComponentInChildren<WeaponShooting>();
            foreach(var r in p.Find("Visual").GetComponentsInChildren<Renderer>(true))r.enabled=false;
            model.SetActive(true);
        }
        var skin=rig.GetComponent<SkinnedMeshRenderer>();
        original=skin.sharedMesh;
        uniform=skin.sharedMaterial;
        Dress();
    }

    void Dress()
    {
        var role=progression.Gear.role;
        var skin=rig.GetComponent<SkinnedMeshRenderer>();
        skin.sharedMesh=role==FrontierRole.Scout?original:Resources.Load<Mesh>(role.ToString());
        skin.sharedMaterial=role==FrontierRole.Scout?uniform:Resources.Load<Material>(role.ToString());
        skin.localBounds=new Bounds(Vector3.zero,Vector3.one*4.8f);
    }

    void Choose(int direction)
    {
        var bag=progression.Gear;
        string key="Frontier_Equipped_";
        PlayerPrefs.SetString(key+bag.role,JsonUtility.ToJson(bag.Current));
        bag.role=(FrontierRole)(((int)bag.role+direction+4)%4);
        progression.LoadSelectedClass();
        string id=GearLibrary.Starter(bag.role);
        GearCopy chosen=null;
        if(PlayerPrefs.HasKey(key+bag.role)){
            var saved=JsonUtility.FromJson<GearCopy>(PlayerPrefs.GetString(key+bag.role));
            chosen=bag.items.Find(g=>g.id==saved.id && g.grade==saved.grade && g.stars==saved.stars && bag.library.Find(g.id).level<=progression.Level);
        }
        chosen??=bag.items.Find(g=>g.id==id && g.grade==Grade.Common)??bag.Add(id,Grade.Common);
        bag.active=bag.items.IndexOf(chosen);
        bag.Save();
        Dress();
        rig.action.ApplyGear();
        LayoutLobby();
    }

    void BuildLobby()
    {
        settings=FindFirstObjectByType<SoloMenu>();
        var icon=settings.gameObject.AddComponent<CanvasGroup>();
        icon.alpha=0;icon.blocksRaycasts=false;icon.interactable=false;
        rig.movement.enabled=false;
        var rotation=progression.GetComponent<PlayerRotation>();
        if(rotation) rotation.enabled=false;
        foreach(Transform child in transform)
            if(!settings.transform.IsChildOf(child)) child.gameObject.SetActive(false);
        var camera=Camera.main;
        var follow=camera.GetComponent<HangarCamera>();
        if(follow) follow.enabled=false;
        var old=camera.GetComponent<CameraFollow>();
        if(old) old.enabled=false;
        var player=progression.transform;
        player.SetPositionAndRotation(new Vector3(0,1,18),Quaternion.Euler(0,164,0));
        camera.orthographic=false;
        camera.fieldOfView=43.5f;
        camera.nearClipPlane=.07f;
        camera.transform.SetPositionAndRotation(player.position+new Vector3(0,.27f,-4.58f),Quaternion.Euler(2.85f,0,0));
        foreach(var source in FindObjectsByType<Light>(FindObjectsSortMode.None))
            if(source.type==LightType.Directional) source.intensity*=.64f;
        var key=new GameObject("Lobby key").AddComponent<Light>();
        key.transform.position=player.position+new Vector3(-1.3f,1.3f,-1.7f);
        key.type=LightType.Point;key.range=5;key.intensity=2.5f;
        key.color=new Color(1,.86f,.73f);
        var rim=new GameObject("Lobby rim").AddComponent<Light>();
        rim.transform.position=player.position+new Vector3(.9f,.8f,1);
        rim.type=LightType.Point;rim.range=3;rim.intensity=4;rim.color=new Color(.27f,.84f,1);
        lobbySafe=Box("Flight deck",transform);
        Plate(lobbySafe,new Color32(5,14,23,12),true);
        LayoutLobby();
        UpdateLobby();
    }

    void UpdateLobby()
    {
        if(!lobbySafe || Screen.width==0 || Screen.height==0)return;
        var area=Screen.safeArea;
        lobbySafe.anchorMin=new Vector2(area.xMin/Screen.width,area.yMin/Screen.height);
        lobbySafe.anchorMax=new Vector2(area.xMax/Screen.width,area.yMax/Screen.height);
        float scale=Mathf.Min(lobbySafe.rect.width/1152,lobbySafe.rect.height/648);
        basePanel.localScale=Vector3.one*scale;
        float coverage=scale*648/Mathf.Max(1,((RectTransform)transform).rect.height);
        Camera.main.fieldOfView=2*Mathf.Rad2Deg*Mathf.Atan(.322f/Mathf.Max(.3f,coverage));
        if(english!=LocalGameSettings.English)LayoutLobby();
        rig.transform.localRotation=Quaternion.Euler(0,Mathf.Sin(Time.time*.55f)*10,0);
    }

    RectTransform Tile(RectTransform parent,string name,float x,float y,float w,float h,Color color)
    {
        var rect=Box(name,parent);
        rect.anchoredPosition=new Vector2(x,y);
        rect.sizeDelta=new Vector2(w,h);
        Plate(rect,color,true);
        return rect;
    }

    TextMeshProUGUI Caption(RectTransform p,string value,float y,float size,Color tint,bool bold=false)
    {
        var l=Label(p,value,size,y,size+12);
        l.color=tint;
        l.enableAutoSizing=true;l.fontSizeMax=size;l.fontSizeMin=12;
        if(bold)l.fontStyle=FontStyles.Bold;
        return l;
    }

    void Link(RectTransform p,string name,float x,float y,float w,float h,UnityEngine.Events.UnityAction click,bool primary=false)
    {
        var r=Tile(p,name,x,y,w,h,primary?gold:slate);
        var button=r.gameObject.AddComponent<Button>();
        button.targetGraphic=r.GetComponent<Image>();
        button.onClick.AddListener(click);
        Caption(r,name,0,primary?23:19,primary?ink:Color.white,true);
    }

    void LayoutLobby()
    {
        english=LocalGameSettings.English;
        if(basePanel){basePanel.gameObject.SetActive(false);Destroy(basePanel.gameObject);}
        basePanel=Box("Base",lobbySafe);
        basePanel.sizeDelta=new Vector2(1152,648);
        var top=Tile(basePanel,"Status",0,277,1118,72,ink);
        Tile(top,"Line",0,-36,1118,2,cyan);
        var portrait=Box("Pilot portrait",top);
        portrait.sizeDelta=new Vector2(56,56);
        portrait.anchoredPosition=new Vector2(-518,0);
        PilotArt.Draw(portrait,PilotArt.Selected);
        var logo=Box("Brand",top);logo.sizeDelta=new Vector2(202,58);logo.anchoredPosition=new Vector2(-382,0);
        Caption(logo,"P R O J E C T",15,13,cyan,true);
        Caption(logo,"FRONTIER",-9,30,Color.white,true);
        var stats=Box("Career",top);stats.sizeDelta=new Vector2(350,58);stats.anchoredPosition=new Vector2(-94,0);
        string xp=progression.IsMaxLevel?"MAX":progression.Experience+" / "+progression.ExperienceToNextLevel+" EXP";
        Caption(stats,T("POZ. ","LV. ")+progression.Level+"     "+xp,8,18,Color.white,true);
        Tile(stats,"Track",0,-14,295,5,slate);
        float fill=progression.IsMaxLevel?1:Mathf.Clamp01((float)progression.Experience/progression.ExperienceToNextLevel);
        Tile(stats,"Progress",147.5f*(fill-1),-14,295*fill,5,cyan);
        var stock=progression.Stock;
        var wallet=Box("Wallet",top);wallet.sizeDelta=new Vector2(270,50);wallet.anchoredPosition=new Vector2(226,0);
        Caption(wallet,T("Kredyty ","Credits ")+stock.credits+"    /    Premium "+stock.premium,0,18,gold,true);
        Link(top,T("Ustawienia","Settings"),462,0,170,50,()=>settings.OpenLobbyPage(0));
        var left=Tile(basePanel,"Operations",-420,-23,274,480,ink);
        Caption(left,T("CENTRUM DOWODZENIA","COMMAND DECK"),205,17,cyan,true);
        string[] labels={T("Profil","Profile"),T("Ekwipunek","Inventory"),T("Magazyn","Storage"),T("Baza","Base"),T("Skrzynka","Inbox"),T("Gildia","Guild"),T("Sklep","Shop"),T("Wydarzenia","Events")};
        int[] tabs={3,1,2,-1,4,-2,-3,-4};
        for(int i=0;i<tabs.Length;i++){
            int n=i;
            Link(left,labels[i],0,151-53*i,244,46,()=>{
                if(tabs[n]>=0) settings.OpenLobbyPage(tabs[n]);
                else Notice(labels[n],tabs[n]==-1?T("Materiały w bazie: ","Base materials: ")+progression.Materials+
                    T("\nRozbudowa bazy będzie dostępna później.","\nConstruction is coming later."):T("Funkcja w przygotowaniu.","Coming soon."));
            });
        }
        var right=Tile(basePanel,"Mission",405,-102,303,394,ink);
        Caption(right,T("WYBÓR MISJI","MISSION SELECT"),161,18,cyan,true);
        Tile(right,"Divider",0,133,259,2,slate);
        Caption(right,T("LOKALIZACJA","LOCATION"),102,14,new Color32(172,195,209,255),true);
        Link(right,mission==Hangar?T("Hangar   >","Hangar   >"):T("Posterunek   >","Outpost   >"),0,57,263,55,()=>{
            mission=mission==Hangar?"Mapa_1":Hangar;LayoutLobby();
        });
        Caption(right,T("TRYB","MODE"),5,14,new Color32(172,195,209,255),true);
        Link(right,"PvE   /   Solo",0,-39,263,51,()=>Notice(T("Tryb rozgrywki","Game mode"),T("PvE solo jest aktywne.\nPvP i kooperacja wymagają trybu online.","Solo PvE is active.\nPvP and co-op require online play.")));
        Caption(right,T("3 MIN   /   3 ODRODZENIA","3 MIN   /   3 RESPAWNS"),-91,15,cyan);
        Link(right,T($"Rozpocznij rundę {RoundNumber}",$"Start Round {RoundNumber}"),0,-145,263,67,RestartRound,true);
        var spec=ClassPower.Specs[(int)progression.Gear.role];
        var details=Tile(basePanel,"Class profile",405,168,303,122,ink);
        Caption(details,spec.Name,29,21,cyan,true);
        Caption(details,$"HP {Mathf.RoundToInt(spec.hp*Mathf.Pow(1.02f,progression.Level-1))}   /   "+T("Pancerz ","Armor ")+spec.armor+"%",0,17,Color.white);
        Caption(details,T("Szybkość ","Speed ")+spec.speed+"%   /   "+spec.duration+" s",-29,16,Color.white);
        var classes=Tile(basePanel,"Operator",0,-263,442,90,ink);
        Link(classes,"<",-181,0,58,66,()=>Choose(-1));
        Link(classes,">",181,0,58,66,()=>Choose(1));
        string[] names={T("ZWIADOWCA","SCOUT"),T("SZTURMOWIEC","ASSAULT"),T("MEDYK","MEDIC"),T("TECHNIK","TECHNICIAN")};
        Caption(classes,names[(int)progression.Gear.role],12,25,Color.white,true);
        Caption(classes,T("KLASA","CLASS")+"    0"+(1+(int)progression.Gear.role)+"   /   04",-19,15,cyan,true);
    }

    void Notice(string title,string message)
    {
        info=Tile(basePanel,"Notice",0,0,1152,648,new Color32(0,9,16,207));
        var panel=Tile(info,"Details",0,0,565,282,ink);
        Caption(panel,title,91,28,cyan,true);
        Label(panel,message,21,15,105);
        Link(panel,T("Wróć","Back"),0,-83,198,51,()=>Destroy(info.gameObject));
    }
}