namespace Frontier.Campaign
{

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

    // Alternative points on the unobstructed central walkway of this room.
    // A group parked at the entry must never prevent the scout from returning.
    Vector3[] shipCheckpoints;
    internal void SetShipCheckpoints(float start, float end, bool east = false)
    {
        shipCheckpoints ??= new Vector3[13];
        for (int i = 0; i < shipCheckpoints.Length; i++)
        {
            float z = Mathf.Lerp(start, end, i / 12f);
            Vector3 p = east ? ShipMission.East(0,z) + Vector3.up :
                new Vector3(z > 500 ? (MissionTravel.Map>=3 ? ColonyPath.Center(z-DuneWorld.Origin) : DuneWorld.Center(z-DuneWorld.Origin)) : 0, 1, z);
            p.y = 1 + CommandBridge.Surface(p);
            shipCheckpoints[i] = p;
        }
    }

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

        if (shipCheckpoints != null)
        {
            foreach (Vector3 point in shipCheckpoints)
            {
                if (!IsPositionSafe(point)) continue;
                safePosition = point;
                return true;
            }
            // Three enemies can cover a small room's safe-distance circles.
            // Still require physical clearance. Normal spawn protection applies.
            foreach (Vector3 point in shipCheckpoints)
            {
                if (!IsPositionSafe(point, 1.65f)) continue;
                safePosition = point;
                return true;
            }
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
            if (shipCheckpoints != null) candidate.y = 1 + CommandBridge.Surface(candidate);

            if (IsPositionSafe(candidate))
            {
                safePosition = candidate;
                return true;
            }
        }

        safePosition = center;
        return false;
    }

    bool IsPositionSafe(Vector3 position, float minimum = -1)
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
            minimum < 0 ? minEnemyDistance : minimum,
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
}
