namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Ten continuous cuts of the buried Khepri hydro plant. All distances in this
// file are local to the 600 m colony origin; collisions belong to ColonyPath.
[DisallowMultipleComponent, DefaultExecutionOrder(155)]
public sealed partial class NereidaWorld : MonoBehaviour
{
    static readonly int Flow = Shader.PropertyToID("_Flow");
    static readonly int Detail = Shader.PropertyToID("_Detail");
    static NereidaWorld active;
    Camera lens;
    Transform scout;
    Material solid, mistMaterial, sky, priorSky;
    CameraClearFlags priorClear;
    Color priorColor;
    float priorFar, drain, clock;
    bool pumping;
    int fidelity=-1;
    readonly List<Part> chunks = new(80);
    readonly List<Fan> fans = new(24);
    struct Part {public MeshRenderer mesh; public float z0,z1; public bool arch, mist;}
    struct Fan {public Transform rotor; public Vector3 axis; public float speed;}

    public static bool IsWet(Vector3 worldPoint)
    {
        float z=worldPoint.z-600;
        float x=worldPoint.x-ColonyPath.Center(z);
        if(ColonyTraversal.Height(z)>.035f) return ColonyTraversal.Slide(worldPoint);
        if(z<10 || z>490 || (z>=350 && z<=400)) return false;
        if(active && active.drain>.7f && z>=200 && z<=300) return false;
        if(z>=450)
        {
            float a=Abs(x)-9, b=z-466, c=z-484;
            return a*a+b*b>25 && x*x+c*c>25;
        }
        if(z<448 && Abs(Repeat(z+25,50)-25)<2) return false;
        return Abs(Abs(x)-9.5f)>1.9f;
    }

    public void Drain(){pumping=true;}

