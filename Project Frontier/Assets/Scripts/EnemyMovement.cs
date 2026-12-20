
using UnityEngine;

public class EnemyMovement : MonoBehaviour
{
    internal global::FoeAgent agent;
    internal static readonly System.Collections.Generic.List<EnemyMovement> Units = new(12);
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ClearUnits() => Units.Clear();
    void OnEnable() { if (!Units.Contains(this)) Units.Add(this); }
    void OnDisable() => Units.Remove(this);

    public Transform target;
    public PlayerHealth playerHealth;

    public float moveSpeed = 2f;
    public float stoppingDistance = 1.5f;

    void Update()
    {
        if (agent || Time.timeScale == 0f)
            return;

        if (target == null)
            return;

        if (playerHealth == null)
            return;

        if (playerHealth.Hidden || playerHealth.CurrentHealth <= 0f)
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
            bool hangar = target.TryGetComponent(out HangarRoutes routes);
            if (hangar)
            {
                previousPosition.y = targetPosition.y = 1f;
                targetPosition = routes.Waypoint(previousPosition, targetPosition);
            }
            Vector3 nextPosition = Vector3.MoveTowards(previousPosition, targetPosition, moveSpeed * Time.deltaTime);
            Vector3 reached = ArenaObstacleMotion.Move(previousPosition, nextPosition - previousPosition, 0.42f, true);
            Vector3 direction = (reached - previousPosition).normalized;
            if (hangar) reached.y += CommandBridge.Surface(reached);
            transform.position = reached;

            if (direction != Vector3.zero)
            {
                transform.rotation = Quaternion.LookRotation(direction);
            }
        }
    }
}
