namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using Pool = UnityEngine.Pool;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Transient, scene-owned visuals only. Each cast is one dynamic mesh and one
// transparent draw, including its ground contact, trails and falling fragments.
[DisallowMultipleComponent, DefaultExecutionOrder(130)]
public sealed class FrontierAbilityFX : MonoBehaviour
{
    enum Effect { Wave, Orb, Burst, Sweep, Shoulder, Impact }
    enum Brush { Glow, Spark, Thread, Ring, Curtain, Core, Rupture, Vapor }
    enum Source { Orb, Fuel, Plasma, Spore }
    static readonly Color Cyan = new(.015f,.8f,1f);
    static readonly Color Blue = new(.01f,.25f,1f);
    static readonly Color Violet = new(.39f,.045f,1f);
    static readonly Color Pink = new(1f,.105f,.48f);
    static readonly Color Gold = new(1f,.44f,.055f);
    static readonly Vector3[] Circle = CreateCircle();
    const float Tau = 2*PI;
    const float Collapse = .18f;
    const float WaveTime = .36f;

    Effect kind;
    Camera lens;
    Mesh mesh;
    MeshRenderer batch;
    Material material;
    List<Vector3> corners;
    List<Vector4> uv;
    List<Color> colors;
    List<int> triangles;
    Vector3 origin, position, right, up, forward, eye;
    float start, age, end, size, depth, near;
    bool low;

    public static void Wave(Vector3 center,float radius) =>
        Create(Effect.Wave,center,radius,.69f);

    public static FrontierAbilityFX Orb(Vector3 position) =>
        Create(Effect.Orb,position,.32f,float.PositiveInfinity);

    public static void Burst(Vector3 position,float radius) =>
        Create(Effect.Burst,position,radius,1.08f);

    Transform runner;
    Vector3 heading,endpoint;
    public static FrontierAbilityFX Rush(Transform body,Vector3 direction)
    {
        var fx=Create(Effect.Shoulder,body.position,1,.85f);
        fx.runner=body;fx.heading=direction;fx.endpoint=body.position;
        return fx;
    }
    public void StopRush()
    {
        if(runner)endpoint=runner.position;
        runner=null;
        end=Min(end,Time.time+.22f);
    }
    public static void Crash(Vector3 p,float radius)=>Create(Effect.Impact,p,radius,.52f);

    void DrawRush()
    {
        if(runner)endpoint=runner.position;
        float s=Vector3.Dot(endpoint-origin,heading);
        var side=Vector3.Cross(Vector3.up,heading);
        float alpha=Clamp01((end-Time.time)*4.5f);
        Vector3 Point(float d,float offset,float height)
        {
            Vector3 p=origin+heading*Max(0,d)+side*offset;
            p.y=CommandBridge.Surface(p)+height;
            return p-origin;
        }
        for(int i=0;i<(low?6:14);i++)
        {
            float l=(i%2==0?1:-1)*(.36f+.21f*Sin(i*13.4f));
            float tail=s-(1.1f+.24f*i);
            float h=.25f+.095f*i;
            Beam(Point(tail,l,h-.24f),Point(s,l,h),.034f+(i%3)*.016f,i%3==0?Cyan:Gold,alpha*.8f,Brush.Thread);
        }
        for(int i=0;i<16 && i*.58f<s;i++)
        {
            float d=i*.58f;
            float n=(i%2==1?-1:1);
            float k=Clamp01(1-(s-d)*.13f)*alpha;
            var a=Point(d,0,.048f); var b=Point(d-.28f,n*.42f,.08f);
            Beam(a,b,.032f,Gold,k);
            Beam(b,Point(d+.09f,n*.84f,.07f),.021f,Gold,k);
            Beam(b,Point(d-.45f,n*.64f,.10f+(1-k)*.55f),.019f,Gold,k);
        }
    }

    // Keep the flight path visible for a moment as the explosion overtakes it.
    public void Dissolve()
    {
        if (kind == Effect.Orb) end = Min(end,Time.time+Collapse);
    }