    public void Build(Camera cam)
    {
        if(lens || !cam) return;
        active=this;
        lens=cam;
        var controller=cam.GetComponent<HangarCamera>();
        if(controller) scout=controller.player;
        var orbital=GameObject.Find("OrbitalSky");
        if(orbital)orbital.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun && sun.TryGetComponent(out Light key))
        {
            sun.transform.rotation=Quaternion.LookRotation(new Vector3(.479f,-.708f,-.518f));
            key.color=new Color(.91f,.975f,1);
            key.intensity=1.28f;
        }
        priorSky=RenderSettings.skybox; priorClear=cam.clearFlags;
        priorFar=cam.farClipPlane; priorColor=cam.backgroundColor;
        cam.backgroundColor=new Color(.29f,.51f,.555f);
        cam.farClipPlane=170;
        sky=new Material(Resources.Load<Shader>("NereidaSky"));
        sky.SetTexture("_Clouds",Resources.Load<Texture2D>("DuneClouds"));
        RenderSettings.skybox=sky;
        cam.clearFlags=CameraClearFlags.Skybox;
        var current=Resources.Load<Texture2D>("NereidaCurrent");
        mistMaterial=new Material(Resources.Load<Shader>("NereidaLight"));
        solid=new Material(Resources.Load<Shader>("NereidaSurface"));
        solid.SetTexture("_Rock",Resources.Load<Texture2D>("DuneCliffRelief"));
        solid.SetTexture("_Plating",Resources.Load<Texture2D>("DuneMetalWear"));
        solid.SetTexture("_Current",current);
        mistMaterial.SetTexture("_Current",current);
        var foundry=new Works(this);
        for(int i=0;i<10;i++)foundry.Build(i);
        LateUpdate();
    }

    void LateUpdate()
    {
        if(!lens || !solid) return;
        if(!scout && lens.TryGetComponent(out HangarCamera rig))scout=rig.player;
        float dt=Time.timeScale>0?Time.deltaTime:(ShuttleFlight.Active?Time.unscaledDeltaTime:0);
        clock+=Min(dt,.075f);
        if(pumping)drain=MoveTowards(drain,1,dt*.26f);
        var player=scout ? scout.position-transform.position : new Vector3(80,0,0);
        var state=new Vector4(clock,SmoothStep(0,1,drain),player.x,player.z);
        int q=QualitySettings.GetQualityLevel();
        if(q!=fidelity)
        {
            fidelity=q;
            quality=LocalGameSettings.Quality;
            solid.SetFloat(Detail,quality);
            mistMaterial.SetFloat(Detail,quality);
        }
        solid.SetVector(Flow,state); mistMaterial.SetVector(Flow,state);
        float z=lens.transform.position.z-transform.position.z;
        bool overhead=lens.transform.forward.y>.6f && lens.transform.position.y>10;
        foreach(var part in chunks)
        {
            float reach=overhead?37:(part.mist ? 61 : (quality==0 ? 92 : 122));
            bool show=!(overhead && part.arch) && z+reach>=part.z0 && z-reach<=part.z1;
            if(part.mesh.enabled!=show)part.mesh.enabled=show;
        }
        foreach(var fan in fans)
        {
            if(Abs(z-fan.rotor.localPosition.z)>80)continue;
            fan.rotor.localRotation=Quaternion.AngleAxis(clock*fan.speed,fan.axis);
        }
    }
    int quality;
    void OnDestroy()
    {
        if(active==this)active=null;
        if(RenderSettings.skybox==sky && sky)RenderSettings.skybox=priorSky;
        if(lens)
        {
            lens.clearFlags=priorClear; lens.farClipPlane=priorFar;
            lens.backgroundColor=priorColor;
        }
        foreach(var part in chunks)
            if(part.mesh) Destroy(part.mesh.GetComponent<MeshFilter>().sharedMesh);
        if(solid) Destroy(solid);
        if(mistMaterial) Destroy(mistMaterial);
        if(sky) Destroy(sky);
    }

    // One static batch per material and sector. Rotating blades receive a
    // separate pivot and retain the same material as the dam.
    sealed partial class Works
    {
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Color32 C(byte r,byte g,byte b,byte a=255)=>new(r,g,b,a);
        static readonly Color32
            basalt=C(97,112,123,76), sandstone=C(170,134,106,76),
            ink=C(29,40,52), steel=C(75,93,106), alloy=C(137,156,162),
            pearl=C(218,212,180), glass=C(22,99,114,52),
            paint=C(217,85,39), gold=C(228,147,51), stripe=C(246,180,51,153),
            amber=C(255,154,53,24), ice=C(62,240,255,24), white=C(226,251,237,24),
            signal=C(118,255,188,24), sea=C(81,150,159,127), cascade=C(196,244,251,102);
        readonly List<Vector3> pos=new(30000),norm=new(30000);
        readonly List<Vector2> tex=new(30000);
        readonly List<Color32> tint=new(30000);
        readonly List<int> tri=new(45000);
        readonly NereidaWorld owner;
        readonly System.Random random=new(39119);
        float R(float a,float b)=>Lerp(a,b,(float)random.NextDouble());
        public Works(NereidaWorld world){owner=world;}
        static float CX(float z)=>ColonyPath.Center(z);
        static float W(float z)=>ColonyPath.Width(z);
        static float Bank(int s,float z,float inset=0)=>CX(z)+s*(W(z)+inset);
        static Vector3 At(int s,float y,float z,float inset=0)=>P(Bank(s,z,inset),y,z);

        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool unit=false)
        {
            int k=pos.Count;
            var u=b-a; var v=d-a;
            var n=Vector3.Cross(u,v).normalized;
            pos.Add(a);pos.Add(b);pos.Add(c);pos.Add(d);
            for(int j=0;j<4;j++){norm.Add(n);tint.Add(paint);}
            float w=unit ? 1 : u.magnitude, h=unit ? 1 : v.magnitude;
            tex.Add(Vector2.zero);tex.Add(new(w,0));tex.Add(new(w,h));tex.Add(new(0,h));
            tri.Add(k);tri.Add(k+1);tri.Add(k+2);
            tri.Add(k);tri.Add(k+2);tri.Add(k+3);
        }

        void Bar(Vector3 p,Vector3 u,Vector3 v,Vector3 w,Color32 col)
        {
            Vector3 a=p-u-v-w,b=p+u-v-w,c=p+u+v-w,d=p-u+v-w;
            Vector3 e=a+w*2,f=b+w*2,g=c+w*2,h=d+w*2;
            Face(a,b,c,d,col);Face(e,f,g,h,col);
            Face(a,e,h,d,col);Face(b,f,g,c,col);
            Face(d,c,g,h,col);Face(a,b,f,e,col);
        }
        void Box(Vector3 p,float w,float h,float d,Color32 col)=>Bar(p,X*(w*.5f),Y*(h*.5f),Z*(d*.5f),col);
        void Beam(Vector3 a,Vector3 b,float w,Color32 col)
        {
            Vector3 u=(b-a).normalized;
            var v=Vector3.Cross(u,Abs(u.y)<.98f?Y:Z).normalized;
            Bar((a+b)*.5f,v*(w*.5f),Vector3.Cross(u,v)*(w*.5f),(b-a)*.5f,col);
        }
        void Pipe(Vector3 a,Vector3 b,float r,Color32 col,int count=10,bool cap=false)
        {
            Vector3 u=(b-a).normalized;
            var v=Vector3.Cross(u,Abs(u.y)<.98f?Y:Z).normalized;
            var w=Vector3.Cross(u,v);
            Vector3 p=v*r;
            for(int j=1;j<=count;j++)
            {
                float angle=j*2*PI/count;
                Vector3 q=(v*Cos(angle)+w*Sin(angle))*r;
                Face(a+p,a+q,b+q,b+p,col);
                if(cap){Face(a,a+p,a+q,a+q,col);Face(b,b+p,b+q,b+q,col);}
                p=q;
            }
        }
        void Hoop(Vector3 p,Vector3 u,Vector3 v,float r,float width,Color32 col,int count=32,int spacing=0)
        {
            Vector3 a=u;
            for(int j=1;j<=count;j++)
            {
                float angle=j*2*PI/count;
                var b=u*Cos(angle)+v*Sin(angle);
                if(spacing==0 || j%spacing!=0)
                    Face(p+a*r,p+b*r,p+b*(r-width),p+a*(r-width),col);
                a=b;
            }
        }

        void Bake(string label,bool arch=false,bool mist=false,Vector3 pivot=default,Vector3 axis=default,float speed=0)
        {
            if(pos.Count==0)return;
            var obj=new GameObject(label,typeof(MeshFilter),typeof(MeshRenderer));
            obj.transform.SetParent(owner.transform,false);
            obj.transform.localPosition=pivot;
            var mesh=new Mesh{name=label};
            if(pos.Count>65534)mesh.indexFormat=IndexFormat.UInt32;
            mesh.SetVertices(pos);mesh.SetNormals(norm);mesh.SetUVs(0,tex);
            mesh.SetColors(tint);mesh.SetTriangles(tri,0);
            var bb=mesh.bounds;
            if(speed!=0)
            {
                float d=Max(bb.extents.y,bb.extents.x,bb.extents.z);
                bb=new Bounds(Vector3.zero,Vector3.one*(d*2.15f));
                owner.fans.Add(new Fan{rotor=obj.transform,axis=axis,speed=speed});
            }
            if(mist)bb.Expand(1.6f);
            mesh.bounds=bb;
            mesh.UploadMeshData(true);
            obj.GetComponent<MeshFilter>().sharedMesh=mesh;
            var draw=obj.GetComponent<MeshRenderer>();
            draw.sharedMaterial=mist?owner.mistMaterial:owner.solid;
            draw.shadowCastingMode=ShadowCastingMode.Off;
            draw.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
            draw.lightProbeUsage=LightProbeUsage.Off;
            draw.reflectionProbeUsage=ReflectionProbeUsage.Off;
            draw.receiveShadows=false;
            owner.chunks.Add(new Part{mesh=draw,z0=bb.min.z+pivot.z,z1=bb.max.z+pivot.z,arch=arch,mist=mist});
            pos.Clear();norm.Clear();tex.Clear();tint.Clear();tri.Clear();
        }
    }
}
}
