
using UnityEngine;
using System.Collections;

public class PlayerHealth : MonoBehaviour
{
    public float maxHealth = 100f;
    public float respawnDelay = 5f;
    public Transform respawnPoint;
    public Transform emergencySpawnPoint;
    public float spawnProtectionDuration = 3f;
    public float respawnRetryInterval = 1f;

    private PlayerProgression progression;
    private float currentHealth;
    private bool isDead = false;
    private bool isInvulnerable = false;

    private DamageFlash damageFlash;
    private SafeRespawn safeRespawn;

    private PlayerMovement movement;
    private PlayerRotation rotation;
    private WeaponShooting shooting;

    public ClassPower Power { get; private set; }
    public bool Hidden => Power && Power.Active && Power.Role==FrontierRole.Scout;
    public void BeginClass(ClassPower power)
    {
        Power=power;
        RefreshArmor();
        maxHealth=power.Spec.hp;
        currentHealth=MaxHealth;
    }
    public void Restore(float hp)
    {
        if(!isDead && hp>0) currentHealth=Mathf.Min(MaxHealth,currentHealth+hp);
    }

    float gearHP=1, gearDamage=1;
    public void RefreshArmor()
    {
        if(progression?.Gear==null)return;
        float fraction=CurrentHealth/MaxHealth;
        var bonuses=progression.Gear.Bonuses();
        gearHP=bonuses.hp;gearDamage=bonuses.incoming;
        currentHealth=Mathf.Min(MaxHealth,fraction*MaxHealth);
    }

    public float MaxHealth => maxHealth * gearHP * Mathf.Pow(1.02f, progression == null ? 0 : progression.Level - 1);
    public float CurrentHealth => currentHealth;
    public bool IsDead => isDead;
    public int RespawnsLeft { get; private set; } = 3;
    public event System.Action OutOfLives;

    public bool IsInvulnerable =>
        isInvulnerable ||
        (movement != null &&
         movement.IsDodgeInvulnerable);

    void Awake()
    {
        progression = GetComponent<PlayerProgression>();
        if (progression != null)
            progression.LevelChanged += ScaleHealthAfterLevelUp;

        damageFlash = GetComponent<DamageFlash>();
        safeRespawn = GetComponent<SafeRespawn>();

        movement = GetComponent<PlayerMovement>();
        rotation = GetComponent<PlayerRotation>();
        shooting = GetComponentInChildren<WeaponShooting>();

        currentHealth = MaxHealth;
    }

    private void OnDestroy()
    {
        if (progression != null)
            progression.LevelChanged -= ScaleHealthAfterLevelUp;
    }

    private void ScaleHealthAfterLevelUp(int previousLevel)
    {
        currentHealth = Mathf.Min(MaxHealth,
            currentHealth * Mathf.Pow(1.02f, progression.Level - previousLevel));
    }

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (Input.GetKeyDown(KeyCode.H))
            TakeDamage(25f);
    }

    public void TakeDamage(float damage)
    {
        if (isDead || damage <= 0f)
            return;

        if (isInvulnerable)
        {
            Debug.Log("Damage blocked: spawn protection.");
            return;
        }

        if (movement != null &&
            movement.IsDodgeInvulnerable)
        {
            Debug.Log("Damage blocked: dodge protection.");
            return;
        }

        currentHealth -= damage*gearDamage*(Power ? Power.DamageFactor : 1f);
        currentHealth = Mathf.Max(currentHealth, 0f);

        Debug.Log("Player HP: " + currentHealth);

        if (damageFlash != null)
            damageFlash.PlayDamageFlash();

        if (currentHealth <= 0f)
            Die();
    }

    void Die()
    {
        if (isDead)
            return;

        isDead = true;
        if(Power) Power.Cancel();

        Debug.Log("Player has died!");

        SetControls(false);

        if (RespawnsLeft == 0)
        {
            OutOfLives?.Invoke();
            return;
        }
        StartCoroutine(RespawnRoutine());
    }

    IEnumerator RespawnRoutine()
    {
        yield return new WaitForSeconds(respawnDelay);

        if (respawnPoint == null || safeRespawn == null)
        {
            Debug.LogError(
                "RespawnPoint or SafeRespawn is missing!"
            );

            yield break;
        }

        Vector3 safePosition;
        Quaternion spawnRotation;

        while (true)
        {
            if (safeRespawn.TryFindSafePosition(
                respawnPoint.position,
                out safePosition))
            {
                spawnRotation = respawnPoint.rotation;
                break;
            }

            if (emergencySpawnPoint != null &&
                safeRespawn.TryFindSafePosition(
                    emergencySpawnPoint.position,
                    out safePosition))
            {
                spawnRotation =
                    emergencySpawnPoint.rotation;

                Debug.Log("Emergency respawn used!");
                break;
            }

            Debug.Log(
                "No safe respawn position. Retrying..."
            );

            yield return new WaitForSeconds(
                respawnRetryInterval
            );
        }

        RespawnsLeft--;
        transform.position = safePosition;
        transform.rotation = spawnRotation;

        currentHealth = MaxHealth;
        isDead = false;
        isInvulnerable = true;

        SetControls(true);

        Debug.Log("Player respawned safely!");
        Debug.Log("Player HP: " + currentHealth);
        Debug.Log("Spawn protection activated.");

        yield return new WaitForSeconds(
            spawnProtectionDuration
        );

        isInvulnerable = false;

        Debug.Log("Spawn protection ended.");
    }

    void SetControls(bool enabled)
    {
        if (movement != null)
            movement.enabled = enabled;

        if (rotation != null)
            rotation.enabled = enabled;

        if (shooting != null)
            shooting.enabled = enabled;
    }
}
