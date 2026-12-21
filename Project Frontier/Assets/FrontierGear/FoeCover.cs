using UnityEngine;
using Campaign = Frontier.Campaign;

// Local, collision-checked cover routes. Never replace the shared pursuit
// grid's goal with a different one for every guard on a crowded map.
public sealed partial class FoeMotor
{
    enum Phase : byte { Free, Withdraw, Wait, Peek, Aim }
    Phase cover;
    Collider shelter;
    Vector3 concealed, exposed;
    float searchAt, deadline, checkSight;
    static readonly Collider[] nearbyCover = new Collider[32];

    public bool OnGantry => unit.Campaign && Campaign.GantryGuard.HasDecks(unit.Map) && actor.TryGetComponent(out Campaign.GantryGuard _);
    public bool UnderCover => cover is Phase.Withdraw or Phase.Wait or Phase.Peek;

    void ReleaseCover()
    {
        if (cover == Phase.Free) return;
        cover = Phase.Free;
        shelter = null;
        searchAt = Time.time + 2.85f + seed * 1.65f;
    }

    static bool Occludes(Collider item, Vector3 hide, Vector3 enemy, int mask)
    {
        return Physics.Linecast(enemy, hide, out var hit, mask, QueryTriggerInteraction.Ignore) &&
            hit.collider == item;
    }

    static bool Open(Vector3 p, Vector3 q, float radius, int mask)
    {
        var offset = q - p;
        return !Physics.CheckSphere(q, radius, mask, QueryTriggerInteraction.Ignore) &&
            (offset.sqrMagnitude < .0001f || !Physics.SphereCast(p, radius, offset, out _,
                offset.magnitude, mask, QueryTriggerInteraction.Ignore));
    }

    // Work on the reference movement plane, but verify lines of fire at the
    // real elevation of each fighter. Test both sides against the capsule,
    // the actual projectile envelope and the weapon's effective reach.
    static bool TryEdge(Collider item, int edge, Vector3 from, Vector3 enemy, float body,
        float range, int mask, out Vector3 hide, out Vector3 peek)
    {
        hide = peek = default;
        Bounds bounds = item.bounds;
        if (bounds.max.y < from.y + .09f || bounds.min.y > from.y ||
            bounds.size.x > 10 || bounds.size.z > 10 ||
            item.TryGetComponent(out Campaign.HangarBlast _) || item.TryGetComponent(out HangarBlast _))
            return false;

        Vector3 away = Flat(bounds.center - enemy);
        float distance = away.magnitude;
        if (distance < 3.2f) return false;
        away /= distance;
        Vector3 right = Vector3.Cross(Vector3.up, away) * edge;
        var ext = bounds.extents;
        float halfWidth = Mathf.Abs(right.x) * ext.x + Mathf.Abs(right.z) * ext.z;
        if (halfWidth < Mathf.Max(.48f, body * .8f)) return false;
        float depth = Mathf.Abs(away.x) * ext.x + Mathf.Abs(away.z) * ext.z;
        var rear = Plane(bounds.center) + away * (depth + body + .19f);
        hide = rear + right * Mathf.Max(0, halfWidth - body - .27f);
        if ((hide - Plane(from)).sqrMagnitude > 5.2f * 5.2f) return false;
        float spread = (halfWidth + .26f) * (distance + depth + body + .19f) / Mathf.Max(1f,distance-depth);
        peek = rear + right * Mathf.Max(spread, halfWidth + body + .22f);
        if ((peek-hide).sqrMagnitude > 3.5f * 3.5f ||
            (peek-Plane(enemy)).sqrMagnitude > range*range) return false;
        var held = hide; held.y = from.y;
        var fire = peek; fire.y = from.y;
        return Occludes(item,held,enemy,mask) && Open(Plane(from),hide,body,mask)
            && Open(hide,peek,body,mask) && Open(enemy,fire,.23f,mask);
    }

    bool FindEdge(Vector3 from, Vector3 threat, float reach)
    {
        float best = float.MaxValue;
        int n = Physics.OverlapSphereNonAlloc(from, 5.2f, nearbyCover, walls, QueryTriggerInteraction.Ignore);
        for (int i=0;i<n;i++)
        {
            Collider item = nearbyCover[i];
            nearbyCover[i] = null;
            if (!item || item == shelter) continue;
            for (int edge=-1;edge<=1;edge+=2)
            {
                if (!TryEdge(item,edge,from,threat,unit.Radius,reach-.2f,walls,out var hide,out var peek)) continue;
                float score = (hide - Plane(from)).sqrMagnitude + .4f * (peek - hide).sqrMagnitude;
                if (score >= best || Mathf.Abs(unit.Ground(hide)+1-from.y)>.25f ||
                    Mathf.Abs(unit.Ground(peek)+1-from.y)>.25f || Occupied(hide,peek)) continue;
                shelter = item;
                best = score;
                concealed = hide;
                exposed = peek;
            }
        }
        if (!shelter) return false;
        StopManeuver();
        cover = Phase.Withdraw;
        deadline = Time.time + .6f + (concealed-Plane(from)).magnitude / unit.Speed;
        return true;
    }

