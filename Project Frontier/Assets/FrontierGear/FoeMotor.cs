using System.Collections.Generic;
using UnityEngine;
using Campaign = Frontier.Campaign;

// A mission still owns its activation queue. Returning to a post is independent
// of that queue so deactivating an enemy cannot freeze its retreat halfway.
public sealed partial class FoeMotor
{
    readonly FoeAgent unit;
    readonly Transform actor;
    readonly Vector3 post;
    readonly Quaternion heading;
    readonly Campaign.EnemyMovement sentry;
    readonly Campaign.HangarRoutes ship;
    readonly HangarRoutes hangar;
    readonly PlayerHealth pilot;
    readonly float wake, lose, tether, seed, clearance;
    readonly int walls;
    bool engaged, hidden;
    float evadeAt, evadeAge, duration, side;
    Vector3 evade;
    List<Vector3> corners;
    float nextProbe, progressAt;
    Vector3 waypoint, lastProgress;
    public bool Returning { get; private set; }
    public float DodgePose { get; private set; }
    public bool Evading => duration > 0;

    static Vector3 Plane(Vector3 p) { p.y = 1; return p; }
    static Vector3 Flat(Vector3 p) { p.y = 0; return p; }

    public FoeMotor(FoeAgent owner)
    {
        unit = owner;
        actor = owner.transform;
        post = actor.position;
        heading = actor.rotation;
        seed = Mathf.Repeat(post.x * .373f + post.z * .817f, 1);
        side = seed < .5f ? -1 : 1;
        walls = LayerMask.GetMask("ArenaObstacle");
        if (unit.Campaign)
        {
            sentry = owner.GetComponent<Campaign.EnemyMovement>();
            ship = owner.Target.GetComponent<Campaign.HangarRoutes>();
        }
        else
        {
            hangar = owner.Target.GetComponent<HangarRoutes>();
            pilot = owner.Target.GetComponent<PlayerHealth>();
        }

        // Hysteresis prevents immediate reacquisition when an enemy returns.
        // Posterunek is a much smaller arena than the hangar.
        bool small = !unit.Campaign && unit.Map == 2;
        wake = small ? 14 : 26;
        lose = unit.Boss ? 43 : small ? 16 : unit.Campaign && unit.Weight == 2 ? 34 : 30;
        tether = unit.Boss ? 46 : small ? 19 : unit.Weight == 2 ? 38 : 34;
        // The pursuit grid guarantees 0.55 m of clearance along the path.
        clearance = Mathf.Clamp(unit.Radius, .33f, unit.Boss ? 1.15f : .45f);
    }

    void ClearDodge()
    {
        duration = DodgePose = 0;
        StopManeuver();
        ReleaseCover();
    }

    public bool Ready()
    {
        if (unit.Dead || !unit.Target || Time.deltaTime <= 0) return false;
        if (sentry && sentry.Stunned)
        {
            ClearDodge();
            return false;
        }
        if (Returning)
        {
            ReturnStep();
            return false;
        }

        // Wounded includes armor damage to a sentry still waiting for its turn.
        bool active = unit.Active, wounded = unit.Wounded;
        if (!active && !wounded && !engaged) return false;
        Vector3 target = unit.Target.position;
        float ds = Flat(target - actor.position).sqrMagnitude;
        bool lost = ds > lose * lose || Flat(target - post).sqrMagnitude > tether * tether;
        bool invisible = unit.Campaign ? Campaign.HeavyPilot.Hidden : pilot && pilot.Hidden;
        if (lost || (!unit.TargetAlive && !invisible) || (engaged && !active))
        {
            if (engaged || wounded)
            {
                Returning = true;
                ClearDodge();
                unit.CancelAttack();
                unit.Disengage();
                lastProgress = actor.position;
                progressAt = Time.time;
                nextProbe = 0;
                ReturnStep();
            }
            else if (active && unit.Campaign) unit.Disengage();
            return false;
        }
        // Scout camouflage breaks target lock without healing nearby enemies.
        if (invisible)
        {
            if (!hidden) { unit.CancelAttack(); ClearDodge(); }
            hidden = true;
            return false;
        }
        hidden = false;
        if (!active) return false;
        if (!engaged)
        {
            if (!unit.Campaign && !wounded && ds > wake * wake) return false;
            engaged = true;
            attacksAtWake = unit.AttacksStarted;
            thinkAt = 0;
            evadeAt = Time.time + .68f + seed * 1.4f + unit.Weight * .24f;
        }
        if (Evading)
        {
            AdvanceDodge();
            return false;
        }
        return true;
    }

    bool Clear(Vector3 p, Vector3 q)
    {
        Vector3 delta = q - p;
        return delta.sqrMagnitude < .000001f || !Physics.SphereCast(p, clearance, delta, out _, delta.magnitude + .025f,
            walls, QueryTriggerInteraction.Ignore);
    }

