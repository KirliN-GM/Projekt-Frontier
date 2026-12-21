namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// One equipment material for the suit, emitter, and first-person glove.
[System.Serializable]
internal sealed partial class ScoutGear
{
    // Both world-space hands are registered to the same Aurora frame.
    // The local -Y axis of each wrist runs through the centre of its palm.
    internal static readonly Vector3 Socket = new Vector3(0, -.074f, 0);
    internal static readonly Vector3 SupportCenter = new Vector3(-.022f, -.018f, .187f);
    internal static readonly Vector3 CycloneSupportCenter = new Vector3(-.36f, .09f, .194f);
    internal static readonly Quaternion PalmRotation = Quaternion.Euler(0,-14,0) * Quaternion.Euler(-90,0,0);
    internal static readonly Quaternion SupportRotation = Quaternion.Euler(-2,35,79) * Quaternion.Euler(-90,0,0);
    static readonly int Vitality = Shader.PropertyToID("_Vitality");
    static readonly int Pulse = Shader.PropertyToID("_Pulse");
    // Keep references to the already-mounted equipment when Unity reloads C# in Play Mode.
    [SerializeField] SkinnedMeshRenderer body;
    [SerializeField] ShadowCastingMode normalShadows;
    [SerializeField] Material surface, originalCoat, coat;
    [SerializeField] MeshRenderer module, stripes, shoulder, emitter;
    [SerializeField] Transform wrist;
    [SerializeField] Transform glove;
    [SerializeField] List<Mesh> owned = new List<Mesh>(6);
    [SerializeField] Camera view;
    [SerializeField] float lastVitality = -1, lastPulse;
    [SerializeField] Color coatTint;
    [SerializeField] float lastImpact;
    [SerializeField] bool cloaked;
    [System.NonSerialized] MaterialPropertyBlock flash;

    public ScoutGear(ScoutMotion scout)
    {
        body = scout.GetComponent<SkinnedMeshRenderer>();
        normalShadows = body.shadowCastingMode;
        Shader shader = Resources.Load<Shader>("FrontierScout");
        if (!shader || !shader.isSupported) return;
        surface = new Material(shader) { name = "Recon equipment" };
        Shader fabric = Resources.Load<Shader>("FrontierCoat");
        originalCoat = body.sharedMaterial;
        if (fabric && fabric.isSupported && originalCoat && originalCoat.HasTexture("_BaseMap"))
        {
            coat = new Material(fabric) { name = "Recon field coat" };
            coatTint = coat.color;
            coat.SetTexture("_BaseMap", originalCoat.GetTexture("_BaseMap"));
            body.sharedMaterial = coat;
        }

        var pack = new Builder();
        BuildPack(pack);
        module = Attach(pack, "Life support", scout.chest);
        module.transform.localPosition = new Vector3(0, .224f, -.16f);

        var insignia = new Builder();
        BuildInsignia(insignia);
        BuildShoulder(insignia);
        stripes = Attach(insignia, "Expedition insignia", scout.arms[0]);
        var guard = new Builder();
        BuildShoulder(guard);
        guard.Mirror();
        shoulder = Attach(guard, "Survey guard", scout.arms[1]);

        wrist = scout.hands[1];
        var shell = new Builder();
        emitterRole=HeavyPilot.Role;
        BuildEmitter(shell);
        emitter = Attach(shell, "Class weapon", wrist);
        aurora = emitter;
        MountEmitter();
        if (HeavyPilot.Selected) SetView(false,null);
    }

    void MountEmitter()
    {
        if (!emitter) return;
        // The same mesh and material switch between the avatar and camera.
        emitter.transform.SetParent(view ? view.transform : wrist, false);
        if (!view)
        {
            emitter.transform.localPosition = Socket;
            emitter.transform.localRotation = Quaternion.Inverse(PalmRotation);
        }
    }

