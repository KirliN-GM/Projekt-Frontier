namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.SceneManagement;

// Lives on the current scout. The batch, timers and collision history never
// cross a scene load, and a fading impact does not reserve the next attack.
[DisallowMultipleComponent, DefaultExecutionOrder(115)]
public sealed class AlienOrb : MonoBehaviour
{
    const float Lifetime = 3.5f, BurstLife = .32f;
    struct Orb
    {
        public Vector3 point, direction, previousScout;
        public float damage, speed, radius, remaining, travel, age;
        public int firstFrame;
        public Color tint;
    }
    struct Burst
    {
        public Vector3 point;
        public Color tint;
        public float radius, start;
    }
    readonly List<Orb> flying = new List<Orb>(4);
    readonly List<Burst> impacts = new List<Burst>(4);
    readonly List<Vector3> corners = new List<Vector3>(256);
    readonly List<Vector3> uv = new List<Vector3>(256);
    readonly List<Color> colors = new List<Color>(256);
    readonly List<int> indices = new List<int>(384);
    PlayerHealth target;
    Camera lens;
    MeshRenderer batch;
    Mesh mesh;
    Material material;
    int solids;
    Vector3 right, up, forward, eye;

    public static bool InFlight(PlayerHealth target) =>
        target && !target.IsDead && target.TryGetComponent<AlienOrb>(out var fx) &&
        fx.isActiveAndEnabled && fx.batch && fx.batch.gameObject.scene == target.gameObject.scene &&
        fx.flying.Count != 0;

    public static void Launch(Vector3 start, Vector3 aim, PlayerHealth player, float damage,
        float speed, float radius, Color tint)
    {
        if (!player || player.IsDead || !player.gameObject.activeInHierarchy ||
            speed <= 0 || damage <= 0 || radius <= 0) return;
        Vector3 path = aim - start;
        float length = path.magnitude;
        if (length < .001f) return;
        if (!player.TryGetComponent<AlienOrb>(out var fx)) fx = player.gameObject.AddComponent<AlienOrb>();
        if (!fx.isActiveAndEnabled || !fx.batch) return; // Never launch an invisible hazard.
        fx.target = player;
        if (Physics.CheckSphere(start, radius, fx.solids, QueryTriggerInteraction.Ignore))
        {
            fx.BurstAt(start, radius, tint);
            return;
        }
        fx.flying.Add(new Orb {
            point = start, direction = path / length, remaining = length + 4f,
            previousScout = player.transform.position, firstFrame = Time.frameCount,
            speed = speed, radius = radius, damage = damage, tint = tint
        });
    }

    void Awake()
    {
        solids = LayerMask.GetMask("ArenaObstacle");
        var shader = Resources.Load<Shader>("AlienOrb");
        if (!shader || !shader.isSupported) return;
        material = new Material(shader) { name = "Corona and hot ash" };
        mesh = new Mesh { name = "Alien energy" };
        mesh.MarkDynamic();
        var go = new GameObject("Alien energy batch");
        if (go.scene != gameObject.scene) SceneManager.MoveGameObjectToScene(go, gameObject.scene);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        batch = go.AddComponent<MeshRenderer>();
        batch.sharedMaterial = material;
        batch.shadowCastingMode = ShadowCastingMode.Off;
        batch.receiveShadows = false;
        batch.lightProbeUsage = LightProbeUsage.Off;
        batch.reflectionProbeUsage = ReflectionProbeUsage.Off;
        batch.enabled = false;
    }

    void OnDisable()
    {
        flying.Clear();
        impacts.Clear();
        if (batch) batch.enabled = false;
    }

    void OnDestroy()
    {
        if (batch) Destroy(batch.gameObject);
        if (mesh) Destroy(mesh);
        if (material) Destroy(material);
    }

    // First intersection of the relative motion with the scout's body.
    // Motion on Y counts as well: a jump can clear a low, locked-in path.
    static float BodyEntry(Vector3 from, Vector3 step, float radius)
    {
        float c = from.sqrMagnitude - radius * radius;
        if (c <= 0) return 0;
        float a = step.sqrMagnitude, b = Vector3.Dot(from, step);
        if (a < .0000001f || b >= 0) return float.PositiveInfinity;
        float d = b*b - a*c;
        return d < 0 ? float.PositiveInfinity : c / (-b + Mathf.Sqrt(d));
    }

    void Update()
    {
        if (Time.deltaTime <= 0 || flying.Count == 0) return;
        if (!target || target.IsDead || MissionTravel.Busy ||
            (target.TryGetComponent<PlayerMovement>(out var movement) && !movement.enabled) ||
            !batch || batch.gameObject.scene != gameObject.scene)
        {
            flying.Clear();
            return;
        }
        Vector3 scout = target.transform.position;
        for (int i = flying.Count - 1; i >= 0; i--)
        {
            Orb o = flying[i];
            if (o.firstFrame == Time.frameCount) continue;
            Vector3 change = scout - o.previousScout;
            // Do not sweep across the map on a respawn or a planet transition.
            if (change.sqrMagnitude > 64f) { flying.RemoveAt(i); continue; }
            float distance = Mathf.Min(o.remaining, o.speed * Mathf.Min(Time.deltaTime, Lifetime - o.age));
            Vector3 step = o.direction * distance;
            float fraction = distance / (o.speed * Time.deltaTime);
            float body = BodyEntry(o.point - o.previousScout, step - change * fraction, .45f + o.radius);
            bool wall = Physics.SphereCast(o.point, o.radius, o.direction, out var hit, distance,
                solids, QueryTriggerInteraction.Ignore);
            bool contact = body <= 1 && (!wall || body * distance < hit.distance);
            if (wall || contact)
            {
                flying.RemoveAt(i);
                BurstAt(o.point + o.direction * (contact ? body * distance : hit.distance), o.radius, o.tint);
                if (contact) target.TakeDamageFrom(o.damage, o.point-o.direction);
                continue;
            }
            o.point += step;
            o.previousScout = scout;
            o.travel += distance;
            o.age += Time.deltaTime;
            o.remaining -= distance;
            if (o.age >= Lifetime || o.remaining <= .0001f) flying.RemoveAt(i);
            else flying[i] = o;
        }
    }

