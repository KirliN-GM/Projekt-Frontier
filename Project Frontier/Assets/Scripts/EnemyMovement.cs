
using UnityEngine;

public class EnemyMovement : MonoBehaviour
{
    public Transform target;
    public PlayerHealth playerHealth;

    public float moveSpeed = 2f;
    public float stoppingDistance = 1.5f;

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (target == null)
            return;

        if (playerHealth == null)
            return;

        if (playerHealth.CurrentHealth <= 0f)
            return;

        Vector3 targetPosition = target.position;
        targetPosition.y = transform.position.y;

        float distance = Vector3.Distance(
            transform.position,
            targetPosition
        );

        if (distance > stoppingDistance || ArenaObstacleMotion.BlocksSight(transform.position, targetPosition))
        {
            Vector3 previousPosition = transform.position;
            if (target.TryGetComponent(out HangarRoutes routes))
                targetPosition = routes.Waypoint(previousPosition, targetPosition);
            Vector3 nextPosition = Vector3.MoveTowards(previousPosition, targetPosition, moveSpeed * Time.deltaTime);
            transform.position = ArenaObstacleMotion.Move(previousPosition, nextPosition - previousPosition, 0.42f, true);
            Vector3 direction = (transform.position - previousPosition).normalized;

            if (direction != Vector3.zero)
            {
                transform.rotation = Quaternion.LookRotation(direction);
            }
        }
    }
}