    // Animate the existing coat, never a renderer-created material instance.
    // The bionic suit handles its own edge light in HeavyRig.Animate.
    internal void SetImpact(float hit)
    {
        if (hit == lastImpact) return;
        lastImpact = hit;
        float t=Mathf.SmoothStep(0,1,hit*2.35f);
        var red=new Color(1.65f,.06f,.025f,1);
        if(coat)coat.color=Color.Lerp(coatTint,red,t);
        // Specialist materials are shared asset references. Apply the tint
        // to the current renderer without mutating their preview or drone.
        if(heavy || HeavyPilot.Role==FrontierRole.Scout || hit<=0)
        {
            if(flash!=null)body.SetPropertyBlock(null);
            return;
        }
        flash??=new MaterialPropertyBlock();
        flash.SetColor("_BaseColor",Color.Lerp(body.sharedMaterial.GetColor("_BaseColor"),red,t));
        body.SetPropertyBlock(flash);
    }

    internal bool TryGetSpark(out Vector3 world)
    {
        world = default;
        if (!emitter || !emitter.enabled || !emitter.gameObject.activeInHierarchy) return false;
        world = heavy ? CycloneSpark() : emitter.transform.TransformPoint(new Vector3(0, .107f, Muzzle(emitterRole)));
        return true;
    }

    MeshRenderer Attach(Builder shape, string name, Transform parent) => Attach(shape.ToMesh(name),name,parent);
    MeshRenderer Attach(Mesh mesh, string name, Transform parent)
    {
        owned.Add(mesh);
        var obj = new GameObject(name, typeof(MeshFilter), typeof(MeshRenderer));
        obj.transform.SetParent(parent, false);
        obj.GetComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = obj.GetComponent<MeshRenderer>();
        renderer.sharedMaterial = surface;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        return renderer;
    }

    public void SetView(bool firstPerson, Camera camera)
    {
        view = firstPerson ? camera : null;
        cloaked=CloakVisual;
        body.shadowCastingMode = view || cloaked ? ShadowCastingMode.ShadowsOnly : normalShadows;
        if (!surface) return;
        SelectEmitter(HeavyPilot.Selected);
        MountEmitter();
        if (loader) loader.enabled = false;
        module.enabled = stripes.enabled = shoulder.enabled = !heavy && !view && !cloaked;
        if (view && !heavy && !glove)
        {
            var gauntlet = new Builder();
            BuildGlove(gauntlet);
            glove = Attach(gauntlet, "Right glove", view.transform).transform;
        }
        if (glove)
        {
            if (view && !heavy) glove.SetParent(view.transform, false);
            glove.gameObject.SetActive(view && !heavy);
        }
        if (heavy) SetCycloneView();
        ShowPlates();
        if (view) Pose(0, 0, 0, 0, 0);
    }

    internal void SetPilot()
    {
        if (heavy != HeavyPilot.Selected || cloaked != CloakVisual) SetView(view != null,view);
    }

    public void Animate(PlayerHealth health, float breath, float swing, float rise, float dodge, float turn,
        float aim, float flashStrength, float recoil, float cant)
    {
        if (!surface) return;
        SetPilot();
        if (!changingWeapon) ApplyWorkshop(health);
        float value = Mathf.Clamp01(health.CurrentHealth / Mathf.Max(1f, health.MaxHealth));
        if (heavy)
        {
            value = HeavyPilot.Overdrive ? .1f : 1f;
            SpinCyclone(health.IsDead,aim,dodge);
        }
        if (value != lastVitality)
        {
            surface.SetFloat(Vitality, value);
            lastVitality = value;
        }
        float pulse = Mathf.Clamp01(aim * .13f + flashStrength);
        if (pulse != lastPulse)
        {
            surface.SetFloat(Pulse, pulse);
            lastPulse = pulse;
        }
        if (emitter && !heavy) emitter.enabled = !health.IsDead && (view || !cloaked);
        UpdateFeed(health.IsDead);
        if (!view) return;
        if (!heavy && glove.gameObject.activeSelf == health.IsDead) glove.gameObject.SetActive(!health.IsDead);
        Pose(breath, swing, rise, dodge, turn, aim, recoil, cant);
    }

