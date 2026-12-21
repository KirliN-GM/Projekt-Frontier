namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

public partial class EnemyMovement : MonoBehaviour
{
    internal global::FoeAgent agent;
    internal bool Stunned => Time.time < stunnedUntil;
    public Transform target;
    public PlayerHealth playerHealth;
    public float moveSpeed = 2f;
    public float stoppingDistance = 1.5f;

    // The hangar shell extends beyond the prefab's capsule. Work on the same
    // horizontal plane as HangarRoutes even on ramps and during the hover cycle.
    internal const float DroneSpacing = 1.65f;
    const float PersonalSpace = 1.94f;
    static readonly List<EnemyMovement> Active = new List<EnemyMovement>(8);

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ClearActive() { Active.Clear(); Occupied.Clear(); }

    // A sentry still occupies space while waiting for its turn. Only moving
    // actors take part in the attack queue, flanking and dodge calculations.
    static readonly List<EnemyMovement> Occupied = new(32);
    internal static IReadOnlyList<EnemyMovement> Units => Occupied;
    internal static IReadOnlyList<EnemyMovement> AlertUnits => Active;
    float stunnedUntil;
    internal float Recoil { get; private set; }
    internal void SetAlert(bool alert)
    {
        if (alert && agent && (agent.Dead || agent.Returning)) return;
        if(alert) duty=WatchDuty.Alert;
        enabled = alert;
        attack.enabled = alert && !agent;
        if (!alert && !Occupied.Contains(this)) Occupied.Add(this);
    }

    // Keep the posed model visible. Skip distant idle joint animation only.
    // A hit or a fall must always finish, even outside the camera frustum.
    internal bool RestingFarAway => !enabled && target &&
        (target.position-transform.position).sqrMagnitude > 34*34;

    internal void Retire()
    {
        enabled = false;
        Occupied.Remove(this);
    }

    void OnDestroy() => Occupied.Remove(this);

    void OnEnable()
    {
        if (!Active.Contains(this)) Active.Add(this);
        if (!Occupied.Contains(this)) Occupied.Add(this);
    }

    // EnemyHealth disables this component at the beginning of the crash.
    void OnDisable()
    {
        Active.Remove(this);
        Occupied.Remove(this);
        coverUntil = 0;
        evadeStart = evadeEnd = nextEvade = 0;
    }

    EnemyAttack attack;
    internal bool ColonyExposed => attack && attack.Exposed;
    float evadeStart, evadeEnd, nextEvade;
    Vector3 evadePath;
    public bool IsEvading => Time.time < evadeEnd;

    void Awake()
    {
        attack = GetComponent<EnemyAttack>();
        obstacles = LayerMask.GetMask("ArenaObstacle");
    }

    // Only the earliest eligible attacker may begin its warning. A cancelled
    // warning or a despawn cannot leave a permanent owner of the turn.
    internal static bool HasTurn(EnemyAttack candidate)
    {
        for (int i = 0; i < Active.Count; i++)
        {
            var other = Active[i].attack;
            if (!other || other == candidate || !other.UseTelegraph || other.player != candidate.player) continue;
            if (other.Charge > 0 || other.Rushing) return false;
            if (other.LastStrikeTime < candidate.LastStrikeTime && other.InReach()) return false;
        }
        return true;
    }

    // One nearby unit can react to a visible pulse. This is evaluated only on
    // emission, never by polling all projectiles or reading the player's input.
    internal static void OnPlayerPulse(ProjectileMovement pulse) =>
        ReactToStream(pulse.transform.position, pulse.transform.forward, pulse.speed);