    static FrontierAbilityFX Create(Effect effect,Vector3 point,float radius,float life)
    {
        var go = new GameObject(effect == Effect.Wave ? "Resonance front" :
            effect == Effect.Orb ? "Phase orb" : effect == Effect.Sweep ? "Melee arc" : "Phase rupture");
        go.transform.position = point;
        var fx = go.AddComponent<FrontierAbilityFX>();
        fx.kind = effect;
        fx.size = Max(radius,.01f);
        fx.origin = point;
        fx.start = Time.time;
        fx.end = fx.start+life;
        fx.low = LocalGameSettings.Quality == 0;
        var shader = Resources.Load<Shader>("FrontierCascade");
        if (!shader || !shader.isSupported) return fx; // Motion is owned by the caller.
        fx.material = new Material(shader) {name="Phase cascade"};
        fx.mesh = new Mesh {name=go.name};
        fx.mesh.MarkDynamic();
        go.AddComponent<MeshFilter>().sharedMesh = fx.mesh;
        fx.batch = go.AddComponent<MeshRenderer>();
        fx.batch.enabled = false;
        fx.batch.sharedMaterial = fx.material;
        fx.batch.shadowCastingMode = ShadowCastingMode.Off;
        fx.batch.receiveShadows = false;
        fx.batch.lightProbeUsage = LightProbeUsage.Off;
        fx.batch.reflectionProbeUsage = ReflectionProbeUsage.Off;
        fx.batch.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        int quads = effect == Effect.Orb ? 48 : effect == Effect.Sweep ? 64 :
            effect == Effect.Burst ? (fx.low ? 192 : 384) : fx.low ? 168 : 324;
        fx.corners = Buffer<Vector3>(4*quads);
        fx.uv = Buffer<Vector4>(4*quads);
        fx.colors = Buffer<Color>(4*quads);
        fx.triangles = Buffer<int>(6*quads);
        return fx;
    }

    static List<T> Buffer<T>(int size)
    {
        var buffer = Pool.ListPool<T>.Get();
        if (buffer.Capacity < size) buffer.Capacity = size;
        return buffer;
    }

    void OnDestroy()
    {
        if (mesh) Destroy(mesh);
        if (material) Destroy(material);
        if (corners==null) return;
        Pool.ListPool<Vector3>.Release(corners);
        Pool.ListPool<Vector4>.Release(uv);
        Pool.ListPool<Color>.Release(colors);
        Pool.ListPool<int>.Release(triangles);
    }

    void LateUpdate()
    {
        if (Time.time>=end) { Destroy(gameObject); return; }
        if (!batch || (Time.timeScale<=0 && batch.enabled)) return;
        if (!lens) lens = Camera.main;
        if (!lens) return;
        var cam = lens.transform;
        age = Time.time-start;
        position = transform.position;
        eye = cam.position-position;
        right = cam.right;
        up = cam.up;
        forward = cam.forward;
        depth = -Vector3.Dot(eye,forward);
        near = lens.nearClipPlane+.05f;
        corners.Clear(); uv.Clear(); colors.Clear(); triangles.Clear();
        if (kind==Effect.Shoulder) DrawRush();
        else if(kind==Effect.Impact)
        {
            float t=Clamp01(age/.38f), r=size*t*(2-t);
            GroundGlow(.2f+r*.86f,Gold,1-t);
            Ring(r,.48f,Gold,1-t,.76f*(1-t));
            Ring(r*.85f,.18f,Cyan,.85f*(1-t),0);
        }
        else if (kind==Effect.Wave) DrawWave();
        else if (kind==Effect.Orb) DrawOrb();
        else if (kind==Effect.Sweep) DrawSweep();
        else DrawBurst();
        batch.enabled = corners.Count>0;
        if (!batch.enabled) return;
        mesh.Clear();
        mesh.SetVertices(corners);
        mesh.SetUVs(0,uv);
        mesh.SetColors(colors);
        mesh.SetTriangles(triangles,0,true);
    }

