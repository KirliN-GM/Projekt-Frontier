namespace Frontier.Campaign
{
using System.Collections;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using static UnityEngine.Mathf;

// Only the current planet exists. Every ambush post on it is occupied at
// landing. The queue controls when a sentry begins moving, never spawning.
public sealed class ColonyMission : MonoBehaviour
{
    struct Post
    {
        public EnemyHealth hp;
        public EnemyMovement motor;
        public int sector,kind;
    }
    readonly List<Post> guards=new(136);
    FoeEncounters.Population population;
    EnemySpawner owner;
    PlayerHealth player;
    HangarRoutes routes;
    MissionHud hud;
    Transform checkpoint,fallback;
    NereidaWorld dam;
    StratosWorld relay;
    EdenWorld garden;
    ColonyWorks works;
    FieldJobs jobs;
    EnemyHealth press,final,duel;
    float nextAlert,scanAt;
    int map,lastReached;
    public int Area { get; private set; }
    public bool Won { get; private set; }
    public bool Drained { get; private set; }
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);

    internal void Begin(EnemySpawner director,HangarRoutes nav)
    {
        owner=director; player=owner.player; routes=nav; map=MissionTravel.Map;
        var body=player.GetComponent<PlayerMovement>();
        body.mapLimit=DuneWorld.Origin+ColonyPath.End+5;
        player.transform.SetPositionAndRotation(ColonyPath.Point(6),Quaternion.identity);
        if(body.cameraPivot)body.cameraPivot.rotation=Quaternion.identity;
        var site=new GameObject(MissionTravel.Name(map));
        site.transform.position=Vector3.forward*DuneWorld.Origin;
        var cam=FindAnyObjectByType<HangarCamera>().GetComponent<Camera>();
        if(map==3){dam=site.AddComponent<NereidaWorld>();dam.Build(cam);}
        if(map==4){relay=site.AddComponent<StratosWorld>();relay.Build(cam);}
        if(map==5){garden=site.AddComponent<EdenWorld>();garden.Build(cam);}
        if(map==6 || map==7)site.AddComponent<RiftWorld>().Build(cam,map);
        if(map==8)site.AddComponent<HelixWorld>().Build(cam);
        if(map==9 || map==10)site.AddComponent<CoreWorld>().Build(cam,map);
        if(map==11)site.AddComponent<RusthavenWorld>().Build(cam);
        works=site.AddComponent<ColonyWorks>();
        works.Build(player.transform);
        jobs=site.AddComponent<FieldJobs>();
        jobs.Begin(player,routes,works,cam);
        if(map>=6)site.AddComponent<ColonyHazards>().Build(player,map);
        Physics.SyncTransforms();
        routes.FollowCanyon(6);
        hud=gameObject.AddComponent<MissionHud>();
        checkpoint=player.respawnPoint=new GameObject("Forward checkpoint").transform;
        fallback=player.emergencySpawnPoint=new GameObject("Reserve checkpoint").transform;
        Enter(1);
        int originalPosts=0;
        for(int n=1;n<=ColonyPath.Count;n++)
        {
            if(n==ColonyPath.Count)
            {
                final=Place(n,4,ColonyPath.Point(ColonyPath.Final+25),FoeEncounters.Boss(map),0);
                originalPosts++;
            }
            else if(map==3 && n==5)
            {
                press=Place(5,3,ColonyPath.Point(225),FoeEncounters.PressId,0);
                jobs.FollowPress(press);
                originalPosts++;
            }
            else originalPosts+=Deploy(n);
        }
#if UNITY_EDITOR
        FoeEncounters.CheckDeployment(player.transform,map,originalPosts);
        if(map==11)works.CheckRusthaven();
        if(GantryGuard.HasDecks(map))works.CheckGantries(map);
#endif
        nextAlert=Time.time+.75f;
        Show(6);
    }

    void Enter(int n)
    {
        Area=n;
        if(n<=lastReached)return;
        lastReached=n;
        routes.EnterRoom(2+RoundToInt(3f*(n-1)/(ColonyPath.Count-1)));
        float z=n==1?6:(n-1)*50+2;
        checkpoint.position=ColonyPath.Point(z);
        fallback.position=ColonyPath.Point(z+7);
        if(player.TryGetComponent(out SafeRespawn safe))
        {
            safe.mapLimit=DuneWorld.Origin+ColonyPath.End+5;
            safe.randomHalfExtents=Vector2.zero;
            safe.SetShipCheckpoints(DuneWorld.Origin+z,DuneWorld.Origin+z+12);
        }
    }

    int Deploy(int sector)
    {
        int sign=ColonyPath.Side(sector);
        float z=(sector-1)*50;
        int first=sector==1 ? 0 : (sector+map)%3;
        int layout=(map+sector*3)%5;
        int blockers=LayerMask.GetMask("ArenaObstacle");
        var pads=new List<(Vector3 pos,int type,WatchDuty duty)>(7);
        void Post(int type,float depth,float side,WatchDuty duty)
        {
            var at=ColonyPath.Point(z+depth,side*sign);
            // Validate against the same physical shell that guides the enemy.
            // Small shifts move a post off a crossing or the lip of a bend.
            for(int attempt=0;attempt<11;attempt++)
            {
                Vector3 p=at+Vector3.right*((attempt+1)/2*2.35f*(attempt%2==0?1:-1));
                if(Mathf.Abs(p.x-ColonyPath.Center(z+depth))>ColonyPath.Width(z+depth)-1.4f ||
                    Physics.CheckSphere(p,.88f,blockers,QueryTriggerInteraction.Ignore))continue;
                bool free=true;
                foreach(var pad in pads)
                {
                    var gap=pad.pos-p; gap.y=0;
                    if(gap.sqrMagnitude<2.83f*2.83f){free=false;break;}
                }
                if(!free)continue;
                pads.Add((p,type,duty));
                return;
            }
        }
        // Alternating exposed scouts, cross-traffic and late flankers, with
        // actual blind-side approaches rather than every guard tracking us.
        Post(first,sector==1?16:9+layout,layout==1?8:layout-2,
            layout%2==0?WatchDuty.Unaware:WatchDuty.Patrol);
        Post((first+1)%3,21.8f,layout==0?-9.2f:Mathf.Abs(ColonyPath.Cover(sector,true)),
            layout==3?WatchDuty.RearGuard:WatchDuty.Flank);
        Post((first+2)%3,28.6f,layout==2?-1.5f:layout%2==0?8.2f:-8.3f,
            layout==1?WatchDuty.Unaware:WatchDuty.Patrol);
        Post(first,35.9f,-Mathf.Abs(ColonyPath.Cover(sector,false)),
            layout%2==1?WatchDuty.Lookout:WatchDuty.RearGuard);
        if(sector>1)Post(sector%2,39,layout==2?1:8.6f,layout==0?WatchDuty.Unaware:WatchDuty.Lookout);
        if(sector>2)Post(2,44,-3.2f,layout==1?WatchDuty.Flank:WatchDuty.Lookout);
        if(ColonyPath.Fork(sector))Post(1,29,0,WatchDuty.Unaware);
        pads.Sort((a,b)=>a.pos.z.CompareTo(b.pos.z));
        var extra=new FoeEncounters.ExtraPosts(map,sector,pads.Count);
        foreach(var pad in pads)extra.Reserve(pad.pos);
        for(int i=0;i<pads.Count;i++)
        {
            var pad=pads[i];
            var unit=FoeEncounters.Planet(map,sector,i,pads.Count);
            Vector3 at=pad.pos;
            if(i<2 && GantryGuard.HasBridge(map,sector))
                at=ColonyPath.Point(z+(i==0?20.5f:29.5f),i==0?-1.42f:1.42f)+Vector3.up*GantryGuard.Rise;
            Place(sector,pad.type,at,unit.id,unit.group,pad.duty);
            Reinforce(pad.pos,unit.id,unit.group,i);
        }
        // Keep the unique boss and the hydraulic press as single objectives.
        // Their extra sentries can fight before the doors to each duel.
        if(ColonyPath.Arena(sector+1))
            Reinforce(ColonyPath.Point(z+42),sector+1==ColonyPath.Count?
                FoeEncounters.Boss(map):FoeEncounters.PressId,0,pads.Count);
        return pads.Count;

        void Reinforce(Vector3 at,int id,int group,int index)
        {
            int seed=sector*7+index;
            var pair=FoeEncounters.Partner(map,id,group,seed);
            int kind=FoeCatalog.Units[pair.id].rank;
            Place(sector,kind,extra.Find(at,seed),pair.id,pair.group,
                (seed&1)==0?WatchDuty.Lookout:WatchDuty.Flank);
        }
    }

    EnemyHealth Place(int sector,int kind,Vector3 position,int id,int group,WatchDuty duty=WatchDuty.Alert)
    {
        bool large=kind>=3;
        bool upper=GantryGuard.HasDecks(map) && position.y>4;
        if(!large)id=(population??=new FoeEncounters.Population(map)).Post(id,upper);
        if(!upper)position.y=1+CommandBridge.Surface(position);
        var go=Instantiate(owner.enemyPrefab,position,Quaternion.LookRotation(Vector3.back));
        go.name=$"{MissionTravel.Name(map)}.{sector:00}.{kind}";
        var hp=go.GetComponent<EnemyHealth>();
        var motor=go.GetComponent<EnemyMovement>();
        EnemyRole role=large ? EnemyRole.Titan : id>=19 ?
            (FoeCatalog.Units[id].rank==0?EnemyRole.Drone:EnemyRole.Warden) : kind==0 ? EnemyRole.Skitter :
            kind==1 ? EnemyRole.Stalker : map==3 ? EnemyRole.Seeker : EnemyRole.Borer;
        motor.target=player.transform;
        motor.playerHealth=player;
        motor.Configure(role);
        if(!large)motor.PostGuard(duty,Vector3.forward,guards.Count+map);
        var agent=FoeAgent.Bind(go,player.transform,id,map,true,group);
        if(upper)go.AddComponent<GantryGuard>();
        if(kind==3)agent.Promote();
        motor.SetAlert(false);
        guards.Add(new Post{hp=hp,motor=motor,sector=sector,kind=kind});
        hp.Died+=Defeat;
        return hp;
    }

    internal void Tick()
    {
        if (Won || player.IsDead || ShuttleFlight.Active)return;
        float z=player.transform.position.z-DuneWorld.Origin;
        routes.FollowCanyon(z);
        int sector=Clamp(1+FloorToInt(z/50),1,ColonyPath.Count);
        if(Area!=sector) Enter(sector);
        if(Time.time>=scanAt)
        {
            scanAt=Time.time+.16f;
            Approach(z);
        }
        Show(z);
    }

    void Show(float z)
    {
        int target=map==3 && !Drained?200:ColonyPath.Final;
        hud.Show(duel ? (duel==press?5:ColonyPath.Count) : Area,owner.DefeatedEnemies,
            jobs && !jobs.Open?CeilToInt(jobs.Range):Max(0,CeilToInt(target-z)),false,duel,false);
        if(map>=4)hud.Guidance(jobs,duel);
    }

    void Approach(float z)
    {
        if(duel)
        {
            // Retreat and respawn cannot leave a boss striking across sectors.
            float boundary=duel==press?200:ColonyPath.Final;
            var guard=duel.GetComponent<EnemyMovement>();
            if(z>=boundary-5 && guard.enabled && !guard.agent.Returning)return;
            if(guard.enabled)guard.SetAlert(false);
            duel=null;
        }
        if(map==3 && !Drained && z>=200)duel=press;
        else if(z>=ColonyPath.Final && (map!=3 || Drained) && (!jobs || jobs.Open))duel=final;
        if(duel)
        {
            var guard=duel.GetComponent<EnemyMovement>();
            float range=duel==press?29f:41f;
            if(guard.agent.Returning || (duel.transform.position-player.transform.position).sqrMagnitude>range*range)
            {
                duel=null;
                return;
            }
            foreach(var p in guards)if(p.motor.enabled)p.motor.SetAlert(false);
            guard.SetAlert(true);
            return;
        }
        bool wet=map==3 && NereidaWorld.IsWet(player.transform.position);
        int alert=0;
        float best=float.PositiveInfinity;
        EnemyMovement next=null,squad=null;
        foreach(var post in guards)
        {
            if(post.kind>=3 || post.motor.agent.Returning) continue;
            var gap=post.motor.transform.position-player.transform.position;
            float sq=gap.sqrMagnitude;
            if(post.motor.enabled)
            {
                if(post.motor.agent.Group>0)squad=post.motor;
                alert++;
                continue;
            }
            if(map==3 && !Drained && post.sector>5) continue;
            if(sq>28*28)continue;
            bool hit=post.motor.agent.Wounded;
            float proximity=post.kind==0 && wet ? 22 : post.kind==2?17:15;
            if(jobs && jobs.Defending)proximity=30;
            bool alarm=jobs && jobs.Defending || post.kind==0 && wet;
            if(!hit && (alarm?sq>proximity*proximity:gap.z < -11 || !post.motor.Detect(gap,proximity)))continue;
            float score=sq-(hit?1200:0);
            if(score<best){best=score;next=post.motor;}
        }
        if(Time.time<nextAlert || !FoeEncounters.Alert(next,squad,alert,Min(routes.DroneLimit,owner.maxEnemies)))return;
        nextAlert=Time.time+Lerp(1.38f,.76f,routes.Difficulty);
    }

    void Defeat(EnemyHealth fallen)
    {
        fallen.Died-=Defeat;
        guards.RemoveAll(p=>p.hp==fallen);
        if(Won)return;
        owner.CountDefeat(fallen);
        nextAlert=Max(nextAlert,Time.time+.45f);
        if(fallen==press)
        {
            duel=null;
            Drained=true;
            dam.Drain();
            jobs.PressDown();
            return;
        }
        if(fallen!=final)return;
        Won=true;
        hud.Cinematic=true;
        if(jobs)jobs.EndJobs();
        foreach(var p in guards)if(p.motor.enabled)p.motor.SetAlert(false);
        player.GetComponent<PlayerMovement>().enabled=false;
        player.GetComponent<PlayerRotation>().enabled=false;
        player.GetComponentInChildren<WeaponShooting>().enabled=false;
        PlayerProgression.FinishMission(player,owner.DefeatedEnemies,map>=4 && jobs.Helped ? 5 : 0,()=>
        {
            if(relay)relay.Restore();
            if(garden)StartCoroutine(Restoration());
            else ShuttleFlight.Extract(player);
        });
    }

    IEnumerator Restoration()
    {
        var oldHUD=new List<Canvas>();
        foreach(var c in FindObjectsByType<Canvas>(FindObjectsSortMode.None))
            if(c.isRootCanvas && c.enabled && c.sortingOrder<26000){oldHUD.Add(c);c.enabled=false;}
        yield return new WaitForSeconds(1.2f);
        int choice=0;
        var root=new GameObject("Colony restoration",typeof(RectTransform),typeof(Canvas),typeof(CanvasScaler),typeof(GraphicRaycaster));
        var canvas=root.GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;canvas.sortingOrder=26000;
        var scale=root.GetComponent<CanvasScaler>();
        scale.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scale.referenceResolution=new Vector2(1920,1080);scale.matchWidthOrHeight=.5f;
        var shade=root.AddComponent<Image>();shade.color=new Color32(2,14,26,169);
        var title=Caption(root.transform,T("Odbuduj kolonię","Restore the colony"),55,149);
        var line=Caption(root.transform,T("Który moduł przywrócić jako pierwszy?","Which module should be restored first?"),34,72);
        var water=Key("Eden.Greenhouse",T("Szklarnia","Greenhouse"),-224,1,new Color32(119,240,172,255));
        var machine=Key("Eden.Workshop",T("Warsztat","Workshop"),224,2,new Color32(135,217,255,255));
        Time.timeScale=0;
        while(choice==0)yield return null;
        Time.timeScale=1;
        bool plants=choice==1;
        if(!Application.isEditor)
        {
            PlayerPrefs.SetInt("Frontier_Eden_Module",choice);
            PlayerPrefs.Save();
        }
        garden.Restore(plants);
        HangarSignals.Emit(HangarSignals.Cue.Uplink);
        shade.color=Color.clear;
        water.SetActive(false);machine.SetActive(false);
        line.gameObject.SetActive(false);
        title.text=plants ? T("Nawadnianie uruchomione","Irrigation online"):T("Łazik gotowy","Rover online");
        title.rectTransform.anchoredPosition=new Vector2(0,314);
        var rig=FindAnyObjectByType<HangarCamera>();
        var old=rig.transform.position; var aim=rig.transform.rotation;
        rig.enabled=false;
        var from=ColonyPath.Point(267,-8)+Vector3.up*5;
        var target=ColonyPath.Point(289,plants?0:12)+Vector3.up*(plants?4:.3f);
        for(float t=0;t<4.4f;t+=Time.deltaTime)
        {
            Vector3 eye=from+Vector3.forward*(t*2.15f);
            rig.transform.SetPositionAndRotation(eye,Quaternion.LookRotation(target-eye));
            yield return null;
        }
        rig.transform.SetPositionAndRotation(old,aim);rig.enabled=true;
        Destroy(root);
        foreach(var c in oldHUD)if(c)c.enabled=true;
        ShuttleFlight.Extract(player);

        TextMeshProUGUI Caption(Transform parent,string message,float size,float y)
        {
            var label=new GameObject("Message",typeof(RectTransform)).AddComponent<TextMeshProUGUI>();
            label.transform.SetParent(parent,false);label.text=message;label.alignment=TextAlignmentOptions.Center;
            label.fontSize=size;label.raycastTarget=false;
            label.rectTransform.sizeDelta=new Vector2(970,82);
            label.rectTransform.anchoredPosition=new Vector2(0,y);
            return label;
        }
        GameObject Key(string id,string label,float x,int result,Color32 tint)
        {
            var obj=new GameObject(id,typeof(RectTransform),typeof(Image),typeof(Button));
            var face=obj.GetComponent<Image>();
            face.transform.SetParent(root.transform,false);
            face.rectTransform.sizeDelta=new Vector2(416,124);
            face.rectTransform.anchoredPosition=new Vector2(x,-66);
            face.color=tint;
            var button=obj.GetComponent<Button>();button.targetGraphic=face;
            button.onClick.AddListener(()=>choice=result);
            Caption(obj.transform,label,39,0).color=new Color32(8,28,41,255);
            return obj;
        }
    }
}
}