    internal static void ReactToStream(Vector3 source, Vector3 path, float speed)
    {
        float grade=path.y/Mathf.Max(.001f,new Vector2(path.x,path.z).magnitude);
        path.y = 0;
        path.Normalize();
        Vector3 side = Vector3.Cross(Vector3.up, path);
        EnemyMovement first = null;
        float nearest = float.PositiveInfinity;
        for (int i = 0; i < Active.Count; i++)
        {
            var unit = Active[i];
            if (!unit || unit.agent || !unit.target || !unit.attack || !unit.attack.UseTelegraph || Time.time < unit.stunnedUntil) continue;
            Vector3 offset = unit.transform.position - source;
            float ahead = Vector3.Dot(path, offset);
            if (ahead <= 0 || ahead >= nearest || Mathf.Abs(offset.y-grade*ahead) > 1.05f ||
                Mathf.Abs(Vector3.Dot(side, offset)) > .62f) continue;
            first = unit;
            nearest = ahead;
        }
        if (!first || first.Heavy || first.attack.Charge > 0 || first.attack.Rushing ||
            first.attack.MeleeAge < .55f || Time.time < first.nextEvade ||
            !first.target.TryGetComponent(out HangarRoutes room) || room.RoomNumber < 2) return;
        float difficulty = room.Difficulty;
        float timeLeft = nearest / Mathf.Max(.1f, speed);
        float reaction = Mathf.Lerp(.30f, .105f, difficulty);
        if (timeLeft < reaction + .17f || timeLeft > Mathf.Lerp(.47f, .72f, difficulty)
            || ArenaObstacleMotion.BlocksSight(source, first.transform.position)) return;
        Vector3 start = first.transform.position;
        start.y = 1;
        if (Vector3.Dot(side, start - source) < 0) side = -side;
        for (int j = 0; j < 2; j++, side = -side)
        {
            Vector3 destination = ArenaObstacleMotion.Move(start, side * 1.12f, .52f);
            Vector3 roomToMove = first.LimitTravel(start, destination) - start;
            if (Vector3.Dot(roomToMove, side) < .88f) continue;
            first.evadePath = roomToMove;
            first.evadeStart = Time.time + reaction;
            first.evadeEnd = first.evadeStart + .285f;
            first.nextEvade = first.evadeEnd + Mathf.Lerp(5.5f, 2.4f, difficulty) *
                (first.Prowler ? .72f : 1f);
            break;
        }
    }

    public EnemyRole Role { get; private set; }
    bool Heavy => Role is EnemyRole.Regent or EnemyRole.Titan or EnemyRole.Warden or EnemyRole.Borer;
    bool Prowler => Role is EnemyRole.Stalker or EnemyRole.Skitter;
    internal void Configure(EnemyRole role) => Role = role;
    static readonly Collider[] CoverCandidates = new Collider[32];
    int obstacles;
    Vector3 shelter;
    float coverUntil, checkCover;
    int orbitSign;
    internal bool InCover => Time.time < coverUntil;

    // A unit leaving the front of the pack may withdraw to a nearby solid.
    // Prefer a short, reachable path and discard a hiding spot if exposed.
    bool FindCover(Vector3 from, Vector3 player)
    {
        int count = Physics.OverlapSphereNonAlloc(from, 5.4f, CoverCandidates,
            obstacles, QueryTriggerInteraction.Ignore);
        float best = 6.3f;
        for (int i = 0; i < count; i++)
        {
            Collider item = CoverCandidates[i];
            Bounds b = item.bounds;
            if (b.size.x > 8 || b.size.z > 8 || b.max.y < .91f) continue;
            Vector3 center = b.center; center.y = 1;
            Vector3 away = (center - player).normalized;
            float radius = Mathf.Abs(away.x) * b.extents.x + Mathf.Abs(away.z) * b.extents.z;
            Vector3 side = Vector3.Cross(Vector3.up, away);
            for (int j = -1; j <= 1; j += 2)
            {
                Vector3 p = center + away * (radius + .76f) + side * (.7f * j);
                float distance = (from - p).magnitude;
                if (distance >= best || distance < .12f || (p - player).sqrMagnitude < 7 ||
                    Physics.CheckSphere(p, .63f, obstacles, QueryTriggerInteraction.Ignore) ||
                    !ArenaObstacleMotion.BlocksSight(p, player)) continue;
                // Don't select an unreachable spot on the far side of a wall.
                if (Physics.SphereCast(from, .43f, p - from, out _, distance, obstacles,
                    QueryTriggerInteraction.Ignore)) continue;
                shelter = p;
                best = distance;
            }
        }
        if (best >= 6.3f) return false;
        coverUntil = Time.time + Mathf.Min(3.9f, best / Mathf.Max(1f, moveSpeed * .75f) + 1.25f);
        return true;
    }