    void Pose(float breath, float swing, float rise, float dodge, float turn, float aim = 0, float recoil = 0, float cant = 0)
    {
        float framing = Mathf.Tan(view.fieldOfView * Mathf.Deg2Rad * .5f) / .65f;
        if (heavy)
        {
            PoseCyclone(framing,breath,swing,rise,dodge,aim,recoil,cant);
            FrameStow(cyclone.transform,framing);
            PoseFeed(cyclone.transform,framing);
            return;
        }
        if (!emitter || !glove) return;
        Vector3 resting = new Vector3(0f,
            (-.315f + .004f * breath + .011f * swing + .018f * rise - .048f * dodge) * framing,
            .47f + .016f * swing);
        var focus = new Vector3(0f, -.279f * framing, .474f);
        var hold = Quaternion.Euler(-1.2f * swing + 20 * dodge, 0f, 0f);
        var raised = Quaternion.AngleAxis(cant*.36f,Vector3.forward);
        var obj = emitter.transform;
        // The entire camera prop and its glove recede together. A pulse has
        // no pitch or yaw term, so the lens and reticle stay completely still.
        obj.localPosition = Vector3.Lerp(resting, focus, aim) + Vector3.back * (.064f * recoil);
        obj.localRotation = Quaternion.Slerp(hold, raised, aim);
        FrameStow(obj,framing);
        PoseFeed(obj,framing);
        glove.localPosition = obj.localPosition + obj.localRotation * new Vector3(.038f, -.012f, -.074f);
        glove.localRotation = obj.localRotation * Quaternion.Euler(-9, -6, -81);
    }

    public void Dispose()
    {
        if (body) body.shadowCastingMode = normalShadows;
        if (body && coat && body.sharedMaterial == coat) body.sharedMaterial = originalCoat;
        RemovePlates();
        RemoveReserve();
        if (coat) Object.Destroy(coat);
        if (aurora) Object.Destroy(aurora.gameObject);
        if (cyclone) Object.Destroy(cyclone.gameObject);
        if (module) Object.Destroy(module.gameObject);
        if (stripes) Object.Destroy(stripes.gameObject);
        if (shoulder) Object.Destroy(shoulder.gameObject);
        if (glove) Object.Destroy(glove.gameObject);
        foreach (Mesh mesh in owned) Object.Destroy(mesh);
        if (surface) Object.Destroy(surface);
    }

    static readonly Color32 Graphite = new Color32(42, 48, 57, 150);
    static readonly Color32 Alloy = new Color32(95, 105, 117, 150);
    static readonly Color32 Black = new Color32(25, 21, 21, 20);
    static readonly Color32 Canvas = new Color32(194, 180, 161, 7);
    static readonly Color32 Enamel = new Color32(183, 172, 153, 120);
    static readonly Color32 Charge = new Color32(255, 156, 46, 187);
    static readonly Color32 Leather = new Color32(93, 73, 52, 20);
    static readonly Color32 Gold = new Color32(228, 140, 45, 28);
    static readonly Color32 Glow = new Color32(8, 217, 253, 210);
    static readonly Color32 Gauge = new Color32(8, 217, 253, 255);

    static void BuildPack(Builder b)
    {
        // Negative Z points out of the back of the scout.
        b.Plate(0, 0, 0, .234f, .236f, .066f, .041f, Black);
        b.Plate(0, 0, -.031f, .201f, .251f, .074f, .051f, Alloy);
        b.Plate(0, 0, -.063f, .184f, .238f, .051f, .047f, Graphite);
        b.Plate(0, 0, -.088f, .042f, .169f, .009f, .008f, Black);
        b.Plate(0, 0, -.094f, .017f, .136f, .006f, .004f, Gauge);
        for (int s = -1; s <= 1; s += 2)
        {
            b.Plate(s * .111f, 0, -.018f, .031f, .13f, .049f, .006f, Leather);
            b.Plate(s*.118f,0,-.041f,.029f,.115f,.014f,.005f,Graphite);
            b.Plate(s*.118f,0,-.05f,.018f,.071f,.01f,.004f,Gold);
            b.Plate(s*.118f,0,-.056f,.008f,.043f,.004f,.003f,Black);
            b.Plate(s*.066f,.045f,-.09f,.036f,.009f,.006f,.002f,Enamel);
            b.Plate(s*.066f,-.046f,-.09f,.036f,.009f,.006f,.002f,Gold);
            // Shoulder strap clasps with raised, stone-coloured retaining bridge.
            b.Plate(s*.15f,.087f,.022f,.049f,.077f,.044f,.01f,Graphite);
            b.Plate(s*.15f,.087f,-.003f,.039f,.05f,.012f,.008f,Enamel);
            b.Plate(s*.15f,.087f,-.011f,.027f,.017f,.006f,.003f,Black);
            for (int v = -1; v <= 1; v += 2)
                b.Plate(.062f*s, .067f*v, -.09f, .011f, .011f, .005f, .003f, Alloy);
            for (int j = -2; j <= 2; j++)
                b.Plate(.062f*s, j*.014f, -.09f, .034f, .008f, .005f, .003f, Black);
        }
        b.Plate(0,.098f,-.086f,.056f,.013f,.009f,.003f,Alloy);
        b.Plate(0,-.097f,-.086f,.054f,.009f,.009f,.003f,Charge);
        for (int j=-2;j<=2;j++)
            b.Plate(0,j*.025f,-.099f,.02f,.003f,.003f,.0009f,Graphite);
    }