    bool Occupied(Vector3 hide,Vector3 peek)
    {
        for(int i=0;i<Count;i++)
        {
            var other=Other(i);
            if(!other || other==unit || other.Dead || other.Target!=unit.Target || other.Returning) continue;
            var at=Plane(other.transform.position);
            float margin=unit.Radius+other.Radius+.12f;
            if((hide-at).sqrMagnitude < margin*margin || (peek-at).sqrMagnitude < margin*margin) return true;
        }
        return false;
    }

    // True transfers movement to this routine. Only Aim may start an attack.
    public bool TakeCover(float reach)
    {
        var now = Time.time;
        if (cover == Phase.Free && now < searchAt) return false;
        var from = actor.position;
        var p = Plane(from);
        var target = unit.Target.position;
        var approach = Plane(target)-p;
        if (unit.Boss || reach < 5f || approach.sqrMagnitude < 4.1f*4.1f ||
            approach.sqrMagnitude > reach*reach || OnGantry)
        {
            ReleaseCover();
            return false;
        }
        if (cover == Phase.Free)
        {
            searchAt = now + .91f + seed * .67f;
            if (!unit.Wounded && unit.AttacksStarted == 0 &&
                Vector3.Dot(unit.Target.forward, -approach.normalized) < .57f) return false;
            if (!FindEdge(from,target,reach)) return false;
            checkSight = now + .13f;
        }
        if (!shelter || !shelter.enabled || !shelter.gameObject.activeInHierarchy ||
            (now >= deadline && cover != Phase.Wait))
        {
            ReleaseCover();
            return false;
        }
        if (now >= checkSight)
        {
            checkSight = now + .13f;
            var held = concealed; held.y = unit.Ground(held)+1;
            var fire = exposed; fire.y = unit.Ground(fire)+1;
            if (!Occludes(shelter,held,target,walls) || !Open(target,fire,.23f,walls) ||
                Flat(fire-target).sqrMagnitude > reach*reach)
            {
                ReleaseCover();
                return false;
            }
        }
        Turn(approach);
        if (cover == Phase.Wait && now >= deadline)
        {
            cover = Phase.Peek;
            deadline = now + .55f + (exposed-p).magnitude / unit.Speed;
        }
        if (cover == Phase.Wait || cover == Phase.Aim) return true;
        var gap = (cover == Phase.Withdraw ? concealed : exposed)-p;
        if (gap.sqrMagnitude > .009f)
        {
            Travel(p,Vector3.ClampMagnitude(gap,unit.Speed * Time.deltaTime),false);
            return true;
        }
        if (cover == Phase.Withdraw)
        {
            cover = Phase.Wait;
            deadline = now + .38f + .38f * seed;
        }
        else
        {
            cover = Phase.Aim;
            deadline = now + 1.75f;
        }
        return true;
    }

    public void BeginVolley()
    {
        StopManeuver();
        ReleaseCover();
    }

#if UNITY_EDITOR
    // A real physics fixture outside every mission, including denied peeks
    // and a destroyed obstacle. Called by Frontier / Test bestiariusza.
    internal static void VerifyCover()
    {
        int layer = LayerMask.NameToLayer("ArenaObstacle"), mask = 1 << layer;
        var obstacle = new GameObject("Test / firing corner") {layer = layer};
        var block = obstacle.AddComponent<BoxCollider>();
        var shot = new Vector3(0,1,-620);
        var from = shot + new Vector3(.35f,0,9);
        obstacle.transform.position = shot + Vector3.forward * 6;
        block.size = new Vector3(3.2f,2.4f,1.3f);
        try
        {
            Physics.SyncTransforms();
            VerifyTactics(shot,mask);
            for(int edge=-1;edge<=1;edge+=2)
            {
                if (!TryEdge(block,edge,from,shot,.55f,13,mask,out var hide,out var peek) ||
                    hide.x * edge < 0 || peek.x * edge < 1.6f || !Physics.Linecast(shot,hide,mask) ||
                    Physics.Linecast(shot,peek,mask) || TryEdge(block,edge,from,shot,.55f,6,mask,out _,out _))
                    throw new System.InvalidOperationException("Frontier / invalid cover edge");
            }
            block.enabled = false;
            if (TryEdge(block,1,from,shot,.55f,13,mask,out _,out _))
                throw new System.InvalidOperationException("Frontier / destroyed cover retained");
            Debug.Log("Frontier / Cover / OK / both firing edges, approach, range, destroyed obstacle");
        }
        finally { block.enabled=false; Object.Destroy(obstacle); }
    }
#endif
}