    static Vector3[] CreateCircle()
    {
        var rim = new Vector3[81];
        for (int i=0;i<80;i++) rim[i]=Radial(i*(Tau/80));
        rim[80]=rim[0];
        return rim;
    }

    static Vector3 Radial(float a) => new(Sin(a),0,Cos(a));
    static float Fade(float t) => 1-SmoothStep(0,1,Clamp01(t));
    static float Out(float t) { float q=1-Clamp01(t); return 1-q*q; }

    Vector3 Floor(Vector3 offset)
    {
        offset.y = CommandBridge.Surface(position+offset)+.075f-position.y;
        return offset;
    }

    // One world-space warning follows the committed direction. In the last
    // part of the animation, sample the actual tips for a very brief trail.
    EnemyAttack attacker;
    AlienVisual hybrid;
    DuneBeast beast;
    ColonyBeast creature;
    struct Trace { public Vector3 a,b; public float time; }
    Trace[] trail;
    int count;

    internal static void Melee(EnemyAttack source)
    {
        var fx = Create(Effect.Sweep,source.transform.position,source.MeleeReach,1.35f);
        fx.attacker = source;
        fx.hybrid = source.GetComponent<AlienVisual>();
        fx.beast = source.GetComponent<DuneBeast>();
        fx.creature = source.GetComponent<ColonyBeast>();
        fx.trail = new Trace[12];
    }

    void DrawSweep()
    {
        if (!attacker || !attacker.isActiveAndEnabled ||
            (attacker.MeleeWindup<=0 && attacker.MeleeAge>.21f))
        {
            Destroy(gameObject);
            return;
        }
        float t = attacker.MeleeWindup;
        float after = attacker.MeleeAge;
        float opacity = t>0 ? .48f+.46f*t : Fade(after/.15f);
        Vector3 axis = attacker.MeleeDirection;
        Vector3 side = Vector3.Cross(Vector3.up,axis);
        Color danger = new(1f,.062f,.022f);
        if (opacity>.01f)
        {
            int steps = low ? 12 : 20;
            float limit = Deg2Rad*attacker.MeleeHalfAngle;
            Vector3 a=default,b=default;
            for (int i=0;i<=steps;i++)
            {
                float angle = limit*(2f*i/steps-1);
                Vector3 ray = axis*Cos(angle)+side*Sin(angle);
                Vector3 c = Floor(ray*(size-.14f));
                Vector3 d = Floor(ray*size);
                if (i>0)
                {
                    Quad(a,c,d,b,danger,opacity,Brush.Thread);
                    Quad(Floor(a*.42f),Floor(c*.42f),c,a,danger,.16f*opacity,Brush.Thread);
                }
                if (i==0 || i==steps)
                {
                    Vector3 w=Vector3.Cross(Vector3.up,ray)*.048f;
                    Vector3 start=ray*.77f, tip=ray*size;
                    Quad(Floor(start-w),Floor(tip-w),Floor(tip+w),Floor(start+w),danger,opacity,Brush.Thread);
                }
                a=c;b=d;
            }
        }
        if (!hybrid && !beast && !creature || t>0 && t<.69f) return;
        if (t>0 || after<=.114f)
        {
            int top = Min(count,trail.Length-1);
            for (int i=top;i>0;i--) trail[i]=trail[i-1];
            count = Min(count+1,trail.Length);
            trail[0]=new Trace{
                a=(hybrid ? hybrid.EdgeTip : creature ? creature.ClawTip(0) : beast.ClawTip(0))-position,
                b=creature ? creature.ClawTip(1)-position : beast ? beast.ClawTip(1)-position : Vector3.zero,
                time=Time.time
            };
        }
        for (int i=1;i<count;i++)
        {
            float gain=Fade((Time.time-trail[i-1].time)/.106f);
            if (gain<.01f) break;
            Beam(trail[i].a,trail[i-1].a,.074f*gain,hybrid?Cyan:Gold,.8f*gain,Brush.Thread);
            if (beast || creature) Beam(trail[i].b,trail[i-1].b,.058f*gain,Gold,.64f*gain,Brush.Thread);
        }
    }

