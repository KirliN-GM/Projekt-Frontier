
using UnityEngine;

public class SafeRespawn : MonoBehaviour
{
    public float searchRadius = 4f;
    public float clearanceRadius = 0.8f;
    public float minEnemyDistance = 3f;
    public float mapLimit = 9f;
    public int maxAttempts = 30;

    // Leave at zero for arenas that respawn near a fixed start.
    public Vector2 randomHalfExtents;
    public Transform[] fallbackPoints;

    public LayerMask obstacleLayers = ~0;
    public bool debugMode = false;

    public bool TryFindSafePosition(
        Vector3 center,
        out Vector3 safePosition)
    {
        Physics.SyncTransforms();

        if (randomHalfExtents.x > 0 && randomHalfExtents.y > 0)
        {
            for (int i = 0; i < maxAttempts; i++)
            {
                safePosition = new Vector3(
                    Random.Range(-randomHalfExtents.x, randomHalfExtents.x), center.y,
                    Random.Range(-randomHalfExtents.y, randomHalfExtents.y));
                if (IsPositionSafe(safePosition)) return true;
            }

            int count = fallbackPoints?.Length ?? 0;
            int first = count > 0 ? Random.Range(0, count) : 0;
            for (int i = 0; i < count; i++)
            {
                Transform point = fallbackPoints[(first + i) % count];
                if (!point || !IsPositionSafe(point.position)) continue;
                safePosition = point.position;
                return true;
            }
            safePosition = center;
            return false;
        }

        if (IsPositionSafe(center))
        {
            safePosition = center;
            return true;
        }

        for (int i = 0; i < maxAttempts; i++)
        {
            Vector2 offset =
                Random.insideUnitCircle * searchRadius;

            Vector3 candidate = center + new Vector3(
                offset.x,
                0f,
                offset.y
            );

            if (IsPositionSafe(candidate))
            {
                safePosition = candidate;
                return true;
            }
        }

        safePosition = center;
        return false;
    }

    bool IsPositionSafe(Vector3 position)
    {
        if (Mathf.Abs(position.x) > mapLimit ||
            Mathf.Abs(position.z) > mapLimit)
        {
            return false;
        }

        Collider[] obstacles = Physics.OverlapSphere(
            position,
            clearanceRadius,
            obstacleLayers,
            QueryTriggerInteraction.Ignore
        );

        foreach (Collider obstacle in obstacles)
        {
            if (obstacle.transform == transform ||
                obstacle.transform.IsChildOf(transform))
            {
                continue;
            }

            if (debugMode)
            {
                Debug.Log(
                    "SafeRespawn BLOCKED by collider: " +
                    obstacle.gameObject.name
                );
            }

            return false;
        }

        Collider[] nearbyObjects = Physics.OverlapSphere(
            position,
            minEnemyDistance,
            Physics.AllLayers,
            QueryTriggerInteraction.Ignore
        );

        foreach (Collider nearbyObject in nearbyObjects)
        {
            EnemyHealth enemy =
                nearbyObject.GetComponentInParent<EnemyHealth>();

            if (enemy != null && !enemy.IsDead)
            {
                if (debugMode)
                {
                    Debug.Log(
                        "SafeRespawn BLOCKED by nearby enemy: " +
                        nearbyObject.gameObject.name
                    );
                }

                return false;
            }
        }

        if (debugMode)
        {
            Debug.Log(
                "SafeRespawn SUCCESS: " + position
            );
        }

        return true;
    }
}
