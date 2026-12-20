namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The damaged maintenance shell is purely visual. AI, HP, collision and rewards
// remain on the existing enemy prefab. One cached mesh is shared by the swarm.
[DisallowMultipleComponent]
public sealed class InfestedDrone : MonoBehaviour
{
    static Mesh sharedMesh, poolMesh;
    static Material sharedPaint, poolPaint;
    static int users;
    static readonly int Signal = Shader.PropertyToID("_DroneSignal");
    EnemyMovement motor;
    EnemyHealth health;
    EnemyAttack attack;
    MeshRenderer shell, capsule, pool;
    [System.NonSerialized] MaterialPropertyBlock state;
    Vector3 previous;
    Quaternion heading;
    float phase, lastHp, lastHit = -10, speed, crashedAt = -1;
    bool aligned;

    void Awake()
    {
        previous = transform.position;
        heading = transform.rotation;
        phase = previous.x * .73f + previous.z * 1.37f;
        BindVisuals();
        if (health) lastHp = health.CurrentHealth;
    }

    // During a script reload Unity keeps the native renderers and their assets,
    // but clears the managed property block and shared-resource counters.
    void OnEnable()
    {
        if (state == null) BindVisuals();
    }

    void BindVisuals()
    {
        motor = GetComponent<EnemyMovement>();
        health = GetComponent<EnemyHealth>();
        attack = GetComponent<EnemyAttack>();
        capsule = GetComponent<MeshRenderer>();
        if (!health || !motor || !attack || !capsule) { enabled = false; return; }
        if (!shell && transform.Find("Compromised salvage unit") is Transform unit)
            shell = unit.GetComponent<MeshRenderer>();
        if (shell)
        {
            if (!sharedPaint) sharedPaint = shell.sharedMaterial;
            if (!sharedMesh) sharedMesh = shell.GetComponent<MeshFilter>().sharedMesh;
        }
        if (!sharedPaint)
        {
            var shader = Resources.Load<Shader>("FrontierInfestedDrone");
            if (!shader || !shader.isSupported) { enabled = false; return; }
            sharedPaint = new Material(shader) { name = "Salvage drone / infection" };
        }
        if (!sharedMesh) sharedMesh = new Model().Assemble();
        users++;
        if (!shell)
        {
            var child = new GameObject("Compromised salvage unit", typeof(MeshFilter), typeof(MeshRenderer));
            child.transform.SetParent(transform, false);
            child.layer = gameObject.layer;
            shell = child.GetComponent<MeshRenderer>();
        }
        shell.GetComponent<MeshFilter>().sharedMesh = sharedMesh;
        shell.shadowCastingMode = ShadowCastingMode.Off;
        shell.receiveShadows = false;
        shell.sharedMaterial = sharedPaint;
        capsule.enabled = false;
        state = new MaterialPropertyBlock();
        CreatePool();
    }

    // A small decal follows each hover unit. It adds no realtime lights and
    // does not evaluate every drone against every pixel of the deck.
    void CreatePool()
    {
        if (!pool && transform.Find("Hover contact") is Transform contact)
            pool = contact.GetComponent<MeshRenderer>();
        if (pool)
        {
            if (!poolPaint) poolPaint = pool.sharedMaterial;
            if (!poolMesh) poolMesh = pool.GetComponent<MeshFilter>().sharedMesh;
        }
        if (!poolPaint)
        {
            var shader = Resources.Load<Shader>("FrontierDronePool");
            if (!shader || !shader.isSupported) return;
            poolPaint = new Material(shader) {name="Lift reflection"};
        }
        if (!poolMesh)
        {
            poolMesh = new Mesh {name="Lift reflection patch"};
            poolMesh.vertices = new [] {new Vector3(-1,0,-1),new Vector3(-1,0,1),
                new Vector3(1,0,1),new Vector3(1,0,-1)};
            poolMesh.triangles = new [] {0,1,2,0,2,3};
            poolMesh.UploadMeshData(true);
        }
        if (!pool)
        {
            var plane = new GameObject("Hover contact", typeof(MeshFilter),typeof(MeshRenderer));
            plane.transform.SetParent(transform,false);
            pool = plane.GetComponent<MeshRenderer>();
        }
        pool.GetComponent<MeshFilter>().sharedMesh = poolMesh;
        pool.sharedMaterial = poolPaint;
        pool.shadowCastingMode = ShadowCastingMode.Off;
        pool.receiveShadows = false;
        pool.lightProbeUsage = LightProbeUsage.Off;
        pool.reflectionProbeUsage = ReflectionProbeUsage.Off;
    }