    void DrawWave()
    {
        float t = Clamp01(age/WaveTime);
        float radius = size*(.045f+.955f*t);
        float fade = Fade((age-.30f)/.25f);
        GroundGlow(1.3f+radius*.67f,Cyan,.72f*Fade(age/.31f));
        Ring(radius,Min(1.8f,radius),Cyan,fade,1.15f*(1-.5f*t));
        if (age>.075f)
        {
            float echo = Clamp01((age-.075f)/.46f);
            Ring(size*(.045f+.955f*echo),.72f,Blue,.78f*Fade((echo-.53f)/.46f),0);
        }
        // Split the front into tapered radial wake streaks. A second set lifts
        // above the floor so the wave is readable even when viewed edge-on.
        int n = low ? 32 : 60;
        for(int i=0;i<n;i++)
        {
            float k = Repeat(i*.4173f,.999f);
            float progress = Clamp01(age/(.39f+.18f*k));
            float glow = Fade((age-.16f-.16f*k)/.37f);
            if(glow<=0) continue;
            var ray = Radial(i*2.399963f);
            float d = size*(.055f+progress*(.75f+.19f*k));
            float lift = (.11f+1.23f*k*k)*Sin(PI*progress);
            Vector3 p = Floor(ray*d)+Vector3.up*lift;
            Vector3 tail = Floor(ray*Max(.03f,d-(.54f+2.6f*k)*(1-.68f*progress)));
            tail.y += .57f*lift;
            Beam(tail,p,.028f+.043f*k,(i%3==0 ? Blue : Cyan),glow);
            if(i%3==1) Disc(p,.075f+.06f*k,Cyan,glow,Brush.Spark);
        }
    }

    void Ring(float r,float width,Color tint,float gain,float curtain)
    {
        if (gain<=.001f || r<=.01f) return;
        width = Min(width,1.37f*r);
        float inner = r-width*.69f, outer = inner+width;
        int stride = low ? 2 : 1;
        Vector3 a=default,b=default,c=default,d=default;
        for(int i=0;i<=80;i+=stride)
        {
            Vector3 axis=Circle[i];
            Vector3 u=Floor(axis*inner),v=Floor(axis*outer);
            if(i>0) Quad(a,u,v,b,tint,gain,Brush.Ring);
            a=u; b=v;
            if(curtain<=0) continue;
            float theta=i*(Tau/80);
            Vector3 bottom=Floor(axis*r);
            float scale=.94f+.21f*Sin(theta*11+age*18)+.16f*Sin(theta*7-age*23);
            Vector3 top=bottom+(Vector3.up-axis*.42f)*(curtain*scale);
            if(i>0) Quad(c,bottom,top,d,tint,gain*.87f,Brush.Curtain,theta-stride*(Tau/80),theta,0);
            c=bottom; d=top;
        }
    }

