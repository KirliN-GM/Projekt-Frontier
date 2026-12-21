namespace Frontier.Campaign
{
using UnityEngine;

// The movement and navigation casts stay on the original horizontal plane.
public sealed class CommandBridge : MonoBehaviour
{
    public const float Rise = .9f;
    public const float Front = 24.8f, Rear = 30.8f, HalfWidth = 6, StairWidth = 3.6f;
    public Collider railing;

    public static float Surface(Vector3 p)
    {
        if (GantryGuard.HasDecks(MissionTravel.Map)) return GantryGuard.Surface(p);
        if (MissionTravel.Map>=3 && p.z>=DuneWorld.Origin) return ColonyTraversal.Height(p.z-DuneWorld.Origin);
        if (p.z>500 || (p.x>=26 && p.z<60)) return EarlyRoute.Height(p);
        if (p.z < Front || p.z > Rear) return 0;
        return Rise * Mathf.Clamp01((HalfWidth + StairWidth - Mathf.Abs(p.x)) / StairWidth);
    }

    // Both the original transverse stair and the longitudinal slides need
    // a local tangent for grounded decals, shadows and resting creatures.
    public static Quaternion Incline(Vector3 point)
    {
        Vector3 axis=point.z>500 ? Vector3.forward : Vector3.right;
        float rise=Surface(point+axis*.4f)-Surface(point-axis*.4f);
        if(Mathf.Abs(rise)<.0001f) return Quaternion.identity;
        return Quaternion.FromToRotation(Vector3.up,Vector3.up*.8f-axis*rise);
    }

    public Vector3 Resolve(Vector3 from, Vector3 delta, float jump)
    {
        // Only the front railing can be bypassed. All other obstacles still block.
        float clearance = from.z >= Front ? .78f : 1.68f;
        bool vault = jump >= clearance;
        Vector3 p = ArenaObstacleMotion.Move(from, delta, .43f, false, vault ? railing : null);
        if (!vault && Mathf.Abs(p.x) < HalfWidth + .4f && Mathf.Abs(p.z - Front) < .54f)
            p.z = Front + (p.z >= Front ? .54f : -.54f);
        return p;
    }
}
}
