namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// One camera-facing batch for the hangar. The original rigidbodies still own all motion.
[DefaultExecutionOrder(110)]
public sealed class PulseEffects : MonoBehaviour
{
    public static event System.Action<bool> EnemyHit;
    static PulseEffects active;
    const int Capacity = 32;
    const int Traces = 12;
    const int Quads = Capacity * 4 + 8 * 16 + Traces * 4;
    static readonly Color Ice = new Color(.05f, .8f, 1f);
    static readonly Color Hot = new Color(1f, .32f, .075f);

    struct Flight
    {
        public ProjectileMovement motion;
        public Vector3 origin;
    }

    struct Burst
    {
        public Vector3 point, normal;
        public float start, duration;
        public bool hit, defeated, overdrive, kinetic;
    }

    struct Laser
    {
        public Vector3 start, contact, end;
        public float born;
        public bool red, mounted, kinetic;
    }

    readonly List<Laser> lasers = new(Traces);
    readonly List<Flight> flights = new List<Flight>(Capacity);
    readonly List<Burst> bursts = new List<Burst>(8);
    readonly List<Vector3> corners = new List<Vector3>(Quads * 4);
    readonly List<Vector3> tex = new List<Vector3>(Quads * 4);
    readonly List<Color> colors = new List<Color>(Quads * 4);
    readonly List<int> indices = new List<int>(Quads * 6);
    Mesh mesh;
    Material lightMaterial;
    MeshRenderer batch;
    Camera lens;
    ScoutMotion scout;
    Vector3 right, up, forward, eye;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ClearStatics()
    {
        active = null;
        EnemyHit = null;
    }

    static void EnsureBatch()
    {
        if (!active)
            active = new GameObject("Hangar pulse batch").AddComponent<PulseEffects>();
    }

    internal static void LaserPath(Vector3 source, Vector3 contact, Vector3 end, bool red, int count, float period, bool kinetic)
    {
        EnsureBatch();
        if (!active.mesh) return;
        // Group the segments produced by a low refresh frame in the same mesh.
        // Keep separate phases so the boosted stream remains legible at 30 Hz.
        var records = active.lasers;
        for (int i=count-1; i>=0; i--)
        {
            if (records.Count==Traces) records.RemoveAt(0);
            records.Add(new Laser {
                start=source, contact=contact, end=end, red=red, kinetic=kinetic, born=Time.time-i*period
            });
        }
    }

    internal static void LaserImpact(Vector3 point, Vector3 normal, bool red, bool enemy, bool defeated, bool kinetic)
    {
        EnsureBatch();
        if (active.mesh)
        {
            var records = active.bursts;
            if (records.Count==8) records.RemoveAt(0);
            records.Add(new Burst {
                point=point+normal*.05f, normal=normal, start=Time.time, overdrive=red, kinetic=kinetic,
                duration=defeated ? .37f : .092f, hit=enemy, defeated=defeated
            });
        }
        if (enemy) EnemyHit?.Invoke(defeated);
    }

    public static void Attach(GameObject projectile)
    {
        if (!projectile || !projectile.TryGetComponent(out ProjectileMovement motion) || motion.pulseEffects)
            return;
        EnsureBatch();
        motion.pulseEffects = active;
        if (!active.mesh || active.flights.Count >= Capacity) return;
        if (projectile.TryGetComponent(out MeshRenderer original)) original.enabled = false;
        active.flights.Add(new Flight { motion = motion, origin = projectile.transform.position });
    }

    // Physics can recycle a pulse before this frame's LateUpdate.
    internal void Detach(ProjectileMovement motion)
    {
        for (int i=flights.Count-1; i>=0; i--)
            if (flights[i].motion==motion) { flights.RemoveAt(i); return; }
    }

    void Awake()
    {
        scout = FindAnyObjectByType<ScoutMotion>();
        var shader = Resources.Load<Shader>("FrontierPulse");
        if (!shader || !shader.isSupported) return;
        lightMaterial = new Material(shader) { name = "Pulse glow" };
        mesh = new Mesh { name = "Hangar pulses" };
        mesh.MarkDynamic();
        gameObject.AddComponent<MeshFilter>().sharedMesh = mesh;
        batch = gameObject.AddComponent<MeshRenderer>();
        batch.sharedMaterial = lightMaterial;
        batch.shadowCastingMode = ShadowCastingMode.Off;
        batch.receiveShadows = false;
        batch.lightProbeUsage = LightProbeUsage.Off;
        batch.reflectionProbeUsage = ReflectionProbeUsage.Off;
        batch.enabled = false;
    }

    void OnDestroy()
    {
        if (active == this) active = null;
        if (mesh) Destroy(mesh);
        if (lightMaterial) Destroy(lightMaterial);
    }