    void BurstAt(Vector3 p, float radius, Color tint)
    {
        impacts.Add(new Burst { point = p, radius = radius, tint = tint, start = Time.time });
    }

    void LateUpdate()
    {
        if (!batch || (flying.Count == 0 && impacts.Count == 0 && !batch.enabled)) return;
        if (!lens) lens = Camera.main;
        if (!lens) return;
        Transform cam = lens.transform;
        right = cam.right; up = cam.up; forward = cam.forward; eye = cam.position;
        corners.Clear(); uv.Clear(); colors.Clear(); indices.Clear();
        for (int i = 0; i < flying.Count; i++) DrawOrb(flying[i]);
        for (int i = impacts.Count - 1; i >= 0; i--)
        {
            float t = (Time.time - impacts[i].start) / BurstLife;
            if (t >= 1) impacts.RemoveAt(i);
            else DrawImpact(impacts[i], t);
        }
        batch.enabled = corners.Count != 0;
        if (!batch.enabled) return;
        mesh.Clear();
        mesh.SetVertices(corners);
        mesh.SetUVs(0, uv);
        mesh.SetColors(colors);
        mesh.SetTriangles(indices, 0, true);
    }

    void DrawOrb(Orb o)
    {
        Vector3 p = o.point;
        float depth = Vector3.Dot(p - eye, forward);
        if (depth < lens.nearClipPlane + .025f) return;
        float r = Mathf.Min(o.radius, depth * .21f);
        Vector3 tail = p - o.direction * Mathf.Min(o.travel, o.radius * 8f + .27f);
        float back = Vector3.Dot(tail - eye, forward);
        float near = lens.nearClipPlane + .025f;
        if (back < near) tail = Vector3.Lerp(p, tail, (depth - near)/(depth - back));
        Vector3 side = Vector3.Cross(p - eye, o.direction).normalized;
        Color tint = o.tint;
        // A projected glow provides a height cue for jumping. It is geometry in
        // the same batch, not a dynamic light or an extra camera pass.
        float floor = CommandBridge.Surface(p) + .059f;
        float lift = p.y - floor;
        if (lift > 0 && lift < 2.45f)
        {
            float reach = .5f + 1.94f*o.radius;
            tint.a = .76f * (1 - lift/2.45f);
            Quad(new Vector3(p.x,floor,p.z), Vector3.right*reach, Vector3.forward*reach, tint, 4);
        }
        tint.a = 1;
        if (side.sqrMagnitude > .5f && o.travel > .005f)
        {
            Quad((tail + p) * .5f, (p - tail) * .5f, side * (1.45f*r), tint, 1);
            for (int j = 0; j < 5; j++)
            {
                float f = Mathf.Repeat(j * .31f + o.age * 3.8f, 1);
                Vector3 c = Vector3.Lerp(p, tail, f) + side * ((j%2 == 0 ? 1 : -1)*r*(.8f+.9f*f));
                Quad(c, o.direction * (.52f*r), side * (.14f*r), tint*(1-f), 3);
            }
        }
        float extent = r * (2.05f + .095f * Mathf.Sin(o.age * 27));
        Quad(p, right * extent, up * extent, tint, 0);
    }

    void DrawImpact(Burst b, float t)
    {
        float depth = Vector3.Dot(b.point - eye, forward);
        if (depth < lens.nearClipPlane + .025f) return;
        float fade = 1-t, k = 1-fade*fade;
        float span = Mathf.Min(.55f+b.radius*3, depth*.44f);
        Color tint = b.tint;
        tint.a = fade;
        float r = span * (.19f + .81f*k);
        Quad(b.point, right*r, up*r, tint, 2);
        Quad(b.point, right*r, up*r, tint, 0);
        for (int j = 0; j < 14; j++)
        {
            float a = j * 2.4f + b.start;
            Vector3 dir = right*Mathf.Cos(a) + up*Mathf.Sin(a);
            Vector3 p = b.point + dir * (r*(.59f+.18f*(j%5))) - up * (span*t*t*.31f);
            Quad(p, dir*(.31f*span*fade), Vector3.Cross(forward,dir)*(.043f*span), tint, 3);
        }
    }

    void Quad(Vector3 p, Vector3 a, Vector3 b, Color tint, float kind)
    {
        int n = corners.Count;
        corners.Add(p-a-b); corners.Add(p+a-b); corners.Add(p+a+b); corners.Add(p-a+b);
        uv.Add(new Vector3(-1,-1,kind)); uv.Add(new Vector3(1,-1,kind));
        uv.Add(new Vector3(1,1,kind)); uv.Add(new Vector3(-1,1,kind));
        for (int i = 0; i < 4; i++) colors.Add(tint);
        indices.Add(n); indices.Add(n+1); indices.Add(n+2);
        indices.Add(n); indices.Add(n+2); indices.Add(n+3);
    }
}
}
