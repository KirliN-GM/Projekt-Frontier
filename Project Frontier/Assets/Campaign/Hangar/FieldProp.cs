namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// A single vertex-coloured mesh per equipment type. Articulation groups use
// three small local matrices, leaving mission colliders and prompts untouched.
[DisallowMultipleComponent]
public sealed partial class FieldProp : MonoBehaviour
{
    public enum Kind { Survivor, Case, Cell, Generator, Console, Shuttle, Valve, Scanner, Drone, Beacon, Reactor, Sample, Archive, Medkit, FuelPack, Mineral, Ingot, Furnace, CryoPod, CommandKey }
    public float MarkerHeight {get; private set;}

    static readonly Vector3 O=Vector3.zero,X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
    static Vector3 P(float x,float y,float z)=>new(x,y,z);
    static readonly int First=Shader.PropertyToID("_ArmOne"),Second=Shader.PropertyToID("_ArmTwo"),
        Third=Shader.PropertyToID("_ArmThree"),Signal=Shader.PropertyToID("_Status"),Hue=Shader.PropertyToID("_Region");
    static readonly Dictionary<(Kind,int),Mesh> models=new();
    static Material shared;
    static int owners;
    static Transform observer;
    int role;
    Kind kind;
    MeshRenderer batch;
    Transform rig;
    MaterialPropertyBlock block;
    bool complete,retired,shutdown;
    float phase,finish,nextScan;
    internal bool Collect => kind is Kind.FuelPack or Kind.Mineral or Kind.Case or Kind.Cell or Kind.Sample or Kind.Archive or Kind.Medkit or Kind.Ingot or Kind.CommandKey;

    public void Build(Kind kind,int map)
    {
        if(batch) return;
        this.kind=kind;
        shutdown=kind==Kind.Reactor && (map==10 || map==13);
        if(!shared)
        {
            var shader=Resources.Load<Shader>("FieldProp");
            if(!shader || !shader.isSupported){Debug.LogError("Field equipment shader unavailable");return;}
            shared=new Material(shader){name="Colony / recovery gear"};
            shared.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        }
        role=kind==Kind.Survivor ? Clamp(map,4,MissionTravel.MapCount) : 0;
        if(!models.TryGetValue((kind,role),out var model))
            models[(kind,role)]=model=new Builder().Create(kind,role);

        var go=new GameObject("Field / "+kind,typeof(MeshFilter),typeof(MeshRenderer));
        rig=go.transform;
        rig.SetParent(transform,false);
        go.GetComponent<MeshFilter>().sharedMesh=model;
        batch=go.GetComponent<MeshRenderer>();
        batch.sharedMaterial=shared;
        batch.shadowCastingMode=ShadowCastingMode.Off;
        batch.receiveShadows=false;
        batch.lightProbeUsage=LightProbeUsage.Off;
        batch.reflectionProbeUsage=ReflectionProbeUsage.Off;
        batch.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        owners++;
        if(role>0)rig.localScale=Vector3.one*CastScale(role);
        MarkerHeight=model.bounds.max.y*rig.localScale.y+.21f;
        block=new MaterialPropertyBlock();
        block.SetColor(Hue,MissionTravel.Accent(map));
        phase=Repeat(transform.position.z*.76f+transform.position.x,2*PI);
        if(!observer)
        {
            var camera=FindAnyObjectByType<HangarCamera>();
            if(camera) observer=camera.transform;
        }
        LateUpdate();
    }

    public void Complete()
    {
        if(complete) return;
        complete=true;
        finish=Time.time;
        nextScan=0;
        LateUpdate();
    }

    static Matrix4x4 Spin(Vector3 pivot,float angle,Vector3 axis)
    {
        var q=Quaternion.AngleAxis(angle,axis);
        return Matrix4x4.TRS(pivot-q*pivot,q,Vector3.one);
    }
    static float S(float a,float b,float t)=>SmoothStep(0,1,InverseLerp(a,b,t));