    void OnDestroy()
    {
        if (state == null) return;
        if (shell) Destroy(shell.gameObject);
        if (pool) Destroy(pool.gameObject);
        if (capsule) capsule.enabled = true;
        if (--users != 0) return;
        Destroy(sharedMesh);
        Destroy(sharedPaint);
        if (poolMesh) Destroy(poolMesh);
        if (poolPaint) Destroy(poolPaint);
        sharedMesh = null;
        sharedPaint = null;
        poolMesh = null;
        poolPaint = null;
    }

    void LateUpdate()
    {
        if (Time.deltaTime <= 0) return;
        if (state == null)
        {
            BindVisuals();
            if (state == null) return;
        }
        if (!health.IsDead && motor.RestingFarAway) return;
        float now = Time.time;
        if (lastHp > health.CurrentHealth && now-lastHit>=.34f) lastHit = now;
        lastHp = health.CurrentHealth;
        float kick = .8f*Mathf.Clamp01(1 - (now - lastHit) * 6.7f);
        float charge = attack.Charge;
        float shutdown = 0;
        if (health.IsDead)
        {
            charge = 0;
            if (crashedAt < 0) crashedAt = now;
            float age = now - crashedAt;
            float drop = Mathf.Clamp01(age / .46f);
            float roll = Mathf.SmoothStep(0, 1, Mathf.Clamp01(age * 2));
            shutdown = Mathf.Clamp01(age * 2.4f);
            float bounce = Mathf.Max(0, 1 - Mathf.Abs(age-.54f) * 12.5f);
            shell.transform.localPosition = Vector3.up * (.09f - .71f * drop * drop + bounce * .09f);
            shell.transform.rotation = heading * Quaternion.Euler(84*roll, 126*roll, 32*roll);
            if (age >= .68f)
            {
                enabled = false;
                FallenEnemy.Settle(health, EnemyRole.Drone, shell, Signal);
                return;
            }
        }
        else
        {
            var pos = transform.position;
            var delta = pos - previous;
            previous = pos;
            delta.y = 0;
            float easing = 1 - Mathf.Exp(-Time.deltaTime * 12);
            speed = Mathf.Lerp(speed, Mathf.Clamp01(delta.magnitude / (Time.deltaTime * Mathf.Max(.1f, motor.moveSpeed))), easing);
            float age = Mathf.Max(0, now - attack.LastStrikeTime);
            float focus = Mathf.SmoothStep(0,1,charge*2.35f);
            Vector3 look = motor.WatchDirection;
            if (attack.IsVolley && (charge > 0 || age < .085f))
            {
                // Aim freezes before release. A dodge must not make the lens
                // yaw toward the scout while the orb travels somewhere else.
                look = attack.Aim - pos;
                easing = Mathf.Lerp(easing,1,age < .085f ? 1 : focus);
            }
            look.y = 0;
            if (look.sqrMagnitude > .0001f)
            {
                var wanted = Quaternion.LookRotation(look);
                heading = aligned ? Quaternion.Slerp(heading, wanted, easing) : wanted;
                aligned = motor.target != null;
            }
            float t = now * 3.2f + phase;
            // Settle the optic at the emission height, then recoil opposite
            // the travelling orb. A delayed correction returns it to hover.
            float recoil = Mathf.SmoothStep(0,1,age/.064f)*(1-Mathf.SmoothStep(0,1,(age-.064f)/.22f));
            float rebound = Mathf.SmoothStep(0,1,(age-.19f)/.135f)*(1-Mathf.SmoothStep(0,1,(age-.325f)/.17f));
            float poised = Mathf.Max(focus,1-Mathf.SmoothStep(0,1,age/.38f));
            float lift = Mathf.Sin(Mathf.PI*charge);
            float idle = 1-poised;
            float pitch = (6*speed+2*Mathf.Sin(t))*idle - 16*kick*(1-.72f*poised)
                - 17*recoil + 6*rebound + 8*lift;
            float roll = 4*Mathf.Cos(.73f*t)*idle + 10*kick + 4*lift*Mathf.Sin(3*t) - 6*recoil;
            shell.transform.rotation = heading * Quaternion.Euler(pitch-32*motor.Recoil,0,roll+24*motor.Recoil);
            shell.transform.position = pos + Vector3.up*((.1f+.055f*Mathf.Sin(t))*idle
                + .21f*lift+.113f*recoil-.035f*rebound)
                + heading * Vector3.forward*(-.275f*recoil+.076f*rebound-.07f*kick-.113f*lift);
            charge = Mathf.Max(charge,1-Mathf.SmoothStep(0,1,age/.14f));
        }
        state.SetVector(Signal, new Vector4(charge, kick, shutdown, phase));
        shell.SetPropertyBlock(state);
        if (pool)
        {
            Vector3 p = transform.position;
            float y = CommandBridge.Surface(p);
            // Fade out on a bridge edge rather than projecting onto open space.
            float edge = Mathf.Abs(Mathf.Abs(p.z - (CommandBridge.Front + CommandBridge.Rear)*.5f)
                                - (CommandBridge.Rear - CommandBridge.Front)*.5f);
            pool.enabled = edge > .85f || Mathf.Abs(p.x) > CommandBridge.HalfWidth + CommandBridge.StairWidth + .8f;
            pool.transform.position = new Vector3(p.x,y+.018f,p.z);
            pool.transform.rotation = CommandBridge.Incline(p)*heading;
            pool.SetPropertyBlock(state);
        }
    }

