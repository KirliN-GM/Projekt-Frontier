using UnityEngine;

internal static class ArenaObstacleMotion
{
    private static readonly int ObstacleMask = LayerMask.GetMask("ArenaObstacle");
    private const float Skin = 0.035f;

    public static bool BlocksSight(Vector3 from, Vector3 to) =>
        Physics.Linecast(from - Vector3.up * 0.25f, to - Vector3.up * 0.25f,
            ObstacleMask, QueryTriggerInteraction.Ignore);

    public static Vector3 Move(Vector3 position, Vector3 delta, float radius, bool steerAround = false)
    {
        if (!Cast(position, delta, radius, out RaycastHit hit))
            return position + delta;

        float distance = delta.magnitude;
        float allowed = Mathf.Max(0f, hit.distance - Skin);
        Vector3 approach = delta * (allowed / distance);
        Vector3 remaining = delta - approach;
        Vector3 normal = Vector3.ProjectOnPlane(hit.normal, Vector3.up).normalized;
        if (normal == Vector3.zero)
            return position + approach;

        Vector3 slide = Vector3.ProjectOnPlane(remaining, normal);
        if (steerAround && slide.magnitude < remaining.magnitude * 0.3f)
        {
            Vector3 tangent = Vector3.Cross(Vector3.up, normal);
            if (Vector3.Dot(tangent, remaining) < 0f)
                tangent = -tangent;
            slide = tangent * remaining.magnitude;
        }

        position += approach;
        if (Cast(position, slide, radius, out RaycastHit slideHit))
            slide = slide.normalized * Mathf.Max(0f, slideHit.distance - Skin);
        return position + slide;
    }

    private static bool Cast(Vector3 position, Vector3 delta, float radius, out RaycastHit hit)
    {
        hit = default;
        float distance = delta.magnitude;
        return distance > 0.0001f && Physics.SphereCast(position, radius, delta / distance, out hit,
            distance + Skin, ObstacleMask, QueryTriggerInteraction.Ignore);
    }
}
