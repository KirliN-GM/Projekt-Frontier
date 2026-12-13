
using UnityEngine;

public class EnemyAttack : MonoBehaviour
{
    public PlayerHealth player;

    public float attackRange = 2.5f;
    public float damage = 10f;
    public float attackCooldown = 1.5f;

    private float nextAttackTime = 0f;

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (player == null)
            return;

        if (player.CurrentHealth <= 0f)
            return;

        float distance = Vector3.Distance(
            transform.position,
            player.transform.position
        );

        if (distance <= attackRange && Time.time >= nextAttackTime &&
            !ArenaObstacleMotion.BlocksSight(transform.position, player.transform.position))
        {
            player.TakeDamage(damage);

            Debug.Log("Enemy attacked Player!");

            nextAttackTime = Time.time + attackCooldown;
        }
    }
}