    sealed class Model
    {
        // Alpha encodes the material: metal, paint, parasite, bioluminescence,
        // eye, hot core, lift jets. No extra textures or renderers are needed.
        static readonly Color32 Seal = new Color32(27,31,43,0);
        static readonly Color32 Steel = new Color32(88,99,113,0);
        static readonly Color32 Rim = new Color32(152,165,170,0);
        static readonly Color32 Bone = new Color32(223,215,189,40);
        static readonly Color32 Ochre = new Color32(250,154,32,40);
        static readonly Color32 Husk = new Color32(84,26,94,80);
        static readonly Color32 Spine = new Color32(152,59,157,80);
        static readonly Color32 Vein = new Color32(233,72,182,120);
        static readonly Color32 Danger = new Color32(255,67,31,160);
        static readonly Color32 WhiteHot = new Color32(255,203,103,200);
        static readonly Color32 Jet = new Color32(120,215,247,240);
        readonly List<Vector3> points = new List<Vector3>(5400);
        readonly List<Color32> colors = new List<Color32>(5400);
        readonly List<int> indices = new List<int>(8100);

        void Face(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color32 tint)
        {
            int n = points.Count;
            points.Add(a); points.Add(b); points.Add(c); points.Add(d);
            for (int i=0; i<4; i++) colors.Add(tint);
            indices.Add(n); indices.Add(n+1); indices.Add(n+2);
            indices.Add(n); indices.Add(n+2); indices.Add(n+3);
        }

        // Join two parallel rings with an outward-facing band. Coincident
        // depths form the annular face of an inset groove or raised panel.
        void Band(Vector3 p, Quaternion q, Color32 color, float r0, float z0,
            float r1, float z1, int count=20, float start=0, float end=360)
        {
            Vector3 V(float angle, float radius, float z) => p + q *
                new Vector3(Mathf.Cos(angle)*radius, Mathf.Sin(angle)*radius,z);
            for (int i=0;i<count;i++)
            {
                float a = Mathf.Lerp(start,end,(float)i/count) * Mathf.Deg2Rad;
                float b = Mathf.Lerp(start,end,(float)(i+1)/count) * Mathf.Deg2Rad;
                Face(V(a,r0,z0), V(b,r0,z0), V(b,r1,z1), V(a,r1,z1), color);
            }
        }