    void DrawOrb()
    {
        if (depth<=near) return;
        float gain = Clamp01((end-Time.time)/Collapse);
        float r = Min(depth*.125f,size*(1+.055f*Sin(age*27)));
        float span = r*2.22f;
        GroundGlow(4*r,Violet,gain*.84f);
        Vector3 travel=position-origin;
        float distance=travel.magnitude;
        if (distance>.005f)
        {
            var axis=travel/distance;
            var a=Vector3.Cross(axis,Vector3.up);
            a=a.sqrMagnitude>.001f ? a.normalized : right;
            var b=Vector3.Cross(axis,a);
            float length=Min(distance,4.2f)*gain;
            var back=-axis*length;
            Beam(back,Vector3.zero,r*1.35f,Violet,gain*.64f);
            int steps=low?10:17;
            for(int j=0;j<2;j++)
            {
                Vector3 last=default;
                for(int i=0;i<=steps;i++)
                {
                    float f=i/(float)steps;
                    float angle=age*17+j*PI-f*length*3.4f;
                    Vector3 p=back*f+(a*Cos(angle)+b*Sin(angle))*r*(.78f-.73f*f);
                    if (i>0) Beam(last,p,r*(.31f-.20f*f),j==0?Violet:Gold,
                        gain*(1-f)*.94f,Brush.Thread);
                    last=p;
                }
            }
        }
        if (end<float.PositiveInfinity) return;
        Disc(Vector3.zero,span,Violet,1,Brush.Core);
        Quad(Vector3.zero,right*(span*1.54f),up*(r*.092f),Gold,.81f,Brush.Spark);
        // Brief orbiting accents survive the foreshortening of a head-on shot.
        for(int i=0;i<8;i++)
        {
            float a = i*2.399963f+age*7;
            var radial=right*Cos(a)+up*Sin(a);
            var tangent=right*Sin(a)-up*Cos(a);
            var p=radial*r*(1.25f+.076f*(i%4));
            Quad(p,tangent*(r*.34f),radial*(r*.061f),i%3==0 ? Gold : Violet,.93f,Brush.Spark);
        }
    }

    // Keep the true blast radius in the ground front. The trailing effects
    // share its draw call and do not apply any secondary damage.
    Source source;
    Color flame=Violet,halo=Pink,spark=Gold;
    internal static void Tank(Vector3 centre,float radius,bool plasma) =>
        Detonation(centre,radius,plasma ? Source.Plasma : Source.Fuel);

    internal static void Overload(Vector3 centre,float radius,bool robot) =>
        Detonation(centre,radius,robot ? Source.Plasma : Source.Spore);

    static FrontierAbilityFX Detonation(Vector3 centre,float radius,Source source)
    {
        var fx=Create(Effect.Burst,centre,radius,source==Source.Fuel ? 1.48f : 1.08f);
        fx.source=source;
        if(source==Source.Spore)
        {
            fx.flame=new Color(.18f,.54f,.018f);
            fx.halo=new Color(.64f,.96f,.044f);
            fx.spark=new Color(.91f,1f,.42f);
            return fx;
        }
        bool plasma=source==Source.Plasma;
        fx.flame=plasma?Blue:new Color(1f,.115f,.014f);
        fx.halo=plasma?Cyan:new Color(1f,.34f,.018f);
        fx.spark=plasma?new Color(.49f,1f,1f):new Color(1f,.74f,.21f);
        return fx;
    }

    void Plumes()
    {
        bool fuel=source==Source.Fuel;
        float life=fuel ? 1.48f : 1.08f;
        int count=low ? 3 : FrontierQuality.Detail==2 ? 8 : 5;
        for(int i=0;i<count;i++)
        {
            float delay=.085f+.044f*i;
            float t=Clamp01((age-delay)/(life-delay));
            if (t<=0 || t>=1) continue;
            var ray=Radial(i*2.399963f);
            float k=Repeat(.43f*i+.36f,1);
            var center=ray*(size*Out(t)*(.14f+.47f*k))+
                Vector3.up*(t*(fuel?2.36f:.98f)+.29f*Sin(t*PI+i));
            float lift=Min(1,t*9)*Fade((t-.18f)/.82f);
            var color=Color.Lerp(halo,fuel ? new Color(.066f,.049f,.045f) : flame,Out(t*2.32f));
            Disc(center,size*(.13f+.27f*Out(t)),color,.68f*lift,Brush.Vapor);
            if (fuel && !low)
            {
                var ember=center+ray*.43f;
                Beam(ember,ember+Vector3.up*.29f,.043f,spark,lift);
            }
        }
    }

