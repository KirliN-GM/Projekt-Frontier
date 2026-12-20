namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The suit reuses Recon's animation skeleton, including the wrist sockets,
// foot plant solver, medical feedback and boarding copy. All body sections
// share one skinned draw. Positions are stored in the space of their joint.
[System.Serializable]
internal sealed class HeavyRig
{
    [SerializeField] SkinnedMeshRenderer body;
    [SerializeField] Material fabric, original;
    [SerializeField] Mesh skin, originalSkin;
    [SerializeField] Bounds bounds;
    [SerializeField] Transform[] bones;
    [SerializeField] Vector3[] originalPoints;
    [SerializeField] MeshRenderer vapour;
    [SerializeField] Mesh mist;
    [SerializeField] Material steam;
    [SerializeField] bool wearing;
    [SerializeField] float pressure;
    static readonly int Power = Shader.PropertyToID("_RescueState");
    static readonly int Jets = Shader.PropertyToID("_Jets");

    public HeavyRig(ScoutMotion source)
    {
        body = source.GetComponent<SkinnedMeshRenderer>();
        originalSkin = body.sharedMesh;
        bounds = body.localBounds;
        original = body.sharedMaterial;
        bones = body.bones;
        originalPoints = System.Array.ConvertAll(bones, x => x.localPosition);
        var shader = Resources.Load<Shader>("HeavySuit");
        if (!shader || !shader.isSupported) shader = Resources.Load<Shader>("FrontierScout");
        fabric = new Material(shader) {name="Dzianis / rescue armour"};
        fabric.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        var b = new HeavySculpt(bones);
        b.Torso(source.hips, source.chest);
        b.Face(source.head);
        b.Arms(source.arms,source.elbows,source.hands);
        b.Legs(source.thighs,source.calves,source.feet,source.skirts[1],source.hems[1]);
        skin = b.Bake();
        MakeMist(source);
    }

    public void Dress(ScoutMotion rig, bool select)
    {
        if (wearing == select) return;
        wearing = select;
        if (select)
        {
            for (int i=0;i<2;++i)
            {
                float s = i==0 ? -1 : 1;
                rig.thighs[i].localPosition = new Vector3(s*.138f,-.01f,0);
                rig.arms[i].localPosition = new Vector3(s*.30f,.347f,0);
                rig.elbows[i].localPosition = new Vector3(s*.056f,-.351f,0);
                rig.hands[i].localPosition = new Vector3(s*.016f,-.312f,0);
            }
            rig.head.localPosition = new Vector3(0,.438f,.024f);
            rig.skirts[1].localPosition = new Vector3(.238f,.089f,-.036f);
            rig.hems[1].localPosition = new Vector3(.041f,-.249f,-.036f);
        }
        else
        {
            // The hips are animated in local position every frame.
            for(int i=0;i<bones.Length;i++)
                if(bones[i]!=rig.hips) bones[i].localPosition=originalPoints[i];
            if (vapour) vapour.enabled = false;
            pressure = 0;
            fabric.SetVector(Power,Vector4.zero);
        }
        body.sharedMesh = select ? skin : originalSkin;
        body.sharedMaterial = select ? fabric : original;
        body.localBounds = bounds;
    }

    public void Animate(ScoutMotion actor, float hit, float charge, bool fps)
    {
        bool active = HeavyPilot.Overdrive && !actor.health.IsDead;
        pressure = Mathf.MoveTowards(pressure,active?1:0,Time.deltaTime*(active?9:1.9f));
        // The rotor, shoulder strips and spinal coupler switch in the same
        // frame. Only the vapour has a physical warm-up and cool-down.
        fabric.SetVector(Power,new Vector4(active?1:0,charge,hit,Time.time));
        if (!vapour) return;
        vapour.enabled = !fps && pressure>.001f;
        if (!vapour.enabled) return;
        Vector3 p = actor.transform.InverseTransformPoint(actor.chest.TransformPoint(.095f,.294f,-.208f));
        Vector3 q = actor.transform.InverseTransformPoint(actor.elbows[1].TransformPoint(.075f,-.116f,-.042f));
        steam.SetVector(Jets,new Vector4(p.x,p.y,p.z,pressure));
        steam.SetVector("_Arm",new Vector4(q.x,q.y,q.z,Time.time));
    }