    void LateUpdate()
    {
        if(!batch || retired) return;
        float now=Time.time;
        float age=complete ? now-finish : 0;
        if(complete && ((Collect && age>=.54f) || ((kind==Kind.Shuttle || kind==Kind.Drone) && age>=2.7f)))
        {
            batch.enabled=false;
            retired=true;
            enabled=false;
            return;
        }
        if(now>=nextScan)
        {
            nextScan=now+.16f+phase*.01f;
            batch.enabled=!observer || (observer.position-transform.position).sqrMagnitude<68*68;
        }
        if(!batch.enabled) return;
        float t=now+phase,ready=S(0,.52f,age);
        var a=Matrix4x4.identity;
        var b=a;var c=a;
        if(Collect)
        {
            float lift=S(0,.54f,age);
            rig.localPosition=Y*(lift*.84f);
            rig.localScale=Vector3.one*(1-.98f*S(.12f,.54f,age));
            rig.localRotation=Quaternion.AngleAxis(lift*108,Y);
        }
        switch(kind)
        {
            case Kind.Survivor:
                FacePlayer();
                Gesture(t,age,complete,false,out a,out b,out c);
                break;
            case Kind.Generator:
                a=Spin(P(0,1.03f,0),-(age*ready*315+6*Sin(1.8f*t)*(1-ready)),Z);
                break;
            case Kind.Valve:
                a=Spin(P(0,1.05f,0),450*S(0,1.32f,age),Z);
                b=Spin(P(.35f,1.89f,0),-123*S(.22f,1.42f,age)+3*Sin(t*5),Z);
                break;
            case Kind.Console:
                a=Matrix4x4.Translate(Y*(.188f*Sin(t*2.8f)*(1-ready)));
                break;
            case Kind.CommandKey:
                a=Matrix4x4.Translate(Y*(.041f*Sin(t*2.7f)+S(0,.25f,age)*.14f));
                break;
            case Kind.Scanner:
                a=Spin(O,Sin(t*1.36f)*37*(1-ready)+age*94*ready,Y);
                break;
            case Kind.Beacon:
                a=Spin(O,(now*61+age*114),Y);
                break;
            case Kind.Reactor:
                var core=P(0,1.28f,0);
                float rotor=shutdown && complete ? finish+Min(.55f,age) : now;
                float run=shutdown ? 0 : age;
                a=Spin(core,rotor*29+run*118,Y);
                b=Spin(core,-rotor*53-run*83,P(1,.24f,0));
                c=Spin(core,rotor*73+run*162,Z);
                break;
            case Kind.Furnace:
                // The halves of the heat shield part to reveal the hot crucible.
                float open=S(.16f,1.66f,age);
                a=Matrix4x4.Translate(-X*(open*.324f));
                b=Matrix4x4.Translate(X*(open*.324f));
                c=Spin(Y*1.904f,age*ready*114,Y);
                break;
            case Kind.CryoPod:
                float slide=.344f*S(.15f,1.42f,age);
                a=Matrix4x4.Translate(-X*slide);
                b=Matrix4x4.Translate(X*slide);
                c=Spin(P(0,1.75f,-.2f),S(1,2.1f,age)*(19+3*Sin(t*2)),X);
                break;
            case Kind.Sample:
                a=Spin(O,t*63,Y);
                break;
            case Kind.Shuttle:
            case Kind.Drone:
                bool ship=kind==Kind.Shuttle;
                float fly=Clamp01((age-.19f)/2.51f);
                float rise=fly*fly;
                float bank=Sin(PI*fly);
                rig.localPosition=P(-3.4f*rise, (ship?0:.056f*Sin(t*3))+rise*13.4f,-rise*fly*10);
                rig.localRotation=Quaternion.Euler(12*bank,-22*rise,-11*bank);
                if(ship) a=Matrix4x4.Translate(Y*(.37f*S(.51f,1.3f,age)));
                else
                {
                    a=Spin(P(0,.96f,0),Sin(2*t)*19*(1-ready),Y);
                    b=Matrix4x4.Translate(Y*(.23f*S(.13f,.61f,age)));
                }
                break;
        }
        block.SetMatrix(First,a); block.SetMatrix(Second,b); block.SetMatrix(Third,c);
        block.SetVector(Signal,new Vector4(ready,Sin(PI*Clamp01(age/.57f)),.5f+.5f*Sin(4.7f*t),shutdown ? ready : 0));
        batch.SetPropertyBlock(block);
    }

    void OnDestroy()
    {
        if(block==null || --owners>0) return;
        foreach(var pair in models) if(pair.Value) Destroy(pair.Value);
        models.Clear();
        // Single-scene loading can create the new props in the same frame
        // as disposal of the old material. Never hand out a dying reference.
        if(shared) Destroy(shared);
        shared=null;
        observer=null;
    }

