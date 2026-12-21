using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// All creature families use one skin and one material per actor. Bind coordinates
// are in metres, measured from the floor. Skinning rigid plates to a hierarchy
// keeps the attack appendages and articulated legs together when the torso rolls.
[DisallowMultipleComponent]
public sealed partial class FoeRig : MonoBehaviour
{
    enum Motion { Body, Head, Jaw, Tail, Wing, Thigh, Shin, Arm, Claw, Gun, Tendril, Wheel, Fin, Drill, Ladle }
    [System.Serializable]
    struct Hinge
    {
        public Motion kind;
        public Vector3 pivot;
        public int side, parent;
        public float phase;
    }

    sealed class Shape
    {
        public Mesh mesh, remains;
        public Hinge[] hinges;
        public bool flying;
    }
    static readonly Dictionary<int,Shape> catalogue = new();
    static readonly int Pulse=Shader.PropertyToID("_AlienPulse");
    static readonly int Contact=Shader.PropertyToID("_DroneSignal");
    static Material surface, shade;
    static Mesh patch;
    static int users;
    Transform rig;
    Transform[] joints;
    Hinge[] hinges;
    SkinnedMeshRenderer skin;
    MeshRenderer floor;
    [System.NonSerialized] MaterialPropertyBlock block;
    int species;
    // Keep species IDs stable in saves, but never share a live or fallen mesh
    // between the industrial command chassis and the standard excavator.
    int chassis;
    int ModelKey => chassis==0 ? species : -chassis;
    bool flying, settled;
    float size, clock, stride, cycle;

    // Far sentries use the shared bind-pose mesh until approached or hit.
    // Bones are allocated once, with no churn while crossing the threshold.
    MeshRenderer reserve;
    internal int DeferredJoints => reserve?hinges.Length:0;
    internal float Top => skin ? skin.sharedMesh.bounds.max.y*size : 1.75f;
    public void Build(int id,float scale,bool defer=false,int map=0)
    {
        if(rig)return;
        if(!surface)
        {
            var shader=Resources.Load<Shader>("FrontierAlienSkin");
            if(!shader || !shader.isSupported)
            {
                Debug.LogError("FrontierAlienSkin unavailable",this);
                return;
            }
            surface=new Material(shader){name="Frontier / bestiary"};
        }
        species=id;
        chassis=id==20 && map is 11 or 12 or 13 or 14 or 15 or 16 ? map : 0;
        size=Max(.05f,scale);
        if(!catalogue.TryGetValue(ModelKey,out Shape model))
        {
            model=new Sculpt().Make(id,chassis);
            catalogue.Add(ModelKey,model);
        }
        flying=model.flying;
        hinges=model.hinges;
        rig=new GameObject("Carapace "+id,typeof(SkinnedMeshRenderer)).transform;
        rig.SetParent(transform,false);
        rig.gameObject.layer=gameObject.layer;
        rig.localPosition=Vector3.down;
        rig.localScale=Vector3.one*size;
        skin=rig.GetComponent<SkinnedMeshRenderer>();
        skin.rootBone=rig;
        skin.enabled=false;
        skin.sharedMesh=model.mesh;
        skin.sharedMaterial=surface;
        skin.quality=SkinQuality.Bone1;
        skin.skinnedMotionVectors=false;
        var bounds=model.mesh.bounds;
        bounds.Expand(new Vector3(1.7f,2.1f,1.9f));
        skin.localBounds=bounds;
        UnlitOptions(skin);
        Footprint();
        Bind();
        clock=transform.position.x*.37f+transform.position.z*.271f;
        cycle=clock*1.72f;
        if(defer)
        {
            var proxy=new GameObject("Outpost",typeof(MeshFilter),typeof(MeshRenderer));
            proxy.layer=gameObject.layer;
            proxy.transform.SetParent(rig,false);
            proxy.GetComponent<MeshFilter>().sharedMesh=model.mesh;
            reserve=proxy.GetComponent<MeshRenderer>();
            reserve.sharedMaterial=surface;
            UnlitOptions(reserve);
            if(floor)floor.enabled=false;
        }
        else Tick(0,0,0,0,0);
    }

