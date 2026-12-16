
using UnityEngine;

public class EnemyHealth : MonoBehaviour
{
    [SerializeField, Min(0)] private int experienceReward = 25;
    public int ExperienceReward => experienceReward;

    public float maxHealth = 100f;
    public float deathDelay = 5f;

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

        Destroy(gameObject, deathDelay);
        Died?.Invoke(this);
    }
}