    internal void Impact(ProjectileMovement motion, Collision collision, bool hit, bool defeated)
    {
        if (mesh)
        {
            Vector3 point = motion.transform.position;
            Vector3 normal = -motion.transform.forward;
            if (collision.contactCount > 0)
            {
                var contact = collision.GetContact(0);
                point = contact.point;
                normal = contact.normal;
            }
            if (bursts.Count == 8) bursts.RemoveAt(0);
            bursts.Add(new Burst
            {
                point = point + normal * .06f, normal = normal, start = Time.time,
                duration = defeated ? .48f : hit ? .3f : .19f, hit = hit, defeated = defeated
            });
        }
        if (hit) EnemyHit?.Invoke(defeated);
    }

    void LateUpdate()
    {
        if (!mesh || (flights.Count + bursts.Count + lasers.Count == 0 && !batch.enabled)) return;
        if (!lens) lens = Camera.main;
        if (!lens) return;
        Transform cameraTransform = lens.transform;
        right = cameraTransform.right;
        up = cameraTransform.up;
        forward = cameraTransform.forward;
        eye = cameraTransform.position;
        corners.Clear(); tex.Clear(); colors.Clear(); indices.Clear();
        if (lasers.Count!=0) DrawLasers();

        for (int i = flights.Count - 1; i >= 0; --i)
        {
            Flight f = flights[i];
            if (!f.motion || !f.motion.pulseEffects) { flights.RemoveAt(i); continue; }
            DrawFlight(f, i == flights.Count - 1);
        }

        for (int i = bursts.Count - 1; i >= 0; --i)
        {
            Burst b = bursts[i];
            float t = (Time.time - b.start) / b.duration;
            if (t >= 1) { bursts.RemoveAt(i); continue; }
            if (Vector3.Dot(b.point - eye, forward) > .25f) DrawBurst(b, Mathf.Max(0, t));
        }

        batch.enabled = corners.Count != 0;
        if (!batch.enabled) return;
        mesh.Clear();
        mesh.SetVertices(corners);
        mesh.SetUVs(0, tex);
        mesh.SetColors(colors);
        mesh.SetTriangles(indices, 0, true);
    }

    void DrawFlight(Flight f, bool latest)
    {
        const float ribbon = 1.65f;
        Vector3 pos = f.motion.transform.position;
        Vector3 travel = pos - f.origin;
        Vector3 tail = pos - Vector3.ClampMagnitude(travel, ribbon);
        float link = 0;
        // After the hand pose and camera update, start the existing glow on the
        // visible prop. Only mesh vertices move. The simulated object is untouched.
        if (latest && travel.sqrMagnitude < 2.4f * 2.4f && scout && scout.isActiveAndEnabled &&
            scout.TryGetSpark(out Vector3 spark) && Vector3.Dot(spark - eye, forward) > lens.nearClipPlane + .03f)
        {
            float distance = travel.magnitude;
            float blend = Mathf.SmoothStep(0, 1, distance / 1.05f);
            pos = Vector3.Lerp(spark + travel, pos, blend);
            link = 1 - Mathf.SmoothStep(0, 1, Mathf.InverseLerp(1.05f, 2.4f, distance));
            tail = Vector3.Lerp(tail, spark, link);
        }

        float depth = Vector3.Dot(pos - eye, forward);
        float safe = lens.nearClipPlane + .03f;
        if (depth < safe) return;
        float back = Vector3.Dot(tail - eye, forward);
        if (back < safe) tail = Vector3.Lerp(pos, tail, (depth - safe) / (depth - back));
        float scale = Mathf.Min(Mathf.Clamp(depth * .48f, .52f, 1f), depth * .25f);
        Vector3 side = Vector3.Cross(pos - eye, pos - tail).normalized;
        if (side.sqrMagnitude > .5f)
        {
            // Limit the angular width at the nearby end of the ribbon in FPS.
            float width = Mathf.Min(.12f * scale, .028f * Mathf.Max(safe, back));
            Quad((pos + tail) * .5f, (pos - tail) * .5f, side * width, Ice, 1, -1 + .83f * link);
        }
        Disc(pos, .32f * scale, Ice, 0);
        Quad(pos, right * (.42f * scale), up * (.023f * scale), .5f * Ice, 3);
    }

    static readonly Color TracerGold = new Color(1.7f,.79f,.18f,.76f);
    static readonly Color Scarlet = new Color(1.6f, .036f, .016f, .32f);