    void Articulate()
    {
        joints=new Transform[hinges.Length];
        for(int i=0;i<joints.Length;i++)
        {
            var h=hinges[i];
            var part=joints[i]=new GameObject(h.kind.ToString()).transform;
            part.SetParent(i==0?rig:joints[h.parent],false);
            part.localPosition=h.pivot-(i==0?Vector3.zero:hinges[h.parent].pivot);
            part.gameObject.layer=gameObject.layer;
        }
        skin.bones=joints;
        skin.enabled=true;
        if(floor)floor.enabled=true;
        if(reserve)
        {
            reserve.enabled=false;
            Destroy(reserve.gameObject);
            reserve=null;
        }
    }

    static void UnlitOptions(Renderer r)
    {
        r.receiveShadows=false;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
    }

    float CampaignDeckContact() => Frontier.Campaign.MissionTravel.Map is 13 or 14 or 15 or 16 ? .106f/size : .015f;

    void Footprint()
    {
        if(!shade)
        {
            var shader=Resources.Load<Shader>("FrontierDronePool");
            if(!shader || !shader.isSupported)return;
            shade=new Material(shader){name="Bestiary / contact"};
            patch=new Mesh{name="Bestiary / shadow"};
            patch.vertices=new Vector3[]{new(-1,0,-1),new(-1,0,1),new(1,0,1),new(1,0,-1)};
            patch.triangles=new[]{0,1,2,0,2,3};
            patch.UploadMeshData(true);
        }
        var obj=new GameObject("Ground contact",typeof(MeshFilter),typeof(MeshRenderer));
        obj.layer=gameObject.layer;
        obj.transform.SetParent(rig,false);
        obj.transform.localPosition=Vector3.up*CampaignDeckContact();
        var ext=skin.sharedMesh.bounds.extents;
        obj.transform.localScale=new Vector3(Max(.65f,ext.x*1.17f),1,Max(.7f,ext.z*1.25f));
        obj.GetComponent<MeshFilter>().sharedMesh=patch;
        floor=obj.GetComponent<MeshRenderer>();
        floor.sharedMaterial=shade;
        UnlitOptions(floor);
    }

    // Rebind if scripts reload during a Play Mode session.
    void OnEnable(){if(skin && block==null)Bind();}
    void Bind()
    {
        if(block!=null)return;
        if(!surface)surface=skin.sharedMaterial;
        if(!catalogue.ContainsKey(ModelKey))
            catalogue.Add(ModelKey,new Shape{mesh=skin.sharedMesh,hinges=hinges,flying=flying});
        block=new MaterialPropertyBlock();
        users++;
        if(!floor)return;
        if(!shade)shade=floor.sharedMaterial;
        if(!patch)patch=floor.GetComponent<MeshFilter>().sharedMesh;
        // Suppress the drone's lift jets, keep only the contact shadow.
        block.SetVector(Contact,new Vector4(0,0,1,0));
        floor.SetPropertyBlock(block);
        block.Clear();
    }

    void OnDestroy()
    {
        if(rig)Destroy(rig.gameObject);
        if(block==null || --users!=0)return;
        foreach(var shape in catalogue.Values)
        {
            if(shape.mesh)Destroy(shape.mesh);
            if(shape.remains)Destroy(shape.remains);
        }
        catalogue.Clear();
        if(surface)Destroy(surface);
        if(shade)Destroy(shade);
        if(patch)Destroy(patch);
        surface=shade=null; patch=null;
    }