    static void BuildShoulder(Builder b)
    {
        // Contoured hard shell above the fabric bands.
        b.Loft(Graphite, new Ring(-.053f,.009f,-.113f,.045f,.036f),
            new Ring(-.052f,.016f,-.066f,.086f,.069f),
            new Ring(-.046f,.024f,.005f,.101f,.078f),
            new Ring(-.051f,.012f,.086f,.075f,.058f),
            new Ring(-.051f,.002f,.108f,.041f,.038f));
        b.Loft(Enamel,new Ring(-.058f,.028f,-.108f,.046f,.027f),
            new Ring(-.058f,.032f,-.064f,.09f,.063f),
            new Ring(-.054f,.041f,.008f,.103f,.068f),
            new Ring(-.056f,.029f,.076f,.079f,.049f),
            new Ring(-.052f,.018f,.099f,.044f,.036f));
        b.Plate(-.061f,.004f,-.107f,.089f,.042f,.024f,.009f,Graphite);
        b.Plate(-.064f,.006f,-.121f,.054f,.011f,.006f,.003f,Charge);
        b.Plate(-.147f,.02f,.002f,.027f,.054f,.081f,.01f,Alloy);
        b.Plate(-.16f,.02f,.002f,.01f,.03f,.052f,.004f,Black);
    }

    // Follow the elliptical sleeve profile in its bind pose, with diagonal cuts across the outer arm.
    static void BuildInsignia(Builder b)
    {
        for (int band = 0; band < 2; band++)
        {
            for (int j = 0; j < 20; j++)
            {
                float a = Mathf.Lerp(-1.64f, 1.64f, j / 20f);
                float e = Mathf.Lerp(-1.64f, 1.64f, (j+1) / 20f);
                float y = -.061f - band * .066f;
                b.Quad(Sleeve(a,y), Sleeve(a,y-.039f), Sleeve(e,y-.039f), Sleeve(e,y), Gold);
            }
        }
    }

    static Vector3 Sleeve(float angle, float height)
    {
        float y = height + .029f * Mathf.Sin(angle);
        float radius = .118f + .127f*y;
        return new Vector3(-.043f + y*.083f - radius*Mathf.Cos(angle), y, (radius+.006f)*Mathf.Sin(angle));
    }

