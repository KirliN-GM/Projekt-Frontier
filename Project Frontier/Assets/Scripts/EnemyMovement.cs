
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

        if (distance > stoppingDistance)
        {
            Vector3 direction = (targetPosition - transform.position).normalized;

            transform.position = Vector3.MoveTowards(
                transform.position,
                targetPosition,
                moveSpeed * Time.deltaTime
            );

            if (direction != Vector3.zero)
            {
                transform.rotation = Quaternion.LookRotation(direction);
            }
        }
    }
}