        void Block(Vector3 p, Quaternion q, float x, float y, float z, Color32 color)
        {
            var a=q*Vector3.right*(x*.5f);
            var b=q*Vector3.up*(y*.5f);
            var c=q*Vector3.forward*(z*.5f);
            Face(p-a-b+c,p+a-b+c,p+a+b+c,p-a+b+c,color);
            Face(p+a-b-c,p-a-b-c,p-a+b-c,p+a+b-c,color);
            Face(p-a+b+c,p+a+b+c,p+a+b-c,p-a+b-c,color);
            Face(p-a-b-c,p+a-b-c,p+a-b+c,p-a-b+c,color);
            Face(p+a-b+c,p+a-b-c,p+a+b-c,p+a+b+c,color);
            Face(p-a-b-c,p-a-b+c,p-a+b+c,p-a+b-c,color);
        }

        void Tendril(Vector3 start, Vector3 mid, Vector3 end, float size, Color32 skin)
        {
            var last = start;
            for (int j=1;j<=6;j++)
            {
                float t=j/6f;
                Vector3 p = (1-t)*(1-t)*start + 2*t*(1-t)*mid + t*t*end;
                Vector3 dir = p-last;
                float r = size*(1-(j-1)/6f);
                Band(last,Quaternion.LookRotation(dir),j==3 ? Spine : skin,
                    r,-.009f,size*(1-t),dir.magnitude+.008f,6);
                if (j==2 || j==4)
                    Band(last,Quaternion.LookRotation(dir),Vein,r*1.04f,0,r*.98f,.017f,6);
                last=p;
            }
        }