    // speed in world units/s, signed lateral dodge, negative attack for
    // windup and positive for recoil, normalized fall and hit pulse.
    public void Tick(float speed,float dodge,float attack,float fall,float hit,float elapsed=-1f)
    {
        if(!skin || settled)return;
        if(joints==null)Articulate();
        if(block==null)Bind();
        float dt=Min(.12f,elapsed<0?Time.deltaTime:elapsed);
        float dead=Clamp01(fall);
        float life=1-dead;
        float warn=Clamp01(-attack)*life, snap=Clamp01(attack)*life;
        float accel=Clamp01(speed/(2.25f*size));
        stride=Lerp(stride,accel,1-Exp(-dt*12f));
        float walk=stride*life;
        clock+=dt*life;
        cycle+=dt*Min(17f,speed*5.5f/size)*life;
        dodge=Clamp(dodge,-1,1)*life;
        float crouch=Abs(dodge), wave=Sin(clock*3.35f), beat=Sin(cycle);
        float pitch=walk*2*Sin(cycle*2)-warn*11+snap*10-hit*6+dead*9;
        bool biped=species==11 || species==21 || species==22 || species>=24;
        float collapse=biped?82:flying?58:24;
        float roll=walk*beat*3-dodge*(flying?48:26)+dead*collapse*((species&1)==0?-1:1);
        float jump=flying?.087f*wave+.15f*crouch:.012f*wave+.052f*Abs(beat)*walk-.11f*crouch;
        // A hound springs through the dodge instead of banking like the glider.
        if(species==8 || species==15 || species==17)jump+=.29f*crouch+.25f*Sin(snap*PI);
        if(species==1)jump-=.27f*snap;
        var offset=new Vector3(.085f*dodge,jump*life-.055f*warn-.39f*dead,-warn*.13f+snap*.17f-.07f*hit);
        joints[0].SetLocalPositionAndRotation(hinges[0].pivot+offset,
            Quaternion.Euler(pitch,beat*walk*4-dodge*11,roll));
        float knee=(species==21 || species==22)?-1:1;
        for(int i=1;i<hinges.Length;i++)
        {
            var h=hinges[i];
            float side=h.side, swing=Sin(cycle+h.phase)*walk;
            float lift=Max(0,Cos(cycle+h.phase))*walk;
            float breathe=Sin(clock*3.7f+h.phase)*life;
            float x=0,y=0,z=0;
            Vector3 shift=Vector3.zero;
            switch(h.kind)
            {
                case Motion.Head:
                    x=-2*breathe-warn*10+snap*13+dead*29;
                    y=3*Sin(clock*2+h.phase)*life+dodge*13;
                    z=-roll*.42f; break;
                case Motion.Jaw:
                    x=3+2*breathe+27*warn+10*snap+14*dead; break;
                case Motion.Tail:
                    x=6*breathe+warn*20-snap*32+dead*13;
                    // The scorpion's tail arches over the head. Other tails trail behind.
                    if(species==6)x=4*breathe-12*warn+(h.parent==0?47:23)*snap+12*dead;
                    y=7*Sin(clock*2.7f+h.phase)*life+walk*beat*8-dodge*17; break;
                case Motion.Wing:
                    z=side*(Sin(clock*12+h.phase)*31*life+warn*23-snap*29-48*dead);
                    y=side*(crouch*24+dead*49);
                    x=5*breathe; break;
                case Motion.Thigh:
                    x=-swing*21-knee*lift*15-knee*44*dead;
                    z=side*(lift*6+dead*19)-dodge*12;
                    if(species==7)z+=side*(26*warn-18*snap);
                    shift.y=.065f*lift;
                    shift.z=swing*.055f;
                    break;
                case Motion.Shin:
                    x=knee*(lift*26+dead*69)+swing*3;
                    z=side*(dead*9-lift*4); break;
                case Motion.Arm:
                    x=11*swing+3*breathe-31*warn+21*snap+dead*28;
                    y=side*(warn*24-snap*35+dead*36);
                    z=side*(warn*13-snap*8+dead*17); break;
                case Motion.Claw:
                    y=side*(13+5*breathe+18*warn-26*snap);
                    x=3*breathe-16*warn+24*snap+dead*12; break;
                case Motion.Ladle:
                    x=-pitch-13*warn+48*snap+23*dead; break;
                case Motion.Gun:
                    x=-pitch*.6f+warn*4-snap*9+dead*24;
                    if(species==24 || species==25)y=-29f*SmoothStep(0,1,1.42f*Max(warn,snap));
                    if(species==3)
                    {
                        // The acid tongue uncoils from its socket on release.
                        joints[i].localScale=new Vector3(1,1,1+1.25f*snap-.27f*warn);
                        x=-6*warn-13*snap;
                    }
                    else shift.z=-snap*.14f;
                    break;
                case Motion.Tendril:
                    x=breathe*11+warn*12-snap*23+dead*17;
                    y=side*(Sin(clock*4.6f+h.phase)*13*life+dead*16);
                    z=side*(8*wave*life+snap*18); break;
                case Motion.Wheel: x=cycle*48;break;
                case Motion.Drill: z=clock*185+snap*400;break;
                case Motion.Fin:
                    z=side*(7*breathe+warn*32+dead*26);
                    x=breathe*7-snap*14;break;
            }
            var anchor=h.pivot-hinges[h.parent].pivot;
            joints[i].SetLocalPositionAndRotation(anchor+shift,Quaternion.Euler(x,y,z));
        }
        block.SetVector(Pulse,new Vector4(warn,Clamp01(hit)*life,dead,clock));
        skin.SetPropertyBlock(block);
        if(dead>=1)Settle();
    }

