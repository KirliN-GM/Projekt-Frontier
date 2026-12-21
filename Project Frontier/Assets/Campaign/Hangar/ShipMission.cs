namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

public enum EnemyRole { Drone, Stalker, Warden, Regent, Skitter, Seeker, Borer, Titan }

// A single connected deck. Each section starts when the scout crosses its
// threshold. No timers, scene changes or player warps between encounters.
public sealed class ShipMission : MonoBehaviour
{
    static readonly float[] Centres = { 0, 0, 60, 104, 152, 211 };
    static readonly float[] Depth = { 0, 36, 18, 20, 22, 31 };
    static readonly float[] Width = { 0, 24, 11, 12, 14, 21 };
    readonly ShipGate[] gates = new ShipGate[5];
    readonly BoxCollider[] doors = new BoxCollider[5];
    readonly List<EnemyHealth>[] decks = new List<EnemyHealth>[6];
    readonly int[] defeats = new int[6];
    readonly Dictionary<EnemyHealth,int> stations = new(25);
    readonly FoeEncounters.Population population=new(1);
    EnemySpawner spawner;
    HangarRoutes routes;
    PlayerHealth player;
    MissionHud hud;
    FieldJobs jobs;
    Transform checkpoint;
    Transform fallback;
    EnemyHealth boss;
    float nextAlert;
    public int Room { get; private set; }
    public int Kills => defeats[Room];
    public int Required => Room == 0 ? 0 : AmbushLayout.Decks[Room].Length;
    public bool Cleared => Kills >= Required && (Room!=3 || jobs && jobs.Open);
    public bool Won { get; private set; }

    // The branch begins at the east face (24,8). All later decks and gates
    // share a single local axis, including enemy pads and checkpoint headings.
    internal static Vector3 East(float x, float z) => new Vector3(z - 12, 0, 8 - x);
    internal static float GateDepth(int number)=>Centres[number]+Depth[number]-.65f;
    static readonly Quaternion Heading = Quaternion.Euler(0, 90, 0);

    internal void Begin(EnemySpawner owner, HangarRoutes nav)
    {
        spawner = owner;
        routes = nav;
        player = owner.player;
        hud = gameObject.AddComponent<MissionHud>();
        player.GetComponent<PlayerMovement>().mapLimit = 245;
        var safe = player.GetComponent<SafeRespawn>();
        if (safe) safe.mapLimit = 245;
        checkpoint = new GameObject("Ship checkpoint").transform;
        fallback = new GameObject("Ship fallback").transform;
        var sky = GameObject.Find("OrbitalSky");
        if (sky) sky.transform.position += Vector3.forward * 104;
        DockDoor.Open();
        for (int i = 1; i <= 5; i++)
        {
            if (i > 1)
            {
                var hall = new GameObject("Ship section " + i);
                hall.transform.SetPositionAndRotation(East(0, Centres[i]), Heading);
                hall.AddComponent<ShipInterior>().Build(i);
            }
            if (i == 5) continue;
            var frame = new GameObject("Transfer gate " + i);
            frame.layer = LayerMask.NameToLayer("ArenaObstacle");
            frame.transform.SetPositionAndRotation(East(0,GateDepth(i)), Heading);
            gates[i] = frame.AddComponent<ShipGate>();
            gates[i].SetOpen(false);
            for (int s = -1; s <= 1; s += 2)
            {
                var jamb = frame.AddComponent<BoxCollider>();
                jamb.size = new Vector3(1, 4, .75f);
                jamb.center = new Vector3(2 * s, 2, 0);
            }
            doors[i] = frame.AddComponent<BoxCollider>();
            doors[i].size = new Vector3(5.2f, 4.4f, .32f);
            doors[i].center = new Vector3(0, 2.2f, 0);
        }
        jobs=gameObject.AddComponent<FieldJobs>();
        jobs.Begin(player,routes,null,FindAnyObjectByType<HangarCamera>().GetComponent<Camera>());
        Physics.SyncTransforms();
        for (int i = 1; i <= 5; i++) Deploy(i);
#if UNITY_EDITOR
        FoeEncounters.CheckDeployment(player.transform,1,25);
#endif
        Enter(1);
    }

    void Enter(int number)
    {
        Room = number;
        nextAlert = Time.time + (number == 1 ? 1.65f : .45f);
        routes.EnterRoom(number);
        routes.IncludeSection(Centres[number] - Depth[number] - (number > 1 ? 6 : 0),
            Centres[number] + Depth[number], Width[number]);
        float start = Centres[number] - Depth[number], finish = Centres[number] + Depth[number];
        checkpoint.position = new Vector3(0, 1, number == 1 ? 11 : start + 3);
        fallback.position = new Vector3(0, 1, number == 1 ? -10 : finish - 5);
        if (number > 1)
        {
            checkpoint.SetPositionAndRotation(East(0,start+3)+Vector3.up, Heading);
            fallback.SetPositionAndRotation(East(0,finish-5)+Vector3.up, Heading);
        }
        player.respawnPoint = checkpoint;
        player.emergencySpawnPoint = fallback;
        // Seal the passage behind the scout only for the final duel.
        if (number == 5)
        {
            jobs.Sealed();
            doors[4].enabled = true;
            gates[4].SetOpen(false);
            routes.RefreshArea(doors[4].bounds);
        }
        var safe = player.GetComponent<SafeRespawn>();
        if (safe)
        {
            safe.randomHalfExtents = Vector2.zero;
            safe.searchRadius = 2;
            safe.SetShipCheckpoints(number == 1 ? -17 : start + 3, number == 1 ? 17 : finish - 4, number > 1);
        }
    }