    Vector3 ApproachPoint(Vector3 position, Vector3 goal, HangarRoutes routes)
    {
        Vector3 radius = position - goal;
        if (!attack || !attack.enabled || !attack.UseTelegraph)
            return routes.Waypoint(position, goal);
        if (routes.RoomNumber == 1 && (radius.sqrMagnitude > 64 || ArenaObstacleMotion.BlocksSight(position,goal)))
            return routes.Waypoint(position,goal);
        if (Role == EnemyRole.Regent)
        {
            // The broad command lane gives the Regent room to shift its weight
            // without driving its outer arms through the side consoles.
            float flankTime = Time.time - attack.LastStrikeTime;
            float angle = Time.time*.66f;
            float stand = attack.IsRush && flankTime < 1.8f ? 12 : 9.5f + 2.2f*Mathf.Cos(angle);
            float x = goal.x + (position.x < goal.x ? -stand : stand);
            return new Vector3(Mathf.Clamp(x,177,221),1,8 + 3.65f * Mathf.Sin(angle));
        }
        if (Role == EnemyRole.Titan)
        {
            Vector3 center = attack.ColonyBoss ? attack.ArenaCenter : new Vector3(0,1,DuneWorld.Origin + 234);
            Vector3 away = radius.sqrMagnitude < .01f ? Vector3.forward : radius.normalized;
            return attack.DuelDestination(center,goal,away);
        }
        Vector3 radial = radius.sqrMagnitude > .0001f ? radius.normalized : Vector3.back;
        Vector3 tangent = Vector3.Cross(Vector3.up, radial);
        int rank = Active.IndexOf(this);
        if (orbitSign == 0) orbitSign = (rank & 1) == 1 ? -1 : 1;
        bool lead = true;
        int peers = 0;
        float spread = 0;
        for (int i = 0; i < Active.Count; i++)
        {
            var other = Active[i];
            if (other == this || !other || other.target != target || !other.attack || other.InCover) continue;
            Vector3 relative = other.transform.position - goal;
            relative.y = 0;
            if (relative.sqrMagnitude > 144) continue;
            peers++;
            bool waited = other.attack.LastStrikeTime < attack.LastStrikeTime ||
                (other.attack.LastStrikeTime == attack.LastStrikeTime && i < rank);
            if (other.attack.Charge > 0 || (waited && relative.sqrMagnitude < 64)) lead = false;
            relative.Normalize();
            float side = Vector3.Dot(relative, tangent);
            float sign = Mathf.Abs(side) < .025f ? (i < rank ? 1 : -1) : Mathf.Sign(side);
            spread -= sign * Mathf.Clamp01(Vector3.Dot(relative, radial) + .22f);
        }

        if (peers == 0 || radius.sqrMagnitude > 144) coverUntil = 0;
        else if (!IsEvading && !Prowler && Time.time >= checkCover &&
            (!lead || Time.time - attack.LastStrikeTime < .8f))
        {
            checkCover = Time.time + 4.7f + .35f * rank;
            FindCover(position, goal);
        }
        if (InCover)
        {
            if (ArenaObstacleMotion.BlocksSight(shelter, goal))
                return (shelter - position).sqrMagnitude < .018f ? position : shelter;
            coverUntil = 0;
        }

        if (radius.sqrMagnitude > 144 || ArenaObstacleMotion.BlocksSight(position, goal))
            return routes.Waypoint(position, goal);
        bool retreat = Time.time - attack.LastStrikeTime < 1;
        bool flank = peers > 0 && (!lead || retreat);
        if (attack.CloseFighter)
        {
            // Release the lane after a strike, successful or not. On the
            // next approach, gradually straighten the flank into a short
            // final step, so crowd steering cannot leave us beyond reach.
            if (attack.MeleeAge < .78f)
                return position + radial*.9f + tangent*(orbitSign*.62f);
            if (!flank)
            {
                float bend = Mathf.SmoothStep(0,1,Mathf.InverseLerp(2.2f,6f,radius.magnitude));
                float offset = orbitSign*1.6f + Mathf.Clamp(spread,-1,1)*.65f;
                if(Role==EnemyRole.Skitter)
                {
                    if(MissionTravel.Map==5)offset+=Mathf.Sin(Time.time*3.1f+scanSeed)*1.59f;
                    if(MissionTravel.Map==6)offset*=1.83f;
                    if(MissionTravel.Map==9)offset*=.4f;
                }
                if(MissionTravel.Map==7)offset*=.29f;
                return goal + radial*1.62f + tangent*(bend*offset);
            }
        }
        float standOff = Heavy ? (flank ? 7.6f : 5.6f)
            : Role == EnemyRole.Drone ? (flank ? 6.8f : 5.25f)
            : Role == EnemyRole.Seeker ? (flank ? 6.5f : 4.65f)
            : flank ? 3.9f : Prowler ? 1.75f : 1.97f;
        float arc = Mathf.Clamp(spread, -1, 1);
        if (flank) arc += orbitSign * (Prowler ? 3.8f : 2.45f);
        else if (Prowler && radius.sqrMagnitude > 13) arc += orbitSign * 2.6f;
        if(!attack.CloseFighter && Role==EnemyRole.Skitter)
        {
            // Flight and prowl cycles only choose an approach point. A charge
            // still uses the fixed warning and the same turn queue as before.
            if(MissionTravel.Map==4)
            {
                standOff=retreat?8.7f:flank?6:4.7f;
                arc=orbitSign*(retreat?5.3f:flank?4.25f:1.75f)*Mathf.Min(1,radius.magnitude*.19f);
            }
            else if(MissionTravel.Map==7)arc*=.18f;
            else if(MissionTravel.Map==8)arc+=1.51f*Mathf.Sin(Time.time*2.69f+scanSeed);
            else if(MissionTravel.Map==10)
            {
                standOff=flank?5.8f:4.4f;
                arc=orbitSign*(flank?4.1f:2.08f)*Mathf.Cos(Time.time*1.87f+scanSeed);
            }
        }
        if(Role==EnemyRole.Borer)
        {
            if(MissionTravel.Map==8) {standOff=8.5f; arc+=Mathf.Sin(Time.time*1.84f)*2.6f;}
            if(MissionTravel.Map==9)standOff=flank?10.3f:7.85f;
            if(MissionTravel.Map==10)standOff=retreat?11.2f:8.8f;
        }
        Vector3 slot = goal + radial * standOff + tangent * arc;
        return (slot - position).sqrMagnitude < .0036f ? position : slot;
    }