    Vector3 Route(Vector3 p, Vector3 q) =>
        ship ? ship.Waypoint(p, q) : hangar ? hangar.Waypoint(p, q) : q;

    // Keep only corners of the outward route. This lets several units retrace
    // a chase around the same obstacle without flooding the map once per home.
    void Record(Vector3 from, Vector3 to)
    {
        corners ??= new List<Vector3>(12) { Plane(post) };
        Vector3 anchor = corners[corners.Count-1];
        if ((to - anchor).sqrMagnitude < .25f) return;
        if (corners.Count > 1 && Clear(to, corners[corners.Count-2]))
        {
            corners.RemoveAt(corners.Count - 1);
            return;
        }
        if (corners.Count < 64 && !Clear(anchor, to)) corners.Add(from);
    }

    void ReturnStep()
    {
        Vector3 p = Plane(actor.position), home = Plane(post);
        float step = Mathf.Max(4.5f, unit.Speed * 1.38f) * Time.deltaTime;
        if ((p - home).sqrMagnitude < .0121f)
        {
            actor.SetPositionAndRotation(post, heading);
            corners?.Clear();
            corners?.Add(home);
            engaged = hidden = Returning = false;
            unit.Refill();
            return;
        }
        if (Flat(actor.position-lastProgress).sqrMagnitude > .16f)
        {
            lastProgress = actor.position;
            progressAt = Time.time;
        }
        if (Time.time >= nextProbe || (p - waypoint).sqrMagnitude < .025f)
        {
            nextProbe = Time.time + .35f;
            waypoint = home;
            if (!Clear(p,home))
            {
                bool found = false;
                if (corners != null)
                {
                    for (int i = corners.Count-1; i > 0; i--)
                    {
                        if ((p-corners[i]).sqrMagnitude < .025f || Clear(p,corners[i-1]))
                        {
                            corners.RemoveAt(i);
                            continue;
                        }
                        if (Clear(p,corners[i])) { waypoint = corners[i]; found = true; }
                        break;
                    }
                }
                if (!found) waypoint = Route(p,home);
            }
        }
        Vector3 dir = waypoint - p;
        Turn(dir);
        // Returning units yield their combat slot and don't wait for a queue of
        // live units to unblock a narrow passage. Static walls still apply.
        Vector3 delta = Vector3.ClampMagnitude(dir, step);
        Vector3 to = Move(p, delta, true, Time.time - progressAt > .65f ? Mathf.Min(.39f, clearance) : clearance);
        if ((to-p).sqrMagnitude < .000001f) nextProbe = 0;
        SetPosition(to);
    }

    void Turn(Vector3 direction)
    {
        if (direction.sqrMagnitude > .00001f)
            actor.rotation = Quaternion.RotateTowards(actor.rotation, Quaternion.LookRotation(direction),
                Time.deltaTime * (660 - 95 * unit.Weight));
    }

    // Evade perpendicular to the actual line of fire. A blocked side is
    // retried on the other side before a cooldown or sound is committed.
    bool TryDodge(Vector3 p, Vector3 axis)
    {
        Vector3 across = Vector3.Cross(Vector3.up, axis);
        float distance = unit.Boss ? 1.82f : 1.59f - unit.Weight * .29f;
        side = -side;
        for (int i=0; i<2; i++, side=-side)
        {
            Vector3 step = across * (side * distance);
            Vector3 available = Constrain(p, Move(p, step, false, clearance)) - p;
            if (Vector3.Dot(available,step) < .68f * distance * distance) continue;
            evade = available;
            evadeAge = 0;
            duration = .28f + unit.Weight * .066f;
            evadeAt = Time.time + duration + 3.9f + unit.Weight * .95f + seed * 1.24f;
            unit.OnDodge();
            AdvanceDodge();
            return true;
        }
        evadeAt = Time.time + .42f;
        return false;
    }

    void AdvanceDodge()
    {
        float a = Mathf.SmoothStep(0,1,evadeAge/duration);
        evadeAge += Time.deltaTime;
        float t = Mathf.Clamp01(evadeAge/duration);
        Slide(evade * (Mathf.SmoothStep(0,1,t)-a));
        DodgePose = side * Mathf.Sin(Mathf.PI * t);
        if (t >= 1) ClearDodge();
    }

