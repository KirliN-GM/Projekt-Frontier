
using UnityEngine;

public class EnemyAttack : MonoBehaviour
{
    public PlayerHealth player;

    public float attackRange = 2.5f;
    public float damage = 10f;
    public float attackCooldown = 1.5f;

    private float nextAttackTime = 0f;

    public HangarRobot robot;
    Vector3 lockedPoint;
    float resolveAt;

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (player == null)
            return;

        if (player.Hidden || player.CurrentHealth <= 0f)
        {
            resolveAt = 0;
            return;
        }

        if (robot && resolveAt > 0)
        {
            if (Time.time < resolveAt) return;
            resolveAt = 0;
            if ((player.transform.position - lockedPoint).sqrMagnitude < .64f &&
                !ArenaObstacleMotion.BlocksSight(transform.position, lockedPoint))
                player.TakeDamage(damage * .5f);
            robot.Pulse(lockedPoint, true);
            return;
        }

        if (Time.time < nextAttackTime)
            return;

        float distance = Vector3.Distance(
            transform.position,
            player.transform.position
        );

        if (distance > (robot ? 7f : attackRange) ||
            ArenaObstacleMotion.BlocksSight(transform.position, player.transform.position)) return;
        nextAttackTime = Time.time + attackCooldown;
        if (robot && distance > attackRange)
        {
            lockedPoint = player.transform.position;
            resolveAt = Time.time + .42f;
            robot.Pulse(lockedPoint, false);
            return;
        }
        if (robot) robot.Swipe();
        player.TakeDamage(damage);
    }
}