    void Update()
    {
        if (agent || Time.time < stunnedUntil) return;
        if (Time.deltaTime <= 0 || !target || !playerHealth || playerHealth.CurrentHealth <= 0f)
            return;

        Vector3 position = transform.position;
        Vector3 goal = target.position;
        goal.y = position.y;
        bool approach = Vector3.Distance(position, goal) > stoppingDistance ||
            ArenaObstacleMotion.BlocksSight(position, goal);
        bool hangar = target.TryGetComponent(out HangarRoutes routes);
        if (hangar && attack && (attack.Rushing || attack.MeleeAge < .28f ||
            ((Role==EnemyRole.Titan || Role==EnemyRole.Regent) && attack.Exposed))) return;
        if (!approach && !hangar) return;

        float distance = moveSpeed * Time.deltaTime;
        Vector3 delta;
        if (hangar)
        {
            position.y = goal.y = 1;
            if(attack && Role==EnemyRole.Titan)distance*=attack.GraftRate;
            if (evadeEnd > 0 && Time.time - Time.deltaTime < evadeEnd)
            {
                float a = Mathf.InverseLerp(evadeStart, evadeEnd, Time.time - Time.deltaTime);
                float b = Mathf.InverseLerp(evadeStart, evadeEnd, Time.time);
                delta = evadePath * (Mathf.SmoothStep(0, 1, b) - Mathf.SmoothStep(0, 1, a));
            }
            else
            {
                distance *= Mathf.Lerp(.55f, 1, routes.Difficulty);
                bool charging = attack && attack.Charge > 0;
                Vector3 point = charging ? position : ApproachPoint(position, goal, routes);
                if (point == goal && !approach) point = position;
                delta = Vector3.MoveTowards(position, point, distance) - position;
                if (!charging) delta = Steer(position, delta, distance);
            }
        }
        else delta = Vector3.MoveTowards(position, goal, distance) - position;
        if (delta.sqrMagnitude < 1e-10f) return;

        Vector3 reached = ArenaObstacleMotion.Move(position, delta, .42f, true);
        if (hangar)
        {
            reached = LimitTravel(position, reached);
            // Do not let a crowded doorway push an NPC through a stationary scout.
            Vector3 gap = position - goal;
            float clearance = Role == EnemyRole.Titan ? 4.15f : Role == EnemyRole.Regent ? 2.45f : 1.22f;
            if ((reached - goal).sqrMagnitude < clearance * clearance &&
                (reached - goal).sqrMagnitude < gap.sqrMagnitude) reached = position;
        }
        Vector3 direction = reached - position;
        if (hangar) reached.y += CommandBridge.Surface(reached);
        transform.position = reached;
        if (direction.sqrMagnitude > .000001f) transform.rotation = Quaternion.LookRotation(direction);
    }

