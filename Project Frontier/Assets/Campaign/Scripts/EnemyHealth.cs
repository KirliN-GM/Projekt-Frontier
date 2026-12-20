namespace Frontier.Campaign
{

using UnityEngine;

public class EnemyHealth : MonoBehaviour
{
    [SerializeField, Min(0)] private int experienceReward = 25;
    internal FoeAgent agent;
    public int ExperienceReward => agent ? agent.Experience : experienceReward;
    internal void ConfigureLife(float hp)
    {
        maxHealth=currentHealth=hp;
        deathDelay=10f;
    }

    // When no bestiary actor is present, derive its rank from role and
    // authored health after sector scaling, never the HP left at death.
    internal FoeDifficulty Difficulty => agent ? agent.Difficulty : Rate(movement ? movement.Role : EnemyRole.Drone, maxHealth);
    internal static FoeDifficulty Rate(EnemyRole role, float hp) => role switch
    {
        EnemyRole.Regent or EnemyRole.Titan => FoeDifficulty.Boss,
        EnemyRole.Warden or EnemyRole.Borer => FoeDifficulty.Elite,
        EnemyRole.Stalker or EnemyRole.Seeker when hp >= 250f => FoeDifficulty.Elite,
        EnemyRole.Stalker or EnemyRole.Seeker => FoeDifficulty.Veteran,
        _ => hp >= 125f ? FoeDifficulty.Veteran : FoeDifficulty.Standard
    };

    public float maxHealth = 100f;
    public float deathDelay = 10f;

    private float currentHealth;
    private bool isDead = false;
    private DamageFlash damageFlash;

    public float CurrentHealth => currentHealth;
    public bool IsDead => isDead;
    internal float DiedAt { get; private set; }
    // Both bosses are placed at map creation, well before their arenas open.
    internal bool Aimable => !isDead && gameObject.activeInHierarchy && (!movement || movement.enabled ||
        (movement.Role != EnemyRole.Regent && movement.Role != EnemyRole.Titan));
    EnemyMovement movement;
    public event System.Action<EnemyHealth> Died;

    // Called only at spawn. Entering a new room never heals an existing drone.
    internal void SetSpawnHealth(float multiplier)
    {
        maxHealth = Mathf.Max(1f, maxHealth * multiplier);
        currentHealth = maxHealth;
    }

    void Awake()
    {
        movement = GetComponent<EnemyMovement>();
        damageFlash = GetComponent<DamageFlash>();
        currentHealth = maxHealth;
    }

    public void TakeDamage(float damage)
    {
        if (!Aimable || damage <= 0f)
            return;

        if (movement && movement.ColonyExposed) damage *= 1.65f;
        if(agent){BestiaryLog.Spot(agent);damage=agent.Absorb(damage);}
        currentHealth -= damage;
        currentHealth = Mathf.Max(currentHealth, 0f);

        if (damageFlash != null)
            damageFlash.PlayDamageFlash();

        if (currentHealth <= 0f)
        {
            Die();
        }
    }

    internal float Integrity => agent ? agent.Integrity : currentHealth/Mathf.Max(1f,maxHealth);
    void Die()
    {
        if (isDead)
            return;

        isDead = true;
        DiedAt=Time.time;
        if(agent)agent.Killed();

        Debug.Log("Enemy has died!");

        EnemyAttack attack = GetComponent<EnemyAttack>();
        Collider enemyCollider = GetComponent<Collider>();

        if (movement != null)
            movement.Retire();

        if (attack != null)
            attack.enabled = false;

        if (enemyCollider != null)
            enemyCollider.enabled = false;

        // Keep the posed body only. Movement, damage and collisions stop at death.
        Destroy(gameObject,10f);
        Died?.Invoke(this);
    }
}
}
