namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using System.Collections.Generic;
using static UnityEngine.Mathf;

// Two sides of the same deep space anomaly. Geometry is local to the
// expedition root. The path, floor, collision and cover remain with ColonyWorks.
[DisallowMultipleComponent, DefaultExecutionOrder(170)]
public sealed class CoreWorld : MonoBehaviour
{
    Material surface, glow, sky, previousSky;
    Camera lens;
    CameraClearFlags savedClear;
    Color savedColor;
    float savedFar, elapsed;
    Light key;
    float savedIntensity;
    Color savedLight;
    Quaternion savedRotation;
    GameObject stars;
    readonly List<Batch> all=new(66);
    static readonly int Clock=Shader.PropertyToID("_Clock");
    static readonly int Mist=Shader.PropertyToID("_Mist");
    struct Batch
    {
        public MeshRenderer renderer;
        public Mesh data;
        public float station, span, speed;
        public int layer;
        public Vector3 axis;
    }

    public void Build(Camera cam,int map)
    {
        if(lens || !cam)return;
        lens=cam;
        bool lake=map==9;
        stars=GameObject.Find("OrbitalSky");
        if(stars)stars.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun && sun.TryGetComponent(out key))
        {
            savedRotation=key.transform.rotation;
            savedLight=key.color;
            savedIntensity=key.intensity;
            key.transform.rotation=Quaternion.LookRotation(new Vector3(.56f,-.82f,-.4f));
            key.color=lake?new Color(.72f,.91f,1):new Color(1,.861f,.704f);
            key.intensity=lake?1.06f:1.28f;
        }
        savedFar=lens.farClipPlane;
        savedColor=lens.backgroundColor;
        savedClear=lens.clearFlags;
        previousSky=RenderSettings.skybox;
        var haze=lake?new Vector4(.019f,.103f,.178f,1):new Vector4(.065f,.046f,.109f,0);
        surface=new Material(Resources.Load<Shader>("CorePolarity")) {name=lake?"Lumen | opal":"Nexus | solar alloy"};
        surface.SetTexture("_Rock",Resources.Load<Texture2D>("DuneCliffRelief"));
        surface.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        surface.SetTexture("_Lake",Resources.Load<Texture2D>("NereidaCurrent"));
        surface.SetVector(Mist,haze);
        glow=new Material(Resources.Load<Shader>("CoreScatter")) {name=lake?"Lumen | spores":"Nexus | flux"};
        sky=new Material(Resources.Load<Shader>("CoreFirmament")) {name=lake?"Lumen | ice ceiling":"Nexus | corona"};
        sky.SetVector(Mist,haze);
        sky.SetTexture("_Field",Resources.Load<Texture2D>("DuneSandField"));
        lens.farClipPlane=360;
        lens.backgroundColor=new Color(haze.x,haze.y,haze.z);
        lens.clearFlags=CameraClearFlags.Skybox;
        RenderSettings.skybox=sky;
        var sculptor=new Sculptor(this,lake);
        for(int i=1;i<=ColonyPath.Count;i++) sculptor.Sector(i);
        LateUpdate();
    }

    void LateUpdate()
    {
        if(!lens || !surface)return;
        float dt=Time.timeScale>0?Time.deltaTime:ShuttleFlight.Active?Time.unscaledDeltaTime:0;
        elapsed+=Min(.08f,dt);
        int q=LocalGameSettings.Quality;
        float z=lens.transform.position.z-transform.position.z;
        bool top=lens.transform.forward.y<-.63f && lens.transform.position.y>10;
        float horizon=q==0?107:148;
        var clock=new Vector4(elapsed,q,horizon,top?1:0);
        surface.SetVector(Clock,clock);
        glow.SetVector(Clock,clock);
        sky.SetVector(Clock,clock);
        foreach(var b in all)
        {
            float reach=b.layer==0?horizon:b.layer==1?34+q*19:b.layer==2?65+q*22:horizon;
            if(top)reach=b.layer==3?0:Min(33,reach);
            bool show=reach>0 && Abs(z-b.station)<reach+b.span;
            if(b.renderer.enabled!=show)b.renderer.enabled=show;
            if(show && b.speed!=0)
                b.renderer.transform.localRotation=Quaternion.AngleAxis(elapsed*b.speed,b.axis);
        }
    }

    void OnDestroy()
    {
        if(lens)
        {
            lens.farClipPlane=savedFar;
            lens.backgroundColor=savedColor;
            lens.clearFlags=savedClear;
        }
        if(key)
        {
            key.color=savedLight;
            key.intensity=savedIntensity;
            key.transform.rotation=savedRotation;
        }
        if(stars)stars.SetActive(true);
        if(sky && RenderSettings.skybox==sky)RenderSettings.skybox=previousSky;
        if(surface)Destroy(surface);
        if(glow)Destroy(glow);
        if(sky)Destroy(sky);
        foreach(var b in all)
        {
            if(b.data)Destroy(b.data);
            if(b.renderer)Destroy(b.renderer.gameObject);
        }
    }

    sealed class Sculptor
    {
        readonly CoreWorld owner;
        readonly bool lake;
        readonly System.Random random;
        readonly List<Vector3> position=new(21504), normal=new(21504);
        readonly List<Vector2> uv=new(21504);
        readonly List<Color32> color=new(21504);
        readonly List<int> indices=new(32256);
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        static readonly int[] sides={-1,1};
        static readonly Color32
            Shale=new(42,59,86,255), Basalt=new(49,44,74,255), Moss=new(32,99,102,255),
            Obsidian=new(39,37,56,223), Titanium=new(94,103,127,223), Brass=new(201,131,55,223),
            Pearl=new(231,219,179,223), Alloy=new(107,73,55,223),
            Stem=new(111,160,197,196), Plum=new(129,82,192,196),
            Opal=new(68,238,245,166), Violet=new(193,114,244,166), Ruby=new(255,87,165,166),
            Azure=new(64,156,244,166), Coral=new(249,152,87,166),
            Moon=new(192,254,255,36),
            Flame=new(255,163,43,36), Aureole=new(255,241,160,36), Indigo=new(118,109,255,36),
            Pool=new(29,91,158,12), Eye=new(243,173,66,74);
        float start,end,middle,span;
        int sector;
        string region;
        bool last;
        Color32 hue;

        public Sculptor(CoreWorld owner,bool lake)
        {
            this.owner=owner; this.lake=lake;
            random=new System.Random(lake?15255:19624);
        }
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Vector3 Rad(float a)=>new(Cos(a),0,Sin(a));
        static Vector3 Polar(float a)=>new(Cos(a),Sin(a),0);
        float R(float a,float b)=>Lerp(a,b,(float)random.NextDouble());
        static float Lane(float z)=>ColonyPath.Center(z);
        static Vector3 Rim(float z,int s,float x=0,float y=0)=>P(Lane(z)+s*(ColonyPath.Width(z)+x),y,z);
        static Color32 Mode(Color32 c,byte a)=>new(c.r,c.g,c.b,a);

        // One opaque batch and one distance-limited detail batch per sector.
        // Overhead spans disappear entirely in the tactical camera.
        void Bake(string label,int layer=0,Vector3 pivot=default,float speed=0,Vector3 axis=default)
        {
            if(position.Count==0)return;
            if(pivot!=Vector3.zero)
                for(int i=0;i<position.Count;i++)position[i]-=pivot;
            var m=new Mesh {name=region+label};
            if(position.Count>65000)m.indexFormat=IndexFormat.UInt32;
            m.SetVertices(position); m.SetColors(color); m.SetNormals(normal); m.SetUVs(0,uv);
            m.SetTriangles(indices,0,true);
            var bounds=m.bounds;bounds.Expand(layer==2?8:4);m.bounds=bounds;
            m.UploadMeshData(true);
            var obj=new GameObject(m.name,typeof(MeshFilter),typeof(MeshRenderer));
            obj.transform.SetParent(owner.transform,false);
            obj.transform.localPosition=pivot;
            obj.GetComponent<MeshFilter>().sharedMesh=m;
            var mr=obj.GetComponent<MeshRenderer>();
            mr.sharedMaterial=layer==2?owner.glow:owner.surface;
            mr.shadowCastingMode=ShadowCastingMode.Off;
            mr.receiveShadows=false;
            mr.lightProbeUsage=LightProbeUsage.Off;
            mr.reflectionProbeUsage=ReflectionProbeUsage.Off;
            mr.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
            owner.all.Add(new Batch {renderer=mr,data=m,station=middle,span=span,
                layer=layer,speed=speed,axis=axis});
            position.Clear();color.Clear();normal.Clear();uv.Clear();indices.Clear();
        }
        void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool tri=false,
            float u=0,float v=0,float e=1,float f=1)
        {
            int k=position.Count;
            var n=Vector3.Cross(b-a,c-a).normalized;
            void V(Vector3 p,float x,float y)
            {
                position.Add(p);normal.Add(n);color.Add(paint);uv.Add(new Vector2(x,y));
            }
            V(a,u,v);V(b,e,v);V(c,e,f);
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            if(tri)return;
            V(d,u,f);indices.Add(k);indices.Add(k+2);indices.Add(k+3);
        }

        void Block(Vector3 p,Vector3 u,Vector3 v,Vector3 w,Color32 paint)
        {
            void Ends(Vector3 a,Vector3 b,Vector3 c)
            {
                Quad(p+a-b-c,p+a+b-c,p+a+b+c,p+a-b+c,paint);
                Quad(p-a-b-c,p-a-b+c,p-a+b+c,p-a+b-c,paint);
            }
            Ends(u,v,w);Ends(v,w,u);Ends(w,u,v);
        }
        void Box(Vector3 p,float x,float y,float z,Color32 paint)=>Block(p,X*x*.5f,Y*y*.5f,Z*z*.5f,paint);
        void Beam(Vector3 a,Vector3 b,float w,Color32 paint)
        {
            Vector3 d=(b-a).normalized;
            var u=Vector3.Cross(Abs(d.y)>.91f?Z:Y,d).normalized*(w*.5f);
            Block((a+b)*.5f,u,Vector3.Cross(d,u),(b-a)*.5f,paint);
        }
        void Tube(Vector3 a,Vector3 b,float r,float t,Color32 paint,int count=7,bool caps=false)
        {
            var d=(b-a).normalized;
            var u=Vector3.Cross(Abs(d.y)>.91f?X:Y,d).normalized;
            var v=Vector3.Cross(d,u);
            var lastDir=u;
            for(int j=1;j<=count;j++)
            {
                float angle=2*PI*j/count;
                var dir=u*Cos(angle)+v*Sin(angle);
                Quad(a+lastDir*r,a+dir*r,b+dir*t,b+lastDir*t,paint);
                if(caps)
                {
                    Quad(a,a+dir*r,a+lastDir*r,a,paint,true);
                    Quad(b,b+lastDir*t,b+dir*t,b,paint,true);
                }
                lastDir=dir;
            }
        }
        void Crystal(Vector3 a,Vector3 b,float radius,Color32 paint)
        {
            var h=Vector3.Lerp(a,b,.65f);
            Tube(a,h,radius*.32f,radius,paint,5);
            Tube(h,b,radius,.015f,Mode(paint,36),5);
        }
        void Orb(Vector3 p,float r,Color32 paint,int steps=9)
        {
            for(int j=1;j<=steps;j++)
            {
                float a=PI*(j-1)/steps,b=PI*j/steps;
                var u=p+Y*Cos(a)*r;
                var v=p+Y*Cos(b)*r;
                float r0=Max(.001f,Sin(a))*r,r1=Max(.001f,Sin(b))*r;
                Tube(u,v,r0,r1,paint,steps*2);
            }
        }
        void Haze(Vector3 p,float w,float h,Color32 paint,byte type)
        {
            // The additive pass expands billboards in camera space.
            Quad(p-X*w-Y*h,p+X*w-Y*h,p+X*w+Y*h,p-X*w+Y*h,Mode(paint,type),false,-w,-h,w,h);
        }

        // Lumen. Each bell has a rippled brim, radial luminous gills and
        // a grooved, softly pigmented upper surface. Polyps hang freely.
        void Cap(Vector3 p,float r,float h,Color32 paint,int slices,bool floating=false)
        {
            var top=p+Y*h;
            var cap=floating?Mode(paint,124):paint;
            var rim=floating?Mode(paint,123):Mode(paint,36);
            var membrane=floating?Mode(paint,126):Mode(paint,143);
            var core=p+Y*h*.09f;
            float seed=p.z*.43f;
            Vector3 Rib(float a)
            {
                float wobble=1+.071f*Sin(3*a+seed)+.027f*Sin(7*a);
                return Rad(a)*r*wobble+Y*(r*.07f*Sin(a*5+seed));
            }
            var prev=Rib(0);
            for(int j=1;j<=slices;j++)
            {
                var next=Rib(j*PI*2/slices);
                Vector3 A(Vector3 dir)=>p+dir*.62f+Y*h*.76f;
                Vector3 B(Vector3 dir)=>p+dir+Y*h*.14f;
                float u=(j-1f)/slices,v=(float)j/slices;
                Quad(A(prev),A(next),top,top,cap,true,u,.5f,v,1f);
                Quad(B(prev),B(next),A(next),A(prev),cap,false,u,0,v,.5f);
                Quad(p+prev,p+next,B(next),B(prev),rim);
                Quad(p+next,p+prev,core,core,membrane,true,v,0,u,1);
                prev=next;
            }
        }

        void Fungus(Vector3 p,float height,float r,Color32 paint,bool high)
        {
            var lean=P(R(-.13f,.13f),0,R(-.15f,.15f))*height;
            var top=p+Y*height+lean;
            var mid=p+Y*(height*.58f)+lean*.28f;
            int n=high?9:5;
            var skin=paint.r>150?Plum:Stem;
            Tube(p-Y*.22f,mid,r*.31f,r*.125f,skin,n);
            Tube(mid,top,r*.14f,r*.196f,skin,n);
            Tube(top-Y*height*.11f,top-Y*.028f,r*.13f,r*.4f,Mode(paint,143),n);
            Cap(top,r,r*R(.31f,.59f),paint,high?18:7);
            if(!high)return;
            for(int j=0;j<7;j++)
            {
                var d=Rad(2*PI*j/7);
                var a=p+d*r*.57f;
                Tube(a-Y*.38f,mid,r*.114f,r*.049f,skin,4);
                var startPoint=top+d*r*.86f;
                var low=startPoint-Y*R(.12f,.58f)*height+d*.14f;
                Quad(startPoint-X*.049f,startPoint+X*.049f,low+X*.031f,low-X*.031f,skin);
                Crystal(low+Y*.24f,low-Y*.24f,.078f,paint);
            }
        }
        void Jelly(Vector3 p,float size,Color32 paint)
        {
            Cap(p,size,.75f*size,paint,16,true);
            for(int j=0;j<9;j++)
            {
                var d=Rad(2*PI*j/9);
                var a=p+d*size*.61f;
                float length=size*R(1.05f,2.1f);
                for(int k=1;k<=6;k++)
                {
                    float t=k/6f;
                    var b=p+d*size*(.6f+.13f*Sin(j+6*t))+X*(.5f*Sin(j+5*t)*t*size)-Y*length*t;
                    var w=Vector3.Cross(d,Y)*size*(.081f-.065f*t);
                    Quad(a-w,a+w,b+w,b-w,Mode(paint,123));
                    a=b;
                }
            }
        }
        void Crag(Vector3 p,float size,float height)
        {
            var head=p+P(R(-.31f,.31f)*size,height,R(-.23f,.23f)*size);
            var waist=Vector3.Lerp(p,head,.82f);
            Tube(p,waist,size,size*.71f,Shale,7);
            Tube(waist,head,size*.72f,size*.34f,Basalt,7,true);
            for(int j=0;j<3;j++)
            {
                var a=p+Rad(j*2.35f)*size;
                Tube(a,Vector3.Lerp(a,head,R(.31f,.76f)),size*.51f,size*.16f,j==2?Moss:Shale,5,true);
            }
        }
        Color32 Biome(int n)
        {
            return n switch
            {
                1=>Opal,2=>Azure,3=>Violet,4=>Coral,5=>Ruby,6=>Azure,7=>Opal,8=>Violet,9=>Ruby,10=>Coral,_=>Opal
            };
        }
        void TidalGarden()
        {
            bool open=sector==2 || sector==6 || sector==9;
            bool cave=sector==3 || sector==5 || sector==8;
            var water=Y*-.83f;
            Quad(P(-94,-.83f,start),P(94,-.83f,start),P(94,-.83f,end),P(-94,-.83f,end),Pool);
            foreach(int s in sides)
            {
                for(float z=start;z<end;z+=2)
                {
                    var a=Rim(z,s); var b=Rim(Min(end,z+2),s);
                    var rise=Y*R(.11f,.29f);
                    var outer=X*s*.36f;
                    Quad(a+rise,b+rise,b+water,a+water,Basalt);
                    Quad(a+rise,b+rise,b+rise+outer,a+rise+outer,Shale);
                    Quad(a+Y*.084f,b+Y*.084f,b+Y*.14f,a+Y*.14f,Mode(hue,36));
                }
                for(float z=start+3;z<end+3;z+=11)
                {
                    Crag(Rim(z,s,R(36,51),-4.1f),R(8,15),R(30,46));
                    Crag(Rim(z+4,s,R(22,33),-3.1f),R(4,8),R(7,24));
                    if(cave)Crag(Rim(z,s,8.5f,-2.5f),R(2.4f,4.2f),R(11,25));
                }
                for(int j=0;j<(open?2:4);j++)
                {
                    float z=start+(end-start)*(j+.37f)/(open?2:4)+s*2.51f;
                    if(sector==1 && z<14)z=16+s*4;
                    var a=Rim(z,s,open?12:cave?6.5f:5.7f,-1.37f);
                    float h=R(7.7f,15.2f);
                    Crag(a,2.3f,2.1f);
                    Fungus(a,h,h*.49f,j%2==0?hue:Biome(sector+1),true);
                    Fungus(a+Z*2.9f,h*.52f,h*.25f,Opal,false);
                }
                for(float z=start+4;z<end;z+=6.7f)
                {
                    var p=Rim(z,s,1.36f,-1.13f);
                    if(!open || z<start+6)
                    {
                        Tube(p,p+P(0,1.51f,.3f),1.81f,1.36f,Moss,6,true);
                        Fungus(p+Y*1.22f,R(.91f,3.8f),R(.81f,1.69f),hue,false);
                    }
                    if(sector%3==0 || last)
                    {
                        var foot=Rim(z,s,1.3f,-1);
                        Crystal(foot,foot+P(s*.57f,R(2.1f,5.51f),1.2f),.61f,hue);
                        Crystal(foot,foot+P(s*.37f,2.4f,-.78f),.45f,Azure);
                    }
                }
            }
            if(sector==1 || last)
            {
                float tail=last?end+12:-49;
                for(int j=-4;j<=4;j++) Crag(P(j*9,-4,tail+8),R(5,9),R(17,34));
                if(last)
                {
                    // A wall of organ pipes rises behind the last host colony.
                    for(int j=-5;j<=5;j++)
                    {
                        float h=27-Abs(j)*3.47f;
                        var a=P(j*4,-1,tail);
                        Fungus(a,h,h*.46f,j%2==0?Opal:Violet,true);
                    }
                }
            }
            Bake("The littoral");

            foreach(int s in sides)
            {
                for(float z=start+.5f;z<end;z+=1.36f)
                {
                    var p=Rim(z,s,.42f,-.01f);
                    Tube(p-Y*.74f,p+Y*.36f,.42f,.34f,Shale,5,true);
                    var d=Rad(R(0,PI*2));
                    for(int k=-1;k<=1;k++)
                    {
                        Vector3 low=p+d*k*.23f;
                        Vector3 high=low+Y*R(.41f,1.41f)+X*s*.21f+Z*k*.29f;
                        Quad(low-X*.031f,low+X*.031f,high+X*.012f,high-X*.012f,Stem);
                        Crystal(high-Y*.09f,high+Y*.13f,.073f,k==0?hue:Opal);
                    }
                }
            }
            Bake("Lantern colonies",1);
            // Above the path everything stays clear of jump and landing volumes.
            float arch=middle+(sector==1?11:0);
            if(!last)
            {
                if(cave)
                {
                    for(int j=-6;j<=6;j++)
                    {
                        var a=P(Lane(arch)+j*3,34,arch+R(-2.51f,2.51f));
                        var b=a-Y*R(10,21);
                        Tube(a,b,R(2.3f,3.3f),.26f,Shale,7);
                        Crystal(b+Y*.5f,b-Y*R(.91f,2.71f),.33f,hue);
                    }
                }
                for(int j=0;j<(open?4:2);j++)
                {
                    var p=P(Lane(arch)+R(-9,9),R(11,18),arch+j*6.1f);
                    Jelly(p,R(1.25f,2.31f),j%2==0?hue:Opal);
                }
            }
            else
            {
                Jelly(P(0,19,end+6),5.5f,Violet);
                foreach(int s in sides)Jelly(P(s*13,15,end+2),3.7f,Opal);
            }
            // The far roof and its eroded edges catch cyan skylight.
            if(!last)
            {
                Quad(P(-83,33,start),P(83,33,start),P(83,33,end),P(-83,33,end),Shale);
                for(int j=0;j<13;j++)
                {
                    var a=P(R(-34,34),35,R(start,end));
                    Tube(a,a+P(R(-1,1),R(-13,-3),0),R(1.5f,4.6f),.13f,Basalt,6);
                }
            }
            Bake("Jellyfish and cave teeth",3);
            foreach(int s in sides)
            {
                for(float z=start+3;z<end;z+=6.1f)
                {
                    Haze(Rim(z,s,1,1.61f),3.54f,2.43f,hue,51);
                    Haze(Rim(z+2,s,5,11),7,8,hue,45);
                }
            }
            for(int j=0;j<71;j++)
            {
                float z=R(start,end);
                var p=P(Lane(z)+R(-13,13),R(.37f,8.7f),z);
                float r=R(.021f,.139f);
                Haze(p,r,r,j%2==0?Moon:hue,244);
            }
            for(int j=0;j<3;j++)
            {
                var p=P(Lane(arch)+R(-13,13),18,arch+j*1.9f);
                Haze(p,2.39f,18,hue,146);
            }
            Bake("Bloom and spores",2);
        }

        // Nexus. Partial orbits and diagonal crowns recur at different scales.
        // Each rotating assembly has a local origin, so the mesh bounds rotate too.
        void Orbit(Vector3 p,float r,float w,float depth,int n,Color32 plating,Color32 line,bool split=false)
        {
            for(int j=0;j<n;j++)
            {
                if(split && j%6==0)continue;
                float a=j*2*PI/n,b=(j+.968f)*2*PI/n;
                var u=Polar(a);var v=Polar(b);
                var a0=p+u*r;var a1=a0+u*w;
                var b0=p+v*r;var b1=b0+v*w;
                var face=Z*(depth*.5f);
                Quad(a0-face,b0-face,b1-face,a1-face,plating);
                Quad(a1+face,b1+face,b0+face,a0+face,plating);
                Quad(a0-face,a0+face,b0+face,b0-face,j%3==0?line:Brass);
                Quad(a1-face,b1-face,b1+face,a1+face,Alloy);
                Quad(a0-face,a1-face,a1+face,a0+face,Brass);
                Quad(b0-face,b0+face,b1+face,b1-face,Brass);
                var near=face+Z*.012f;
                Quad(a0+u*w*.16f-near,b0+v*w*.16f-near,b0+v*w*.28f-near,a0+u*w*.28f-near,line);
                if(j%3==1)
                {
                    Vector3 d=(u+v).normalized;
                    Vector3 tangent=Vector3.Cross(d,Z);
                    Block(p+d*(r+w*.65f),tangent*Min(1.1f,r*.08f),d*w*.74f,face*1.6f,Alloy);
                    Block(p+d*(r+w*.69f)-face*1.61f,tangent*.11f,d*w*.66f,Z*.09f,line);
                }
            }
        }

        void Beacon(Vector3 p,float size)
        {
            var a=p+Y*size;
            var b=p-Y*size;
            Tube(a,p,.026f,size*.48f,Brass,4);
            Tube(p,b,size*.48f,.026f,Obsidian,4);
            foreach(int s in sides)
            {
                Beam(a,p+X*s*size*.48f,size*.045f,Flame);
                Beam(b,p+Z*s*size*.48f,size*.045f,Aureole);
            }
        }

        void Spire(Vector3 p,float height,float w,bool engraved)
        {
            Vector3 foot=p-Y*11;
            Vector3 top=p+Y*height;
            float depth=w*.74f;
            float length=height+11;
            var center=(foot+top)*.5f;
            Box(center,w,length,depth,Obsidian);
            Box(top,w*1.04f,.46f,depth*1.04f,Brass);
            Box(top-Y*.61f,w*1.05f,.25f,depth*1.06f,Flame);
            Box(center-Z*depth*.503f,w*.67f,length*.92f,.23f,Titanium);
            Box(center-Z*depth*.55f,w*.49f,length*.84f,.22f,Obsidian);
            Box(center-Z*depth*.62f,w*.086f,length*.71f,.24f,Flame);
            for(int k=-1;k<=1;k+=2)
            {
                var rail=center+X*k*w*.47f;
                Box(rail,w*.21f,length*.93f,depth*1.14f,Alloy);
                Box(rail-Z*depth*.576f,w*.067f,length*.92f,.12f,Brass);
                Box(center+X*k*w*.58f,w*.074f,length*.83f,.21f,Flame);
            }
            if(!engraved)return;
            for(int i=0;i<5;i++)
            {
                float t=.15f+i*.155f;
                var band=Vector3.Lerp(foot,top,t);
                Box(band,w*1.32f,.59f,depth*1.16f,i%2==0?Titanium:Brass);
                Box(band+Y*.23f,w*1.33f,.081f,depth*1.18f,i==3?Indigo:Aureole);
            }
            Tube(top,top+Y*w*.9f,w*.51f,.05f,Brass,4,true);
            Beacon(top+Y*w*1.52f,w*.53f);
        }

        void Causeway(int s)
        {
            for(float z=start;z<end;z+=2)
            {
                var a=Rim(z,s); var b=Rim(Min(z+2,end),s);
                var u=(b-a)*.5f;
                var p=(a+b)*.5f;
                Block(p+Y*.08f+X*s*.29f,X*.31f,Y*.19f,u,Obsidian);
                Block(p+Y*.286f+X*s*.19f,X*.176f,Y*.036f,u*.93f,Flame);
                Block(p+X*s*.23f-Y*1.31f,X*.22f,Y*1.24f,u,Alloy);
                if(z%6==0)
                {
                    Box(a+X*s*.39f+Y*.78f,.76f,1.71f,1.17f,Titanium);
                    Box(a+X*s*.39f+Y*1.62f,.81f,.23f,1.21f,Brass);
                    Box(a+X*s*.39f+Y*1.2f,.81f,.12f,1.21f,Aureole);
                    Beam(a+X*s*.4f-Y*2.7f,a+X*s*6.8f-Y*11.6f,.68f,Brass);
                }
            }
            int style=sector%4;
            int count=style==2?2:4;
            for(int j=0;j<count;j++)
            {
                float z=start+(j+.53f)*(end-start)/count;
                float h=j%2==0?R(7,13):R(14,24);
                var p=Rim(z,s,4.1f+style*.93f);
                Spire(p,h,R(3,5.6f),true);
                if(style==0 || style==3)
                {
                    var elbow=p+P(s*6,4,0);
                    var root=p+P(s*19,-5,0);
                    Beam(p+Y*1.23f,elbow,1.23f,Alloy);
                    Beam(elbow,root,1.81f,Titanium);
                    Beam(elbow-Z*.92f,root-Z*.92f,.11f,Flame);
                    Beacon(elbow+Y*4,2.1f);
                }
            }
            for(float z=start+4;z<end;z+=10.42f)
            {
                var p=Rim(z,s,R(21,46),R(-19,-8));
                Spire(p,R(9,53),R(4,9),false);
                var a=Rim(z+3,s,R(40,55),R(13,36));
                Beacon(a,R(2.4f,6.3f));
                if(style==2)
                {
                    var d=Rim(z,s,15,R(-7,1));
                    Tube(d-Y*20,d,1.36f,.42f,Alloy,6);
                    Orb(d+Y*1.42f,1.03f,Eye,5);
                }
            }
        }

        void Engine()
        {
            // The spindle sits beyond the last platform and outside the
            // departure corridor. The concentric structures turn separately.
            var p=P(0,14,end+26);
            foreach(int s in sides)
            {
                var a=p+X*s*29;
                var b=p+X*s*51;
                Spire(a-Y*26,52,10,true);
                Spire(b-Y*35,72,8,true);
                Beam(a,b+Y*21,2.63f,Brass);
                Beam(a,b-Y*21,2.63f,Brass);
                Beam(a+Y*9,p+X*s*11,1.7f,Alloy);
                Beam(a-Y*9,p+X*s*11,1.7f,Alloy);
            }
            Orb(p,8.05f,Eye,17);
            Orbit(p+Z*5,25,2.4f,2.7f,72,Brass,Aureole,false);
            Bake("The singularity");
            for(int k=0;k<3;k++)
            {
                float r=10+k*4.32f;
                Orbit(p,r,1.83f,1.12f,48,k==1?Brass:Obsidian,k==1?Indigo:Flame,true);
                for(int j=0;j<8;j++)
                {
                    var d=Polar(j*PI*.25f);
                    var left=Vector3.Cross(Z,d);
                    Block(p+d*(r+.94f),d*2.37f,left*.29f,Z*.43f,Pearl);
                    Block(p+d*(r+.93f)-Z*.47f,d*2.29f,left*.14f,Z*.09f,Aureole);
                }
                var axis=k==0?P(.25f,.61f,1):k==1?P(.61f,-.41f,1):Z;
                Bake("Axial band "+(k+1),3,p,k==1?-18:9+k*2,axis.normalized);
            }
        }

        void SolarGate()
        {
            float z=sector==1?39:start+23;
            var p=P(Lane(z),1.1f,z);
            int style=sector%4;
            if(last)
            {
                Engine();return;
            }
            if(style==3)
            {
                foreach(int s in sides)
                {
                    var point=Rim(z,s,4.9f,10.46f);
                    var arm=p+P(s*2.24f,13,0);
                    Beam(point,arm,1.41f,Titanium);
                    Beam(point-Z*.78f,arm-Z*.78f,.29f,Flame);
                }
                var sun=p+Y*12.7f;
                Orb(sun,2.56f,Eye);
                Orbit(sun,3.55f,.5f,.64f,24,Brass,Aureole,true);
                Bake("Binary latches",3,sun,0);
                return;
            }
            // The circular apertures encircle the full walkway. Even the
            // bosses and flying creatures fit under the lowest arc.
            float r=ColonyPath.Width(z)+3.6f;
            Orbit(p,r,1.73f,1.26f,48,style==0?Pearl:Titanium,Flame,true);
            for(int j=0;j<12;j++)
            {
                var dir=Polar(j*PI/6);
                var q=p+dir*(r+2.92f);
                var u=Vector3.Cross(dir,Z);
                Block(q,dir*2.1f,u*.76f,Z*.65f,Brass);
                Block(q-Z*.72f,dir*1.94f,u*.19f,Z*.12f,Aureole);
            }
            Bake("Rotating threshold",3,p,sector%2==0?-5.7f:6.5f,Z);
            var center=p+Y*11.44f-Z*1.65f;
            Orb(center,1.7f,Eye,8);
            Orbit(center,2.38f,.46f,.46f,24,Alloy,Aureole);
            foreach(int s in sides)
            {
                Beam(center+X*s*2.7f,p+X*s*11+Y*13,1.01f,Alloy);
                Beam(center+X*s*2.7f-Z*.59f,p+X*s*11+Y*13-Z*.59f,.16f,Flame);
            }
            Bake("Lens",3);
        }

        void Nexus()
        {
            foreach(int s in sides)Causeway(s);
            if(sector==1)
            {
                var p=P(0,7,-47);
                Orbit(p,18,3,2,36,Alloy,Flame);
                Orb(p,6.1f,Eye);
                foreach(int s in sides)Spire(P(s*19,-11,-29),38,5,true);
            }
            Bake("Star piers");
            foreach(int s in sides)
            {
                for(float z=start+1;z<end;z+=4.3f)
                {
                    var p=Rim(z,s,1.68f);
                    float height=R(.38f,2.44f);
                    Box(p+Y*height*.5f,.47f,height,.48f,Alloy);
                    Box(p+Y*height,.43f,.092f,.43f,Aureole);
                    for(int j=0;j<4;j++)
                    {
                        var q=p+Y*height*(j*.25f);
                        Box(q,.57f,.063f,.6f,Brass);
                    }
                    Beacon(p+Y*(height+.73f),.51f);
                }
            }
            Bake("Ciphers",1);
            SolarGate();
            foreach(int s in sides)
            {
                for(float z=start+6;z<end;z+=8.7f)
                {
                    Haze(Rim(z,s,.28f,.8f),1.76f,1.04f,Aureole,58);
                    Haze(Rim(z,s,4.63f,6),.42f,14,Flame,137);
                }
            }
            if(last)
            {
                var core=P(0,14,end+26);
                Haze(core,27,27,Flame,85);
                Haze(core,34,2,Flame,90);
            }
            else
            {
                float lensZ=sector==1?39:start+23;
                Haze(P(Lane(lensZ),12,lensZ-2),9,7,Flame,63);
            }
            for(int i=0;i<51;i++)
            {
                float z=R(start,end);
                var p=P(Lane(z)+R(-14,14),R(.46f,11.67f),z);
                Haze(p,.031f,R(.054f,.25f),i%4==0?Indigo:Aureole,244);
            }
            Bake("Suspended gold",2);
        }

        public void Sector(int n)
        {
            sector=n;last=n==ColonyPath.Count;
            start=n==1?-18:(n-1)*50;
            end=last?ColonyPath.End:n*50;
            middle=(start+end)*.5f;
            span=(end-start)*.5f;
            region=(lake?"Lumen ":"Nexus ")+n+" | ";
            hue=Biome(n);
            if(lake) TidalGarden(); else Nexus();
        }
    }
}
}
