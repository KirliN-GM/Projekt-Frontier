namespace Frontier.Campaign
{
using UnityEngine;

// Resolve parallax and cover once. The laser, projectiles, orb and HUD all
// read the same physical line, independent of the animated wrist and recoil.
internal sealed class AimSweep
{
    readonly Collider[] contact = new Collider[8];
    readonly int solids = LayerMask.GetMask("ArenaObstacle", "Ground");
    readonly int mask = Physics.DefaultRaycastLayers & ~LayerMask.GetMask("Player", "Projectile", "UI");
    public Vector3 Origin { get; private set; }
    public Vector3 Direction { get; private set; }
    public Vector3 Impact { get; private set; }
    public EnemyHealth Target { get; private set; }
    internal HangarBreakable Scenery {get; private set;}
    public bool Clear { get; private set; }

    internal void Resolve(Camera camera, Transform player, Vector3 socket, float barrel, float radius, float range,
        float pitch, bool overhead, bool automatic)
    {
        EnemyHealth previous = Target;
        Target = null;
        Scenery = null;
        Clear = false;
        Origin = Impact = socket;
        Direction = player.rotation * Quaternion.Euler(pitch, 0, 0) * Vector3.forward;
        // Don't let an offset shoulder reach a target through a corner.
        Vector3 chest = player.position;
        chest.y = socket.y;
        Vector3 side = socket - chest;
        if (side.sqrMagnitude > .0001f &&
            Physics.SphereCast(chest, radius, side.normalized, out var wall, side.magnitude, solids, QueryTriggerInteraction.Ignore))
        {
            Impact = wall.point;
            return;
        }
        // In first/third person intersect the line through the exact lens
        // centre. In TOP the neutral shot is level, with optional manual elevation.
        if (!overhead)
        {
            var sight = camera.transform;
            Vector3 axis = sight.forward;
            Vector3 point = Physics.Raycast(sight.position, axis, out var focus, range + 4f, mask, QueryTriggerInteraction.Ignore)
                ? focus.point : sight.position + axis * range;
            Vector3 delta = point - socket;
            if (Vector3.Dot(delta, axis) > .02f) Direction = delta.normalized;
        }

        // SphereCast ignores initial overlap. Never start a pulse on the far
        // side of cover, or miss a small enemy standing inside the barrel.
        int n = Physics.OverlapSphereNonAlloc(socket, radius, contact, mask, QueryTriggerInteraction.Ignore);
        if (n == contact.Length) return;
        if (n > 0)
        {
            for (int i = 0; i < n; i++)
                if (!contact[i].TryGetComponent(out EnemyHealth unit) || !unit.Aimable) return;
            Clear = true;
            if (Visible(camera, socket)) Target = contact[0].GetComponent<EnemyHealth>();
            return;
        }
        Clear = true;
        float reach = range + barrel;
        Trace(camera, socket, barrel, radius, reach);
        if (!automatic || Target || Scenery) return;

        // A direct hit always wins. Only automatic mode may correct the
        // direction towards a visible body. Use the actual collider height
        // on stairs, moving bridges, raised props, jumps and flying units.
        var actors = EnemyMovement.Units;
        Vector3 forward = player.forward, right = player.right;
        float best = float.PositiveInfinity;
        for (int i = 0; i < actors.Count; i++)
        {
            var actor = actors[i];
            if (!actor || actor.target != player || !actor.gameObject.activeInHierarchy) continue;
            Vector3 offset = actor.transform.position - socket;
            float depth = Vector3.Dot(offset, forward);
            if (depth <= .01f || depth > reach + 4f || Mathf.Abs(Vector3.Dot(offset,right)) > .32f * depth + 2.5f) continue;
            if (!actor.TryGetComponent(out EnemyHealth enemy) || !enemy.Aimable ||
                !actor.TryGetComponent(out Collider body) || !body.enabled || body.isTrigger) continue;
            Bounds box = body.bounds;
            Vector3 delta = box.center - socket;
            float distance = delta.magnitude;
            float horizontal = Mathf.Abs(Vector3.Dot(delta, right));
            float width = Mathf.Max(box.extents.x, box.extents.z);
            if (distance > reach + box.extents.magnitude || horizontal > .27f * depth + width) continue;
            float tilt = -Mathf.Atan2(delta.y, depth) * Mathf.Rad2Deg;
            float error = Mathf.Abs(tilt - pitch);
            if (error > 42f) continue;
            float score = horizontal / Mathf.Max(1f, depth) + .0035f * error + distance * .006f;
            if (enemy == previous) score *= .72f;
            if (score >= best) continue;
            // An exposed torso above a balcony can be hit even if the
            // collider's centre is hidden by the edge. Never shoot through it.
            Vector3 lift = Vector3.up * (.65f * box.extents.y);
            if (Acquire(camera, socket, box.center, body, radius, reach, overhead) ||
                Acquire(camera, socket, box.center + lift, body, radius, reach, overhead) ||
                Acquire(camera, socket, box.center - lift, body, radius, reach, overhead)) best = score;
        }
        if (best < float.PositiveInfinity)
            Trace(camera, socket, barrel, radius, reach);
    }

    bool Acquire(Camera camera, Vector3 socket, Vector3 point, Collider body, float radius, float reach, bool overhead)
    {
        if (!Visible(camera,point)) return false;
        Vector3 ray = (point - socket).normalized;
        if (!Physics.SphereCast(socket, radius, ray, out var hit, reach, mask, QueryTriggerInteraction.Ignore) ||
            hit.collider != body || !Visible(camera,hit.point)) return false;
        if (!overhead && Physics.Linecast(camera.transform.position,hit.point,solids,QueryTriggerInteraction.Ignore)) return false;
        Direction = ray;
        return true;
    }

    void Trace(Camera camera, Vector3 socket, float barrel, float radius, float reach)
    {
        float length = barrel;
        Impact = socket + Direction * reach;
        if (Physics.SphereCast(socket, radius, Direction, out var hit, reach, mask, QueryTriggerInteraction.Ignore))
        {
            length = Mathf.Min(length, Mathf.Max(0, hit.distance - .035f));
            Impact = hit.point;
            if (hit.collider.TryGetComponent(out EnemyHealth enemy) && enemy.Aimable && Visible(camera, Impact))
                Target = enemy;
            else if (hit.collider.TryGetComponent(out HangarBreakable prop) && !prop.Broken && Visible(camera,Impact))
                Scenery=prop;
        }
        Origin = socket + Direction * length;
    }

    static bool Visible(Camera camera, Vector3 world)
    {
        Vector3 p = camera.WorldToViewportPoint(world);
        return p.z > 0 && p.x > .01f && p.x < .99f && p.y > .012f && p.y < .985f;
    }
}
}
