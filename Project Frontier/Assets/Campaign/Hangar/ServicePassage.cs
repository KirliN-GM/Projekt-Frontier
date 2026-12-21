namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;

// One service shortcut per world. The door occupies a gap cut into an
// existing wall. The two sides of the route remain accessible normally.
[DisallowMultipleComponent]
public sealed class ServicePassage : MonoBehaviour
{
    internal const float HalfWidth=1.6f;
    const float High=3.22f;
    static readonly Color32 Steel=new(123,135,145,255), Dark=new(29,40,52,255),
        Amber=new(248,163,36,255), Light=new(248,209,94,32), Mint=new(72,248,213,36);
    static readonly Vector3 Up=Vector3.up;
    static Vector3 P(float x,float y,float z)=>new(x,y,z);
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);

    // Every recovered recorder continues the same story. A player can walk
    // back to a reader to view the transmission again without a second drop.
    static readonly (string pl,string en)[] logs={
        ("Kopalnia nadaje SOS. Od trzech dni nikt tam nie pracuje.",
         "The mine is sending an SOS. Its last shift left three days ago."),
        ("Pompy biją w rytm sygnału. Coś odpowiada spod zapory.",
         "The pumps pulse in time with the signal. Something answers below the dam."),
        ("Przekaźnik powtarza głosy załogi. Odłączcie antenę.",
         "The relay is repeating the crew’s voices. Unplug the antenna."),
        ("Próbki z filtrów poruszają się w stronę głośników.",
         "Samples from the filters move towards the speakers."),
        ("Lód tłumi sygnał. Ukryliśmy ocalałych w kriokomorach.",
         "Ice muffles the signal. We hid the survivors in the cryopods."),
        ("Odlew stygnie, ale w jego wnętrzu coś wciąż rośnie.",
         "The casting is cooling, but something inside it is still growing."),
        ("Czarne skrzynki wysłały ten sam rozkaz. Kurs na Lumen.",
         "The flight recorders all sent the same order. Set course for Lumen."),
        ("Zarodniki nie śpią. Nasłuchują rozkazów z rdzenia.",
         "The spores are awake. They listen for orders from the core."),
        ("To matryca nadała sygnał SOS. Znała nasz kod od początku.",
         "The matrix sent the SOS. It knew our codes all along."),
        ("Ogniwo z wraku zgasiło światła. Ktoś puka od środka garażu.",
         "The salvaged cell killed the lights. Someone is knocking from inside the garage."),
        ("Pomost jest pusty. Kustosz nadal liczy kroki nad oddziałem.",
         "The catwalk is empty. The Curator is still counting footsteps above the ward."),
        ("Na pancerzu każdego drona widnieje numer wytopu z Heliosa. Wytapiacz przetopił nasze kapsuły.",
         "Every drone bears a Helios batch number on its hull. The Smelter melted down our pods."),
        ("Co noc o 03.17 szyldy gasną. Przez te cztery sekundy stado przestaje nas ścigać.",
         "Every night at 03:17 the signs go dark. For those four seconds the pack stops hunting us."),
        ("System podaje zero ocalałych. Słyszę dwanaście uderzeń serca. Podłączyłam czujniki w kapsułach do masztu SOS.",
         "The system reports no survivors. I hear twelve heartbeats. I wired the pod sensors to the SOS mast."),
        ("Na skrzyniach jest nasza pieczęć. Komendant kazał wgrać do działek sygnatury ciężarówek z konwoju.",
         "Our seal is on the crates. The Commandant had the guns programmed to target the convoy trucks.")
    };

    HangarBreakable door;
    Transform locker,rails;
    Mesh gateMesh,boxMesh,pathMesh;
    PlayerHealth hero;
    PlayerProgression pilot;
    RectTransform panel;
    TextMeshProUGUI label;
    Vector3 entry;
    int map,lastLine;
    bool opened,claimed,inside,english,reread;
    float readingUntil;
    int Supply=>map+2;

    internal static void Install(Transform world,Vector3 local)
    {
        var route=world.gameObject.AddComponent<ServicePassage>();
        route.map=MissionTravel.Map;
        route.entry=world.TransformPoint(local);
        var director=FindAnyObjectByType<EnemySpawner>();
        route.hero=director?director.player:FindAnyObjectByType<PlayerHealth>();
        if(route.hero)route.pilot=route.hero.GetComponent<PlayerProgression>();
        route.Build();
    }

    void Build()
    {
        door=FieldHazards.Spawn(entry,HazardKind.Barricade);
        door.name="Breakable / access panel";
        door.transform.position=entry+Up*(High*.5f);
        // Keep the full footprint down to the routing plane on high decks.
        var body=door.GetComponent<BoxCollider>();
        body.size=P(2*HalfWidth,High+entry.y,.78f);
        body.center=-Up*(entry.y*.5f);
        var material=door.GetComponent<MeshRenderer>().sharedMaterial;
        var gate=new ColonyMesh(1800);
        gate.Box(Vector3.zero,P(3.2f,High,.47f),Dark);
        for(int s=-1;s<=1;s+=2)
        {
            gate.Box(P(s*.75f,0,0),P(1.38f,3.04f,.52f),Steel);
            gate.Box(P(s*.75f,0,0),P(1.17f,2.77f,.56f),Dark);
            for(int j=-2;j<=2;j++)
                gate.Box(P(s*.75f,j*.45f,0),P(1.08f,.38f,.58f),Steel);
            gate.Box(P(s*1.52f,0,0),P(.15f,High,.64f),Amber);
            gate.Box(P(0,1.42f*s,0),P(3.12f,.29f,.62f),Dark);
            for(int i=-4;i<=4;i++)
                gate.Box(P(i*.33f,1.42f*s,0),P(.16f,.29f,.64f),Amber,Quaternion.Euler(0,0,-33));
            gate.Box(P(s*.6f,0,0),P(.17f,2.58f,.66f),Amber,Quaternion.Euler(0,0,25*s));
            gate.Box(P(s*1.18f,.87f,0),P(.1f,.58f,.69f),Light);
        }
        gate.Box(Vector3.zero,P(.68f,.68f,.72f),Dark,Quaternion.Euler(0,0,45));
        gate.Box(Vector3.zero,P(.36f,.36f,.76f),Light,Quaternion.Euler(0,0,45));
        gateMesh=gate.Geometry("Breach panel");
        door.GetComponent<MeshFilter>().sharedMesh=gateMesh;

        var deck=new ColonyMesh(400);
        for(int s=-1;s<=1;s+=2)
        {
            deck.Box(P(s*1.35f,.078f,0),P(.13f,.043f,3.32f),Dark);
            deck.Box(P(s*1.35f,.103f,0),P(.057f,.014f,3.26f),Mint);
            for(int i=-1;i<=1;i++)
                deck.Beam(P(s*.43f,.109f,i*.72f-.16f),P(0,.109f,i*.72f+.13f),.10f,.025f,Mint);
        }
        rails=deck.Bake(transform,"Service lane",material);
        rails.position=entry;
        pathMesh=rails.GetComponent<MeshFilter>().sharedMesh;
        rails.gameObject.SetActive(false);

        var chest=new ColonyMesh(640);
        chest.Box(P(0,.31f,0),P(.87f,.62f,.72f),Dark);
        chest.Box(P(0,.59f,0),P(.92f,.23f,.75f),Steel);
        chest.Box(P(0,.48f,0),P(.94f,.065f,.77f),Mint);
        for(int s=-1;s<=1;s+=2)
            chest.Box(P(.31f*s,.38f,0),P(.089f,.75f,.8f),Amber);
        chest.Box(P(0,.83f,0),P(.43f,.23f,.38f),Dark);
        for(int i=-1;i<=1;i++)
            chest.Box(P(0,.83f+i*.064f,0),P(.32f-.056f*i,.026f,.39f),Mint);
        locker=chest.Bake(transform,"Archive / supplies",material);
        locker.position=entry+P(.92f,.04f,1.15f);
        boxMesh=locker.GetComponent<MeshFilter>().sharedMesh;
        locker.gameObject.SetActive(false);
        door.Destroyed+=Unlock;
    }

    void Unlock()
    {
        opened=true;
        rails.gameObject.SetActive(true);
        locker.gameObject.SetActive(true);
    }

    bool Collect(Vector3 feet,PlayerProgression visitor)
    {
        Vector3 p=feet-entry;
        if(!opened || claimed || !visitor || p.z<.12f || p.z>2.7f ||
            Mathf.Abs(p.x)>HalfWidth+.15f || Mathf.Abs(p.y)>1.65f)return false;
        claimed=true;
        visitor.CollectCache(Supply);
        return true;
    }

    void LateUpdate()
    {
        if(!hero || hero.IsDead || Time.timeScale<=0 || MissionTravel.Busy ||
           ShuttleFlight.Active || !FieldJobs.For(hero))
        {
            Hide();
            return;
        }
        Vector3 feet=hero.transform.position-Up;
        Vector3 d=feet-entry;
        float range=d.sqrMagnitude;
        if(!opened)
        {
            if(range<45 && Mathf.Abs(d.x)<3.7f)Show(1);
            else Hide();
            return;
        }
        if(Collect(feet,pilot))
        {
            ScoutMotion.Interact(pilot,transform.position,true);
            readingUntil=Time.time+8;
            HangarSignals.Emit(HangarSignals.Cue.Uplink);
            inside=true;
            Show(3);
        }
        else if(claimed)
        {
            if(range>20)inside=false;
            if(!inside && range<6)
            {
                inside=true;
                readingUntil=Time.time+8;
                reread=true;
            }
            if(Time.time<readingUntil)Show(reread?4:3);
            else Hide();
        }
        else if(range<76)Show(2);
        else Hide();
    }

    void Hide()
    {
        if(panel && panel.gameObject.activeSelf)panel.gameObject.SetActive(false);
    }

    void Show(int line)
    {
        if(!panel)
        {
            var hud=FindAnyObjectByType<PlayerHealthHud>();
            if(!hud)return;
            var safe=hud.transform.Find("HUD Safe Area");
            if(!safe)return;
            var backing=new GameObject("Service log",typeof(RectTransform),typeof(Image)).GetComponent<Image>();
            backing.raycastTarget=false;
            backing.color=new Color32(9,24,36,239);
            panel=backing.rectTransform;
            panel.SetParent(safe,false);
            panel.anchorMin=panel.anchorMax=new Vector2(.48f,.305f);
            label=new GameObject("Transmission",typeof(RectTransform),typeof(TextMeshProUGUI)).GetComponent<TextMeshProUGUI>();
            var r=label.rectTransform;
            r.SetParent(panel,false);
            r.anchorMin=Vector2.zero;r.anchorMax=Vector2.one;r.sizeDelta=new Vector2(-24,-8);
            label.raycastTarget=false;
            label.alignment=TextAlignmentOptions.Center;
            label.enableAutoSizing=true;
            label.fontSizeMin=16;
            label.fontSizeMax=25;
            label.fontStyle=FontStyles.Bold;
        }
        if(!panel.gameObject.activeSelf)panel.gameObject.SetActive(true);
        if(lastLine==line && english==LocalGameSettings.English && !string.IsNullOrEmpty(label.text))return;
        lastLine=line;
        english=LocalGameSettings.English;
        panel.sizeDelta=new Vector2(554,line<3?54:112);
        if(line==1)label.text=T("Ostrzelaj żółtą barykadę","Shoot the yellow barricade");
        else if(line==2)label.text=T("Skrót otwarty. Wejdź po zapasy","Shortcut open. Walk in for supplies");
        else
        {
            var log=logs[map-2];
            string gain=line==3?"   +"+Supply+T(" mat. do skrzyni"," supplies for extraction"):"";
            label.text="<color=#72EFD6>"+MissionTravel.Name(map)+T("   /   Dziennik","   /   Log")+gain+
                "</color>\n"+(english?log.en:log.pl);
        }
    }

    void OnDestroy()
    {
        if(door)door.Destroyed-=Unlock;
        if(panel)Destroy(panel.gameObject);
        if(gateMesh)Destroy(gateMesh);
        if(pathMesh)Destroy(pathMesh);
        if(boxMesh)Destroy(boxMesh);
    }