    internal void Tick()
    {
        if (Won)
        {
            if (!player.IsDead && player.GetComponent<PlayerMovement>().enabled) EndControls();
            return;
        }
        if (player.IsDead) return;
        if (Room==3 && Cleared && doors[3].enabled) OpenDoor(3);
        if (Cleared && Room < 5 && player.transform.position.x + 12 >= Centres[Room] + Depth[Room] + 2.8f)
            Enter(Room + 1);

        if (Kills<Required && Time.time >= nextAlert) AlertNext();
        hud.Show(Room, Kills, Required, Cleared, boss, Won);
        if (Room==3 && Kills>=Required && !jobs.Open)hud.AwaitTerminal();
    }

    void AlertNext()
    {
        int moving = 0;
        float best = float.PositiveInfinity;
        EnemyMovement next = null, squad = null;
        if (boss && !boss.GetComponent<EnemyMovement>().enabled) boss = null;
        foreach (var hp in decks[Room])
        {
            var motor = hp.GetComponent<EnemyMovement>();
            if (motor.agent.Returning) continue;
            if (motor.enabled)
            {
                moving++;
                if (motor.agent.Group > 0) squad=motor;
                continue;
            }
            float distance = (hp.transform.position-player.transform.position).sqrMagnitude;
            // Do not immediately re-aggro a guard across the entire deck.
            if (distance > (Room==5 ? 41*41 : 26*26)) continue;
            if (motor.agent.Wounded) distance = -1;
            else if(Room<5 && !motor.Detect(hp.transform.position-player.transform.position,18))
            {
                // The ship requires every guard to be cleared. An unseen
                // survivor always responds to the alarm of its fallen squad.
                if(moving>0 || Kills==0 && decks[Room].Count>1) continue;
                distance+=16;
            }
            if (distance >= best) continue;
            best = distance;
            next = motor;
        }
        nextAlert = Time.time + .16f;
        if (moving != 0 && best > 18*18) next=null;
        if (!FoeEncounters.Alert(next,squad,moving,Mathf.Min(routes.DroneLimit,spawner.maxEnemies))) return;
        if (Room == 5 && next) boss = next.GetComponent<EnemyHealth>();
        nextAlert = Time.time + 1.15f;
    }

    void Deploy(int room)
    {
        var posts = AmbushLayout.Decks[room];
        decks[room] = new List<EnemyHealth>(posts.Length);
        Vector3 entry = room == 1 ? new Vector3(0,1,11) : East(0,Centres[room]-Depth[room])+Vector3.up;
        for (int i=0; i<posts.Length; i++)
        {
            var post=FoeEncounters.Decks[room][i];
            if(room<5)post.id=population.Post(post.id);
            Vector3 point = new Vector3(posts[i].x,0,posts[i].y);
            point.y = 1 + CommandBridge.Surface(point);
            Vector3 direction = entry-point;
            direction.y = 0;
            var obj = Instantiate(spawner.enemyPrefab, point, Quaternion.LookRotation(direction));
            var health = obj.GetComponent<EnemyHealth>();
            var motor = obj.GetComponent<EnemyMovement>();
            motor.target = player.transform;
            motor.playerHealth = player;
            motor.Configure(post.id<19 ? EnemyRole.Skitter : FoeCatalog.Units[post.id].rank switch {
                3 => EnemyRole.Regent,
                1 or 2 => EnemyRole.Warden,
                _ => EnemyRole.Drone
            });
            if(room<5)motor.PostGuard(i==0?WatchDuty.Lookout:(WatchDuty)(1+(i+room)%5),
                room==1?Vector3.forward:Vector3.right,i+room);
            FoeAgent.Bind(obj,player.transform,post.id,1,true,post.group);
            if(room==5)obj.name=FoeCatalog.Bosses[0].name;
            motor.SetAlert(false);
            decks[room].Add(health);
            stations.Add(health,room);
            health.Died += Defeat;
        }
    }

    void Defeat(EnemyHealth fallen)
    {
        if (!stations.Remove(fallen,out int room)) return;
        decks[room].Remove(fallen);
        fallen.Died -= Defeat;
        spawner.CountDefeat(fallen);
        defeats[room]++;
        if (room == Room) nextAlert = Mathf.Max(nextAlert,Time.time+.62f);
        if (defeats[room] < AmbushLayout.Decks[room].Length) return;
        if (room < 5)
        {
            if(room!=3 || jobs.Open) OpenDoor(room);
        }
        else
        {
            Won = true;
            jobs.EndJobs();
            EndControls();
            PlayerProgression.FinishMission(player,spawner.DefeatedEnemies,0,()=>ShuttleFlight.Extract(player));
        }
    }
    void OpenDoor(int room)
    {
        var bounds=doors[room].bounds;
        doors[room].enabled=false;
        gates[room].SetOpen(true);
        routes.RefreshArea(bounds);
    }

    void EndControls()
    {
        player.GetComponent<PlayerMovement>().enabled = false;
        player.GetComponent<PlayerRotation>().enabled = false;
        player.GetComponentInChildren<WeaponShooting>().enabled = false;
    }
}
}