    void MakeMist(ScoutMotion rig)
    {
        var shader = Resources.Load<Shader>("HeavyVents");
        if (!shader || !shader.isSupported) return;
        var go = new GameObject("Dzianis / hot coolant", typeof(MeshFilter),typeof(MeshRenderer));
        go.transform.SetParent(rig.transform,false);
        const int count=22;
        var v = new Vector3[count*4];
        var uv = new Vector4[count*4];
        var tris = new int[count*6];
        for(int i=0;i<count;i++)
        {
            int n=i*4, t=i*6;
            for(int j=0;j<4;j++) uv[n+j]=new Vector4(j==0 || j==3?-1:1,j<2?-1:1,i*.618034f,i%2);
            tris[t]=tris[t+3]=n;
            tris[t+1]=n+1; tris[t+2]=tris[t+4]=n+2; tris[t+5]=n+3;
        }
        mist = new Mesh {name="Dzianis / steam",vertices=v,triangles=tris};
        mist.SetUVs(0,uv);
        mist.bounds=new Bounds(Vector3.zero,Vector3.one*5);
        mist.UploadMeshData(true);
        steam = new Material(shader) {name="Dzianis / steam"};
        go.GetComponent<MeshFilter>().sharedMesh=mist;
        vapour=go.GetComponent<MeshRenderer>();
        vapour.enabled=false;
        vapour.shadowCastingMode=ShadowCastingMode.Off;
        vapour.receiveShadows=false;
        vapour.sharedMaterial=steam;
    }

    public void Dispose()
    {
        if(skin) Object.Destroy(skin);
        if(fabric) Object.Destroy(fabric);
        if(vapour) Object.Destroy(vapour.gameObject);
        if(mist) Object.Destroy(mist);
        if(steam) Object.Destroy(steam);
    }
}

// Cross sections run from bottom to top along each joint's local Y.
// Radii, offsets and surface finishes define the silhouette without a
// separate Renderer per plate. Vertex alpha selects finish in HeavySuit.
internal sealed partial class HeavySculpt
{
    readonly Transform[] bones;
    readonly List<Vector3> pos = new(11500);
    readonly List<int> idx = new(47000);
    readonly List<Color32> col = new(11500);
    readonly List<BoneWeight> weights = new(11500);
    BoneWeight anchor;
    static readonly Color32
        Skin=new(179,111,76,58), Sun=new(198,132,90,58), Shade=new(132,75,52,58),
        Hair=new(38,28,26,17), Fade=new(62,47,42,18), Lip=new(130,61,46,57),
        Shirt=new(37,43,48,5), Fabric=new(58,62,69,5), Pants=new(51,48,48,6),
        Rubber=new(27,25,26,29), Leather=new(100,67,44,27), Belt=new(68,50,37,18),
        Joint=new(49,58,66,100), Iron=new(92,99,110,128), Steel=new(166,173,180,167),
        Bone=new(211,202,181,125), Amber=new(238,103,23,126), Sash=new(214,80,20,6),
        Copper=new(176,100,47,122), Light=new(28,220,255,255), Ivory=new(253,232,193,85);

    public HeavySculpt(Transform[] joints) {bones=joints;}
    void JointAt(Transform t) => anchor = new BoneWeight { boneIndex0=System.Array.IndexOf(bones,t),weight0=1 };
    static Vector3 P(float x,float y,float z) => new Vector3(x,y,z);

    void V(Vector3 p,Color32 c)
    {
        pos.Add(p); col.Add(c); weights.Add(anchor);
    }
    void T(int a,int b,int c) {idx.Add(a);idx.Add(b);idx.Add(c);}
    void Connect(int n,int sides)
    {
        for(int i=0;i<sides;i++)
        {
            int j=n+i,k=n+(i+1)%sides;
            T(j-sides,k-sides,k); T(j-sides,k,j);
        }
    }
    void Caps(int start,int sides)
    {
        int end=pos.Count-sides;
        for(int j=1;j<sides-1;++j)
        {
            T(start,start+j+1,start+j);
            T(end,end+j,end+j+1);
        }
    }

