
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

    private List<EnemyHealth> spawnedEnemies =
        new List<EnemyHealth>();

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (enemyPrefab == null || player == null)
            return;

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

    private void CountDefeat(EnemyHealth enemy)
    {
        DefeatedEnemies++;
        if (player != null && player.TryGetComponent(out PlayerProgression progression))
        {
            progression.CollectDrop();
            progression.GrantExperience(enemy.ExperienceReward);
        }
    }

    void SpawnEnemy()
    {
        if (enemyPrefab.GetComponent<EnemyHealth>() == null)
        {
            Debug.LogError("Enemy prefab has no EnemyHealth!");
            return;
        }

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

            if (difference.magnitude < minDistanceFromPlayer)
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

            EnemyHealth enemyHealth =
                newEnemy.GetComponent<EnemyHealth>();

            if (player.TryGetComponent<HangarRoutes>(out _))
                newEnemy.AddComponent<HangarRobot>().Initialize(Random.value < .5f);
            enemyHealth.Died += CountDefeat;
            spawnedEnemies.Add(enemyHealth);

            Debug.Log("Enemy spawned!");

            return;
        }
    }
}
