namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;

public class EnemySpawner : MonoBehaviour
{
    public GameObject enemyPrefab;
    public PlayerHealth player;

    public int maxEnemies = 3;
    public float spawnInterval = 5f;
    public float minDistanceFromPlayer = 5f;

    public float minX = -8f;
    public float maxX = 8f;
    public float minZ = -8f;
    public float maxZ = 8f;

    public float spawnHeight = 1f;
    public float clearanceRadius = 0.8f;

    public int DefeatedEnemies { get; private set; }

    private float nextSpawnTime = 0f;
    MissionBalance budget;
    int rosterIndex;
    ShipMission mission;
    DuneMission colony;
    ColonyMission frontier;

    void Start()
    {
        if (player && player.TryGetComponent(out HangarRoutes routes))
        {
            if (MissionTravel.Map>=3)
            {
                frontier = gameObject.AddComponent<ColonyMission>();
                frontier.Begin(this,routes);
                BeginSession();
                return;
            }
            if (MissionTravel.Planet)
            {
                colony = gameObject.AddComponent<DuneMission>();
                colony.Begin(this,routes);
                BeginSession();
                return;
            }
            mission = gameObject.AddComponent<ShipMission>();
            mission.Begin(this, routes);
            BeginSession();
        }
    }

    void BeginSession()
    {
        SecretRoom.Install(player,player.GetComponent<HangarRoutes>());
        gameObject.AddComponent<CampaignConditions>().Begin(player);
        FieldMonitor.Attach(player,FieldMonitor.Enabled);
        budget=new MissionBalance(MissionTravel.Map,player.transform);
        if (!MissionTravel.Busy && !SoloMenu.Launch(player)) ShuttleFlight.Arrive(player);
    }

    private List<EnemyHealth> spawnedEnemies =
        new List<EnemyHealth>();

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (enemyPrefab == null || player == null)
            return;

        if (mission) { mission.Tick(); return; }
        if (colony) { colony.Tick(); return; }
        if (frontier) { frontier.Tick(); return; }

        if (player.CurrentHealth <= 0f)
            return;

        spawnedEnemies.RemoveAll(enemy => enemy == null);

        int aliveEnemies = 0;

        foreach (EnemyHealth enemy in spawnedEnemies)
        {
            if (!enemy.IsDead)
            {
                aliveEnemies++;
            }
        }

        if (aliveEnemies >= maxEnemies)
            return;

        if (Time.time >= nextSpawnTime)
        {
            SpawnEnemy();

            nextSpawnTime = Time.time + spawnInterval;
        }
    }

    internal void CountDefeat(EnemyHealth enemy)
    {
        DefeatedEnemies++;
        BestiaryLog.Record(enemy.agent);
        if (player != null && player.TryGetComponent(out PlayerProgression progression))
        {
            progression.CollectDrop(enemy.Difficulty);
            progression.GrantExperience(budget?.Award(enemy.Difficulty,enemy.ExperienceReward) ?? enemy.ExperienceReward);
        }
    }

    void SpawnEnemy()
    {
        if (enemyPrefab.GetComponent<EnemyHealth>() == null)
        {
            Debug.LogError("Enemy prefab has no EnemyHealth!");
            return;
        }

        int map=gameObject.scene.name=="Arena_Posterunek"?2:1;
        float outerRadius=player.TryGetComponent<HangarRoutes>(out _)?23f:13f;
        for (int attempt = 0; attempt < 20; attempt++)
        {
            Vector3 spawnPosition = new Vector3(
                Random.Range(minX, maxX),
                spawnHeight,
                Random.Range(minZ, maxZ)
            );

            Vector3 difference =
                spawnPosition - player.transform.position;

            difference.y = 0f;

            if (difference.sqrMagnitude < minDistanceFromPlayer*minDistanceFromPlayer || difference.sqrMagnitude>outerRadius*outerRadius)
                continue;
            if (Physics.CheckSphere(
                spawnPosition,
                clearanceRadius,
                Physics.AllLayers,
                QueryTriggerInteraction.Ignore))
            {
                continue;
            }

            if (player.TryGetComponent<CommandBridge>(out _))
                spawnPosition.y += CommandBridge.Surface(spawnPosition);

            GameObject newEnemy = Instantiate(
                enemyPrefab,
                spawnPosition,
                Quaternion.identity
            );

            EnemyHealth enemyHealth = newEnemy.GetComponent<EnemyHealth>();
            var motor = newEnemy.GetComponent<EnemyMovement>();
            motor.target=player.transform;
            motor.playerHealth=player;
            newEnemy.GetComponent<EnemyAttack>().player=player;
            int id=Frontier.Campaign.FoeEncounters.Arena(map,rosterIndex++);
            FoeAgent.Bind(newEnemy,player.transform,id,map,true);
            enemyHealth.Died += CountDefeat;
            spawnedEnemies.Add(enemyHealth);

            return;
        }
    }
}
}
