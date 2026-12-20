using UnityEngine;
using TMPro;

// All classes use the same clock for movement and invulnerability.
// Heights refer to the soles in world space.
internal sealed class FrontierMotion
{
    internal const float JumpHeight = 3f, DodgeSeconds = 1f, RecoverySeconds = 8f;
    const float Radius = .43f, BodyHeight = 1.8f, Skin = .015f;
    static readonly Vector3 HalfBody = new(Radius, BodyHeight * .5f, Radius);
    static readonly Vector3 HalfSoles = new(Radius, .01f, Radius);
    static int Objects, Terrain;

    // PlayerMovement fields can be constructed on Unity's loading thread.
    // Resolve the names on the main thread, before any scene becomes active.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void LoadLayers()
    {
        Objects = LayerMask.GetMask("ArenaObstacle");
        Terrain = LayerMask.GetMask("Ground");
    }
    readonly RaycastHit[] hits = new RaycastHit[16];

    internal bool Grounded { get; private set; } = true;
    internal Vector3 Heading { get; private set; }
    internal float Support { get; private set; }
    bool jumping, rolling;
    float launch, age, downward, distance, progress;
    double end, ready;
    TextMeshProUGUI label;
    int display;

    internal bool Dodging(double now) => rolling && now < end;
    internal float Remaining(double now) => Mathf.Clamp((float)(ready - now), 0f, RecoverySeconds);
    internal float Progress(double now) => Dodging(now) ? Mathf.Clamp01(1 - (float)(end - now) / DodgeSeconds) : 0f;

    internal void Bind(Transform hud)
    {
        Transform button = hud ? hud.Find("Button_Dodge") : null;
        if (button) label = button.GetComponentInChildren<TextMeshProUGUI>(true);
    }

    void UpdateLabel(double now)
    {
        if (!label) return;
        int n = Mathf.CeilToInt(Remaining(now));
        if (display == n) return;
        display = n;
        if (n > 0) label.SetText("{0}s", n);
        else label.text = LocalGameSettings.Text("Unik", "Dodge");
    }

    internal bool Jump(float feet, double now)
    {
        if (!Grounded || Dodging(now)) return false;
        launch = Support = feet;
        age = downward = 0;
        jumping = true;
        Grounded = false;
        return true;
    }

    internal bool Dodge(Vector3 direction, float metres, double now)
    {
        if (now < ready || !Grounded || direction.sqrMagnitude < .0001f) return false;
        Heading = direction.normalized;
        end = now + DodgeSeconds;
        ready = now + RecoverySeconds; // The first second of the cooldown is the roll itself.
        progress = 0;
        distance = metres;
        rolling = true;
        UpdateLabel(now);
        return true;
    }

    internal void Stop()
    {
        // Menu transitions, death or temporarily disabling controls cannot reset the timer.
        rolling = jumping = false;
        downward = 0;
        Grounded = true;
        UpdateLabel(Time.timeAsDouble);
    }

    static float Travel(float t)
    {
        const float brake = .30f, speed = 1f / (1f - .5f * brake);
        return t < 1f - brake ? t * speed : 1f - (1f - t) * (1f - t) * speed / (2f * brake);
    }

    internal Vector3 Tick(Vector3 position, Vector3 velocity, float pivot, float seconds,
        float limit, System.Func<Vector3, float> surface, double now, float dt)
    {
        UpdateLabel(now);
        Vector3 delta = velocity * dt;
        bool roll = rolling;
        if (roll)
        {
            float t = Mathf.Clamp01(1 - (float)(end - now) / DodgeSeconds);
            delta = Heading * (distance * (Travel(t) - Travel(progress)));
            progress = t;
            if (now >= end) rolling = false;
        }

        float feet = position.y - pivot;
        float desired = feet;
        bool descending = false;
        if (jumping)
        {
            float duration = Mathf.Max(.01f, seconds);
            float before = age;
            age += dt;
            // Keep the summit in the swept path even if no frame lands exactly on it.
            float t = before < duration * .5f && age >= duration * .5f
                ? .5f : Mathf.Clamp01(age / duration);
            desired = launch + JumpHeight * Mathf.Sin(Mathf.PI * t);
            descending = t >= .5f;
            if (desired > feet && Physics.BoxCast(
                new Vector3(position.x, feet + BodyHeight - .01f, position.z), HalfSoles,
                Vector3.up, out var ceiling, Quaternion.identity, desired - feet + Skin,
                Objects | Terrain, QueryTriggerInteraction.Ignore))
            {
                desired = feet + Mathf.Max(0, ceiling.distance - Skin);
                jumping = false;
                downward = 0;
            }
        }
        else if (!Grounded)
        {
            downward += 32 * dt;
            desired -= downward * dt;
        }

        float clearance = Mathf.Max(feet, desired);
        Vector3 next = Sweep(position, delta, clearance, limit, !roll, surface);
        if (roll && (next - position - delta).sqrMagnitude > .000001f) distance = 0;
        float floor = Floor(next, clearance, surface);
        bool landing = jumping && descending && desired <= floor + .0002f;
        if (landing)
        {
            jumping = false;
            desired = floor;
        }
        else if (jumping && age >= seconds)
        {
            // A jump from a ledge can finish lower than its take-off point.
            jumping = false;
            downward = Mathf.PI * JumpHeight / Mathf.Max(.01f, seconds);
        }

        // Stay in contact with contiguous downhill ramps, but fall off ledges.
        float snap = Grounded ? .025f + (next - position).magnitude * .85f : .0002f;
        Grounded = !jumping && desired <= floor + snap;
        if (Grounded)
        {
            desired = Support = floor;
            downward = 0;
        }
        next.y = pivot + Mathf.Max(desired, floor);
        return next;
    }