#if UNITY_EDITOR
    // Last action before a surveyed world unloads. No selected player or save
    // data is modified. Probe the actual divider and cache with a spare pilot.
    internal static void VerifyLive()
    {
        int map=MissionTravel.Map;
        if(map<2)return;
        var route=FindAnyObjectByType<ServicePassage>();
        void Require(bool good,string what)
        {
            if(!good)throw new System.InvalidOperationException($"Passage / {map} / {what}");
        }
        Require(route && route.map==map && route.door && route.pilot && !route.opened,"installation");
        Require(logs.Length==MissionTravel.MapCount-1,"log count");
        Require(!string.IsNullOrEmpty(logs[map-2].pl) && !string.IsNullOrEmpty(logs[map-2].en),"log");
        Require(MissionTravel.Busy && Time.timeScale==0,"paused survey");
        var random=Random.state;
        var isolated=new GameObject("Passage / test pilot");
        isolated.SetActive(false);
        try
        {
            var visitor=PlayerProgression.TestCareer(isolated);
            var pos=route.entry;
            var obstacle=LayerMask.GetMask("ArenaObstacle");
            Physics.SyncTransforms();
            bool Free(Vector3 ground)=>!Physics.CheckCapsule(ground+Up*.52f,ground+Up*1.47f,.49f,
                obstacle,QueryTriggerInteraction.Ignore);
            Require(!Free(pos) && !route.Collect(pos+Vector3.forward,visitor),"initial lock");
            route.door.DamageBy(999);
            Physics.SyncTransforms();
            for(int i=-4;i<=4;i++)Require(Free(pos+Vector3.forward*i*.5f),"blocked lane at "+i);
            Require(route.opened && route.locker.gameObject.activeSelf && route.rails.gameObject.activeSelf,"reveal");
            Require(!route.Collect(pos-Vector3.forward,visitor) && route.Collect(pos+Vector3.forward,visitor) &&
                !route.Collect(pos+Vector3.forward,visitor) && visitor.DropCount==map+2,"once only");
            Debug.Log($"Frontier / Passage / OK / map {map} / door, lane, log, {visitor.DropCount} supplies once");
        }
        finally
        {
            Random.state=random;
            Destroy(isolated);
        }
    }
#endif
}
}
