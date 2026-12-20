namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

// A patrol has a place on the trail rather than a timer. The scout may run
// past a group. No doors, kill quotas or scene changes separate the outposts.
public sealed class DuneMission : MonoBehaviour
{
    internal const float ApproachLength = 6f;
    static readonly float[] Boundaries = { 0, 44, 94, 155, 207 };
    readonly List<EnemyHealth> living = new((AmbushLayout.Canyon.Length+1)*2);
    readonly FoeEncounters.Population population=new(2);
    EnemySpawner owner;
    PlayerHealth player;
    HangarRoutes routes;
    MissionHud hud;
    FieldJobs jobs;
    Transform checkpoint,fallback;
    EnemyHealth boss, titan;
    int checkpointArea;
    float nextScan, nextAlert;
    public int Area {get; private set;}
    public bool Won {get; private set;}

    internal void Begin(EnemySpawner director,HangarRoutes nav)
    {
        owner=director; player=director.player; routes=nav;
        var body=player.GetComponent<PlayerMovement>();
        body.mapLimit=900;
        player.transform.SetPositionAndRotation(Point(ApproachLength),Quaternion.identity);
        if(body.cameraPivot) body.cameraPivot.rotation=Quaternion.identity;
        var world=new GameObject("Khepri | Abandoned colony").AddComponent<DuneWorld>();
        world.Build();
        jobs=world.gameObject.AddComponent<FieldJobs>();
        jobs.Begin(player,routes,null,FindAnyObjectByType<HangarCamera>().GetComponent<Camera>());
        Physics.SyncTransforms();
        routes.FollowCanyon(ApproachLength);
        hud=gameObject.AddComponent<MissionHud>();
        checkpoint=player.respawnPoint=new GameObject("Surface checkpoint").transform;
        fallback=player.emergencySpawnPoint=new GameObject("Surface fallback").transform;
        Enter(1);
        Deploy();
        Display(0);
    }

    static Vector3 Point(float z) => new Vector3(DuneWorld.Center(z),1+KhepriRoute.Floor(z),DuneWorld.Origin+z);

    void Enter(int n)
    {
        Area=n;
        if(n<=checkpointArea) return;
        checkpointArea=n;
        routes.EnterRoom(n+1);
        float start=Boundaries[n-1];
        checkpoint.position=Point(n==1 ? ApproachLength : start);
        fallback.position=Point(start+12);
        var safe=player.GetComponent<SafeRespawn>();
        if (safe)
        {
            safe.mapLimit=900; safe.randomHalfExtents=Vector2.zero;
            safe.SetShipCheckpoints(DuneWorld.Origin+start,DuneWorld.Origin+start+24);
        }
    }

    internal void Tick()
    {
        if(Won || player.IsDead) return;
        float z=player.transform.position.z-DuneWorld.Origin;
        routes.FollowCanyon(z);
        jobs.AdvanceConvoy();
        int n=1;
        while(n<5 && z>=Boundaries[n]) n++;
        if(n!=Area) Enter(n);
        if(Time.time>=nextScan)
        {
            nextScan=Time.time+.22f;
            Approach(z);
        }
        Display(z);
    }

    void Display(float z)
    {
        int distance=jobs.PassedModule?Mathf.CeilToInt(jobs.Range):KhepriRoute.ToArena(z);
        hud.Show(boss?5:Area,owner.DefeatedEnemies,distance,false,boss,Won);
        if(jobs.PassedModule)hud.AwaitModule();
    }

    void Deploy()
    {
        if(jobs.Carrier)population.ReserveAmbush();
        int count=AmbushLayout.Canyon.Length;
        var extra=new FoeEncounters.ExtraPosts(2,0,count);
        foreach(var p in AmbushLayout.Canyon)
            extra.Reserve(new Vector3(p.x,1,DuneWorld.Origin+p.y));
        for(int i=0;i<AmbushLayout.Canyon.Length;i++)
        {
            EnemyRole role=i<2 ? EnemyRole.Skitter :
                i>5 && i%4==2 ? EnemyRole.Borer : i%3==0 || i==2 ? EnemyRole.Seeker : EnemyRole.Skitter;
            var post=AmbushLayout.Canyon[i];
            float z=post.y;
            var position=new Vector3(post.x,1,DuneWorld.Origin+z);
            int sector=1;
            while(sector<5 && z>=Boundaries[sector]) sector++;
            var unit=FoeEncounters.Canyon[i];
            position.y=1+CommandBridge.Surface(position);
            var hp = SpawnGuard(role,position,unit.id,unit.group);
            hp.GetComponent<EnemyMovement>().PostGuard((WatchDuty)(1+((i*3+sector)%5)),Vector3.forward,i);
            hp.GetComponent<EnemyMovement>().SetAlert(false);
            Reinforce(position,unit.id,unit.group,i);
        }
        Reinforce(Point(196),FoeEncounters.Boss(2),0,count);
        titan=SpawnGuard(EnemyRole.Titan,Point(239),FoeEncounters.Boss(2));
        titan.GetComponent<EnemyMovement>().SetAlert(false);
        // Include the concealed ambush in the initial population and XP
        // budget. The truck wakes this pair once, even after a respawn.
        if(jobs.Carrier)
        {
            var left=extra.Find(Point(87)-Vector3.right*8,2);
            var right=extra.Find(Point(87)+Vector3.right*8,8);
            jobs.Carrier.Reserve(SpawnGuard(EnemyRole.Skitter,left,3,reserved:true),SpawnGuard(EnemyRole.Drone,right,25,reserved:true));
        }
        nextAlert=Time.time+.75f;
#if UNITY_EDITOR
        FoeEncounters.CheckDeployment(player.transform,2,count+1+(jobs.Carrier?1:0));
#endif

        void Reinforce(Vector3 at,int id,int group,int index)
        {
            var pair=FoeEncounters.Partner(2,id,group,index);
            var role=FoeCatalog.Units[pair.id].rank==0?EnemyRole.Drone:EnemyRole.Warden;
            var companion=SpawnGuard(role,extra.Find(at,index),pair.id,pair.group);
            var motor=companion.GetComponent<EnemyMovement>();
            motor.PostGuard((index&1)==0?WatchDuty.Lookout:WatchDuty.Flank,Vector3.forward,index+count);
            motor.SetAlert(false);
        }
    }