    // Static ground profiles include the command bridge and the variable-height
    // decks on Khepri and in the colony. A crate can support even one planted foot.
    static float Top(RaycastHit hit)
    {
        if (hit.collider is BoxCollider box && box.transform.up.y > .99999f)
            return box.bounds.max.y;
        return hit.point.y;
    }

    float Floor(Vector3 p, float clearance, System.Func<Vector3, float> surface)
    {
        float floor = surface != null ? surface(p) : 0;
        Vector3 origin = new(p.x, clearance + .025f, p.z);
        float depth = Mathf.Max(.05f, clearance - floor + .05f);
        if (Physics.BoxCast(origin, HalfSoles, Vector3.down, out var support,
            Quaternion.identity, depth, Objects, QueryTriggerInteraction.Ignore)
            && support.normal.y > .55f && Top(support) <= clearance + .00025f)
            floor = Mathf.Max(floor, Top(support));
        // A flat Ground platform has the same contact footprint as a crate.
        // On inclines use the centre instead so boots do not hover above a slope.
        if (Physics.BoxCast(origin, HalfSoles, Vector3.down, out var deck,
            Quaternion.identity, depth, Terrain, QueryTriggerInteraction.Ignore)
            && deck.normal.y > .9999f && Top(deck) <= clearance + .00025f)
            floor = Mathf.Max(floor, Top(deck));
        if (Physics.Raycast(origin, Vector3.down, out var ground, depth, Terrain, QueryTriggerInteraction.Ignore)
            && ground.normal.y > .55f && ground.point.y <= clearance + .00025f)
            floor = Mathf.Max(floor, ground.point.y);
        return floor;
    }

    Vector3 Sweep(Vector3 p, Vector3 delta, float clearance, float limit, bool slide, System.Func<Vector3, float> surface)
    {
        for (int pass = 0; pass < 2 && delta.sqrMagnitude > 1e-10f; pass++)
        {
            Vector3 center = new(p.x, clearance + HalfBody.y + .001f, p.z);
            float length = delta.magnitude;
            Vector3 direction = delta / length;
            int count = Physics.BoxCastNonAlloc(center, HalfBody, direction, hits,
                Quaternion.identity, length + Skin, Objects | Terrain, QueryTriggerInteraction.Ignore);
            float nearest = float.PositiveInfinity;
            Vector3 normal = Vector3.zero;
            for (int i = 0; i < count; i++)
            {
                var hit = hits[i];
                if (hit.distance >= nearest || hit.normal.y > .55f) continue;
                // A lateral cast can return the top face we are already standing on
                // as an initial overlap. Only geometry above our soles can block us.
                if (hit.collider.bounds.max.y <= clearance + .00025f) continue;
                // The leading edge of the body reaches a deck before the centre
                // finishes climbing its ramp. Ignore that seam only if the
                // walkable ground profile reaches the same height there.
                if (Grounded && surface != null && (Terrain & (1 << hit.collider.gameObject.layer)) != 0 &&
                    hit.collider.bounds.max.y <= clearance + .35f &&
                    surface(p + direction * (hit.distance + Radius + Skin)) >= hit.collider.bounds.max.y - .001f)
                    continue;
                // PhysX reports distance zero with a synthetic reverse normal for
                // casts starting inside the ground mesh on grades.
                if (hit.distance == 0 && hit.point == Vector3.zero &&
                    (Terrain & (1 << hit.collider.gameObject.layer)) != 0) continue;
                nearest = hit.distance;
                normal = hit.normal;
            }
            if (float.IsPositiveInfinity(nearest)) { p += delta; break; }
            Vector3 step = direction * Mathf.Max(0, nearest - Skin);
            p += step;
            if (!slide) break;
            normal.y = 0;
            if (normal.sqrMagnitude < .0001f) break;
            delta = Vector3.ProjectOnPlane(delta - step, normal.normalized);
        }
        p.x = Mathf.Clamp(p.x, -limit, limit);
        p.z = Mathf.Clamp(p.z, -limit, limit);
        return p;
    }
}

