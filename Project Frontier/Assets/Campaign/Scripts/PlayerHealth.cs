namespace Frontier.Campaign
{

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

    float armorHealth=1f, armorIncoming=1f;

    // Menu changes retain the same fraction of health, even during a mission.
    internal void RefreshArmor() => RefreshArmor(MaxHealth);
    internal void RefreshArmor(float oldMax)
    {
        if (progression && progression.Gear!=null)
        {
            var effects=progression.Gear.Bonuses();
            armorHealth=effects.hp;
            armorIncoming=Mathf.Clamp01(effects.incoming)*(1f-HeavyPilot.Spec(progression.Gear.role).armor*.01f);
        }
        ChangeSuit(oldMax);
    }

    public float MaxHealth => maxHealth * armorHealth * Mathf.Pow(1.02f, progression == null ? 0 : progression.Level - 1) *
        (progression && progression.Gear!=null ? HeavyPilot.Spec(progression.Gear.role).hp*.01f : 1f);
    public bool Hidden => !isDead && progression && HeavyPilot.Hidden;
    internal void ChangeSuit(float oldMax)
    {
        currentHealth=MaxHealth*Mathf.Clamp01(currentHealth/Mathf.Max(1f,oldMax));
    }
    public float CurrentHealth => currentHealth;
    public bool IsDead => isDead;

#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
    internal bool TestImmortal { get; set; }
#endif

    public bool IsInvulnerable =>
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        TestImmortal ||
#endif
        isInvulnerable || HeavyPilot.Charging || FieldJobs.Protected(this) ||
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
        RefreshArmor();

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

    public void FieldAid(float amount)
    {
        if (!isDead && amount > 0) currentHealth = Mathf.Min(MaxHealth, currentHealth + amount);
    }

    // Animation consumes confirmed damage, never a change to the health cap
    // or a contact rejected by invulnerability. Combine simultaneous pellets.
    internal int ImpactSequence { get; private set; }
    internal Vector3 ImpactImpulse { get; private set; }
    internal float ImpactLoss { get; private set; }
    int impactFrame = -1;

    public void TakeDamage(float damage) => TakeDamageFrom(damage, transform.position + transform.forward);

    internal void TakeDamageFrom(float damage, Vector3 source)
    {
        if (isDead || damage <= 0f || HeavyPilot.Charging || FieldJobs.Protected(this))
            return;

#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if (TestImmortal)
            return;
#endif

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

        float before = currentHealth;
        currentHealth -= damage * armorIncoming * (HeavyPilot.Overdrive ? .4f : progression ? HeavyPilot.PowerDefense : 1f);
        currentHealth = Mathf.Max(currentHealth, 0f);
        if (before > currentHealth)
        {
            if (impactFrame != Time.frameCount)
            {
                impactFrame = Time.frameCount;
                ImpactLoss = 0f;
                ImpactImpulse = Vector3.zero;
                var normal = (source-transform.position).normalized;
                PulseEffects.Splash(transform.position+normal*.38f,normal,
                    armorIncoming < 1f ? PulseEffects.Mark.Armor : PulseEffects.Mark.Suit,false);
            }
            float loss = before - currentHealth;
            ImpactLoss += loss;
            ImpactImpulse += (transform.position - source).normalized * loss;
            ImpactSequence++;
        }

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

        if(TryGetComponent(out PilotRadio radio)) radio.Fallen();
        Debug.Log("Player has died!");

        SetControls(false);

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
}