        public Mesh Assemble()
        {
            var p = Vector3.zero;
            var q = Quaternion.identity;
            // Black pressure vessel, rear intake and cage.
            Band(p,q,Seal,0,-.415f,.223f,-.41f);
            Band(p,q,Steel,.223f,-.41f,.39f,-.215f);
            Band(p,q,Seal,.39f,-.215f,.425f,.045f);
            Band(p,q,Steel,.425f,.045f,.33f,.277f);
            Band(p,q,Seal,.33f,.277f,0,.32f);
            Band(p,q,Danger,.175f,-.419f,.207f,-.419f);
            for (int i=-2; i<=2; i++) Block(new Vector3(0,i*.05f,-.424f),q,.24f,.018f,.018f,Steel);

            // Eight offset armor petals. Each has a dark split, chamfer,
            // inspection mark and contrasting lip framing the optical unit.
            for (int i=0;i<8;i++)
            {
                float a=i*45-21, b=a+42;
                Color32 color = i==7 ? Husk : (i==1 || i==5 ? Ochre : Bone);
                void Panel(float x, float y, float u, float v, Color32 paint) =>
                    Band(p,q,paint,x,y,u,v,4,a,b);
                Panel(.23f,-.39f,.39f,-.26f,color);
                Panel(.39f,-.26f,.449f,-.105f,color);
                Panel(.449f,-.105f,.45f,-.08f,Steel);
                Panel(.45f,-.08f,.452f,.042f,color);
                Panel(.452f,.042f,.445f,.102f,color);
                Panel(.445f,.102f,.347f,.268f,color);
                Panel(.347f,.268f,.302f,.306f,Rim);
                Panel(.302f,.306f,.282f,.293f,Steel);
                Quaternion orientation = Quaternion.Euler(0,0,i*45);
                Block(orientation*new Vector3(.457f,0,-.01f),orientation,.017f,.14f,.065f,Seal);
                Block(orientation*new Vector3(.469f,0,-.01f),orientation,.009f,.102f,.028f,Danger);
                for (int j=-1;j<=1;j++)
                {
                    Block(orientation*new Vector3(.405f,j*.044f,.19f),orientation*Quaternion.Euler(0,-31,0),
                        .009f,.022f,.088f,j==0?Ochre:Seal);
                }
            }

            // Stepped optical collar, segmented orange ring, floating hot iris.
            Band(p,q,Seal,.292f,.274f,.26f,.339f);
            Band(p,q,Steel,.26f,.339f,.243f,.363f);
            Band(p,q,Seal,.243f,.363f,.201f,.364f);
            for (int i=0;i<6;i++) Band(p,q,Danger,.236f,.367f,.214f,.367f,4,i*60+4,i*60+56);
            Band(p,q,Rim,.202f,.364f,.176f,.386f);
            Band(p,q,Seal,.176f,.386f,.135f,.39f);
            Band(p,q,Danger,.135f,.39f,.091f,.437f);
            Band(p,q,WhiteHot,.091f,.437f,.046f,.452f);
            Band(p,q,Danger,.046f,.452f,0,.456f);
            Block(new Vector3(0,0,.458f),q,.031f,.175f,.009f,Seal);

            for (int s=-1;s<=1;s+=2)
            {
                // Outboard lift nacelles with warning lights above and lit exhaust below.
                var mount = new Vector3(s*.485f,-.049f,-.065f);
                var down = Quaternion.Euler(90,0,-s*13);
                void Pod(float r,float z,float r2,float z2,Color32 paint) =>
                    Band(mount,down,paint,r,z,r2,z2,10);
                Pod(0,-.282f,.092f,-.282f,Danger);
                Pod(.092f,-.282f,.139f,-.242f,Steel);
                Pod(.139f,-.242f,.166f,-.13f,Ochre);
                Pod(.166f,-.13f,.167f,-.095f,Seal);
                Pod(.167f,-.095f,.143f,.09f,Bone);
                Pod(.143f,.09f,.142f,.136f,Seal);
                Pod(.142f,.136f,.12f,.164f,Steel);
                Pod(.12f,.164f,.091f,.165f,Jet);
                Pod(.091f,.165f,.083f,.213f,Seal);
                Pod(.083f,.213f,0,.37f,Jet);
                var rack = Quaternion.Euler(16,0,-s*24);
                Block(new Vector3(s*.307f,.384f,-.128f),rack,.106f,.385f,.16f,Steel);
                Block(new Vector3(s*.322f,.399f,-.089f),rack,.112f,.244f,.135f,Bone);
                Block(new Vector3(s*.376f,.523f,-.05f),rack,.093f,.043f,.038f,Danger);
                Tendril(new Vector3(s*.21f,-.27f,.147f),new Vector3(s*.51f,-.5f,.14f),
                    new Vector3(s*.21f,-.8f,-.15f),.081f,Husk);
                Tendril(new Vector3(s*.24f,-.21f,-.15f),new Vector3(s*.17f,-.55f,-.39f),
                    new Vector3(s*.42f,-.64f,-.55f),.047f,Spine);
            }
            // The parasite splits the upper right plate and curls around the lens.
            Tendril(new Vector3(.37f,-.22f,.13f),new Vector3(.24f,-.34f,.45f),
                new Vector3(-.083f,-.27f,.339f),.09f,Husk);
            Tendril(new Vector3(.39f,-.209f,.124f),new Vector3(.6f,.054f,.195f),
                new Vector3(.713f,.334f,.067f),.078f,Husk);
            Tendril(new Vector3(.294f,.228f,.115f),new Vector3(.34f,.52f,.295f),
                new Vector3(.07f,.665f,.184f),.085f,Spine);
            Tendril(new Vector3(.27f,.287f,.154f),new Vector3(.026f,.488f,.32f),
                new Vector3(-.249f,.232f,.265f),.049f,Husk);

            var mesh = new Mesh { name="Unit 07 / breached shell" };
            mesh.SetVertices(points);
            mesh.SetColors(colors);
            mesh.SetTriangles(indices,0);
            mesh.RecalculateNormals();
            mesh.bounds = new Bounds(Vector3.zero,new Vector3(1.76f,1.96f,1.55f));
            mesh.UploadMeshData(true);
            return mesh;
        }
    }
}
}