    static void BuildGlove(Builder b)
    {
        // All sections run from the elbow along +Z. The loading hand mirrors this geometry.
        b.Loft(Canvas, new Ring(.04f,-.062f,-.255f,.067f,.059f), new Ring(.018f,-.021f,-.116f,.062f,.052f),
            new Ring(.01f,-.013f,-.093f,.069f,.059f), new Ring(.008f,-.011f,-.079f,.061f,.05f),
            new Ring(.005f,-.01f,-.064f,.065f,.054f), new Ring(0,0,-.038f,.04f,.035f));
        Color32 rubber = new Color32(51,46,43,20);
        Color32 bone = new Color32(171,158,137,64);
        b.Loft(Leather,new Ring(.025f,-.034f,-.161f,.069f,.061f),
            new Ring(.021f,-.026f,-.133f,.067f,.059f));
        b.Loft(Graphite,new Ring(.017f,-.02f,-.114f,.065f,.057f),
            new Ring(.014f,-.015f,-.102f,.069f,.059f));
        b.Loft(Gold,new Ring(.015f,-.018f,-.111f,.067f,.059f),
            new Ring(.014f,-.017f,-.106f,.069f,.061f));
        b.Plate(.013f,.035f,-.1f,.062f,.016f,.079f,.006f,Graphite);
        b.Plate(.013f,.044f,-.1f,.054f,.007f,.071f,.003f,Enamel);
        for (int k=0;k<4;k++)
            b.Plate(.013f,.048f,-.124f+.012f*k,.038f,.003f,.006f,.001f,k==3?Gold:Graphite);
        b.Plate(.002f,0,-.028f,.105f,.088f,.054f,.024f,Graphite);
        for (int j=0; j<2; j++)
            b.Plate(.002f,0,-.051f+j*.043f,.106f,.09f,.006f,.024f,j==0?Black:Gold);
        b.Plate(0,.044f,-.028f,.063f,.014f,.043f,.006f,Alloy);
        b.Plate(0,.051f,-.028f,.056f,.008f,.035f,.003f,Black);
        for (int i=0;i<5;i++) b.Plate(-.02f+.01f*i,.055f,-.028f,.006f,.002f,.015f,.0007f, Charge);
        for (int s=-1;s<=1;s+=2)
        {
            b.Plate(.042f*s,.033f,-.028f,.019f,.019f,.046f,.005f,Enamel);
            b.Plate(.041f*s,.043f,-.028f,.009f,.004f,.024f,.002f,Black);
            b.Plate(.039f*s,.028f,.037f,.011f,.013f,.046f,.004f,Graphite);
            b.Plate(.039f*s,.035f,.037f,.005f,.003f,.022f,.001f,Gold);
        }
        b.Loft(rubber, new Ring(0,0,-.012f,.04f,.033f), new Ring(0,0,.041f,.047f,.028f),
            new Ring(0,.001f,.079f,.048f,.024f), new Ring(0,.002f,.092f,.039f,.017f));
        b.Plate(0,.023f,.041f,.085f,.02f,.06f,.009f,Leather);
        b.Plate(0,.031f,.041f,.076f,.011f,.053f,.005f,bone);
        b.Plate(0,.036f,.041f,.058f,.005f,.046f,.002f,Graphite);
        // Concentric ceramic and optical rings on the gauntlet.
        b.Dial(.041f,.039f,.022f,.004f,Alloy);
        b.Dial(.041f,.043f,.018f,.002f,Charge);
        b.Dial(.041f,.045f,.014f,.002f,Black);
        b.Dial(.041f,.047f,.009f,.002f,Charge);
        for(int i=-1;i<=1;i+=2)
            for(int j=-1;j<=1;j+=2)
                b.Dial(.041f+.016f*j,.0385f,.0023f,.0015f,Enamel,.022f*i);
        // The camera hand closes around Aurora. The fingers curve from
        // the knuckles across the front of the grip to the inner palm.
        for (int j=0; j<4; j++)
        {
            float x=(j-1.5f)*.023f;
            float z=.102f - Mathf.Abs(j-1)*.004f;
            b.Loft(rubber, new Ring(x,.001f,.071f,.0117f,.021f),
                new Ring(x,-.004f,z,.0115f,.019f),new Ring(x,-.012f,z+.014f,.01f,.013f));
            b.Plate(x,-.038f,z+.005f,.022f,.071f,.026f,.006f,Graphite);
            b.Plate(x,-.073f,z-.013f,.02f,.022f,.047f,.005f,rubber);
            b.Plate(x,.018f,z-.014f,.02f,.014f,.028f,.004f,bone);
            b.Plate(x,-.032f,z+.019f,.017f,.015f,.005f,.002f,Leather);
        }
        b.Loft(Leather,new Ring(-.033f,-.006f,.009f,.019f,.018f),
            new Ring(-.048f,-.034f,.046f,.018f,.018f),
            new Ring(-.044f,-.06f,.079f,.015f,.016f));
        b.Plate(-.05f,-.054f,.065f,.025f,.022f,.032f,.005f,Enamel);
    }

    readonly struct Ring
    {
        public readonly Vector3 center;
        public readonly float x,y,cut;
        public Ring(float cx,float cy,float z,float x,float y,float cut=-1)
        {
            center=new Vector3(cx,cy,z);
            this.x=x; this.y=y;
            this.cut = cut<0 ? Mathf.Min(x,y)*.56f : cut;
        }
    }

    sealed partial class Builder
    {
        readonly List<Vector3> vertices = new List<Vector3>();
        readonly List<Color32> colors = new List<Color32>();
        readonly List<int> indices = new List<int>();

