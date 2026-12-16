using UnityEngine;

// AI uses the deck profile. Player collision sweeps also account for jump height.
public sealed class CommandBridge : MonoBehaviour
{
    public const float Rise = .9f;
    public const float Front = 24.8f, Rear = 30.8f, HalfWidth = 6, StairWidth = 3.6f;
    public Collider railing;

    public static float Surface(Vector3 p)
    {
        if (p.z < Front || p.z > Rear) return 0;
        return Rise * Mathf.Clamp01((HalfWidth + StairWidth - Mathf.Abs(p.x)) / StairWidth);
    }

    int Mask;
    void Awake() => Mask = LayerMask.GetMask("ArenaObstacle");
    static readonly Vector3 Half = new Vector3(.43f, .9f, .43f);

    public Vector3 Resolve(Vector3 from, Vector3 delta, float feet, out float floor)
    {
        // Sweep from the soles upwards. A step at the peak must still clear the obstacle.
        Vector3 p = from;
        for (int i = 0; i < 2 && delta.sqrMagnitude > 1e-10f; i++)
        {
            Vector3 center = new Vector3(p.x, feet + Half.y + .001f, p.z);
            if (!Physics.BoxCast(center, Half, delta.normalized, out var hit, Quaternion.identity,
                delta.magnitude + .015f, Mask, QueryTriggerInteraction.Ignore))
            {
                p += delta;
                break;
            }
            Vector3 advance = delta.normalized * Mathf.Max(0, hit.distance - .015f);
            p += advance;
            delta = Vector3.ProjectOnPlane(delta - advance, hit.normal);
            delta.y = 0;
        }

        floor = Surface(p);
        // Same footprint for support and side contact, including the edges of narrow rails.
        Vector3 start = new Vector3(p.x, feet + .025f, p.z);
        if (Physics.BoxCast(start, new Vector3(Half.x,.01f,Half.z), Vector3.down,
            out var below, Quaternion.identity, feet + .05f, Mask, QueryTriggerInteraction.Ignore))
            floor = Mathf.Max(floor, below.point.y);
        return p;
    }
}