    sealed partial class Builder
    {
        // Alpha encodes the finish. Signals change from amber to green in the shader.
        static readonly Color32
            Ink=new(21,29,42,255),Rubber=new(39,45,57,255),Steel=new(92,112,131,227),Alloy=new(169,187,190,227),
            Bone=new(235,232,206,255),Orange=new(253,108,27,255),Red=new(197,36,32,255),Maroon=new(112,29,30,255),
            Brass=new(201,129,54,227),Yellow=new(255,176,32,255),Hazard=new(252,162,28,173),
            Glass=new(26,80,113,132),Visor=new(62,170,192,132),Ice=new(77,222,255,90),White=new(233,255,251,90),
            Lime=new(122,247,139,90),Lilac=new(192,97,253,90),Light=new(253,149,28,48),Local=new(255,255,255,20);
        readonly List<Vector3> pos=new(4400),normals=new(4400);
        readonly List<Color32> colors=new(4400);
        readonly List<Vector2> data=new(4400);
        readonly List<int> indices=new(6600);
        int group;
        public Mesh Create(Kind kind,int role)
        {
            switch(kind)
            {
                case Kind.Survivor: Survivor(role);break;
                case Kind.FuelPack: FuelPack();break;
                case Kind.Mineral: Mineral();break;
                case Kind.Case: Cargo(false);break;
                case Kind.Medkit: Cargo(true);break;
                case Kind.Cell: Cylinder(false);break;
                case Kind.Sample: Cylinder(true);break;
                case Kind.Archive: Archive();break;
                case Kind.CommandKey: CommandKey();break;
                case Kind.Generator: Generator();break;
                case Kind.Valve: Valve();break;
                case Kind.Console: Terminal();break;
                case Kind.Scanner: Scanner();break;
                case Kind.Beacon: Beacon();break;
                case Kind.Drone: Drone();break;
                case Kind.Shuttle: Shuttle();break;
                case Kind.Reactor: Reactor();break;
                case Kind.Ingot: Ingot();break;
                case Kind.Furnace: Furnace();break;
                case Kind.CryoPod: CryoPod();break;
            }
            var mesh=new Mesh{name=role==0?"Recovery / "+kind:"Resident / "+MissionTravel.Name(role)};
            mesh.SetVertices(pos);mesh.SetNormals(normals);mesh.SetColors(colors);
            mesh.SetUVs(0,data);mesh.SetTriangles(indices,0);
            var bounds=mesh.bounds;
            bounds.Expand(role==0 ? new Vector3(.35f,.2f,.35f) : new Vector3(.69f,.2f,.62f));
            mesh.bounds=bounds;
            mesh.UploadMeshData(true);
            return mesh;
        }
        void V(Vector3 p,Vector3 n,Color32 paint)
        {
            pos.Add(p); normals.Add(n); colors.Add(paint); data.Add(new Vector2(group,0));
        }
        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint)
        {
            int k=pos.Count;
            var n=Vector3.Cross(b-a,c-a).normalized;
            V(a,n,paint);V(b,n,paint);V(c,n,paint);V(d,n,paint);
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            indices.Add(k);indices.Add(k+2);indices.Add(k+3);
        }
        void Quad(Vector3 p,Vector3 u,Vector3 v,Color32 paint)=>Face(p-u-v,p+u-v,p+u+v,p-u+v,paint);
        void Box(Vector3 p,float w,float h,float d,Color32 paint,float tilt=0,float pitch=0,float yaw=0)
        {
            var q=Quaternion.Euler(pitch,yaw,tilt);
            var u=q*X*(w*.5f); var v=q*Y*(h*.5f); var z=q*Z*(d*.5f);
            Quad(p+z,u,v,paint);Quad(p-z,-u,v,paint);
            Quad(p+u,v,z,paint);Quad(p-u,-v,z,paint);
            Quad(p+v,z,u,paint);Quad(p-v,-z,u,paint);
        }
        static readonly Vector2[] rim={
            new(1,.59f),new(.70f,1),new(-.70f,1),new(-1,.59f),
            new(-1,-.59f),new(-.70f,-1),new(.70f,-1),new(1,-.59f)
        };
        // Bevelled octagonal panel or tapered hull along the local forward axis.
        void Pod(Vector3 p,float w,float h,float d,Color32 paint,float tip=1,float drop=0)
        {
            Vector3 at(int i)=>P(rim[i%8].x*w*.5f,rim[i%8].y*h*.5f,0);
            Vector3 nose=p-Z*(d*.5f)+Y*drop, tail=p+Z*(d*.5f);
            for(int i=0;i<8;i++)
            {
                var a=at(i); var b=at(i+1);
                Face(nose+a*tip,nose+b*tip,tail+b,tail+a,paint);
            }
            for(int j=0;j<3;j++)
            {
                var a=at(j);var b=at(j+1);var c=at(6-j);var d1=at(7-j);
                Face(tail+a,tail+b,tail+c,tail+d1,paint);
                Face(nose+d1*tip,nose+c*tip,nose+b*tip,nose+a*tip,paint);
            }
        }
        void Tube(Vector3 a,Vector3 b,float ra,Color32 paint,float rb=-1,int n=10)
        {
            if(rb<0)rb=ra;
            var axis=(b-a).normalized;
            var u=Vector3.Cross(Abs(axis.y)>.94f?Z:Y,axis).normalized;
            var v=Vector3.Cross(axis,u);
            Vector3 prev=u;
            for(int i=1;i<=n;i++)
            {
                float t=2*PI*i/n;
                var e=u*Cos(t)+v*Sin(t);
                Face(a+prev*ra,a+e*ra,b+e*rb,b+prev*rb,paint);
                int k=pos.Count;
                V(a,-axis,paint);V(a+e*ra,-axis,paint);V(a+prev*ra,-axis,paint);
                V(b,axis,paint);V(b+prev*rb,axis,paint);V(b+e*rb,axis,paint);
                for(int j=0;j<6;j++)indices.Add(k+j);
                prev=e;
            }
        }
        void Hoop(Vector3 p,Vector3 axis,float r,float width,float depth,Color32 paint,int count=20)
        {
            var u=Vector3.Cross(Abs(axis.y)>.94f?Z:Y,axis).normalized;
            var v=Vector3.Cross(axis,u);
            var z=axis*(depth*.5f);
            Vector3 prev=u;
            for(int i=1;i<=count;i++)
            {
                float t=i*2*PI/count;
                var e=u*Cos(t)+v*Sin(t);
                var a=p+prev*r;var b=p+e*r;var c=p+e*(r-width);var d=p+prev*(r-width);
                Face(a-z,b-z,b+z,a+z,paint);
                Face(c-z,d-z,d+z,c+z,paint);
                Face(a+z,b+z,c+z,d+z,paint);
                Face(d-z,c-z,b-z,a-z,paint);
                prev=e;
            }
        }
        void Ball(Vector3 p,float w,float h,float d,Color32 paint,int seg=12)
        {
            int bands=seg/2, step=seg+1;
            for(int j=0;j<=bands;j++)
            {
                float t=PI*(j/(float)bands-.5f);
                for(int i=0;i<=seg;i++)
                {
                    float a=2*PI*i/seg,x=Cos(a)*Cos(t),y=Sin(t),z=Sin(a)*Cos(t);
                    int k=pos.Count;
                    V(p+P(x*w,y*h,z*d)*.5f,P(x/w,y/h,z/d).normalized,paint);
                    if(j==0 || i==0)continue;
                    indices.Add(k-step-1);indices.Add(k-1);indices.Add(k);
                    indices.Add(k);indices.Add(k-step);indices.Add(k-step-1);
                }
            }
        }
        void Drum(float y,float height,float r,Color32 paint,int n=12) =>
            Tube(Y*(y-height*.5f),Y*(y+height*.5f),r,paint,-1,n);
        void Stand(float r)
        {
            Drum(.065f,.13f,r,Ink);
            Drum(.154f,.064f,r*.95f,Steel);
            Drum(.207f,.048f,r*.78f,Hazard);
            Drum(.25f,.062f,r*.74f,Rubber);
            for(int s=-1;s<=1;s+=2)Box(P(s*r*.46f,.125f,-r*.84f),.18f,.035f,.055f,Light);
        }