        void Add(Vector3 p, Color32 color) { vertices.Add(p); colors.Add(color); }
        void Triangle(int a,int b,int c) { indices.Add(a); indices.Add(b); indices.Add(c); }

        public void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 tint)
        {
            int n=vertices.Count;
            Add(a,tint); Add(b,tint); Add(c,tint); Add(d,tint);
            Triangle(n,n+1,n+2); Triangle(n,n+2,n+3);
        }

        public void Dial(float z, float y, float radius, float depth, Color32 color, float x=0)
        {
            int sides=radius < .005f ? 6 : 16;
            int center=vertices.Count;
            Add(new Vector3(x,y+depth,z),color);
            for (int i=0;i<=sides;i++)
            {
                float a=i*2*Mathf.PI/sides;
                float px= x+radius*Mathf.Cos(a), pz=z+radius*Mathf.Sin(a);
                int n=vertices.Count;
                Add(new Vector3(px,y+depth,pz),color);
                Add(new Vector3(px,y,pz),color);
                if(i==0) continue;
                Triangle(center,n,n-2);
                Triangle(n-2,n,n+1); Triangle(n-2,n+1,n-1);
            }
        }

        public void Plate(float x,float y,float z,float w,float h,float depth,float cut, Color32 color)
        {
            float r=Mathf.Min(depth*.19f,cut*.4f);
            float a=z-depth*.5f, b=z+depth*.5f;
            Loft(color, new Ring(x,y,a,w*.5f-r,h*.5f-r,cut-r), new Ring(x,y,a+r,w*.5f,h*.5f,cut),
                 new Ring(x,y,b-r,w*.5f,h*.5f,cut), new Ring(x,y,b,w*.5f-r,h*.5f-r,cut-r));
        }

        public void Loft(Color32 color, params Ring[] slices)
        {
            int start=vertices.Count;
            foreach (Ring ring in slices)
            {
                int n=vertices.Count;
                float x=ring.x, y=ring.y, c=ring.cut;
                void V(float a,float b) => Add(ring.center+new Vector3(a,b,0),color);
                V(x-c,y); V(-x+c,y); V(-x,y-c); V(-x,-y+c);
                V(-x+c,-y); V(x-c,-y); V(x,-y+c); V(x,y-c);
                if (n==start) continue;
                for (int i=0; i<8; i++)
                {
                    int u=n+i, v=n+(i+1)%8;
                    Triangle(u-8,v-8,v); Triangle(u-8,v,u);
                }
            }
            int end=vertices.Count-8;
            for (int i=1;i<7;i++)
            {
                Triangle(start,start+i+1,start+i);
                Triangle(end,end+i,end+i+1);
            }
        }

        public void Translate(Vector3 offset)
        {
            for (int i=0;i<vertices.Count;i++) vertices[i]+=offset;
        }

        public void Mirror()
        {
            for (int i=0;i<vertices.Count;i++)
            {
                Vector3 v=vertices[i]; v.x=-v.x; vertices[i]=v;
            }
            indices.Reverse();
        }

        // Keep the vertex alpha channel, which carries the material ID,
        // along with the optics, warning stripes and dark rubber inserts.
        public void PaintShell(int finish)
        {
            if(finish==0)return;
            var paint=finish>=6?HeavySculpt.Finish(finish-6):ArmoryBench.Paint(finish);
            for(int i=0;i<colors.Count;i++)
            {
                var old=colors[i];
                if(old.a>=180 || old.r+old.g+old.b<220 || (profile!=null && i<profile.Length))continue;
                float light=Mathf.Clamp((old.r+old.g+old.b)/570f,.44f,1.08f);
                byte Shade(byte channel)=>(byte)Mathf.Min(255,channel*light);
                colors[i]=new Color32(Shade(paint.r),Shade(paint.g),Shade(paint.b),old.a);
            }
        }

        public Mesh ToMesh(string name)
        {
            var mesh = new Mesh { name=name };
            mesh.SetVertices(vertices);
            mesh.SetColors(colors);
            if(profile!=null)
            {
                System.Array.Resize(ref profile,vertices.Count);
                mesh.SetUVs(0,profile);
            }
            mesh.SetTriangles(indices,0);
            mesh.RecalculateNormals();
            mesh.UploadMeshData(true);
            return mesh;
        }
    }
}
}
