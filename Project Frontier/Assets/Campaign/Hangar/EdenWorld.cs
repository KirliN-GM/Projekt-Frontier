namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Eden uses a single opaque material. Wind, solar cells, sap, sprinklers and the
// greenhouse restart are attributes on the same batched meshes as the colony.
public sealed class EdenWorld : MonoBehaviour
{
    Material garden, sky, previousSky;
    Camera lens;
    CameraClearFlags priorClear;
    Color priorColor;
    float priorFar;
    bool priorFog;
    readonly List<Mesh> meshes = new();
    readonly List<MeshRenderer> sectors = new();
    readonly List<float> stations = new();
    Texture2D shade;
    Transform water, rover;
    float restart = -1;
    bool irrigate;
    Vector3 park;

    public void Build(Camera cam)
    {
        if(lens) return;
        lens=cam;
        var stars=GameObject.Find("OrbitalSky");
        if(stars) stars.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun)
        {
            sun.transform.rotation=Quaternion.LookRotation(new Vector3(.56f,-.82f,-.40f));
            var lamp=sun.GetComponent<Light>();
            if(lamp) { lamp.color=new Color(1,.966f,.83f); lamp.intensity=1.28f; }
        }
        priorClear=cam.clearFlags;
        priorColor=cam.backgroundColor;
        priorFar=cam.farClipPlane;
        previousSky=RenderSettings.skybox;
        priorFog=RenderSettings.fog;
        RenderSettings.fog=false;
        cam.farClipPlane=460;
        sky=new Material(Resources.Load<Shader>("EdenSky")) {name="Eden | blue hour moon"};
        sky.SetTexture("_Clouds",Resources.Load<Texture2D>("DuneClouds"));
        RenderSettings.skybox=sky;
        cam.clearFlags=CameraClearFlags.Skybox;
        garden=new Material(Resources.Load<Shader>("EdenSurface")) {name="Eden | rain garden"};
        garden.SetTexture("_Field",Resources.Load<Texture2D>("DuneSandField"));
        garden.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        new Grove(this).Grow();
        LateUpdate();
    }

    public void Restore(bool greenhouse)
    {
        if(!rover || restart>=0) return;
        restart=Time.unscaledTime;
        irrigate=greenhouse;
        (greenhouse?water:rover).gameObject.SetActive(true);
        LateUpdate();
    }

    void LateUpdate()
    {
        if(!lens) return;
        float z=lens.transform.position.z-transform.position.z;
        float limit=LocalGameSettings.Quality==0 ? 123 : 171;
        for(int i=0;i<sectors.Count;i++)
        {
            var batch=sectors[i];
            bool draw=Abs(stations[i]-z)<limit;
            if(batch && batch.enabled!=draw)batch.enabled=draw;
        }
        if(restart<0) return;
        float t=Time.unscaledTime-restart;
        garden.SetFloat("_Restore",SmoothStep(0,1,t*.64f)*(irrigate?1:-1));
        if(irrigate)
            water.localPosition=Vector3.up*Lerp(-9,0,SmoothStep(0,1,t*.68f));
        else
            rover.localPosition=park+Vector3.right*(11*(1-SmoothStep(0,1,t*.31f)));
    }

    void OnDestroy()
    {
        if(lens)
        {
            lens.clearFlags=priorClear;
            lens.backgroundColor=priorColor;
            lens.farClipPlane=priorFar;
            RenderSettings.fog=priorFog;
        }
        if(sky && RenderSettings.skybox==sky) RenderSettings.skybox=previousSky;
        if(sky)Destroy(sky);
        if(garden)Destroy(garden);
        if(shade)Destroy(shade);
        foreach(var m in meshes) if(m)Destroy(m);
    }

    sealed class Grove
    {
        readonly EdenWorld world;
        readonly List<Vector3> pos=new(44000), normal=new(44000);
        readonly List<int> indices=new(66000);
        readonly List<Color32> tint=new(44000);
        readonly List<Vector2> uv=new(44000);
        readonly System.Random random=new(514177);
        readonly int quality=LocalGameSettings.Quality;
        const int W=256,H=1280;
        readonly byte[] occlusion=new byte[W*H];
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        // Alpha selects the surface response in EdenSurface.
        static readonly Color32
            Slate=new(54,73,80,255), Iron=new(81,103,103,255), Porcelain=new(222,221,192,255),
            Oxide=new(190,79,34,255), Brass=new(245,174,64,255), Teal=new(25,150,152,255),
            Coal=new(29,40,44,255), Glass=new(30,129,130,205), Abyss=new(38,69,69,205),
            Sap=new(255,151,36,32), Ivory=new(255,226,150,32), Strip=new(57,242,208,16),
            Irrigation=new(110,235,255,48), Lamps=new(255,205,98,63),
            Bark=new(102,68,49,185), Heartwood=new(65,49,57,185), Rock=new(76,99,85,185),
            Pine=new(22,82,60,159), Jade=new(42,122,66,159), Moss=new(130,163,57,159),
            Tip=new(154,205,66,128), Fern=new(43,142,76,128), Reef=new(35,119,108,128),
            Orchid=new(255,92,104,128), Pollen=new(255,228,124,80), Floor=new(255,255,255,0);

        public Grove(EdenWorld owner) => world=owner;
        float R(float min,float max)=>Lerp(min,max,(float)random.NextDouble());
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Vector3 Rad(float a)=>new(Cos(a),0,Sin(a));
        static float Lane(float z)=>ColonyPath.Center(z);
        static float Rim(float z,int s,float extra=0)=>Lane(z)+s*(ColonyPath.Width(z)+extra);
        static Vector3 Edge(float z,int s,float extra=0,float height=0)=>P(Rim(z,s,extra),height,z);

        Transform Bake(string name,float station=-100)
        {
            var m=new Mesh {name=name};
            if(pos.Count>65000)m.indexFormat=IndexFormat.UInt32;
            m.SetVertices(pos);m.SetNormals(normal);m.SetUVs(0,uv);m.SetColors(tint);
            m.SetTriangles(indices,0,true);
            var bounds=m.bounds;
            bounds.Expand(1.7f);
            m.bounds=bounds;
            m.UploadMeshData(true);
            world.meshes.Add(m);
            var go=new GameObject(name,typeof(MeshFilter),typeof(MeshRenderer));
            go.transform.SetParent(world.transform,false);
            var mr=go.GetComponent<MeshRenderer>();
            mr.shadowCastingMode=ShadowCastingMode.Off;
            mr.receiveShadows=false;
            mr.lightProbeUsage=LightProbeUsage.Off;
            mr.reflectionProbeUsage=ReflectionProbeUsage.Off;
            mr.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
            go.GetComponent<MeshFilter>().sharedMesh=m;
            mr.sharedMaterial=world.garden;
            if(station>-99){world.sectors.Add(mr);world.stations.Add(station);}
            pos.Clear();normal.Clear();tint.Clear();indices.Clear();uv.Clear();
            return go.transform;
        }

        // Soft, static masks at the base of each planter, buttress and tree.
        void Shadow(Vector3 p,float w,float d,float darkness=.83f)
        {
            float x=p.x*3.2f+128,z=(p.z+30)*3.2f;
            w*=3.2f; d*=3.2f;
            int x0=Max(0,FloorToInt(x-w)),x1=Min(W-1,CeilToInt(x+w));
            int z0=Max(0,FloorToInt(z-d)),z1=Min(H-1,CeilToInt(z+d));
            for(int j=z0;j<=z1;j++)
            for(int i=x0;i<=x1;i++)
            {
                float a=(i-x)/w,b=(j-z)/d;
                int value=(int)(255*darkness*Clamp01((1-a*a-b*b)*2.1f));
                if(value>occlusion[j*W+i])occlusion[j*W+i]=(byte)value;
            }
        }

        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool tri=false,bool road=false)
        {
            int k=pos.Count;
            Vector3 n=Vector3.Cross(b-a,c-a).normalized;
            void V(Vector3 v,float u,float w)
            {
                pos.Add(v);normal.Add(n);tint.Add(paint);
                uv.Add(road?new Vector2(v.x-Lane(v.z),ColonyPath.Width(v.z)):new Vector2(u,w));
            }
            V(a,0,0);V(b,1,0);V(c,1,1);
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            if(tri)return;
            V(d,0,1);indices.Add(k);indices.Add(k+2);indices.Add(k+3);
        }

        void Rod(Vector3 start,Vector3 end,float r,float t,Color32 paint,int count=7,bool caps=false)
        {
            Vector3 axis=(end-start).normalized;
            Vector3 u=Vector3.Cross(axis,Abs(axis.y)>.96f?Z:Y).normalized;
            Vector3 v=Vector3.Cross(axis,u);
            Vector3 last=u;
            for(int i=1;i<=count;i++)
            {
                float a=2*PI*i/count;
                Vector3 next=u*Cos(a)+v*Sin(a);
                Face(start+last*r,start+next*r,end+next*t,end+last*t,paint);
                if(caps)
                {
                    Face(start,start+next*r,start+last*r,start,paint,true);
                    Face(end,end+last*t,end+next*t,end,paint,true);
                }
                last=next;
            }
        }

        void Bar(Vector3 p,Vector3 u,Vector3 v,Vector3 w,Color32 paint)
        {
            void Ends(Vector3 a,Vector3 b,Vector3 c)
            {
                Face(p+a-b-c,p+a+b-c,p+a+b+c,p+a-b+c,paint);
                Face(p-a-b-c,p-a-b+c,p-a+b+c,p-a+b-c,paint);
            }
            Ends(u,v,w);Ends(v,w,u);Ends(w,u,v);
        }
        void Box(Vector3 p,float w,float h,float d,Color32 paint)=>Bar(p,X*(w*.5f),Y*(h*.5f),Z*(d*.5f),paint);
        void Beam(Vector3 a,Vector3 b,float w,Color32 paint)
        {
            Vector3 dir=(b-a).normalized;
            var u=Vector3.Cross(dir,Abs(dir.y)>.95f?X:Y).normalized*w*.5f;
            Bar((a+b)*.5f,u,Vector3.Cross(dir,u),(b-a)*.5f,paint);
        }

        void Crown(Vector3 p,float w,float h,Color32 paint)
        {
            // Irregular layered canopy. The lower rim is narrower than the sunlit part.
            const int count=7;
            var low=p-Y*h*.8f;
            var high=p+Y*h;
            var u=Rad(0)*w;
            var a=p+u*.88f-Y*h*.29f;
            var b=p+u*.77f+Y*h*.42f;
            var first=a;var second=b;
            for(int i=1;i<=count;i++)
            {
                var d=Rad(i*PI*2/count)*w;
                var c=i==count?first:p+d*R(.74f,1.12f)-Y*h*R(.11f,.52f);
                var e=i==count?second:p+d*R(.43f,1.01f)+Y*h*R(.27f,.74f);
                Face(low,a,c,low,paint,true);
                Face(a,b,e,c,paint);
                Face(high,e,b,high,paint,true);
                a=c;b=e;
            }
        }

        void Fan(Vector3 p,float r,int leaves,bool flowers=false)
        {
            float angle=R(0,6);
            for(int i=0;i<leaves;i++)
            {
                float a=angle+i*2.4f, k=R(.54f,1.12f)*r;
                Vector3 d=Rad(a)*k,l=Rad(a+PI/2)*(k*.128f);
                Vector3 toe=p+d*.14f+Y*k*.21f;
                Vector3 crown=p+d*.53f+Y*k*R(.56f,.76f);
                Vector3 tip=p+d+Y*k*R(.12f,.62f);
                Vector3 joint=crown-Y*(k*.066f);
                var paint=i%4==0?Tip:i%3==0?Reef:Fern;
                Face(p,toe-l*.34f,joint-l,crown,paint);
                Face(p,crown,joint+l,toe+l*.34f,paint);
                Face(crown,joint-l,tip,crown,paint,true);
                Face(crown,tip,joint+l,crown,paint,true);
                if(flowers && i%4==0)
                {
                    Vector3 bud=p+d*.25f+Y*r*.88f;
                    Face(p,bud-l*.14f,bud+l*.14f,p,Tip,true);
                    for(int j=0;j<4;j++)
                    {
                        var arm=bud+Rad(j*1.57f)*r*.17f+Y*(r*.169f);
                        Face(bud,arm-l*.48f,arm+Y*r*.09f,arm+l*.48f,Orchid);
                    }
                }
            }
        }

        void Vine(Vector3 p,float len)
        {
            Vector3 a=p;
            int steps=Clamp((int)(len*1.67f),3,14);
            for(int i=1;i<=steps;i++)
            {
                float t=(float)i/steps;
                var b=p+P(.17f*Sin(t*7),-len*t,.21f*Sin(t*5));
                Vector3 side=Rad(t*17)*.28f;
                Face(a-X*.026f,a+X*.026f,b+X*.023f,b-X*.023f,Jade);
                Face(a,a+side, b+side*.4f,b,i%2==0?Tip:Fern);
                a=b;
            }
        }

        void Tree(Vector3 p,float height)
        {
            var fork=p+P(R(-1.5f,1.5f),height*.66f,R(-1.3f,1.3f));
            Rod(p-Y*.68f,fork,.083f*height,.034f*height,Bark);
            Shadow(p+P(.55f,0,-.4f)*height,height*.53f,height*.4f,.48f);
            for(int i=0;i<5;i++)
            {
                Vector3 end=fork+(Rad(2.4f*i)*R(.17f,.34f)+Y*R(.1f,.46f))*height;
                Rod(fork-Y*.58f,end,.04f*height,.014f*height,Bark,5);
                Crown(end,height*.30f,height*.18f,i%2==0?Pine:Jade);
                Crown(end+Y*height*.11f,height*.21f,height*.123f,i%2==0?Jade:Moss);
                if(i==2)Vine(end,height*.45f);
            }
        }

        void Habitat(int side,float z,int levels,bool academy=false)
        {
            Vector3 p=Edge(z,side,5.7f);
            Vector3 front=-side*X;
            Color32 trim=academy?Brass:Teal;
            float roof=levels*3.55f+1;
            Shadow(p+P(2,0,-1),8.5f,7.8f);
            Box(p+Y*.64f,9.3f,1.4f,11.8f,Iron);
            Box(p+Y*roof*.5f,8.35f,roof,11.13f,Porcelain);
            for(int i=0;i<levels;i++)
            {
                var storey=p+Y*(1.9f+3.55f*i);
                Box(storey+front*4.18f,.18f,1.82f,11.23f,Coal);
                Box(storey-Z*5.61f,8.4f,1.82f,.18f,Glass);
                for(int j=-2;j<=2;j++)
                {
                    Box(storey+front*4.29f+Z*j*2.15f,.12f,1.42f,1.9f,Glass);
                    Box(storey+front*4.35f+Z*j*2.15f+Y*.61f,.06f,.047f,1.4f,Lamps);
                }
                Box(storey+Y*1.1f,9.92f,.33f,11.93f,Porcelain);
                Box(storey+Y*1.1f+front*4.98f,.09f,.33f,11.97f,trim);
                Box(storey+Y*1.11f-Z*6,9.9f,.24f,.13f,trim);
            }
            for(int k=-1;k<=1;k+=2)
            {
                var c=p+Z*(k*5.2f)+front*4.33f;
                Box(c+Y*(roof*.5f),.69f,roof+.1f,.72f,Iron);
                Box(c+Y*2.3f+front*.37f,.1f,3.8f,.14f,Irrigation);
                Box(c+Y*roof,.98f,.5f,1.01f,Porcelain);
            }
            Vector3 door=p+front*4.65f;
            Box(door+Y*1.58f,.65f,3.2f,3.7f,Slate);
            Box(door+front*.34f+Y*1.4f,.12f,2.77f,2.82f,Abyss);
            Box(door+front*.43f+Y*1.4f,.1f,2.8f,.063f,trim);
            Box(door+front*.44f+Y*2.9f,.11f,.13f,2.7f,Lamps);
            if(academy)
            {
                // Three gilded leaves on the solar school's entrance canopy.
                var shield=door+front*.45f+Y*4.72f;
                Rod(shield-front*.32f,shield,1.43f,1.43f,Slate,18,true);
                for(int j=-1;j<=1;j++)
                {
                    Vector3 a=shield-Y*.74f+front*.02f;
                    Vector3 b=shield+Y*(1-Abs(j)*.68f)+Z*j*.94f+front*.02f;
                    Vector3 mid=(a+b)*.5f;
                    Vector3 w=Vector3.Cross((b-a).normalized,X)*.29f;
                    Face(a,mid-w,b,mid+w,j==0?Ivory:Brass);
                }
            }
            Rod(p+Y*(roof-.3f),p+Y*(roof+.82f),2.3f,2.3f,Slate,14,true);
            Rod(p+Y*(roof+.71f),p+Y*(roof+.96f),2.41f,2.38f,trim,14,true);
            for(int i=-2;i<=2;i++)
            {
                Vector3 v=p+Y*roof+front*3.65f+Z*(2.1f*i);
                Crown(v,R(1.1f,2.1f),.72f,i%2==0?Jade:Moss);
                Fan(v+Y*.3f,1.72f,7);
                Vine(v+front*1.46f,R(1.5f,roof*.66f));
            }
        }

        void Rib(float z,float height,int slices,bool broken)
        {
            float span=ColonyPath.Width(z)+2.5f;
            Vector3 bottom=P(Lane(z),2.8f,z);
            Vector3 Point(float a)=>bottom+P(Cos(a)*span,Sin(a)*height,0);
            for(int j=0;j<slices;j++)
            {
                if(broken && j>slices*.32f && j<slices*.62f)continue;
                var a=Point(PI*j/slices);
                var b=Point(PI*(j+1)/slices);
                Beam(a,b,.58f,Iron);
                Beam(a-Z*.306f,b-Z*.306f,.16f,Porcelain);
                if(j%2==0)Beam(a-Y*.31f,b-Y*.31f,.10f,broken?Brass:Irrigation);
                if(j%3==1)Vine(a-Y*.23f,Min(R(1.7f,6),a.y-3.1f));
                if(j==3 || j==slices-4)
                {
                    var v=(a+b)*.5f;
                    Fan(v+Y*.2f,1.81f,7);
                    Vine(v,R(2.4f,5));
                }
            }
            foreach(int s in sides)
            {
                var a=bottom+X*s*span;
                Rod(a-Y*3,a,.93f,.59f,Iron,8,true);
                Rod(a-Y*.82f,a,.79f,.79f,broken?Oxide:Teal,8,true);
            }
        }

        void Nursery(int s,float z)
        {
            Vector3 p=Edge(z,s,5.3f);
            Box(p+Y*.48f,8.9f,1.2f,10,Slate);
            Box(p+Y*2.53f,8.03f,3.7f,9.6f,Glass);
            for(int j=-2;j<=2;j++)
            {
                var side=p+Z*j*2.38f;
                for(int k=-1;k<=1;k+=2)
                {
                    var a=side+X*4.06f*k;
                    var b=side+Y*6.86f;
                    Box(a+Y*2.25f,.19f,4.55f,.19f,Porcelain);
                    Beam(a+Y*4.39f,b,.22f,Porcelain);
                    Vector3 v=Z*1.14f,u=a+Y*4.39f;
                    if(j<2 && R(0,1)>.14f)Face(u,u+v*2,b+v*2,b,Glass);
                }
                var head=side-X*s*4.22f;
                Fan(head+Y*.86f,1.6f,8,j%2==0);
                if(j%2==1)Vine(head+Y*4.53f,3.2f);
                Box(head+Y*3.3f,.21f,.14f,1.79f,Irrigation);
            }
            for(int j=1;j<=3;j++)
                Box(p-X*s*4.23f+Y*j*1.42f,.31f,.17f,9.97f,Teal);
            Rod(p+Y*6.83f-Z*5.43f,p+Y*6.83f+Z*5.43f,.26f,.26f,Iron,8,true);
            Shadow(p+P(2,0,-1.7f),8.4f,7.1f,.62f);
        }

        void Garage(int s,float z)
        {
            var p=Edge(z,s,6.1f);
            var front=-X*s;
            float h=R(5.4f,8.1f);
            Box(p+Y*h*.5f,9.8f,h,13.3f,Iron);
            Box(p+Y*(h-.55f),10.5f,1.3f,13.72f,Oxide);
            var face=p+front*4.94f;
            Box(face+Y*2.66f,.22f,5.31f,8.91f,Coal);
            for(int j=0;j<12;j++)
                Box(face+front*.17f+Y*(.37f*j+.21f),.18f,.315f,8,j==8?Brass:Slate);
            for(int k=-1;k<=1;k+=2)
            {
                var rib=face+Z*(k*4.4f);
                Box(rib+Y*h*.5f,1.24f,h,.94f,Porcelain);
                for(int j=0;j<3;j++)
                    Box(rib+Y*(.61f+j*.52f),1.27f,.26f,.97f,Brass);
                Box(rib+Y*3.42f+front*.63f,.09f,1.21f,.14f,Lamps);
                var vent=p+Z*(3.52f*k);
                Rod(vent+Y*h,vent+Y*(h+1.6f),1.71f,1.15f,Slate,10,true);
                Rod(vent+Y*(h+1.51f),vent+Y*(h+1.84f),1.34f,1.34f,Porcelain,10,true);
                Crown(rib+Y*h,1.8f,.84f,Jade);
                Vine(rib+Y*h+front*.64f,R(1.72f,4.9f));
            }
            Box(face+Y*4.82f+front*.57f,.68f,.19f,4.5f,Lamps);
            Shadow(p+P(2,0,-2),9,9);
        }

        void Crane(float z)
        {
            Vector3 a=Edge(z,-1,2.9f);
            var b=a+Y*12.7f;
            Box(a+Y*6.12f,2.76f,12.41f,2.71f,Slate);
            for(int k=0;k<8;k++)Box(a+Y*(1.4f*k+1),2.95f,.23f,2.96f,Brass);
            Box(b-X*3,3.2f,2.79f,3.38f,Oxide);
            Beam(b-X*4,b+X*20,.69f,Brass);
            Beam(b+Y*2-X*4,b+Y*2+X*20,.52f,Brass);
            for(int j=-2;j<10;j++)
                Beam(b+X*j*2+Y*(j%2==0?0:2),b+X*(j+1)*2+Y*(j%2==0?2:0),.28f,Iron);
            var hook=b+X*14;
            for(int k=-1;k<=1;k+=2)Beam(hook+X*k*.36f,hook-Y*3.2f+X*k*.36f,.068f,Coal);
            Box(hook-Y*3.45f,1.45f,.69f,.88f,Oxide);
            Vine(b+X*17,4.6f);
            Vine(b+X*5,3.54f);
        }

        void Conduit(int s,float z)
        {
            // Ruptured capsules are tilted toward the centre line at the break.
            Vector3 a=Edge(z,s,4.8f);
            Vector3 b=Edge(z+11,s,4.9f,R(.2f,4.6f));
            Rod(a+Y*2,b+Y*2,3.6f,3.6f,Iron,14,true);
            for(int j=0;j<=4;j++)
            {
                var c=Vector3.Lerp(a,b,j*.25f)+Y*2;
                Rod(c-Z*.17f,c+Z*.17f,3.85f,3.85f,j%2==0?Brass:Porcelain,14);
                Vine(c-X*s*3.89f+Y*1.23f,3);
            }
            Rod(a+Y*2-Z*.32f,a+Y*2-Z*.24f,3.21f,3.21f,Coal,14,true);
            Rod(a+Y*2-Z*.36f,a+Y*2-Z*.32f,2.77f,2.77f,Teal,14,true);
            Rod(a+Y*2-Z*.39f,a+Y*2-Z*.36f,2.66f,2.66f,Abyss,14,true);
            Shadow(a+Z*5,7,9);
        }

        void Circuit(Vector3 p,float r,float width,Color32 paint,int count=48,bool half=false)
        {
            for(int j=0;j<count;j++)
            {
                if(half && j%4==0)continue;
                var a=Rad(j*2*PI/count);var b=Rad((j+1)*2*PI/count);
                Face(p+a*r,p+b*r,p+b*(r-width),p+a*(r-width),paint);
            }
        }

        void Reactor()
        {
            Vector3 p=P(Lane(315),0,330);
            // The original reactor chamber has been split into an amber seed pod.
            Rod(p-Y*3,p+Y*3,9.6f,8.6f,Slate,28,true);
            Rod(p+Y*2.1f,p+Y*3.2f,9.15f,9.12f,Brass,28,true);
            Rod(p+Y*3.17f,p+Y*3.48f,9.1f,9.1f,Sap,28);
            Rod(p+Y*3.5f,p+Y*29,7.8f,3.4f,Heartwood,19,true);
            var seed=p+Y*13-Z*5.7f;
            Rod(seed-Y*7,seed,0.24f,4.59f,Sap,10);
            Rod(seed,seed+Y*6,4.59f,.16f,Ivory,10);
            for(int i=0;i<14;i++)
            {
                var d=Rad(i*PI*2/14);
                var tangent=Rad(i*PI*2/14+PI*.5f);
                var foot=p+d*8.15f+Y*3;
                var elbow=p+d*6.6f+tangent*2+Y*13;
                var shoulder=p+d*4.6f+Y*24;
                // Leave a clear vertical approach for the shuttle above the pad.
                Vector3 branch=d;
                if(d.z<-.72f) branch.x=Mathf.Sign(d.x)*Max(.73f,Abs(d.x));
                var outer=p+branch*R(20,31)+Y*R(27,39);
                Color32 wood=i%2==0?Bark:Heartwood;
                Rod(foot,elbow,2.03f,1.52f,wood,8);
                Rod(elbow,shoulder,1.58f,1.68f,wood,8);
                Rod(shoulder,outer,1.91f,.6f,wood);
                Rod(foot+d*2,elbow+d*1.55f,.19f,.12f,Sap,5);
                Rod(elbow+d*1.53f,shoulder+d*1.69f,.12f,.09f,Sap,5);
                var canopy=outer+Y*2;
                Crown(canopy,11,6.7f,i%2==0?Jade:Pine);
                for(int k=0;k<5;k++)
                {
                    var limb=canopy+Rad(k*2.4f)*8.2f+Y*R(-2.51f,3.6f);
                    Crown(limb,6.4f,4,k%2==0?Moss:Jade);
                    if(k%2==0)Vine(limb-Y*2.3f,R(5,13));
                }
            }
            // Two luminous broken containment rings in front of the trunk.
            for(int j=0;j<48;j++)
            {
                if(j%12==11)continue;
                Vector3 RimAt(float t)=>P(Cos(t),Sin(t),.1f*Sin(3*t));
                var a=RimAt(j*PI/24);var b=RimAt((j+1)*PI/24);
                Beam(seed+a*8.4f-Z*3.2f,seed+b*8.4f-Z*3.2f,.51f,Slate);
                Beam(seed+a*8.41f-Z*3.5f,seed+b*8.41f-Z*3.5f,.14f,Sap);
                if(j%2==0)Beam(seed+a*8.62f-Z*3.1f,seed+a*9.2f-Z*3.1f,.24f,Brass);
            }
            // Outer roots reach up the banks on both sides of the launch corridor.
            foreach(int s in sides)
            {
                var basePoint=p+X*s*6+Y*6;
                for(int k=0;k<4;k++)
                {
                    var bent=p+P(s*(14+k*2.7f),R(1,7),-5);
                    var root=Edge(267+9*k,s,2.65f);
                    Rod(basePoint,bent,2.8f,1.97f,Bark,9);
                    Rod(bent,root,2.03f,1.11f,Heartwood,9);
                    Rod(bent-X*s*2.1f,root-X*s*1.1f,.17f,.092f,Sap,5);
                }
            }
            var pit=P(Lane(277),.009f,277);
            Circuit(pit,17.1f,.53f,Iron,80);
            Circuit(pit,16.3f,.17f,Brass,80,true);
            Circuit(pit,15.92f,.073f,Sap,80);
            Circuit(pit,7.11f,.54f,Iron);
            Circuit(pit,6.52f,.06f,Sap,48,true);
            Circuit(pit,2.4f,.31f,Brass,48,true);
            for(int j=0;j<12;j++)
            {
                var d=Rad(j*PI/6);var r=Rad(j*PI/6+PI*.5f);
                for(int k=-1;k<=1;k+=2)
                    Face(pit+d*7.11f+r*.22f*k,pit+d*15.83f+r*.22f*k,
                        pit+d*15.83f+r*.39f*k,pit+d*7.11f+r*.39f*k,Brass);
            }
        }

        void UtilityCart()
        {
            // The six-wheel maintenance rover emerges from the service gate.
            Box(Y*.46f,3.54f,.53f,1.58f,Slate);
            Box(Y*.81f,3.38f,.43f,1.72f,Brass);
            Box(Y*1.07f-X*.62f,1.78f,.24f,1.57f,Iron);
            Box(Y*1.44f-X*.62f,1.48f,.64f,1.45f,Glass);
            Box(Y*1.81f-X*.62f,1.65f,.14f,1.63f,Porcelain);
            Box(Y*1.18f+X*.96f,1.11f,.41f,1.48f,Slate);
            Box(Y*1.5f+X*.96f,1.15f,.23f,1.59f,Porcelain);
            Rod(P(1.4f,1,0),P(1.56f,2.4f,0),.052f,.02f,Iron,6);
            Box(P(1.56f,2.4f,0),.13f,.23f,.13f,Lamps);
            foreach(int s in sides)
            {
                Box(P(-1.72f,.89f,.52f*s),.16f,.19f,.44f,Strip);
                Beam(P(-1.37f,1.12f,.72f*s),P(-1.27f,1.81f,.72f*s),.12f,Brass);
                Beam(P(.06f,1.12f,.72f*s),P(.06f,1.81f,.72f*s),.12f,Porcelain);
                for(int j=-1;j<=1;j++)
                {
                    var p=P(j*1.26f,.43f,s*.78f);
                    Rod(p,p+Z*s*.43f,.43f,.43f,Coal,12,true);
                    Rod(p+Z*s*.43f,p+Z*s*.51f,.21f,.21f,Brass,9,true);
                    Rod(p+Z*s*.51f,p+Z*s*.54f,.085f,.085f,Iron,8,true);
                }
            }
            world.rover=Bake("M-01 | service rover");
            world.park=P(Lane(289)+8,0,289);
            world.rover.localPosition=world.park+X*11;
            world.rover.gameObject.SetActive(false);
        }

        void Fountain(int s,float z,bool running)
        {
            Vector3 p=Edge(z,s,1.71f);
            float h=z>200?6.75f:4.7f;
            if(!running)
            {
                Box(p+Y*h*.5f,1.38f,h+.17f,5.08f,Iron);
                Box(p+Y*h,2.78f,.72f,5.23f,Porcelain);
                Box(p+Y*.46f,3.07f,1.06f,5.64f,Slate);
                Box(p+Y*h-X*s*1.42f,.081f,.19f,4.72f,Irrigation);
                foreach(int k in sides)
                {
                    var a=p+Z*k*2.35f-X*s*.8f;
                    Rod(a,a+Y*h,.31f,.31f,Brass);
                    Vine(a+Y*h-X*s*.34f,3.24f);
                    Fan(a+Y,1.6f,7,true);
                }
            }
            else
            {
                // Three bands of cascading water with different scroll speeds.
                for(int j=0;j<3;j++)
                {
                    Vector3 a=p+Y*(h-.29f)-X*s*(1.16f+j*.094f);
                    Vector3 b=p+Y*.94f-X*s*(1.43f+j*.054f);
                    float w=2.09f-.24f*j;
                    Face(a-Z*w,b-Z*w,b+Z*w,a+Z*w,new Color32(98,205,201,96));
                }
            }
        }

        // Freestanding letterforms avoid another font atlas and canvas.
        void Sign(float z,float height)
        {
            var p=P(Lane(z),height,z);
            Box(p,10.9f,2.6f,.68f,Slate);
            Box(p-Y*1.21f-Z*.34f,10.77f,.09f,.07f,Teal);
            string[] name={"111100110100111","110101101101110","111100110100111",
                           "1000111001101011001110001","000000111000000","111101101101111"};
            float off=-4.53f;
            for(int i=0;i<name.Length;i++)
            {
                int columns=name[i].Length/5;
                for(int j=0;j<name[i].Length;j++)
                {
                    if(name[i][j]=='0')continue;
                    var cell=p+P(off+(j%columns)*.37f,(2-j/columns)*.37f,-.41f);
                    Box(cell,.339f,.339f,.11f,i>=4?Brass:Porcelain);
                }
                off+=(columns+1)*.37f;
            }
            foreach(int s in sides)
            {
                var a=p+X*s*5.5f;
                Beam(a,p+P(s*16.4f,-1.62f,0),.54f,Iron);
                Beam(a+Y*.22f-Z*.27f,p+P(s*16.4f,-1.4f,-.27f),.12f,Strip);
                var b=p+P(s*16.4f,-1.62f,0);
                Rod(b,b-Y*height,.52f,.88f,Porcelain,10);
                Fan(a+Y*.24f,2.14f,10);
                Vine(a-Z*.39f,R(1.71f,3.72f));
            }
        }

        static readonly int[] sides={-1,1};

        void Border(float start,float end,int sector)
        {
            foreach(int s in sides)
            {
                // Low terraced planter lips follow both free-form path boundaries.
                for(float z=start;z<end;z+=2)
                {
                    var a=Edge(z,s,.21f,.28f);
                    var b=Edge(Min(z+2,end),s,.21f,.28f);
                    var d=(b-a)*.5f;
                    Bar((a+b)*.5f,X*.23f,Y*.33f,d,sector==2?Iron:Slate);
                    Bar((a+b)*.5f+Y*.36f,X*.28f,Y*.076f,d,Porcelain);
                    if(z%6==0)
                        Bar((a+b)*.5f-X*s*.24f,X*.025f,Y*.064f,d*.68f,sector==5?Sap:Strip);
                    if(z%4==0)
                        Shadow(a,2.1f,4,.86f);
                }
                for(float z=start+1;z<end;z+=4)
                {
                    var p=Edge(z,s,1.18f);
                    Crown(p,2.91f,R(.76f,2.31f),R(0,1)<.45f?Rock:Pine);
                    Fan(p+Y*.71f-X*s*.54f,R(1.18f,2.3f),quality==0?6:9,z%3==0);
                    if(quality>0)
                    {
                        Fan(Edge(z+2,s,.3f,.6f),1.31f,7,z%5==1);
                        Vine(Edge(z+1,s,-.15f,1.1f),1.26f);
                    }
                }
                for(float z=start+3;z<end;z+=11)
                {
                    Tree(Edge(z,s,R(9,17)),R(14,24));
                    if(quality>0)Tree(Edge(z+7,s,R(18,26)),R(17,34));
                    var far=Edge(z,s,R(33,50));
                    var w=R(13,25);
                    Crown(far,w,w*R(1.2f,2.8f),s>0?Pine:Rock);
                    Crown(far+Y*w*.9f,w*.82f,w*.66f,Jade);
                }
            }
        }

        void ForestFloor(float start,float end,int sector)
        {
            // Project the footprint of the common equipment into the same mask.
            if(!ColonyPath.Arena(sector+1))
            {
                int sign=sector%2==0?-1:1;
                void Cabinet(float z,float lateral)
                {
                    var p=P(Lane(z)+lateral,0,z);
                    Shadow(p,2.77f,1.76f,.91f);
                    Shadow(p+P(.91f,0,-.66f),3.12f,2.28f,.61f);
                }
                Cabinet(sector*50+19,sign*5);
                Cabinet(sector*50+33,-sign*5);
                if(ColonyPath.Fork(sector+1))
                    for(int i=-1;i<=1;i++)Cabinet(sector*50+25,i*3.82f);
            }
            // Terrain coordinates interpolate across short rows along the canyon.
            for(float z=start;z<end;z+=2)
            {
                float e=Min(z+2,end);
                for(int j=-4;j<4;j++)
                {
                    float x=j*10;
                    Face(P(x,0,z),P(x,0,e),P(x+10,0,e),P(x+10,0,z),Floor,false,true);
                }
            }
            var paint=sector==0?Brass:sector==2?Oxide:Teal;
            for(float z=start+3;z<end;z+=6)
            {
                if(z<9 || z>241)continue;
                var p=P(Lane(z),.016f,z);
                foreach(int s in sides)
                {
                    Vector3 a=p+X*s*.62f;
                    Vector3 b=p+Z*.46f;
                    Face(a,a+Z*.14f,b+Z*.14f,b,paint);
                    if(z%12==1)
                        Face(a-Z*.33f,a-Z*.23f,b-Z*.23f,b-Z*.33f,Strip);
                }
            }
            if(sector==0 || sector==5)
            {
                var pad=P(0,.01f,sector==0?-7.55f:305);
                Circuit(pad,8.52f,.34f,Iron,64);
                Circuit(pad,8.01f,.16f,Strip,64,true);
                Circuit(pad,6.41f,.12f,Brass,64,true);
            }
            int count=quality==0?30:quality==1?61:97;
            for(int j=0;j<count;j++)
            {
                float z=R(start,end);
                var side=j%2==0?1:-1;
                Vector3 p=Edge(z,side,-R(.2f,9.34f),.023f);
                Vector3 u=Rad(R(0,6))*R(.07f,.27f);
                Vector3 v=Vector3.Cross(u,Y)*.37f;
                Face(p-u,p-v+Y*.014f,p+u,p+v,j%4==1?Brass:Moss);
                if(j%4==0)
                {
                    var h=p+Y*R(.25f,3.1f);float w=R(.017f,.043f);
                    Face(h-Y*w,h-X*w,h+Y*w,h+X*w,Pollen);
                }
                if(j%5==0 && z>15 && z<244)
                {
                    var basePoint=Edge(z,side,-R(.57f,3.74f));
                    Fan(basePoint,R(.31f,.74f),6);
                    Shadow(basePoint,.91f,.92f,.63f);
                }
            }
        }

        public void Grow()
        {
            for(int i=0;i<6;i++)
            {
                float start=i==0?-18:i*50;
                float end=i==5?320:i*50+50;
                float middle=(start+end)/2;
                ForestFloor(start,end,i);
                Border(start,end,i);
                Bake("Eden | canopy "+(i+1),middle);
                switch(i)
                {
                    case 0:
                        Box(P(0,1,-19.7f),48,2.2f,2.9f,Slate);
                        for(int j=-2;j<=2;j++)Tree(P(j*9,0,-28),R(12,21));
                        Habitat(-1,18,2,true);
                        Habitat(1,11,2);Habitat(1,28,3);Habitat(-1,36,3);
                        Sign(29,8.4f);Rib(42,13.2f,16,false);
                        break;
                    case 1:
                        for(int j=0;j<4;j++)
                        {
                            Nursery(j%2==0?1:-1,52+j*11.3f);
                            Rib(55+j*11,14,18,false);
                        }
                        Fountain(-1,59,false);Fountain(1,86,false);
                        break;
                    case 2:
                        Garage(1,108);Garage(-1,121);Garage(1,137);
                        Crane(103);Crane(145);
                        break;
                    case 3:
                        Conduit(1,152);Conduit(-1,165);Conduit(1,181);
                        for(int j=0;j<6;j++)Rib(153+j*8,9.4f,14,j!=2);
                        break;
                    case 4:
                        Habitat(-1,210,2);Habitat(1,218,3);Nursery(-1,236);
                        Sign(211,8.4f);Rib(239,11,14,true);
                        break;
                    case 5:
                        Garage(1,289);
                        Fountain(-1,270,false);Fountain(1,270,false);
                        Fountain(-1,295,false);
                        Reactor();
                        break;
                }
                Bake("Eden | precinct "+(i+1),middle);
            }
            Fountain(-1,59,true);Fountain(1,86,true);
            Fountain(-1,270,true);Fountain(1,270,true);
            Fountain(-1,295,true);
            world.water=Bake("Eden | cisterns");
            world.water.gameObject.SetActive(false);
            UtilityCart();
            world.shade=new Texture2D(W,H,TextureFormat.R8,true,true)
            {name="Eden | canopy projection",wrapMode=TextureWrapMode.Clamp};
            world.shade.SetPixelData(occlusion,0);
            world.shade.Apply(true,true);
            world.garden.SetTexture("_Shade",world.shade);
        }
    }
}
}