    void Filaments()
    {
        // Plasma forks outwards. The phase orb pulls its wake back towards
        // the core, keeping the two attacks distinguishable even in grayscale.
        bool plasma=source==Source.Plasma;
        float t=Clamp01(age/.71f);
        if (t>=1) return;
        int paths=low ? 3 : FrontierQuality.Detail==2 ? 8 : 5;
        int parts=low ? 4 : 7;
        for(int i=0;i<paths;i++)
        {
            float phase=i*2.4f;
            float brightness=(.75f+.23f*Sin(phase+age*38))*Fade((t-.45f)/.55f);
            var last=Vector3.zero;
            for(int j=0;j<=parts;j++)
            {
                float u=j/(float)parts;
                float r=plasma ? Out(t*2.3f)*u : (.54f+.44f*u)*(1-t*t);
                float twist=plasma ? .14f*Sin(j*21+phase+FloorToInt(age*21)) : t*5-u*1.6f;
                var p=Radial(phase+twist)*(size*r);
                p.y=plasma ? .17f*Sin(j*5+phase+age*17) : u*t*1.4f;
                if(j>0) Beam(last,p,.078f*(1-.48f*u),plasma?Cyan:Violet,brightness,Brush.Thread);
                last=p;
            }
            Disc(last,.13f,spark,brightness,Brush.Spark);
        }
    }

    void DrawBurst()
    {
        float pressure = Out(age/.32f);
        float light = Fade(age/.54f);
        float core = Fade((age-.075f)/.32f);
        float r = size*(.08f+.92f*pressure);
        GroundGlow(r*1.1f,halo,light*.74f);
        Ring(r,1.3f,flame,Fade((age-.23f)/.34f),.61f*light);
        if(source is Source.Fuel or Source.Spore) Plumes();
        else Filaments();
        if (depth>near && core>0)
        {
            // Limit angular coverage on point-blank impact in first person.
            float extent = Min(size*(.23f+.82f*Out(age/.36f)),depth*.48f);
            Disc(Vector3.zero,extent,flame,core,Brush.Rupture);
            Quad(Vector3.zero,right*extent*1.58f,up*extent*.045f,spark,Fade(age/.23f),Brush.Spark);
            Quad(Vector3.zero,right*extent*.019f,up*extent*.92f,halo,Fade(age/.16f),Brush.Spark);
        }
        // Fast, broken plasma spokes travel outward ahead of the hot fragments.
        int n=low?32:58;
        for(int i=0;i<n;i++)
        {
            float k=Repeat(i*.3769f+.4f,1);
            float j=Repeat(i*.7193f,1);
            float life=.5f+.58f*k;
            if(age>=life) continue;
            float t=age/life;
            Vector3 ray=Radial(i*2.399963f);
            float speed=size*(.35f+.72f*j);
            float rise=1.1f+4.8f*k;
            Vector3 p=ray*(speed*Out(t))+Vector3.up*(rise*t-7.8f*t*t);
            float floor=Floor(p).y;
            if(p.y<floor) continue;
            var tint = i%3==0 ? flame : i%5==1 ? halo : spark;
            float fade=Fade((t-.36f)/.64f);
            float before=Max(0,t-.11f+.075f*t);
            Vector3 trail=ray*(speed*Out(before))+Vector3.up*(rise*before-7.8f*before*before);
            Beam(trail,p,.035f+.048f*j,tint,fade);
            Disc(p,.055f+.09f*j,tint,fade*.9f,Brush.Spark);
            if(i%2==0 && age<.34f)
            {
                var outwards=ray+Vector3.up*(k*1.48f-.39f);
                var edge=outwards*r*(.61f+.56f*j);
                Beam(edge*(.18f+.62f*pressure),edge,.15f*(1-.65f*pressure),
                    i%4==0?flame:spark,Fade(age/.34f));
            }
        }
    }

#if UNITY_EDITOR
    internal static void VerifyBursts()
    {
        var centre=Vector3.up;
        foreach(Source kind in System.Enum.GetValues(typeof(Source)))
        {
            var fx=kind==Source.Orb ? Create(Effect.Burst,centre,4,1.08f) : Detonation(centre,4,kind);
            try
            {
                if(!fx.mesh || !fx.material.shader.isSupported || fx.source!=kind || fx.GetComponent<Collider>())
                    throw new System.InvalidOperationException("Frontier / Impacts / blast fixture "+kind);
                fx.position=centre; fx.right=Vector3.right; fx.up=Vector3.up; fx.forward=Vector3.forward;
                fx.eye=Vector3.back*10; fx.depth=10; fx.near=.1f;
                foreach(bool lowDetail in new[]{true,false})
                {
                    fx.low=lowDetail;
                    foreach(float elapsed in new[]{.08f,.22f,.58f})
                    {
                        fx.corners.Clear(); fx.colors.Clear(); fx.triangles.Clear(); fx.uv.Clear();
                        fx.age=elapsed;
                        fx.DrawBurst();
                        var brush=kind is Source.Spore or Source.Fuel ? Brush.Vapor : Brush.Thread;
                        if(fx.corners.Count>(lowDetail?192:384)*4 || fx.corners.Count!=fx.uv.Count ||
                           elapsed>.1f && !fx.uv.Exists(u=>u.z==(float)brush))
                            throw new System.InvalidOperationException("Frontier / Impacts / blast geometry "+kind);
                        foreach(var p in fx.corners) if(!(p.sqrMagnitude<250f))
                            throw new System.InvalidOperationException("Frontier / Impacts / blast vertex "+kind);
                    }
                }
            }
            finally{fx.gameObject.SetActive(false);Destroy(fx.gameObject);}
        }
    }
#endif