    void Approach(float z)
    {
        var guard=titan.GetComponent<EnemyMovement>();
        if (boss && (!guard.enabled || guard.agent.Returning || z<199))
        {
            if(guard.enabled)guard.SetAlert(false);
            boss=null;
        }
        bool engageBoss = jobs.Open && !boss && !guard.agent.Returning && z>=204 &&
            (titan.transform.position-player.transform.position).sqrMagnitude<41*41;
        int awake = 0;
        float best = float.PositiveInfinity;
        EnemyMovement next = null, squad = null, farthest = null;
        float far = -1;
        foreach (var hp in living)
        {
            if (!hp || hp==titan || !hp.gameObject.activeInHierarchy) continue;
            var motor = hp.GetComponent<EnemyMovement>();
            if (motor.agent.Returning) continue;
            Vector3 gap = hp.transform.position-player.transform.position;
            float distance = gap.sqrMagnitude;
            if (motor.enabled)
            {
                if (motor.agent.Group>0)squad=motor;
                if (distance>far) { farthest=motor; far=distance; }
                awake++;
                continue;
            }
            if (boss || engageBoss || distance>27*27) continue;
            bool hit = motor.agent.Wounded;
            bool raider=jobs.Carrier && jobs.Carrier.Ambusher(hp);
            if (!raider && !hit && (gap.z < -10 || !motor.Detect(gap,19))) continue;
            float score = distance - (raider ? 1600 : hit ? 800 : 0);
            if (score < best) { best=score; next=motor; }
        }
        int limit = Mathf.Min(routes.DroneLimit,owner.maxEnemies);
        if (engageBoss)
        {
            if (awake>=limit && farthest) farthest.SetAlert(false);
            boss=titan;
            boss.GetComponent<EnemyMovement>().SetAlert(true);
        }
        else if (!boss && Time.time>=nextAlert && FoeEncounters.Alert(next,squad,awake,limit))
            nextAlert=Time.time+1.05f;
    }

    public EnemyHealth Spawn(EnemyRole role,Vector3 position) =>
        SpawnGuard(role,position,role switch {
            EnemyRole.Titan=>FoeEncounters.Boss(2), EnemyRole.Borer=>6, EnemyRole.Seeker=>3, _=>5
        });

    EnemyHealth SpawnGuard(EnemyRole role,Vector3 position,int id,int group=0,bool reserved=false)
    {
        if(role!=EnemyRole.Titan)
        {
            if(!reserved)id=population.Post(id);
            if(id>=19)role=FoeCatalog.Units[id].rank==0?EnemyRole.Drone:EnemyRole.Warden;
            else if(role==EnemyRole.Drone || role==EnemyRole.Warden)role=EnemyRole.Skitter;
        }
        Vector3 look=player.transform.position-position;look.y=0;
        var go=Instantiate(owner.enemyPrefab,position,Quaternion.LookRotation(look.sqrMagnitude>.001f?look:Vector3.back));
        var hp=go.GetComponent<EnemyHealth>();
        var motor=go.GetComponent<EnemyMovement>();
        motor.target=player.transform;
        motor.playerHealth=player;
        motor.Configure(role);
        FoeAgent.Bind(go,player.transform,id,2,true,group);
        living.Add(hp);
        hp.Died+=Defeat;
        return hp;
    }

    void Defeat(EnemyHealth fallen)
    {
        if(!living.Remove(fallen) || Won) return;
        fallen.Died-=Defeat;
        owner.CountDefeat(fallen);
        if(fallen!=titan) return;
        Won=true;
        jobs.EndJobs();
        foreach(var enemy in living) if(enemy) enemy.GetComponent<EnemyMovement>().SetAlert(false);
        player.GetComponent<PlayerMovement>().enabled=false;
        player.GetComponent<PlayerRotation>().enabled=false;
        player.GetComponentInChildren<WeaponShooting>().enabled=false;
        PlayerProgression.FinishMission(player,owner.DefeatedEnemies,0,()=>ShuttleFlight.Extract(player));
    }
}
}