    // Apply the push on the same collision plane and against the same
    // occupied discs as normal navigation. Sentries keep their place in the
    // attack queue even when the wave physically moves them.
    internal System.Collections.IEnumerator PushAway(EnemyHealth hp, Vector3 away, float strength)
    {
        bool boss = agent ? agent.Boss : Role is EnemyRole.Titan or EnemyRole.Regent;
        bool armored = agent ? agent.Weight == 2 : Heavy;
        float weight = boss ? .13f : armored ? .60f : 1f;
        float distance = strength*weight;
        float duration = boss ? .25f : .48f;
        float start = Time.time;
        stunnedUntil = start + (boss ? .34f : armored ? .78f : 1.05f);
        if (agent) agent.CancelAttack(); else attack.Stagger(stunnedUntil);
        coverUntil = evadeStart = evadeEnd = 0;
        Vector3 direction = away.normalized;
        float radius = agent ? agent.Radius : boss ? (Role==EnemyRole.Titan ? 2f : 1.72f) : armored ? .62f : .5f;
        float last = 0;
        bool stopped = false;
        while (this && hp && !hp.IsDead)
        {
            float t = Mathf.Clamp01((Time.time-start)/duration);
            float travel = t*(2-t);
            Recoil = Mathf.Sin(t*Mathf.PI)*(boss ? .27f : armored ? .65f : 1);
            float step = distance*(travel-last);
            if (!stopped && step>.00001f)
            {
                var p = transform.position;
                p.y = 1;
                if (Physics.SphereCast(p,radius,direction,out var wall,step+.05f,obstacles,QueryTriggerInteraction.Ignore))
                {
                    step = Mathf.Max(0,wall.distance-.05f);
                    stopped = true;
                }
                var end = LimitTravel(p,p+direction*step);
                end.y += CommandBridge.Surface(end);
                transform.position = end;
            }
            if (t >= 1) break;
            last = travel;
            yield return null;
        }
        if (this) Recoil=0;
    }