        // Ferrum's assay pallet. Only the centre bar carries the witness marks.
        void Ingot()
        {
            Pod(Y*.133f,1.21f,.242f,.852f,Ink);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(.372f*s,.168f,0),.118f,.183f,.887f,Hazard);
                Pod(P(0,.35f,s*.192f),.879f,.186f,.33f,Steel,.89f);
            }
            Pod(Y*.547f,.914f,.213f,.321f,Brass,.87f);
            for(int i=-1;i<=1;i++)
                Box(P(i*.074f,.545f,-.163f),.037f,.105f,.014f,White,-24);
            Box(P(0,.135f,-.438f),.404f,.047f,.024f,Local);
        }

        // A single mesh for both wards. The frost shutters slide into the side
        // rails and the patient lifts their head as the status bars turn green.
        void CryoPod()
        {
            Pod(P(0,.15f,0),1.53f,.3f,1.24f,Ink);
            Pod(P(0,1.38f,.135f),1.39f,2.41f,.76f,Alloy);
            Pod(P(0,1.37f,-.182f),1.22f,2.22f,.31f,Ink);
            Pod(P(0,1.38f,-.31f),1.05f,2.05f,.12f,Glass);
            Pod(P(0,2.415f,-.44f),.97f,.28f,.33f,Coat);
            Box(P(0,2.42f,-.614f),.51f,.059f,.024f,Light);
            Pod(P(0,1.39f,-.382f),.478f,.735f,.287f,Coat,.84f);
            Pod(P(0,1.53f,-.518f),.273f,.16f,.049f,Quartz);
            for(int i=-1;i<=1;i++)Box(P(i*.066f,1.529f,-.551f),.036f,.077f,.018f,Lime);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.124f,1.082f,-.416f),P(s*.135f,.4f,-.424f),.115f,Steel,.089f);
                Tube(P(s*.214f,1.62f,-.394f),P(s*.276f,1.04f,-.428f),.097f,Coat,.073f);
                Ball(P(s*.277f,1.038f,-.44f),.132f,.184f,.14f,Ink);
                Tube(P(s*.61f,.251f,-.302f),P(s*.61f,2.332f,-.302f),.129f,Steel);
                for(int i=0;i<6;i++)Box(P(s*.624f,.48f+.31f*i,.516f),.092f,.184f,.049f,Light);
                group=s<0?1:2;
                float x=s*.182f;
                Pod(P(x,1.32f,-.59f),.36f,1.95f,.087f,Steel);
                Pod(P(x,1.33f,-.635f),.307f,1.82f,.047f,Visor);
                Box(P(s*.035f,1.31f,-.668f),.029f,1.624f,.025f,Ice);
                for(int i=0;i<3;i++)Box(P(x,.747f+.076f*i,-.674f),.16f,.032f,.037f,Light);
                Box(P(x,1.303f,-.692f),.171f,.065f,.059f,Alloy);
                group=0;
            }
            group=3;
            Ball(P(0,1.913f,-.371f),.354f,.418f,.324f,Ink,16);
            Pod(P(0,1.924f,-.507f),.298f,.146f,.077f,Glass);
            Box(P(0,1.922f,-.549f),.229f,.029f,.024f,Light);
            group=0;
        }

        void Furnace()
        {
            Stand(.741f);
            Drum(.413f,.262f,.62f,Alloy);
            Drum(1.088f,1.127f,.516f,Ink,16);
            Drum(1.703f,.166f,.627f,Hazard,16);
            Drum(1.847f,.157f,.477f,Steel,16);
            for(int i=0;i<5;i++)
                Hoop(Y*(.642f+i*.211f),Y,.542f,.047f,.098f,Brass,16);
            Pod(P(0,1.09f,-.525f),.78f,.94f,.121f,Rubber);
            Pod(P(0,1.09f,-.593f),.611f,.773f,.028f,Orange);
            for(int i=-2;i<=2;i++)
                Box(P(0,1.09f+i*.129f,-.614f),.55f,.071f,.024f,Light);
            for(int s=-1;s<=1;s+=2)
            {
                var feed=P(.607f*s,.432f,0);
                Tube(feed,feed+Y*1.412f,.087f,Steel);
                Tube(feed+Y*1.412f,feed+Y*1.412f-X*(.25f*s),.087f,Alloy);
                group=s<0?1:2;
                var panel=P(.174f*s,1.09f,-.662f);
                Box(panel,.347f,.879f,.066f,Steel);
                Box(panel-Z*.039f,.263f,.791f,.026f,Ink);
                for(int i=-1;i<=1;i++)
                    Box(panel+P(0,.202f*i,-.064f),.218f,.081f,.024f,Yellow,26*s);
                group=0;
            }
            group=3;
            for(int i=0;i<4;i++)Box(Y*1.944f,.76f,.043f,.068f,Brass,0,0,i*45);
            Drum(1.977f,.092f,.156f,Light);
        }

        void Cargo(bool medicine)
        {
            var shell=medicine ? Red : Yellow;
            Pod(P(0,.443f,0),1.277f,.798f,.73f,Ink);
            Pod(P(0,.43f,0),1.214f,.661f,.797f,shell);
            Pod(P(0,.688f,0),1.308f,.273f,.897f,medicine?Bone:Orange);
            Box(P(0,.56f,0),1.321f,.061f,.901f,Steel);
            for(int s=-1;s<=1;s+=2)
            {
                for(int j=-1;j<=1;j+=2)
                {
                    Box(P(s*.487f,.418f,j*.403f),.139f,.812f,.123f,Rubber);
                    Box(P(s*.487f,.572f,j*.478f),.128f,.265f,.063f,Alloy);
                    Box(P(s*.487f,.551f,j*.513f),.091f,.059f,.015f,Ink);
                    Box(P(s*.487f,.672f,j*.512f),.068f,.026f,.021f,Ice);
                    Box(P(s*.51f,.103f,j*.351f),.232f,.182f,.222f,Steel);
                }
                Box(P(s*.487f,.818f,0),.14f,.069f,.899f,Hazard);
                Box(P(s*.23f,.933f,.274f),.078f,.208f,.092f,Steel);
            }
            Box(P(0,1.024f,.274f),.52f,.085f,.102f,Ink);
            if(medicine)
            {
                Box(P(0,.446f,-.456f),.536f,.555f,.079f,Red);
                Box(P(0,.448f,-.502f),.424f,.142f,.021f,White);
                Box(P(0,.448f,-.503f),.138f,.423f,.025f,White);
                Box(P(0,.853f,-.089f),.438f,.027f,.145f,Red);
                Box(P(0,.856f,-.089f),.136f,.031f,.443f,Red);
            }
            else
            {
                Pod(P(0,.451f,-.447f),.683f,.385f,.124f,Ink);
                for(int i=0;i<3;i++)
                    for(int s=-1;s<=1;s+=2)
                        Box(P(i*.16f-.16f,.452f+.066f*s,-.525f),.056f,.172f,.03f,Light,s*34);
                Box(P(0,.85f,-.147f),.652f,.037f,.218f,Steel);
                Box(P(0,.873f,-.147f),.497f,.02f,.072f,Local);
            }
        }

        // Orange, portable safety cans use a different silhouette from the
        // destructible red barrels. White handles are visible from overhead.
        void FuelPack()
        {
            for(int i=-1;i<=1;i+=2)
            {
                float x=.302f*i;
                Pod(P(x,.525f,0),.518f,.914f,.62f,Yellow);
                Pod(P(x,.51f,0),.475f,.72f,.66f,Orange);
                Box(P(x,.092f,0),.555f,.14f,.716f,Rubber);
                Box(P(x,1.005f,0),.485f,.095f,.521f,Steel);
                Box(P(x,.538f,-.339f),.053f,.57f,.033f,Yellow,35);
                Box(P(x,.538f,-.34f),.053f,.57f,.033f,Yellow,-35);
                Tube(P(x,.985f,-.185f),P(x,1.144f,-.185f),.108f,Ink);
                Tube(P(x,1.144f,-.185f),P(x,1.17f,-.185f),.114f,Light);
                for(int s=-1;s<=1;s+=2)
                    Box(P(x+s*.154f,1.124f,.126f),.063f,.213f,.106f,Ink);
                Box(P(x,1.227f,.126f),.391f,.063f,.109f,Bone);
            }
            Box(P(0,.27f,.005f),1.186f,.087f,.704f,Ink);
            Box(P(0,.77f,.005f),1.186f,.087f,.704f,Ink);
            Box(P(0,.27f,-.353f),.17f,.065f,.022f,Light);
        }
        void Mineral()
        {
            Drum(.115f,.221f,.7f,Ink,8);
            Drum(.214f,.119f,.718f,Brass,8);
            Drum(.289f,.063f,.629f,Rubber,8);
            for(int i=0;i<6;i++)
            {
                float a=i*2*PI/5;
                Vector3 radial=P(Cos(a),0,Sin(a));
                var foot=Y*.303f+radial*(i==5?0:.33f);
                var axis=i==5?Y:(Y+radial*.28f).normalized;
                var collar=foot+axis*(i==5?.983f:.44f+.098f*(i%3));
                float radius=i==5?.201f:.142f;
                Tube(foot,collar,radius*.81f,Red,radius,6);
                Tube(collar,collar+axis*.041f,radius,Light,radius,6);
                Tube(collar+axis*.041f,collar+axis*(radius*1.72f),radius,Orange,.013f,6);
            }
        }

        void CommandKey()
        {
            Stand(.49f);
            Drum(.413f,.29f,.182f,Steel);
            Pod(P(0,.587f,0),.872f,.191f,.537f,Ink);
            Box(P(0,.581f,-.27f),.375f,.055f,.018f,Light);
            for(int s=-1;s<=1;s+=2)
            {
                Pod(P(.39f*s,.835f,0),.114f,.487f,.33f,Maroon);
                Box(P(.39f*s,.901f,-.175f),.051f,.245f,.029f,Ice);
            }
            // The command card floats between the two reader jaws.
            group=1;
            Pod(P(0,1.056f,0),.543f,.522f,.091f,Red);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(0,1.219f,s*.048f),.5f,.063f,.014f,Ink);
                Box(P(.07f,1.026f,s*.048f),.209f,.051f,.018f,White);
                Box(P(.146f,.99f,s*.048f),.052f,.092f,.018f,White);
                Hoop(P(-.104f,1.026f,s*.05f),Z,.075f,.024f,.014f,White,12);
            }
            group=0;
        }

        void Archive()
        {
            Pod(P(0,.131f,0),1.207f,.229f,.815f,Steel);
            for(int i=0;i<5;i++)
            {
                float y=.278f+i*.153f, x=(i%2-.5f)*.101f;
                Pod(P(x,y,0),1.051f,.136f,.672f,Ink);
                Pod(P(x,y+.037f,0),.982f,.069f,.704f,i==4?Orange:Bone);
                Box(P(x-.256f,y-.023f,-.36f),.324f,.055f,.051f,Steel);
                for(int j=0;j<=i;j++) Box(P(x+.33f-.057f*j,y-.023f,-.363f),.031f,.031f,.029f,Lilac);
            }
            for(int s=-1;s<=1;s+=2)
                Box(P(s*.56f,.59f,.189f),.088f,.937f,.194f,Steel);
            Tube(P(0,.954f,0),P(0,1.018f,0),.253f,Ink);
            Hoop(P(0,1.026f,0),Y,.18f,.032f,.014f,Lilac,16);
            for(int j=0;j<4;j++)Box(P(-.073f+j*.047f,1.036f,0),.026f,.021f,.112f,White);
        }

        void Cylinder(bool sample)
        {
            var color=sample?Lime:Ice;
            for(int i=0;i<2;i++)
            {
                float y=.163f+i*1.061f;
                Drum(y,.243f,.397f,Steel);
                Drum(y-.019f,.089f,.414f,sample?Bone:Yellow);
                Drum(y+.07f,.041f,.424f,Ink);
                Drum(y+.112f,.033f,.387f,color);
            }
            for(int i=0;i<4;i++)
            {
                float t=PI*(.25f+i*.5f);
                var p=P(.34f*Cos(t),.25f,.34f*Sin(t));
                Tube(p,p+.912f*Y,.046f,Ink,-1,8);
                Tube(p+.299f*Y,p+.635f*Y,.049f,Alloy,-1,8);
            }
            Drum(1.381f,.085f,.234f,Ink);
            Hoop(Y*1.438f,Y,.175f,.048f,.047f,color);
            if(!sample)
            {
                Drum(.707f,.915f,.29f,Glass,16);
                for(int i=0;i<8;i++) Drum(.351f+.102f*i,.069f,.308f,Ice,16);
                Pod(P(0,.692f,-.31f),.308f,.537f,.083f,Ink);
                for(int i=0;i<4;i++)Box(P(0,.56f+.09f*i,-.368f),.186f,.06f,.034f,i==3?White:Ice);
            }
            else
            {
                group=1;
                for(int i=0;i<=10;i++)
                {
                    float t=i*.62f;
                    var p=P(.158f*Cos(t),0,.158f*Sin(t));var c=Y*(.314f+.075f*i);
                    Tube(c-p,c+p,.013f,Alloy,-1,6);
                    Ball(c+p,.118f,.114f,.118f,Lime,8);
                    Ball(c-p,.099f,.102f,.099f,Lilac,8);
                }
            }
        }

        void Generator()
        {
            Stand(.746f);
            Pod(P(0,.456f,0),1.41f,.397f,1.08f,Steel);
            var axle=Y*1.03f;
            Tube(axle+Z*.56f,axle-Z*.449f,.642f,Orange,-1,16);
            for(int i=0;i<6;i++) Hoop(axle+Z*(.42f-.134f*i),Z,.688f,.071f,.054f,i==0?Hazard:Steel,16);
            Hoop(axle-Z*.451f,Z,.704f,.127f,.167f,Rubber);
            Hoop(axle-Z*.53f,Z,.665f,.037f,.043f,Alloy);
            Hoop(axle-Z*.527f,Z,.581f,.027f,.037f,Light);
            Tube(axle-Z*.406f,axle-Z*.453f,.565f,Ink,-1,20);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.47f,.281f,-.41f),P(s*.47f,.659f,-.41f),.084f,Steel);
                Tube(P(s*.493f,1.402f,.14f),P(s*.493f,1.791f,.14f),.099f,Brass);
                Tube(P(s*.493f,1.715f,.14f),P(s*.493f,1.805f,.14f),.116f,Rubber);
                Box(P(s*.551f,.402f,-.567f),.23f,.077f,.036f,Local);
            }
            Pod(P(0,1.711f,-.023f),.657f,.291f,.539f,Ink);
            for(int i=0;i<5;i++) Box(P(i*.109f-.217f,1.707f,-.305f),.079f,.111f,.035f,i==4?White:Light);
            group=1;
            for(int i=0;i<9;i++)
            {
                float t=40*i;
                var dir=Quaternion.AngleAxis(t,Z)*Y;
                Box(axle+dir*.326f-Z*.496f,.151f,.42f,.059f,Alloy,t-13);
            }
            Tube(axle-Z*.441f,axle-Z*.624f,.219f,Steel,.149f);
            Tube(axle-Z*.619f,axle-Z*.648f,.113f,Light);
        }

        void Valve()
        {
            Stand(.677f);
            Drum(1,.1f,.364f,Steel);
            Drum(1,.912f,.273f,Steel);
            Drum(.38f,.255f,.316f,Yellow);
            Drum(.51f,.134f,.367f,Rubber);
            Drum(1.47f,.142f,.332f,Brass);
            Drum(1.596f,.12f,.292f,Hazard);
            var c=P(0,1.05f,-.466f);
            Tube(c+Z*.44f,c,.161f,Ink);
            Tube(P(-.694f,.706f,.124f),P(.694f,.706f,.124f),.177f,Brass);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.506f,.706f,.124f),P(s*.633f,.706f,.124f),.246f,Steel);
                Tube(P(s*.543f,.706f,.124f),P(s*.58f,.706f,.124f),.254f,Light);
            }
            var gauge=P(.35f,1.89f,-.216f);
            Tube(P(0,1.604f,0),gauge,.062f,Ink);
            Tube(gauge+Z*.093f,gauge-Z*.07f,.241f,Steel,-1,16);
            Tube(gauge-Z*.07f,gauge-Z*.084f,.202f,Bone,-1,16);
            for(int i=-4;i<=4;i++)
            {
                float tilt=i*26;
                Box(gauge+Quaternion.AngleAxis(tilt,Z)*Y*.165f-Z*.094f,.022f,.047f,.012f,i<-2?Red:Ink,tilt);
            }
            group=1;
            Hoop(c,Z,.613f,.106f,.11f,Red,24);
            Hoop(c-Z*.05f,Z,.583f,.025f,.03f,Orange,24);
            for(int i=0;i<5;i++)
            {
                float angle=i*72;
                var up=Quaternion.AngleAxis(angle,Z)*Y;
                Box(c+up*.314f,.078f,.459f,.074f,Red,angle);
                Box(c+up*.554f,.128f,.116f,.128f,i==0?White:Maroon,angle);
            }
            Tube(c+Z*.079f,c-Z*.082f,.155f,Maroon);
            Tube(c-Z*.082f,c-Z*.14f,.086f,Alloy,-1,6);
            group=2;
            Box(gauge+P(-.056f,.035f,-.103f),.026f,.151f,.016f,Maroon,58);
            Tube(gauge-Z*.101f,gauge-Z*.124f,.033f,Ink);
        }

        void Terminal()
        {
            Stand(.612f);
            Pod(P(0,.881f,.191f),.502f,1.292f,.537f,Alloy);
            Box(P(0,.712f,-.089f),.35f,.755f,.05f,Steel);
            for(int i=0;i<6;i++)Box(P(0,.442f+.065f*i,-.126f),.269f,.031f,.033f,Ink);
            Pod(P(0,1.09f,-.258f),1.169f,.243f,.811f,Steel);
            Box(P(0,1.215f,-.416f),1.031f,.039f,.397f,Ink);
            for(int i=-4;i<=4;i++)
                for(int j=0;j<3;j++)
                    Box(P(i*.105f,1.246f,-.491f+j*.106f),.084f,.028f,.076f,
                        i==4?Light:j==0?Alloy:Steel);
            Pod(P(0,1.686f,0),1.398f,.984f,.286f,Rubber);
            Pod(P(0,1.709f,-.145f),1.277f,.84f,.063f,Alloy);
            Pod(P(0,1.693f,-.189f),1.182f,.735f,.046f,Ink);
            for(int i=0;i<7;i++)
            {
                float width=.11f+(.1f*(i%3));
                Box(P(.129f+.5f*width,1.482f+.071f*i,-.229f),width,.024f,.025f,i==2?Light:Ice);
            }
            var center=P(-.22f,1.709f,-.236f);
            Hoop(center,Z,.229f,.017f,.018f,Local,16);
            Hoop(center,Z,.132f,.012f,.02f,Ice,12);
            Box(center,.425f,.016f,.026f,Steel);
            Box(center,.016f,.425f,.026f,Steel);
            Box(P(0,2.184f,0),.741f,.041f,.131f,Light);
            group=1;
            Box(center-Z*.041f,.421f,.03f,.025f,White);
        }

        void Scanner()
        {
            Stand(.588f);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.523f,.04f,-.386f),Y*.899f,.053f,Orange);
                Tube(P(s*.51f,.04f,.406f),Y*.899f,.053f,Alloy);
            }
            Drum(.731f,.94f,.132f,Alloy);
            Drum(.983f,.341f,.209f,Rubber);
            Drum(1.111f,.097f,.215f,Light);
            Drum(1.243f,.143f,.259f,Steel);
            group=1;
            var hub=P(0,1.636f,.157f);
            var axis=P(0,.43f,-.903f).normalized;
            Tube(Y*1.246f,hub,.113f,Orange);
            Tube(hub-axis*.09f,hub+axis*.044f,.201f,Steel,.293f,16);
            Tube(hub+axis*.044f,hub+axis*.26f,.293f,Alloy,.643f,16);
            var lip=hub+axis*.269f;
            Hoop(lip,axis,.652f,.058f,.077f,Steel,16);
            Hoop(lip+axis*.038f,axis,.626f,.026f,.021f,Ice,16);
            for(int i=0;i<3;i++)
            {
                Hoop(lip+axis*.002f,axis,.144f+.138f*i,.014f,.012f,Ink,16);
                Tube(lip+Quaternion.AngleAxis(i*120,axis)*X*.563f,hub+axis*.608f,.022f,Ink,-1,6);
            }
            Tube(hub+axis*.521f,hub+axis*.656f,.091f,Orange);
            Ball(hub+axis*.677f,.152f,.149f,.153f,Light,8);
        }

        void Beacon()
        {
            Stand(.642f);
            Drum(.652f,.759f,.322f,Alloy);
            for(int i=0;i<5;i++)Drum(.421f+.106f*i,.04f,.344f,Steel);
            Drum(1.024f,.206f,.417f,Yellow);
            Drum(1.222f,.241f,.313f,Ink);
            Drum(1.474f,.392f,.181f,Alloy);
            Drum(1.673f,.132f,.259f,Steel);
            Drum(1.89f,.332f,.204f,Light,16);
            Drum(2.093f,.111f,.244f,Ink);
            Drum(2.19f,.097f,.161f,Local);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.421f,.201f,0),P(s*.421f,1.414f,0),.075f,Steel);
                Tube(P(s*.421f,1.369f,0),P(s*.58f,2.283f,0),.031f,Alloy,.017f);
                Ball(P(s*.58f,2.283f,0),.074f,.074f,.074f,White,8);
            }
            group=1;
            for(int i=0;i<2;i++)
            {
                float s=i==0?-1:1;
                Pod(P(0,1.894f,s*.212f),.189f,.349f,.079f,Steel);
                Box(P(0,1.894f,s*.26f),.107f,.221f,.032f,White);
            }
        }

        void Reactor()
        {
            Stand(.735f);
            Drum(.384f,.254f,.524f,Alloy);
            Drum(.562f,.141f,.411f,Steel);
            Drum(.673f,.094f,.294f,Light);
            Drum(.741f,.062f,.218f,Ink);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(P(s*.478f,.35f,0),P(s*.698f,.956f,0),.088f,Orange);
                Tube(P(s*.707f,.921f,0),P(s*.707f,1.673f,0),.088f,Steel);
                Tube(P(s*.708f,1.683f,0),P(s*.457f,2.08f,0),.077f,Alloy);
                Tube(P(s*.688f,1.249f,0),P(s*.688f,1.314f,0),.107f,Local);
            }
            var p=Y*1.28f;
            group=1;
            Hoop(p,Z,.59f,.059f,.089f,Brass,24);
            Hoop(p,Z,.535f,.019f,.093f,Ice,24);
            group=2;
            Hoop(p,X,.471f,.081f,.077f,Steel);
            Hoop(p,X,.411f,.031f,.084f,Lilac);
            group=3;
            Ball(p,.547f,.547f,.547f,Light);
            for(int i=0;i<3;i++)
                Hoop(p,Quaternion.AngleAxis(60*i,Z)*Y,.306f,.034f,.038f,Rubber,16);
        }

        void Drone()
        {
            Pod(Y*.94f,.661f,.481f,.662f,Bone,.82f);
            Pod(Y*1.084f,.478f,.228f,.44f,Orange);
            for(int s=-1;s<=1;s+=2)
            {
                for(int j=-1;j<=1;j+=2)
                {
                    Vector3 thruster=P(s*.508f,1.003f,j*.413f);
                    Tube(P(s*.193f,.978f,j*.131f),thruster,.068f,Steel,-1,8);
                    Hoop(thruster,Y,.251f,.056f,.131f,Ink,16);
                    Hoop(thruster+Y*.05f,Y,.221f,.02f,.049f,Local,16);
                    Tube(thruster-Y*.052f,thruster+Y*.055f,.077f,Steel,-1,8);
                    for(int i=0;i<3;i++)
                    {
                        var dir=Quaternion.AngleAxis(120*i,Y)*X;
                        Tube(thruster+dir*.046f,thruster+dir*.204f,.021f,Alloy,.009f,5);
                    }
                }
                Tube(P(s*.248f,1.121f,.092f),P(s*.344f,1.368f,.094f),.017f,Ink);
                Ball(P(s*.344f,1.368f,.094f),.059f,.059f,.059f,Light,8);
                group=2;
                Tube(P(s*.179f,.796f,0),P(s*.345f,.512f,0),.035f,Steel);
                Box(P(s*.345f,.51f,0),.063f,.069f,.493f,Ink);
                group=0;
            }
            group=1;
            var lens=P(0,.904f,-.343f);
            Tube(lens+Z*.107f,lens-Z*.091f,.203f,Rubber,-1,12);
            Tube(lens-Z*.079f,lens-Z*.144f,.163f,Alloy,.131f,12);
            Ball(lens-Z*.126f,.217f,.218f,.131f,Glass);
            Hoop(lens-Z*.148f,Z,.141f,.026f,.035f,Light,16);
            Ball(lens-Z*.185f,.052f,.052f,.047f,White,8);
        }

        void Shuttle()
        {
            // Light survey tender, narrower than the player's transport. The
            // split windshield and forward lift fans are visible from above.
            Pod(P(0,1.091f,.081f),1.922f,1.318f,2.685f,Steel);
            Pod(P(0,1.164f,-1.774f),1.93f,1.256f,1.117f,Bone,.54f,-.185f);
            Pod(P(0,.994f,-2.337f),1.104f,.445f,.103f,Rubber,.92f);
            Pod(P(0,1.058f,-2.399f),.626f,.118f,.036f,Local);
            Pod(P(0,1.656f,-1.017f),1.741f,1.002f,1.702f,Ink,.714f,-.351f);
            Pod(P(0,1.694f,-1.103f),1.742f,.975f,1.678f,Glass,.699f,-.364f);
            Tube(P(0,1.493f,-2.009f),P(0,2.236f,-.223f),.044f,Alloy,-1,6);
            Box(P(0,1.319f,-1.962f),.786f,.064f,.05f,Ink);
            Pod(P(0,1.721f,.705f),1.877f,.966f,1.894f,Orange);
            Pod(P(0,1.278f,1.821f),1.794f,1.539f,.716f,Bone,.979f,-.113f);
            Pod(P(0,1.256f,2.19f),1.368f,1.221f,.175f,Ink);
            for(int j=0;j<5;j++)
            {
                Box(P(0,1.185f+.136f*j,2.295f),1.118f,.081f,.045f,Steel);
                Box(P(0,2.204f,.211f+.204f*j),.767f,.069f,.109f,Rubber);
            }
            Box(P(0,.848f,2.318f),1.162f,.121f,.056f,Hazard);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*.617f,1.595f,-1.934f),.076f,.354f,.081f,Steel,-s*28);
                Tube(P(s*.642f,1.568f,-1.926f),P(s*.862f,1.946f,-.228f),.056f,Bone,-1,6);
                Pod(P(s*.641f,.833f,-2.007f),.352f,.295f,.263f,Steel);
                Box(P(s*.645f,.85f,-2.152f),.21f,.113f,.038f,White);
                Box(P(s*.598f,1.882f,.775f),.211f,.767f,1.741f,Alloy);
                Box(P(s*1.103f,1.011f,.348f),.801f,.328f,2.184f,Ink,-s*9);
                Box(P(s*1.202f,1.186f,.432f),.891f,.089f,1.406f,Hazard,-s*8);
                Pod(P(s*1.728f,1.159f,.196f),1.247f,.927f,2.551f,Alloy);
                Pod(P(s*1.728f,1.156f,-1.191f),1.214f,.914f,.28f,Orange,.837f);
                Pod(P(s*1.728f,1.171f,-1.362f),1.067f,.692f,.138f,Ink);
                for(int j=0;j<4;j++)Box(P(s*1.728f,.989f+j*.124f,-1.445f),.741f,.042f,.041f,Steel);
                Box(P(s*2.293f,1.185f,.117f),.152f,.359f,2.042f,Orange);
                Box(P(s*2.381f,1.163f,-.232f),.038f,.084f,.581f,Local);
                for(int j=-1;j<=1;j+=2)
                {
                    var fan=P(s*1.737f,1.644f,.198f+j*.668f);
                    Tube(fan-Y*.121f,fan+Y*.042f,.526f,Ink,-1,16);
                    Hoop(fan+Y*.073f,Y,.524f,.081f,.123f,Steel,16);
                    Hoop(fan+Y*.088f,Y,.442f,.03f,.056f,Light,16);
                    for(int i=0;i<8;i++)
                    {
                        var dir=Quaternion.AngleAxis(i*45,Y)*X;
                        Box(fan+dir*.257f+Y*.067f,.312f,.038f,.076f,Alloy,0,0,i*45-13);
                    }
                    Tube(fan+Y*.031f,fan+Y*.164f,.158f,Orange,.11f);
                }
                var thruster=P(s*1.741f,1.097f,1.478f);
                Tube(thruster-Z*.17f,thruster+Z*.46f,.519f,Steel,.346f,12);
                Hoop(thruster+Z*.375f,Z,.422f,.062f,.154f,Ink,12);
                Tube(thruster+Z*.462f,thruster+Z*.484f,.287f,Light,-1,12);
                Box(P(s*1.249f,1.952f,1.433f),.156f,1.307f,.694f,Steel,-s*15,23);
                Box(P(s*1.411f,2.494f,1.693f),.167f,.159f,.707f,Yellow,-s*15,23);
                Box(P(s*1.427f,2.582f,1.714f),.166f,.066f,.471f,Light,-s*15,23);
                group=1;
                for(int i=-1;i<=1;i+=2)
                {
                    var foot=P(s*1.281f,.114f,i*1.076f);
                    Tube(foot,foot+P(-s*.28f,.746f,0),.075f,Alloy);
                    Tube(foot,foot+P(-s*.169f,.434f,0),.126f,Steel);
                    Pod(foot,.398f,.184f,.627f,Ink);
                    Box(foot+Y*.093f,.279f,.077f,.439f,Yellow);
                }
                group=0;
            }
        }
    }
}
}
