namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Helix orbital salvage yard. The distant planet stays on the sky sphere,
// while local drift, wreck parallax and machine motion happen in world space.
[DefaultExecutionOrder(164),DisallowMultipleComponent]
public sealed partial class HelixWorld : MonoBehaviour
{
    static readonly int State=Shader.PropertyToID("_State");
    static readonly int Level=Shader.PropertyToID("_Level");
    Camera lens;
    Material oldSky,sky,plating;
    CameraClearFlags oldClear;
    Color oldBackground;
    Light key;
    float oldFar,oldIntensity,time;
    Quaternion oldOrientation;
    Color oldTint;
    int fidelity=-1,quality;
    readonly List<Piece> pieces=new(84);
    readonly List<Mesh> owned=new(84);
    struct Piece
    {
        public MeshRenderer renderer;
        public Transform root;
        public Vector3 anchor,axis;
        public float rate,extent;
        public int tier;
        public bool repair;
    }

    public void Build(Camera cam)
    {
        if(lens || !cam)return;
        lens=cam;
        var station=GameObject.Find("OrbitalSky");
        if(station)station.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun && sun.TryGetComponent<Light>(out key))
        {
            oldIntensity=key.intensity;
            oldTint=key.color;
            oldOrientation=key.transform.rotation;
            key.transform.rotation=Quaternion.LookRotation(new Vector3(.74f,-.51f,.47f));
            key.color=new Color(.91f,.946f,1);
            key.intensity=1.38f;
        }
        oldClear=cam.clearFlags;
        oldBackground=cam.backgroundColor;
        oldSky=RenderSettings.skybox;
        oldFar=cam.farClipPlane;
        sky=new Material(Resources.Load<Shader>("HelixSky")){name="Helix | rings"};
        sky.SetTexture("_Dust",Resources.Load<Texture2D>("HelixDust"));
        RenderSettings.skybox=sky;
        cam.backgroundColor=new Color(.01f,.018f,.051f);
        cam.clearFlags=CameraClearFlags.Skybox;
        cam.farClipPlane=245;
        plating=new Material(Resources.Load<Shader>("HelixHull")){name="Helix | hull finish"};
        plating.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        plating.SetTexture("_Rock",Resources.Load<Texture2D>("DuneCliffRelief"));
        var yard=new Slipway(this);
        for(int i=0;i<ColonyPath.Count;i++)yard.Construct(i);
        LateUpdate();
    }

    void LateUpdate()
    {
        if(!lens || !plating)return;
        int tier=QualitySettings.GetQualityLevel();
        if(fidelity!=tier)
        {
            fidelity=tier;
            quality=LocalGameSettings.Quality;
            sky.SetFloat(Level,quality);
        }
        float dt=Time.timeScale>0 ? Time.deltaTime : ShuttleFlight.Active ? Time.unscaledDeltaTime : 0;
        time+=Min(.067f,dt);
        plating.SetVector(State,new Vector4(time,quality,0,0));
        Vector3 p=lens.transform.position-transform.position;
        bool top=lens.transform.forward.y>.6 && p.y>9;
        float range=top?39:quality==0?123:quality==1?154:190;
        foreach(var part in pieces)
        {
            float reach=(part.tier==0 ? range : quality==0 ? 39 : quality==1 ? 76 : 110)+part.extent;
            bool show=(part.anchor-p).sqrMagnitude<reach*reach &&
                !(top && part.anchor.y>15 && part.rate!=0);
            if(part.renderer.enabled!=show)part.renderer.enabled=show;
            if(!show)continue;
            if(part.repair)
            {
                float t=time*1.07f+part.anchor.z;
                part.root.localPosition=part.anchor+new Vector3(.23f*Cos(t*.69f),.75f*Sin(t),.27f*Cos(t*.87f));
                part.root.localRotation=Quaternion.Euler(4*Cos(t),5*Sin(t*1.35f),4*Sin(t));
            }
            else if(part.rate!=0)part.root.localRotation=Quaternion.AngleAxis(time*part.rate,part.axis);
        }
    }

    void OnDestroy()
    {
        if(sky && RenderSettings.skybox==sky)RenderSettings.skybox=oldSky;
        if(lens)
        {
            lens.clearFlags=oldClear;
            lens.backgroundColor=oldBackground;
            lens.farClipPlane=oldFar;
        }
        if(key)
        {
            key.intensity=oldIntensity;
            key.color=oldTint;
            key.transform.rotation=oldOrientation;
        }
        foreach(var mesh in owned)if(mesh)Destroy(mesh);
        if(sky)Destroy(sky);
        if(plating)Destroy(plating);
    }

    sealed partial class Slipway
    {
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Color32 C(byte r,byte g,byte b,byte a=255)=>new(r,g,b,a);
        static readonly Color32
            coal=C(24,28,44),gunmetal=C(67,78,101),steel=C(137,155,178),
            hull=C(219,219,211),gold=C(222,144,61),hazard=C(254,180,51,153),
            copper=C(172,80,40),flame=C(243,83,27),ceramic=C(91,119,150),
            glass=C(17,48,69,85),cell=C(51,66,156,104),
            mint=C(71,242,241,16),ice=C(181,226,255,16),amber=C(255,154,61,16),
            lilac=C(151,117,252,16),arc=C(173,246,255,43),ember=C(255,169,53,43),
            beacon=C(255,99,42,66);
        readonly HelixWorld scene;
        readonly List<Vector3> pos=new(17000),normal=new(17000);
        readonly List<Vector2> uv=new(17000);
        readonly List<Color32> shade=new(17000);
        readonly List<int> tri=new(25000);
        readonly System.Random random=new(802197);
        float R(float a,float b)=>Lerp(a,b,(float)random.NextDouble());
        public Slipway(HelixWorld world){scene=world;}
        static Vector3 Side(int s,float y,float z,float gap=0)=>
            P(ColonyPath.Center(z)+s*(ColonyPath.Width(z)+gap),y,z);

        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 tint)
        {
            int k=pos.Count;
            Vector3 u=b-a,v=d-a;
            var n=Vector3.Cross(u,v).normalized;
            pos.Add(a);pos.Add(b);pos.Add(c);pos.Add(d);
            for(int j=0;j<4;j++){normal.Add(n);shade.Add(tint);}
            float w=u.magnitude,h=v.magnitude;
            uv.Add(Vector2.zero);uv.Add(new(w,0));uv.Add(new(w,h));uv.Add(new(0,h));
            tri.Add(k);tri.Add(k+1);tri.Add(k+2);
            tri.Add(k);tri.Add(k+2);tri.Add(k+3);
        }

        void Panel(Vector3 p,Vector3 u,Vector3 v,Color32 tint)=>Face(p-u-v,p+u-v,p+u+v,p-u+v,tint);
        void Bar(Vector3 p,Vector3 u,Vector3 v,Vector3 w,Color32 tint)
        {
            Panel(p+w,u,v,tint); Panel(p-w,u,v,tint);
            Panel(p+v,u,w,tint); Panel(p-v,u,w,tint);
            Panel(p+u,w,v,tint); Panel(p-u,w,v,tint);
        }
        void Box(Vector3 p,float w,float h,float d,Color32 tint)=>Bar(p,X*(w*.5f),Y*(h*.5f),Z*(d*.5f),tint);
        void Beam(Vector3 a,Vector3 b,float w,Color32 tint)
        {
            Vector3 u=(b-a).normalized;
            var v=Vector3.Cross(u,Abs(u.y)<.98f?Y:Z).normalized;
            Bar((a+b)*.5f,v*(w*.5f),Vector3.Cross(u,v)*(w*.5f),(b-a)*.5f,tint);
        }
        void Cylinder(Vector3 a,Vector3 b,float r,float end,Color32 tint,int count=10,bool cap=false)
        {
            Vector3 u=(b-a).normalized;
            Vector3 v=Vector3.Cross(u,Abs(u.y)<.98f?Y:Z).normalized;
            Vector3 w=Vector3.Cross(u,v);
            Vector3 p=v;
            for(int j=1;j<=count;j++)
            {
                float angle=j*2*PI/count;
                Vector3 q=v*Cos(angle)+w*Sin(angle);
                Face(a+p*r,a+q*r,b+q*end,b+p*end,tint);
                if(cap){Face(a,a+p*r,a+q*r,a+q*r,tint);Face(b,b+p*end,b+q*end,b+q*end,tint);}
                p=q;
            }
        }
        void Hoop(Vector3 p,Vector3 u,Vector3 v,float r,float width,Color32 tint,int count=32,int spacing=0)
        {
            Vector3 a=u;
            for(int j=1;j<=count;j++)
            {
                float angle=j*2*PI/count;
                Vector3 b=u*Cos(angle)+v*Sin(angle);
                if(spacing==0 || j%spacing!=0)
                    Face(p+a*r,p+b*r,p+b*(r-width),p+a*(r-width),tint);
                a=b;
            }
        }
        void Bake(string label,int tier=0,Vector3 pivot=default,Vector3 axis=default,float rate=0,bool repair=false)
        {
            if(pos.Count==0)return;
            var obj=new GameObject(label,typeof(MeshFilter),typeof(MeshRenderer));
            obj.transform.SetParent(scene.transform,false);
            obj.transform.localPosition=pivot;
            var mesh=new Mesh{name=label};
            if(pos.Count>65534)mesh.indexFormat=IndexFormat.UInt32;
            mesh.SetVertices(pos);mesh.SetNormals(normal);mesh.SetUVs(0,uv);
            mesh.SetColors(shade);mesh.SetTriangles(tri,0);
            var bb=mesh.bounds;
            mesh.UploadMeshData(true);
            obj.GetComponent<MeshFilter>().sharedMesh=mesh;
            var draw=obj.GetComponent<MeshRenderer>();
            draw.sharedMaterial=scene.plating;
            draw.shadowCastingMode=ShadowCastingMode.Off;
            draw.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
            draw.lightProbeUsage=LightProbeUsage.Off;
            draw.reflectionProbeUsage=ReflectionProbeUsage.Off;
            draw.receiveShadows=false;
            scene.owned.Add(mesh);
            scene.pieces.Add(new Piece{renderer=draw,root=obj.transform,anchor=rate!=0 || repair?pivot:pivot+bb.center,
                extent=bb.extents.magnitude,tier=tier,repair=repair,axis=axis,rate=rate});
            pos.Clear();normal.Clear();uv.Clear();shade.Clear();tri.Clear();
        }
    }
}
}