    internal Vector3 RushStep(Vector3 delta, float radius)
    {
        Vector3 position=transform.position;
        position.y=1;
        Vector3 next=LimitTravel(position,ArenaObstacleMotion.Move(position,delta,radius));
        Vector3 away=next-target.position;away.y=0;
        Vector3 before=position-target.position;before.y=0;
        float stop = Role == EnemyRole.Titan ? 2.72f : Role == EnemyRole.Regent ? 2.36f : 1.16f;
        if(away.sqrMagnitude < stop*stop && away.sqrMagnitude<before.sqrMagnitude)
        {
            float f=Mathf.Clamp01((before.magnitude-stop)/Mathf.Max(.001f,before.magnitude-away.magnitude));
            next=Vector3.Lerp(position,next,f);
        }
        next.y+=CommandBridge.Surface(next);
        transform.position=next;
        return next;
    }

    Vector3 Steer(Vector3 position, Vector3 step, float distance)
    {
        // Only a handful of drones share a room. Iterate the live units without
        // allocating an overlap query or including the player's collider.
        Vector3 correction = Vector3.zero;
        Vector3 path = step.normalized;
        for (int i = 0; i < Active.Count; i++)
        {
            var other = Active[i];
            if (other == this || !other || other.target != target) continue;
            Vector3 away = position - other.transform.position;
            away.y = 0;
            float sq = away.sqrMagnitude;
            float range = PersonalSpace + distance;
            if (sq > range * range) continue;

            float gap = Mathf.Sqrt(sq);
            Vector3 outward = gap > .0001f ? away / gap : (i < Active.IndexOf(this) ? Vector3.right : Vector3.left);
            float pressure = Mathf.Clamp01((PersonalSpace - gap) / (PersonalSpace - DroneSpacing));
            float closing = -Vector3.Dot(path, outward);
            if (closing > 0)
            {
                // Bias an obstructed follower toward the nearer open side.
                // Alternating list order breaks the tie in a perfectly straight queue.
                Vector3 side = Vector3.Cross(Vector3.up, outward);
                float alignment = Vector3.Dot(side, path);
                if (alignment < -.001f || (Mathf.Abs(alignment) <= .001f && (Active.IndexOf(this) & 1) == 1))
                    side = -side;
                float steer = Mathf.Clamp01((PersonalSpace + distance - gap) / (PersonalSpace - DroneSpacing));
                correction += (side + outward * .8f) * (steer * closing * distance);
            }
            // Also separate a stationary group after a spawn or a scene reload.
            correction += outward * (pressure * distance * (gap < DroneSpacing ? 1f : .45f));
        }
        return Vector3.ClampMagnitude(step + correction, distance);
    }

    Vector3 LimitTravel(Vector3 from, Vector3 to)
    {
        // A wall slide may have redirected the requested step. Sweep the
        // resulting segment against each occupied disc, keeping its safe prefix.
        Vector3 step = to - from;
        float lengthSq = step.sqrMagnitude;
        if (lengthSq < 1e-10f) return from;
        float fraction = 1;
        for (int i = 0; i < Occupied.Count; i++)
        {
            var other = Occupied[i];
            if (other == this || !other || other.target != target) continue;
            Vector3 away = from - other.transform.position;
            away.y = 0;
            float toward = -Vector3.Dot(away, step);
            if (toward <= 0) continue;
            float space = DroneSpacing;
            if (Role == EnemyRole.Borer) space += .52f;
            if (other.Role == EnemyRole.Borer) space += .52f;
            if (Role == EnemyRole.Titan || other.Role == EnemyRole.Titan) space = 4.65f;
            float margin = away.sqrMagnitude - space * space;
            if (margin <= 0) return from;
            float discriminant = toward * toward - lengthSq * margin;
            if (discriminant <= 0) continue;
            float entry = margin / (toward + Mathf.Sqrt(discriminant));
            fraction = Mathf.Min(fraction, entry);
        }
        return from + step * fraction;
    }
}
}