    public void Pursue(float stoppingDistance, bool allowDodge, FoeCatalog.Style technique)
    {
        Vector3 p = Plane(actor.position), goal = Plane(unit.Target.position);
        Vector3 toward = goal-p;
        float ds = toward.sqrMagnitude;
        if (Returning || Evading || ds < .00001f) return;
        float distance = Mathf.Sqrt(ds);
        Vector3 axis = toward / distance;
        bool blocked = Physics.Linecast(p,goal,walls,QueryTriggerInteraction.Ignore);
        if (allowDodge && !blocked && ds < 16 * 16 && Time.time >= evadeAt &&
            (Vector3.Dot(unit.Target.forward, -axis) > .67f || Time.time > evadeAt + 1.4f) &&
            TryDodge(p, axis)) return;
        float step = Time.deltaTime * unit.Speed;
        Vector3 direction = blocked ? Route(p,goal)-p : toward;
        Turn(blocked ? direction : axis);
        if (blocked) StopManeuver();
        else if (Maneuver(p, axis, distance, stoppingDistance, technique, step)) return;
        float gap = blocked ? direction.magnitude : Mathf.Max(0,distance - stoppingDistance);
        Vector3 delta = Vector3.ClampMagnitude(direction, Mathf.Min(gap,step));
        delta = Steer(p,delta,step);
        if (delta.sqrMagnitude > .0000001f) Travel(p,delta,true);
    }

    int Count => unit.Campaign ? Campaign.EnemyMovement.Units.Count : EnemyMovement.Units.Count;
    FoeAgent Other(int i) => unit.Campaign ? Campaign.EnemyMovement.Units[i].agent : EnemyMovement.Units[i].agent;

    Vector3 Steer(Vector3 p, Vector3 delta, float step)
    {
        Vector3 force = Vector3.zero;
        Vector3 dir = delta.normalized;
        for (int i=0; i<Count; i++)
        {
            var other = Other(i);
            if (!other || other == unit || other.Dead || other.Target != unit.Target || other.Returning) continue;
            Vector3 away = p - Plane(other.transform.position);
            float min = unit.Radius + other.Radius + .22f;
            if (away.sqrMagnitude > (min+.65f)*(min+.65f)) continue;
            float d = away.magnitude;
            away = d < .0001f ? Vector3.right * side : away/d;
            float closing = Mathf.Max(0,-Vector3.Dot(dir,away));
            Vector3 right = Vector3.Cross(Vector3.up,away);
            float bias = Vector3.Dot(dir,right);
            if (Mathf.Abs(bias) < .015f ? side < 0 : bias < 0) right = -right;
            // Once inside the soft separation ring, remove the inward component.
            // Otherwise a disc touching another disc can pin a whole squad.
            float pressure = Mathf.Clamp01((min-d)*3) + (d <= min ? closing : 0f);
            force += away * pressure +
                right * closing * Mathf.Clamp01((min+.65f-d)*2);
        }
        return Vector3.ClampMagnitude(delta + force * step,step);
    }

    Vector3 Constrain(Vector3 p, Vector3 to)
    {
        Vector3 step = to-p;
        float lengthSq = step.sqrMagnitude;
        if (lengthSq < .00000001f) return p;
        float limit = 1;
        void Clip(Vector3 position, float spacing)
        {
            Vector3 outward = p - Plane(position);
            float inward = -Vector3.Dot(outward,step);
            if (inward <= 0) return;
            float margin = outward.sqrMagnitude - spacing*spacing;
            if (margin <= 0) { limit = 0; return; }
            float disc = inward*inward - lengthSq*margin;
            if (disc > 0) limit = Mathf.Min(limit, margin/(inward+Mathf.Sqrt(disc)));
        }
        Clip(unit.Target.position, unit.Radius + .38f);
        for (int i=0; i<Count; i++)
        {
            var other = Other(i);
            if (!other || other == unit || other.Dead || other.Target != unit.Target || other.Returning) continue;
            Clip(other.transform.position,unit.Radius + other.Radius + .09f);
        }
        return p + step*limit;
    }

    Vector3 Move(Vector3 p, Vector3 delta, bool steer, float radius) =>
        unit.Campaign ? Campaign.ArenaObstacleMotion.Move(p,delta,radius,steer) :
            ArenaObstacleMotion.Move(p,delta,radius,steer);

    void SetPosition(Vector3 p)
    {
        p.y = ship ? 1 + Campaign.CommandBridge.Surface(p) : hangar ? 1 + CommandBridge.Surface(p) : post.y;
        if (unit.Campaign && Campaign.GantryGuard.HasDecks(unit.Map) && actor.TryGetComponent(out Campaign.GantryGuard guard))
            p = guard.Clamp(p);
        actor.position = p;
    }

    Vector3 Travel(Vector3 p, Vector3 delta, bool steer)
    {
        Vector3 end = Constrain(p, Move(p,delta,steer,clearance));
        if ((end-p).sqrMagnitude > .00000001f) { Record(p,end); SetPosition(end); }
        return end-p;
    }

    // Charges use a locked vector, without automatic tangent steering.
    public Vector3 Slide(Vector3 delta) => Travel(Plane(actor.position),Flat(delta),false);
}

