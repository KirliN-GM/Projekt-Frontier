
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

    // The hangar Scanner (75 HP / 25 XP) and Weaver (100 HP / 35 XP)
    // share a prefab. Grade each configured instance, not the scene.
    internal FoeDifficulty Difficulty => agent ? agent.Difficulty : Rate(maxHealth, experienceReward);
    internal static FoeDifficulty Rate(float hp, int xp) =>
        hp >= 200f || xp >= 50 ? FoeDifficulty.Elite :
        hp >= 125f || xp >= 35 ? FoeDifficulty.Veteran : FoeDifficulty.Standard;

    public float maxHealth = 100f;
    public float deathDelay = 10f;

    private float currentHealth;
    private bool isDead = false;
    private DamageFlash damageFlash;

    public float CurrentHealth => currentHealth;
    public bool IsDead => isDead;
    public event System.Action<EnemyHealth> Died;

    void Awake()
    {
        damageFlash = GetComponent<DamageFlash>();
        currentHealth = maxHealth;
    }

    public void ConfigureSpawn(float hp, int reward)
    {
        maxHealth = currentHealth = hp;
        experienceReward = reward;
    }

    public void TakeDamage(float damage)
    {
        if (isDead || damage <= 0f)
            return;

        if(agent)damage=agent.Absorb(damage);
        currentHealth -= damage;
        currentHealth = Mathf.Max(currentHealth, 0f);

        Debug.Log("Enemy HP: " + currentHealth);

        if (damageFlash != null)
            damageFlash.PlayDamageFlash();

        if (currentHealth <= 0f)
        {
            Die();
        }
    }

    void Die()
    {
        if (isDead)
            return;

        isDead = true;
        if(agent)agent.Killed();

        Debug.Log("Enemy has died!");

        EnemyMovement movement = GetComponent<EnemyMovement>();
        EnemyAttack attack = GetComponent<EnemyAttack>();
        Collider enemyCollider = GetComponent<Collider>();

        if (movement != null)
            movement.enabled = false;

        if (attack != null)
            attack.enabled = false;

        if (enemyCollider != null)
            enemyCollider.enabled = false;

        Destroy(gameObject,10f);
        Died?.Invoke(this);
    }
}