    void DrawLasers()
    {
        // Resolve once the hands have been posed. Older light segments stay in
        // space, even when the player dodges, turns or changes the camera.
        Vector3 socket=default;
        float safe=lens.nearClipPlane+.035f;
        bool hasSocket=scout && scout.isActiveAndEnabled && scout.TryGetSpark(out socket)
            && Vector3.Dot(socket-eye,forward)>safe;
        for(int i=lasers.Count-1;i>=0;i--)
        {
            var ray=lasers[i];
            if(!ray.mounted)
            {
                if(hasSocket && Vector3.Dot(ray.end-socket,ray.end-ray.start)>0) ray.start=socket;
                ray.mounted=true;
                lasers[i]=ray;
            }
            float age=Time.time-ray.born;
            float length=(ray.end-ray.start).magnitude;
            float transit=Mathf.Clamp(length*.0044f,.042f,.117f);
            if(age>transit) { lasers.RemoveAt(i); continue; }
            float t=age/transit;
            float span=ray.kinetic?Mathf.Min(.25f,1.04f/Mathf.Max(length,.05f)):ray.red?.14f:.25f;
            Vector3 a=Vector3.Lerp(ray.start,ray.end,t-.03f);
            Vector3 b=Vector3.Lerp(ray.start,ray.end,t+span);
            float near=Vector3.Dot(a-eye,forward), far=Vector3.Dot(b-eye,forward);
            if(Mathf.Min(near,far)<safe) continue;
            Color tone=ray.red?Scarlet:ray.kinetic?TracerGold:Ice;
            Vector3 side=Vector3.Cross(a-eye,b-a).normalized;
            float width=Mathf.Min(ray.kinetic?.069f:.135f,Mathf.Min(near,far)*.029f);
            if(side.sqrMagnitude>.5f)
                Quad((b+a)*.5f,(b-a)*.5f,side*width,tone,1,-.28f);
            Disc(b,Mathf.Min(.138f,far*.021f),tone*.65f,0);
            if(i==lasers.Count-1 && age<.034f && hasSocket)
            {
                // The leading filament connects to the nearest visible
                // target, even when the tail of a piercing ray is far beyond
                // it. One ribbon for the whole volley limits additive glare.
                Vector3 link=ray.contact-socket;
                Vector3 normal=Vector3.Cross(socket-eye,link).normalized;
                float depth=Vector3.Dot(socket-eye,forward);
                if(!ray.kinetic && normal.sqrMagnitude>.5f && Vector3.Dot(ray.contact-eye,forward)>safe &&
                    Vector3.Dot(link,ray.end-ray.start)>0)
                {
                    float core=Mathf.Min(.098f,depth*.027f);
                    Quad(socket+link*.5f,link*.5f,normal*core,tone*.8f,1,.62f);
                }
                float radius=Mathf.Min(.27f,depth*.075f);
                Disc(socket,radius,tone*.78f,0);
                Quad(socket,right*(radius*1.65f),up*(radius*.072f),tone*.46f,3);
            }
        }
    }

    void DrawBurst(Burst b, float t)
    {
        float fade = 1 - t, expand = 1 - fade * fade;
        float size = b.defeated ? 1.13f : b.hit ? .76f : .46f;
        Vector3 p = b.point + b.normal * (expand * .1f);
        Color edge = b.overdrive ? Scarlet : b.kinetic ? TracerGold : Ice;
        Color bright = b.hit ? Hot : edge;
        if (b.overdrive && !b.defeated) size *= .66f;
        Disc(p, size * (.62f + .5f * expand), bright * (fade * fade), 0);
        Disc(p, size * (.15f + .85f * expand), edge * (fade * fade), 2);
        int n = b.defeated ? 13 : b.hit ? 10 : 6;
        for (int j = 0; j < n; j++)
        {
            // Deterministic directions leave the spawner's random stream untouched.
            float a = j * 2.4f + b.start * 1.7f;
            Vector3 radial = right * Mathf.Cos(a) + up * Mathf.Sin(a);
            float length = size * (.54f + .14f * (j % 5));
            Vector3 center = p + radial * (length * expand) + b.normal * (expand * .25f)
                - Vector3.up * (t * t * size * .5f);
            Quad(center, radial * (.18f * size * fade), Vector3.Cross(forward, radial) * .022f,
                (j % 3 == 0 ? edge : bright) * fade, 3);
        }
    }

    void Disc(Vector3 center, float radius, Color tint, float kind) =>
        Quad(center, right * radius, up * radius, tint, kind);

    void Quad(Vector3 p, Vector3 x, Vector3 y, Color tint, float kind, float startU = -1)
    {
        int n = corners.Count;
        corners.Add(p - x - y); corners.Add(p + x - y);
        corners.Add(p + x + y); corners.Add(p - x + y);
        tex.Add(new Vector3(startU, -1, kind)); tex.Add(new Vector3(1, -1, kind));
        tex.Add(new Vector3(1, 1, kind)); tex.Add(new Vector3(startU, 1, kind));
        for (int i = 0; i < 4; i++) colors.Add(tint);
        indices.Add(n); indices.Add(n + 1); indices.Add(n + 2);
        indices.Add(n); indices.Add(n + 2); indices.Add(n + 3);
    }
}
}