    void GroundGlow(float r,Color color,float gain)
    {
        if (gain<=.001f) return;
        Quad(Floor(Vector3.zero),Vector3.right*r,Vector3.forward*r,color,gain,Brush.Glow);
    }

    void Disc(Vector3 center,float radius,Color tint,float gain,Brush brush)
    {
        float z = depth+Vector3.Dot(center,forward);
        if (z<=near) return;
        float r=Min(radius,.49f*z);
        Quad(center,right*r,up*r,tint,gain,brush);
    }

    void Beam(Vector3 a,Vector3 b,float width,Color tint,float gain,Brush brush=Brush.Spark)
    {
        float za=depth+Vector3.Dot(a,forward), zb=depth+Vector3.Dot(b,forward);
        if (za<=near && zb<=near) return;
        if (za<near) { a=Vector3.Lerp(a,b,(near-za)/(zb-za)); za=near; }
        if (zb<near) { b=Vector3.Lerp(b,a,(near-zb)/(za-zb)); zb=near; }
        Vector3 across=Vector3.Cross(a-eye,b-a);
        if (across.sqrMagnitude<.0000001f) return;
        across.Normalize();
        Vector3 w0=across*Min(width,za*.095f),w1=across*Min(width,zb*.095f);
        Quad(a-w0,b-w1,b+w1,a+w0,tint,gain,brush);
    }

    void Quad(Vector3 center,Vector3 x,Vector3 y,Color tint,float gain,Brush brush) =>
        Quad(center-x-y,center+x-y,center+x+y,center-x+y,tint,gain,brush);

    void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color tint,float gain,
        Brush brush,float u0=-1,float u1=1,float v0=-1)
    {
        int n=corners.Count;
        corners.Add(a); corners.Add(b); corners.Add(c); corners.Add(d);
        float slot=(float)brush;
        uv.Add(new Vector4(u0,v0,slot,age)); uv.Add(new Vector4(u1,v0,slot,age));
        uv.Add(new Vector4(u1,1,slot,age)); uv.Add(new Vector4(u0,1,slot,age));
        tint.a=gain;
        for(int i=0;i<4;i++) colors.Add(tint);
        triangles.Add(n); triangles.Add(n+1); triangles.Add(n+2);
        triangles.Add(n); triangles.Add(n+2); triangles.Add(n+3);
    }
}
}