    // Freeze the pose once per species, even if a whole pack dies in one burst.
    // Normalize the lowest vertex before rendering. The contact patch stays
    // on the actor's floor and offscreen skinning can't move the corpse.
    void Settle()
    {
        settled=true;
        var shape=catalogue[ModelKey];
        if(!shape.remains)
        {
            var mesh=new Mesh{name="Frontier / fallen "+species};
            skin.BakeMesh(mesh,false);
            mesh.RecalculateBounds();
            var points=mesh.vertices;
            float offset=.008f-mesh.bounds.min.y;
            for(int i=0;i<points.Length;i++)points[i].y+=offset;
            mesh.vertices=points;
            mesh.RecalculateBounds();
            shape.remains=mesh;
        }
        var body=new GameObject("Fallen",typeof(MeshFilter),typeof(MeshRenderer));
        body.layer=gameObject.layer;
        body.transform.SetParent(rig,false);
        body.GetComponent<MeshFilter>().sharedMesh=shape.remains;
        var remains=body.GetComponent<MeshRenderer>();
        remains.sharedMaterial=skin.sharedMaterial;
        UnlitOptions(remains);
        remains.SetPropertyBlock(block);
        skin.enabled=false;
    }

    sealed partial class Sculpt
    {
        internal bool flying;
        bool metal;
        readonly List<Vector3> pos=new(3072), norms=new(3072);
        readonly List<Color32> colors=new(3072);
        readonly List<int> indices=new(8500);
        readonly List<BoneWeight> weights=new(3072);
        readonly List<Hinge> nodes=new(24);
        internal Shape Make(int id,int chassis)
        {
            metal=id>=19;
            Joint(Motion.Body,P(0,.82f,0));
            if(id<9)Chitin(id);
            else if(id<19)Beasts(id);
            else if(chassis==12)Curator();
            else if(chassis==13)Smelter();
            else if(chassis==14)SirenKeeper();
            else if(chassis==15)FrostWarden();
            else if(chassis==16)Commandant();
            else Robots(id);
            if(chassis==11)Overseer();
            var mesh=new Mesh{name="Frontier / "+(chassis switch {
                11=>"Overseer",12=>"Curator",13=>"Smelter",14=>"Siren Keeper",15=>"Frost Warden",16=>"Commandant",_=>"specimen "+id
            })};
            mesh.SetVertices(pos);
            mesh.SetNormals(norms);
            mesh.SetUVs(0,pos);
            mesh.SetColors(colors);
            mesh.SetTriangles(indices,0);
            var bind=new Matrix4x4[nodes.Count];
            for(int i=0;i<bind.Length;i++)bind[i]=Matrix4x4.Translate(-nodes[i].pivot);
            mesh.bindposes=bind;
            mesh.boneWeights=weights.ToArray();
            mesh.RecalculateBounds();
            return new Shape{mesh=mesh,hinges=nodes.ToArray(),flying=flying};
        }

        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Color32 C(int rgb,bool glow=false)=>new((byte)(rgb>>16),(byte)(rgb>>8),(byte)rgb,(byte)(glow?255:154));
        int Joint(Motion motion,Vector3 pivot,int side=1,float phase=0,int parent=0)
        {
            nodes.Add(new Hinge{kind=motion,pivot=pivot,side=side,phase=phase,parent=parent});
            return nodes.Count-1;
        }

        int V(int bone,Vector3 point,Vector3 normal,Color32 color)
        {
            if(color.a<207)
            {
                float ao=.79f+.13f*Clamp01(point.y*1.42f)+.115f*normal.y;
                if(metal)color.a=61;
                color.r=(byte)Min(255,color.r*ao);
                color.g=(byte)Min(255,color.g*ao);
                color.b=(byte)Min(255,color.b*ao);
            }
            int i=pos.Count;
            pos.Add(point);norms.Add(normal);colors.Add(color);
            weights.Add(new BoneWeight{boneIndex0=bone,weight0=1f});
            return i;
        }
        void Face(int a,int b,int c)
        {
            indices.Add(a);indices.Add(b);indices.Add(c);
        }
        void Quad(int a,int b,int c,int d){Face(a,b,c);Face(a,c,d);}