    readonly struct R
    {
        public readonly Vector3 center;
        public readonly float rx,rz;
        public R(float y,float rx,float rz,float x=0,float z=0)
        {center=P(x,y,z);this.rx=rx;this.rz=rz;}
    }

    void Loft(Color32 c,int sides,params R[] rings)
    {
        int start=pos.Count;
        foreach(R r in rings)
        {
            int n=pos.Count;
            for(int j=0;j<sides;j++)
            {
                float a=j*Mathf.PI*2/sides;
                V(r.center+P(r.rx*Mathf.Cos(a),0,-r.rz*Mathf.Sin(a)),c);
            }
            if(n!=start) Connect(n,sides);
        }
        Caps(start,sides);
    }

    // Capsule, chamfered hard shell and mechanical links.
    void Oval(Color32 c,Vector3 p,float x,float y,float z,float roll=0,int sides=10)
    {
        int start=pos.Count;
        var frame=Quaternion.AngleAxis(roll,Vector3.forward);
        for(int k=0;k<=6;k++)
        {
            float t=(k-3)*.495f, r=Mathf.Cos(t);
            int n=pos.Count;
            for(int j=0;j<sides;j++)
            {
                float a=j*Mathf.PI*2/sides;
                V(p+frame*P(x*r*Mathf.Cos(a),y*Mathf.Sin(t),-z*r*Mathf.Sin(a)),c);
            }
            if(k!=0) Connect(n,sides);
        }
        Caps(start,sides);
    }
    void Plate(Color32 c,Vector3 p,float w,float h,float d,float roll=0,float yaw=0,float pitch=0)
    {
        int start=pos.Count;
        Quaternion frame=Quaternion.Euler(pitch,yaw,roll);
        float x=w*.5f,y=h*.5f,z=d*.5f,b=Mathf.Min(x,y)*.28f,edge=Mathf.Min(b*.72f,z*.45f);
        for(int layer=0;layer<4;layer++)
        {
            int n=pos.Count;
            float e=layer==0||layer==3?edge:0;
            float q=(layer<2?-1:1)*(z-edge+e);
            float a=x-e,l=y-e;
            void Pt(float u,float v) => V(p+frame*P(u,v,q),c);
            Pt(a,l-b); Pt(a-b,l); Pt(-a+b,l); Pt(-a,l-b);
            Pt(-a,-l+b); Pt(-a+b,-l); Pt(a-b,-l); Pt(a,-l+b);
            if(layer>0) Connect(n,8);
        }
        Caps(start,8);
    }
    void Link(Color32 c,Vector3 p,Vector3 q,float r,int sides=8,float end=1f)
    {
        int n=pos.Count;
        Quaternion frame=Quaternion.FromToRotation(Vector3.up,q-p);
        for(int j=0;j<sides*2;j++)
        {
            float a=j*Mathf.PI*2/sides;
            V((j<sides?p:q)+frame*P(Mathf.Cos(a),0,-Mathf.Sin(a))*(r*(j<sides?1:end)),c);
        }
        Connect(n+sides,sides); Caps(n,sides);
    }

    public Mesh Bake()
    {
        var mesh = new Mesh {name="PRECHOJ / Dzianis"};
        mesh.SetVertices(pos);
        // Project wear in joint space before skinning. The pattern stays
        // attached to the part when its joint rotates, including on rolls.
        var uv=new Vector2[pos.Count];
        for(int i=0;i<pos.Count;i++)
        {
            Vector3 p=pos[i];
            uv[i]=new Vector2((p.x+.622f*p.z)*2.6f,(p.y-.351f*p.z)*2.6f);
        }
        mesh.uv=uv;
        mesh.SetColors(col);
        mesh.SetTriangles(idx,0);
        mesh.bindposes=System.Array.ConvertAll(bones,b=>Matrix4x4.identity);
        mesh.boneWeights=weights.ToArray();
        mesh.RecalculateNormals();
        mesh.bounds = new Bounds(Vector3.zero, Vector3.one*4);
        return mesh;
    }
}
}