        void Ball(int bone,Vector3 centre,Vector3 radii,Color32 color,Vector3 angles=default,int sides=10,int stacks=6)
        {
            var q=Quaternion.Euler(angles);
            var inv=P(1/Max(.001f,radii.x),1/Max(.001f,radii.y),1/Max(.001f,radii.z));
            int bottom=V(bone,centre-q*Vector3.up*radii.y,q*Vector3.down,color);
            for(int j=1;j<stacks;j++)
            {
                float a=PI*(j/(float)stacks-.5f),y=Sin(a),r=Cos(a);
                int ring=pos.Count;
                for(int i=0;i<sides;i++)
                {
                    float t=i*2*PI/sides;
                    var u=P(r*Cos(t),y,r*Sin(t));
                    V(bone,centre+q*Vector3.Scale(u,radii),q*Vector3.Scale(u,inv).normalized,color);
                    int cur=ring+i,next=ring+(i+1)%sides;
                    if(j==1)Face(bottom,cur,next);
                    else Quad(cur-sides,cur,next,next-sides);
                }
            }
            int top=V(bone,centre+q*Vector3.up*radii.y,q*Vector3.up,color);
            int last=top-sides;
            for(int i=0;i<sides;i++)Face(top,last+(i+1)%sides,last+i);
        }
        void Tube(int bone,Vector3 from,Vector3 to,float radiusFrom,float radiusTo,Color32 color,int sides=8)
        {
            var delta=to-from;
            float length=delta.magnitude;
            if(length<.0001f)return;
            var axis=delta/length;
            var u=Vector3.Cross(axis,Abs(axis.y)>.93f?Vector3.right:Vector3.up).normalized;
            var v=Vector3.Cross(axis,u);
            int ca=V(bone,from,-axis,color),cb=V(bone,to,axis,color);
            int first=pos.Count;
            for(int i=0;i<sides;i++)
            {
                float a=i*2*PI/sides;
                var r=u*Cos(a)+v*Sin(a);
                var n=(r*length+axis*(radiusFrom-radiusTo)).normalized;
                var p0=from+r*radiusFrom;
                var p1=to+r*radiusTo;
                int b=V(bone,p0,n,color);
                V(bone,p1,n,color);
                V(bone,p0,-axis,color);V(bone,p1,axis,color);
                int next=first+4*((i+1)%sides);
                if(radiusFrom>0){Face(b,next,next+1);Face(ca,next+2,b+2);}
                if(radiusTo>0){Face(b,next+1,b+1);Face(cb,b+3,next+3);}
            }
        }

        void Box(int bone,Vector3 centre,Vector3 fullSize,Color32 color,Vector3 angles=default)
        {
            var q=Quaternion.Euler(angles);
            var x=q*Vector3.right*(.5f*fullSize.x);
            var y=q*Vector3.up*(.5f*fullSize.y);
            var z=q*Vector3.forward*(.5f*fullSize.z);
            void Panel(Vector3 n,Vector3 u,Vector3 v)
            {
                var point=centre+n;
                n.Normalize();
                int a=V(bone,point-u-v,n,color);
                V(bone,point+u-v,n,color);V(bone,point+u+v,n,color);V(bone,point-u+v,n,color);
                Quad(a,a+1,a+2,a+3);
            }
            Panel(x,y,z);Panel(-x,z,y);
            Panel(y,z,x);Panel(-y,x,z);
            Panel(z,x,y);Panel(-z,y,x);
        }
        void Tri(int bone,Vector3 a,Vector3 b,Vector3 c,Color32 color)
        {
            var n=Vector3.Cross(b-a,c-a).normalized;
            int k=V(bone,a,n,color);
            V(bone,b,n,color);V(bone,c,n,color);
            V(bone,c,-n,color);V(bone,b,-n,color);V(bone,a,-n,color);
            Face(k,k+1,k+2);Face(k+3,k+4,k+5);
        }
    }
}

