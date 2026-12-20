namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Only scenery. All travel, combat and collision stay on the ColonyPath deck.
public sealed class RiftWorld : MonoBehaviour
{
    Material sky, alloy, flakes, oldSky;
    Texture2D crust;
    MeshRenderer weather;
    Camera lens;
    CameraClearFlags oldClear;
    Color oldColor, oldSunTint;
    float oldFar, oldSunStrength;
    Quaternion oldSunRotation;
    bool oldFog, hot;
    Light sun;
    GameObject stars;
    readonly List<Mesh> owned=new();
    readonly List<MeshRenderer> nearby=new();
    readonly List<Transform> cranes=new();
    readonly List<Transform> dishes=new();
    int quality=-1;

    public void Build(Camera cam,int map)
    {
        if(alloy || !cam)return;
        hot=map==7;
        lens=cam;
        oldSky=RenderSettings.skybox;
        oldClear=cam.clearFlags;
        oldFar=cam.farClipPlane;
        oldColor=cam.backgroundColor;
        oldFog=RenderSettings.fog;
        stars=GameObject.Find("OrbitalSky");
        if(stars)stars.SetActive(false);
        var source=GameObject.Find("Directional Light");
        if(source && source.TryGetComponent(out sun))
        {
            oldSunTint=sun.color;oldSunStrength=sun.intensity;oldSunRotation=sun.transform.rotation;
            sun.transform.rotation=Quaternion.LookRotation(new Vector3(.57f,-.52f,-.96f));
            sun.color=hot?new Color(1,.74f,.53f):new Color(.72f,.91f,1);
            sun.intensity=hot?1.31f:1.04f;
        }
        RenderSettings.fog=false;
        lens.farClipPlane=555;
        lens.backgroundColor=hot?new Color(.64f,.19f,.07f):new Color(.17f,.35f,.61f);
        var dome=Resources.Load<Shader>("RiftSky");
        if(dome && dome.isSupported)
        {
            sky=new Material(dome){name=hot?"Vulcan | Ash veil":"Borealis | Aurora"};
            sky.SetTexture("_Clouds",Resources.Load<Texture2D>("DuneClouds"));
            sky.SetFloat("_Hot",hot?1:0);
            RenderSettings.skybox=sky;
            lens.clearFlags=CameraClearFlags.Skybox;
        }
        else lens.clearFlags=CameraClearFlags.SolidColor;
        alloy=new Material(Resources.Load<Shader>("RiftMaterial")){name=hot?"Vulcan | Slag":"Borealis | Glacial glass"};
        alloy.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        alloy.SetFloat("_Hot",hot?1:0);
        BakeFractures();
        new Rim(this).Build();
        Weather();
        Update();
    }

    // One small periodic distance texture handles both coloured mineral
    // seams and the moving boundaries of incandescent crust on the flow.
    void BakeFractures()
    {
        const int W=192,N=8;
        var field=new byte[W*W];
        var seeds=new Vector2[N*N];
        var rng=new System.Random(6123);
        for(int i=0;i<seeds.Length;i++)
            seeds[i]=new Vector2((float)rng.NextDouble(),(float)rng.NextDouble());
        for(int y=0;y<W;y++)
        for(int x=0;x<W;x++)
        {
            float u=x*(N/(float)W),v=y*(N/(float)W),d1=8,d2=9;
            int a=(int)u,b=(int)v;
            for(int j=b-1;j<=b+1;j++)
            for(int i=a-1;i<=a+1;i++)
            {
                var cell=seeds[((j+N)%N)*N+(i+N)%N];
                float dx=u-i-cell.x,dz=v-j-cell.y;
                float d=dx*dx+dz*dz;
                if(d<d1){d2=d1;d1=d;}
                else if(d<d2)d2=d;
            }
            field[y*W+x]=(byte)(255*Clamp01((Sqrt(d2)-Sqrt(d1))*1.93f));
        }
        crust=new Texture2D(W,W,TextureFormat.R8,true,true)
        {name="Rift | Mineral seams",wrapMode=TextureWrapMode.Repeat,filterMode=FilterMode.Bilinear};
        crust.SetPixelData(field,0);
        crust.Apply(true,true);
        alloy.SetTexture("_Crust",crust);
    }

    // World-space wind particles, wrapped around the camera by the vertex
    // shader. One draw call, no emitters or individual transforms.
    void Weather()
    {
        var shader=Resources.Load<Shader>("RiftFlurry");
        if(!shader || !shader.isSupported)return;
        flakes=new Material(shader){name=hot?"Vulcan | Embers":"Borealis | Spindrift"};
        flakes.SetFloat("_Hot",hot?1:0);
        var rng=new System.Random(603);
        int n=hot?497:978;
        var vertices=new Vector3[n*4];var tex=new Vector2[n*4];var tris=new int[n*6];
        for(int i=0;i<n;i++)
        {
            Vector3 p=new Vector3((float)rng.NextDouble()*39,(float)rng.NextDouble()*23,(float)rng.NextDouble()*39);
            int k=i*4,j=i*6;
            for(int m=0;m<4;m++)vertices[k+m]=p;
            tex[k]=new Vector2(-1,-1);tex[k+1]=new Vector2(1,-1);
            tex[k+2]=new Vector2(1,1);tex[k+3]=new Vector2(-1,1);
            tris[j]=k;tris[j+1]=k+1;tris[j+2]=k+2;
            tris[j+3]=k;tris[j+4]=k+2;tris[j+5]=k+3;
        }
        var cloud=new Mesh{name="Rift | Weather"};
        cloud.vertices=vertices;cloud.uv=tex;cloud.triangles=tris;
        cloud.bounds=new Bounds(new Vector3(0,0,ColonyPath.End*.5f),new Vector3(146,139,ColonyPath.End+157));
        cloud.UploadMeshData(true);
        owned.Add(cloud);
        var obj=new GameObject(cloud.name,typeof(MeshFilter),typeof(MeshRenderer));
        obj.transform.SetParent(transform,false);
        obj.GetComponent<MeshFilter>().sharedMesh=cloud;
        weather=obj.GetComponent<MeshRenderer>();
        weather.sharedMaterial=flakes;weather.shadowCastingMode=ShadowCastingMode.Off;
        weather.receiveShadows=false;weather.lightProbeUsage=LightProbeUsage.Off;
    }

    void Update()
    {
        if(!lens)return;
        int q=LocalGameSettings.Quality;
        if(q!=quality)
        {
            quality=q;
            if(sky)sky.SetFloat("_Mip",q==0?1.66f:q==1?.68f:0);
            if(weather)weather.enabled=q>0;
        }
        float z=lens.transform.position.z-transform.position.z;
        float range=q==0?82:q==1?119:161;
        foreach(var mr in nearby)
        {
            var bounds=mr.localBounds;
            bool show=Abs(z-bounds.center.z)<range+bounds.extents.z;
            if(mr.enabled!=show)mr.enabled=show;
        }
        for(int i=0;i<cranes.Count;i++)
        {
            var pivot=cranes[i];
            if(Abs(z-pivot.localPosition.z)<165)
                pivot.localRotation=Quaternion.Euler(0,24*Sin(Time.time*.34f+i*2.7f),0);
        }
        for(int i=0;i<dishes.Count;i++)
        {
            var pivot=dishes[i];
            if(Abs(z-pivot.localPosition.z)<220)
                pivot.localRotation=Quaternion.Euler(0,53*Sin(Time.time*.23f+i*3.1f),0);
        }
    }

    void OnDestroy()
    {
        if(lens)
        {
            lens.clearFlags=oldClear;lens.farClipPlane=oldFar;lens.backgroundColor=oldColor;
            RenderSettings.fog=oldFog;
        }
        if(sun)
        {
            sun.color=oldSunTint;sun.intensity=oldSunStrength;sun.transform.rotation=oldSunRotation;
        }
        if(stars && stars.scene.isLoaded)stars.SetActive(true);
        if(sky && RenderSettings.skybox==sky)RenderSettings.skybox=oldSky;
        if(sky)Destroy(sky);
        if(alloy)Destroy(alloy);
        if(flakes)Destroy(flakes);
        if(crust)Destroy(crust);
        foreach(var m in owned)if(m)Destroy(m);
    }

    sealed class Rim
    {
        readonly RiftWorld site;
        readonly List<Vector3> pos=new(14336),normal=new(14336);
        readonly List<Vector2> uv=new(14336);
        readonly List<Color32> color=new(14336);
        readonly List<int> index=new(20480);
        readonly System.Random random=new System.Random(7119);
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        static readonly Color32
            Night=new(33,41,57,255),Steel=new(87,109,131,255),Frost=new(201,222,230,255),
            Gold=new(238,151,35,255),Oxide=new(155,57,31,255),Glass=new(34,90,137,51),
            Magma=new(220,51,13,142),Rock=new(63,49,59,217),Coal=new(31,28,37,217),
            Ice=new(57,163,211,177),Cobalt=new(30,99,174,177),Floe=new(134,191,218,217),
            Sea=new(93,201,218,177),Belt=new(38,42,49,109),
            Teal=new(29,237,221,24),Cold=new(109,196,255,24),
            Ember=new(255,87,19,24),Lamp=new(255,187,78,24);
        bool Hot=>site.hot;
        public Rim(RiftWorld owner)=>site=owner;
        float Rand(float min,float max)=>min+(float)random.NextDouble()*(max-min);
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Vector3 Radial(float r)=>P(Cos(r),0,Sin(r));
        static float Lane(float z)=>ColonyPath.Center(z);
        static float Half(float z)=>ColonyPath.Width(z);
        static Vector3 Bank(float z,int s,float y=0,float margin=0)=>P(Lane(z)+s*(Half(z)+margin),y,z);

        Transform Finish(string title,bool detail=false)
        {
            if(pos.Count==0)return null;
            var mesh=new Mesh{name=(Hot?"Vulcan | ":"Borealis | ")+title};
            if(pos.Count>65534) mesh.indexFormat=IndexFormat.UInt32;
            mesh.SetVertices(pos); mesh.SetNormals(normal);
            mesh.SetUVs(0,uv); mesh.SetColors(color); mesh.SetTriangles(index,0,true);
            var box=mesh.bounds; box.Expand(1.7f); mesh.bounds=box;
            mesh.UploadMeshData(true);
            site.owned.Add(mesh);
            var obj=new GameObject(mesh.name,typeof(MeshFilter),typeof(MeshRenderer));
            obj.transform.SetParent(site.transform,false);
            obj.GetComponent<MeshFilter>().sharedMesh=mesh;
            var mr=obj.GetComponent<MeshRenderer>();
            mr.sharedMaterial=site.alloy;
            mr.shadowCastingMode=ShadowCastingMode.Off;
            mr.receiveShadows=false; mr.reflectionProbeUsage=ReflectionProbeUsage.Off;
            mr.lightProbeUsage=LightProbeUsage.Off;
            if(detail)site.nearby.Add(mr);
            pos.Clear();normal.Clear();uv.Clear();color.Clear();index.Clear();
            return obj.transform;
        }

        void Vertex(Vector3 p,Vector3 n,Color32 paint,Vector2 tex)
        {pos.Add(p);normal.Add(n);color.Add(paint);uv.Add(tex);}

        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool tri=false)
        {
            Vector3 n=Vector3.Cross(b-a,c-a).normalized;
            int k=pos.Count;
            void Append(Vector3 p)
            {
                Vector2 st=paint.a==109 ? new Vector2(p.z,p.x+p.y) :
                    Abs(n.y)>.78f ? new Vector2(p.x,p.z) :
                    new Vector2(p.z*n.x-p.x*n.z,p.y);
                Vertex(p,n,paint,st);
            }
            Append(a);Append(b);Append(c);
            index.Add(k);index.Add(k+1);index.Add(k+2);
            if(!tri)
            {
                Append(d);
                index.Add(k);index.Add(k+2);index.Add(k+3);
            }
        }

        void Prism(Vector3 p,Vector3 x,Vector3 y,Vector3 z,Color32 paint)
        {
            Vector3 a=p-x-y-z,b=p+x-y-z,c=p+x+y-z,d=p-x+y-z;
            Vector3 e=p-x-y+z,f=p+x-y+z,g=p+x+y+z,h=p-x+y+z;
            Face(d,c,b,a,paint);Face(e,f,g,h,paint);Face(a,b,f,e,paint);
            Face(b,c,g,f,paint);Face(c,d,h,g,paint);Face(d,a,e,h,paint);
        }

        void Box(Vector3 p,float x,float y,float z,Color32 paint) =>
            Prism(p,X*(.5f*x),Y*(.5f*y),Z*(.5f*z),paint);

        void Bar(Vector3 a,Vector3 b,float w,Color32 paint,float h=0)
        {
            Vector3 axis=(b-a).normalized;
            Vector3 x=Vector3.Cross(Abs(axis.y)>.96f?Z:Y,axis).normalized;
            Prism((a+b)*.5f,x*(.5f*w),Vector3.Cross(axis,x)*(.5f*(h>0?h:w)),(b-a)*.5f,paint);
        }

        void Shell(Vector3 p,float h,float r,float end,Color32 paint,int count=12,bool top=false)
        {
            Vector3 u=X;
            for(int i=1;i<=count;i++)
            {
                Vector3 v=i==count?X:Radial(i*(2*PI/count));
                Face(p+u*r,p+u*end+Y*h,p+v*end+Y*h,p+v*r,paint);
                if(top)Face(p+Y*h,p+Y*h+v*end,p+Y*h+u*end,default,paint,true);
                u=v;
            }
        }

        void Ring(Vector3 p,Vector3 x,Vector3 y,float width,Color32 paint,int n=32)
        {
            Vector3 a=p+x;
            for(int i=1;i<=n;i++)
            {
                float f=2*PI*i/n;
                var b=p+x*Cos(f)+y*Sin(f);
                Bar(a,b,width,paint);
                a=b;
            }
        }




        // A non-planar shoulder breaks the deck silhouette. The first band
        // follows the exact curved limit. The outlying massif remains visible
        // while tiny ice shelves and pipes are culled by the district bounds.
        void Ledge(int z0,int z1)
        {
            for(int s=-1;s<=1;s+=2)
            for(int z=z0;z<z1;z+=2)
            {
                int next=Min(z1,z+2);
                Vector3 Row(int depth,float y,float x)=>Bank(depth,s,y,x);
                void Band(float left,float right,float lo,float hi,Color32 paint)
                {
                    Vector3 a=Row(z,lo,left),b=Row(next,lo,left),c=Row(next,hi,right),d=Row(z,hi,right);
                    if(s>0)Face(a,b,c,d,paint);else Face(d,c,b,a,paint);
                }
                Band(-.21f,.54f,-.044f,.19f,Hot?Night:Frost);
                Band(.54f,1.14f,.19f,Hot?-1.24f:-.38f,Hot?Steel:Floe);
                Band(1.14f,13.63f,Hot?-1.24f:-.38f,Hot?-1.24f:-.38f,Hot?Magma:Sea);
                Band(13.63f,29,Hot?-1.24f:-.38f,1.3f,Hot?Rock:Floe);
                Band(29,82,1.3f,5.1f,Hot?Coal:Floe);
                var edge=Bank(z,s,.21f,.54f);
                var end=Bank(next,s,.21f,.54f);
                Bar(edge,end,.184f,Hot?Oxide:Steel);
                if(z%6==0)
                {
                    Box(edge+Y*.45f,.34f,1.21f,.41f,Hot?Gold:Steel);
                    Box(edge+Y*1.08f,.36f,.25f,.37f,Hot?Lamp:Teal);
                }
                if(Hot)Bar(edge+Y*.79f,end+Y*.79f,.104f,Steel);
                else Bar(edge+Y*.43f,end+Y*.43f,.049f,Cold);
            }
            Finish("Perimeter "+z0);
        }

        // Shallow tilted tip and asymmetrical hexagons produce a readable
        // form from both the shoulder camera and the overhead view.
        void Shard(Vector3 p,float h,float r,Vector3 lean,Color32 rock,float neck=.29f)
        {
            const int n=6;
            float twist=Rand(0,PI),ratio=Rand(.44f,.83f);
            var ridge=p+Y*(h*.68f)+lean*.47f;
            var top=p+Y*h+lean;
            Vector3 tip=Radial(twist+1.74f);
            Vector3 Base(float angle)=>Radial(angle)*r;
            Vector3 Cap(Vector3 b)=>top+b*neck+Y*(Vector3.Dot(b,tip)*.35f);
            var a=Base(twist);
            for(int i=1;i<=n;i++)
            {
                var b=Base(twist+2*PI*i/n);
                var m=ridge+a*ratio;var q=ridge+b*ratio;
                Face(p+a,m,q,p+b,rock);
                Face(m,Cap(a),Cap(b),q,rock);
                Face(top,Cap(b),Cap(a),default,Hot?rock:Floe,true);
                a=b;
            }
        }

        void Mountains(int z0,int z1,int sector)
        {
            for(int s=-1;s<=1;s+=2)
            {
                for(int z=z0;z<z1;z+=12)
                {
                    var p=Bank(z,s,-2.6f,Rand(18,30));
                    float h=Rand(6,23);
                    if(!Hot&&(sector==1 || sector==5 || sector==7))h*=1.53f;
                    if(Hot)h*=.66f;
                    Shard(p,h,Rand(5.4f,11.3f),P(s*Rand(-2,6),0,Rand(-6,6)),Hot?Coal:Ice,Hot?.66f:.19f);
                    if(!Hot)Shard(p+Z*6-X*s*4,h*.58f,4.81f,P(s*-3.2f,0,-1.7f),Cobalt);
                }
                for(int z=z0-7;z<z1;z+=31)
                {
                    var p=Bank(z,s,-3,Rand(54,73));
                    Shard(p, Rand(19,63),Rand(19,26),P(s*Rand(-12,10),0,3.8f),Hot?Rock:Floe,.16f);
                }
                if(Hot)
                {
                    var peak=Bank(z0+13,s,0,85);
                    Shell(peak,31,34,11,Coal);
                    Shell(peak+Y*31,.6f,11.14f,11.16f,Magma,12,true);
                    for(int j=0;j<4;j++)
                    {
                        var v=Radial(j*1.6f+.28f);
                        Bar(peak+v*11.06f+Y*31.49f,peak+v*34.42f,1.82f,Magma,.72f);
                    }
                }
            }
            Finish("Skyline "+sector);
            for(int s=-1;s<=1;s+=2)
            for(int z=z0;z<z1;z+=4)
            {
                float r=Rand(.36f,1.49f);
                var p=Bank(z,s,Hot?-1.84f:-.69f,Rand(2.46f,9.3f));
                Shard(p,r*Rand(1,2.4f),r,P(s*.41f,0,.3f),Hot?Rock:Ice,.56f);
                if(!Hot)
                {
                    var q=Bank(z,s,-.25f,1.27f);
                    Shard(q,Rand(.41f,1),Rand(.57f,1.12f),Z*.34f,Floe,.66f);
                }
            }
            Finish("Fragments "+sector,true);
        }

        void Lab(Vector3 p,int side,float h)
        {
            var back=p+X*(side*3.86f);
            Box(p-Y*1.73f,9.4f,3.63f,10.81f,Night);
            Box(p+Y*(h*.5f),8,h,10.1f,Frost);
            Box(p+Y*(h*.67f),8.22f,h*.32f,10.46f,Glass);
            Box(p+Y*(h*.48f),8.39f,.145f,10.54f,Lamp);
            Box(p+Y*.59f,8.43f,.68f,10.74f,Gold);
            Box(p+Y*h,8.71f,.54f,10.79f,Floe);
            for(int j=-2;j<=2;j++)
            {
                var rib=p+Z*(j*2.52f);
                Box(rib+Y*(h*.51f),8.47f,h,.25f,Steel);
                Box(rib+Y*(h-.41f),8.51f,.125f,.48f,Cold);
            }
            for(int j=-1;j<=1;j+=2)
            {
                var wall=p+Z*(5.32f*j);
                Box(wall+Y*1.81f,2.85f,3.5f,.5f,Night);
                Box(wall+Y*1.75f,2.63f,3.29f,.54f,Oxide);
                Box(wall+Y*3.62f,2.63f,.19f,.56f,Teal);
            }
            Box(back+Y*h,1.42f,h*1.06f,1.72f,Night);
            Box(back+Y*(h*1.53f),1.44f,.16f,1.8f,Teal);
            for(int j=0;j<3;j++)
            {
                var vent=p+Y*(h+.63f)+Z*(2.18f*j-2.18f);
                Box(vent,2.44f,.88f,1.51f,Steel);
                for(int k=-2;k<=2;k++)
                    Box(vent+Y*.46f+X*(k*.384f),.24f,.064f,1.28f,Night);
            }
        }

        void Dish(Vector3 p,float h,float r)
        {
            Shell(p-Y,1.93f,r*.91f,r*.81f,Steel,10,true);
            Shell(p,h,r*.34f,.46f,Frost,9);
            Shell(p+Y*(h-.41f),.42f,.92f,.92f,Gold,9,true);
            Finish("Research plinth",true);
            // Dish assembled in its own local frame and slewed about the base.
            var dir=P(0,.63f,-.78f).normalized;
            var up=Vector3.Cross(X,dir);
            var focus=Y*(r*.87f);
            var lip=focus+dir*(r*.49f);
            var tip=focus+dir*(r*1.22f);
            const int n=20;
            for(int i=0;i<n;i++)
            {
                float a=i*2*PI/n,b=(i+1)*2*PI/n;
                var m=lip+(X*Cos(a)+up*Sin(a))*r;
                var q=lip+(X*Cos(b)+up*Sin(b))*r;
                Face(focus,q,m,default,i%4==0?Steel:Frost,true);
                Face(focus,m,q,default,Night,true);
                Bar(q,m,.14f,Teal);
                if(i%5==0)Bar(m,tip,.11f,Gold);
            }
            Bar(Vector3.zero,tip,.32f,Steel);
            Box(tip,.5f,.5f,.51f,Lamp);
            var pivot=Finish("Scanning dish");
            pivot.localPosition=p+Y*h;
            site.dishes.Add(pivot);
        }

        void Observatory(Vector3 p,float r)
        {
            // Pale pressure domes and warm windows, with seam ribs that catch
            // the blue light of the weather beacons.
            Shell(p-Y*3,3.23f,r*1.07f,r,Steel,18,true);
            Shell(p,.97f,r,r,Frost,18);
            Shell(p+Y*.97f,1.44f,r*.99f,r*.99f,Glass,18);
            Shell(p+Y*2.41f,.19f,r,r,Lamp,18);
            var center=p+Y*2.6f;
            for(int j=0;j<5;j++)
            {
                float a=j*PI*.098f,b=(j+1)*PI*.098f;
                Shell(center+Y*(Sin(a)*r),r*(Sin(b)-Sin(a)),Cos(a)*r,Cos(b)*r,
                    j==2?Floe:Frost,18,j==4);
                for(int s=0;s<8;s++)
                {
                    var d=Radial(s*PI*.25f)*r;
                    Bar(center+Y*(Sin(a)*r)+d*Cos(a),center+Y*(Sin(b)*r)+d*Cos(b),.125f,Steel);
                }
            }
            Box(center+Y*(r+.42f),.71f,1.16f,.74f,Teal);
        }


        void Crane(Vector3 p,float h,int side)
        {
            Shell(p-Y*3,4,3.54f,3.11f,Steel,10,true);
            for(int j=-1;j<=1;j+=2)
            {
                var basePoint=p+Z*(j*1.52f);
                Box(basePoint+Y*(h*.5f),2.78f,h,.76f,Gold);
                for(float y=0;y<h-2;y+=3)
                    Bar(basePoint+Y*y,basePoint+Y*(y+3)-Z*(j*2.99f),.44f,Night);
            }
            Shell(p+Y*h,.85f,2.18f,2.18f,Night,10,true);
            Shell(p+Y*(h+.76f),.17f,2.2f,2.2f,Lamp,10,true);
            Finish("Slewing ring",true);
            // Counterweight and lifting cable share the jib pivot. The pivot
            // remains at least ten metres outside the path even at full swing.
            Box(Z*3+Y*.64f,1.67f,1.28f,21,Gold);
            Box(Z*3+Y*1.33f,1.37f,.14f,21.03f,Steel);
            Box(P(0,1.88f,-6.5f),4.15f,3.75f,4.14f,Night);
            Box(P(0,2.66f,-6.5f),4.18f,.37f,4.23f,Ember);
            Box(P(side*-1.94f,2,1.46f),2.71f,3.29f,3.75f,Oxide);
            Box(P(side*-1.94f,2.63f,1.46f),2.74f,1.41f,3.81f,Glass);
            Bar(Y,Y*6.66f,.74f,Gold);
            Bar(Y*6.66f,Y*1.42f+Z*13.4f,.189f,Steel);
            Bar(Y*6.66f,Y*1.42f-Z*6.72f,.24f,Steel);
            for(int j=-1;j<=1;j+=2)
            {
                Bar(P(.48f*j,.22f,12.76f),P(.76f*j,-7.3f,12.76f),.098f,Night);
                Box(P(.88f*j,-8.7f,12.76f),.31f,2.53f,2.63f,Gold);
            }
            Box(P(0,-8.14f,12.76f),1.87f,2.71f,2.14f,Steel);
            Box(P(0,-8.26f,12.76f),1.94f,.31f,2.19f,Ember);
            Box(P(0,6.99f,0),.37f,.65f,.4f,Ember);
            var pivot=Finish("Travelling jib");
            pivot.localPosition=p+Y*(h+1);
            site.cranes.Add(pivot);
        }

        void Conveyor(Vector3 p,float slope)
        {
            Vector3 a=p-Z*12,b=p+Z*12+Y*slope;
            Bar(a,b,4.55f,Night,1.32f);
            Bar(a+Y*.86f,b+Y*.86f,4.51f,Belt,1.13f);
            for(int j=-1;j<=1;j+=2)
            {
                var offset=X*(j*2.28f);
                Bar(a+offset,b+offset,.23f,Gold,2.16f);
                Bar(a+offset+Y*.59f,b+offset+Y*.59f,.27f,Ember,.104f);
                for(int k=0;k<=8;k++)
                {
                    var q=Vector3.Lerp(a,b,k*.125f)+offset;
                    Box(q,.34f,2.34f,.44f,Steel);
                    if(k%2==0)Bar(q,q-Y*(q.y+2),.63f,Night);
                    if(k<8)Bar(q-Y,Vector3.Lerp(a,b,(k+1)*.125f)+offset+Y,.23f,Oxide);
                }
            }
        }

        void Smelter(Vector3 p,float h,float r)
        {
            Shell(p-Y*2.5f,h+2.5f,r,r*.79f,Night,14);
            Shell(p+Y*(h-.52f),1.16f,r*.96f,r*1.07f,Steel,14);
            Shell(p+Y*(h+.58f),.31f,r*1.09f,r*1.09f,Magma,14,true);
            for(int i=0;i<5;i++)
            {
                var q=p+Y*(h*(.15f+.16f*i));
                float a=r*(1.13f-.034f*i);
                Shell(q,1.07f,a,a,Oxide,14);
                Shell(q+Y*.06f,.31f,a+.07f,a+.07f,Ember,14);
            }
            for(int i=0;i<8;i++)
            {
                var v=Radial(i*PI*.25f);
                var b=p+v*r*1.13f;
                var top=p+Y*h+v*r*.95f;
                Bar(b,top,.64f,Steel);
                if(i%2==0)
                {
                    var nozzle=b+Y*(h*.62f)+v*r*.26f;
                    Bar(nozzle,b+Y*(h*.62f)-v*r*.3f,1.55f,Gold);
                    Bar(nozzle,nozzle-Y*(nozzle.y+1.39f),.67f,Magma);
                }
            }
        }

        void Cryo(Vector3 p,int side)
        {
            Box(p-Y*1.07f,8.4f,2.18f,8.42f,Night);
            Shell(p,6.33f,2.91f,2.88f,Glass,12,true);
            Shell(p+Y*1.4f,3.81f,2.91f,2.95f,Ice);
            for(int j=0;j<4;j++)
            {
                var c=p+Y*2.02f*j;
                Shell(c,.4f,3.26f,3.26f,Frost,12,j==3);
                Shell(c-Y*.12f,.18f,3.28f,3.28f,Cold);
            }
            for(int j=-1;j<=1;j+=2)
            {
                var point=p+X*(2.85f*side)+Z*(1.5f*j);
                Box(point+Y*4,1.09f,8.22f,.94f,Steel);
                Bar(point+Y*7.66f,p+Y*6.24f,.56f,Gold);
            }
        }

        void Polar(int i)
        {
            float start=i*50;
            for(int s=-1;s<=1;s+=2)
            {
                switch(i)
                {
                    case 0:
                    case 3:
                        for(int k=0;k<5;k++)
                        {
                            float z=start+5+k*10;
                            var p=Bank(z,s,-1.7f,9.3f);
                            float h=Rand(9,24)*(i==3?1.32f:.82f);
                            Shard(p,h,5.51f,P(Rand(-4,4),0,3.33f),k%2==0?Ice:Sea,.088f);
                            Shard(p+Z*4.12f-X*2.01f*s,h*.58f,3.6f,P(1.43f*s,0,1.72f),Cobalt,.12f);
                        }
                        if(i==0 && s==1)Dish(Bank(39,s,0,6.61f),7,3.44f);
                        break;
                    case 1:
                        Observatory(Bank(start+11,s,0,11.31f),7.51f);
                        Lab(Bank(start+29,s,0,8.21f),s,6.77f);
                        Dish(Bank(start+41,s,0,9.24f),5.41f,4.48f);
                        break;
                    case 2:
                        for(int j=0;j<3;j++)
                            Lab(Bank(start+8+j*15,s,0,8.91f),s,j==1?10:5.6f);
                        break;
                    case 4:
                        for(int j=0;j<3;j++)
                            Dish(Bank(start+6+j*17,s,0,9.63f),j==1?11:5,j==1?6.7f:4.21f);
                        break;
                    case 5:
                        for(int j=0;j<6;j++)
                            Cryo(Bank(start+4+j*8,s,0,6.17f),s);
                        break;
                    case 6:
                        Observatory(Bank(start+12,s,0,12.51f),8.2f);
                        for(int j=0;j<3;j++)
                        {
                            var p=Bank(start+26+j*10,s,-2.16f,6.45f);
                            float h=13+j*4;
                            Shell(p,h,2.5f,.66f,Steel,8);
                            Shell(p+Y*h,3.11f,1.27f,.64f,Teal,8,true);
                            Shell(p+Y*(h-.24f),.5f,1.86f,1.86f,Gold,8,true);
                        }
                        break;
                    default:
                        for(int j=0;j<6;j++)
                        {
                            var p=Bank(start+6+j*11,s,-1.35f,8.23f);
                            Shard(p,Rand(12,21),5.21f,P(s*3,0,-1),Ice,.056f);
                            Shell(p-X*s*4.6f,3.61f,1.4f,.78f,Frost,8);
                            Shell(p-X*s*4.6f+Y*3.61f,1.13f,.78f,.24f,Teal,8,true);
                        }
                        break;
                }
            }
            Finish("Polar district "+(i+1),true);
        }

        void Foundry(int i)
        {
            float start=i*50;
            for(int s=-1;s<=1;s+=2)
            {
                switch(i)
                {
                    case 0:
                    case 5:
                        for(int j=0;j<5;j++)
                        {
                            var p=Bank(start+5+j*10,s,-1.74f,8.24f);
                            Shell(p,Rand(2,5.1f),5.2f,3.12f,Coal,9,true);
                            Shell(p+Y*1.52f,.41f,4.77f,4.49f,Magma,9);
                            Shard(p+X*(s*4.28f),Rand(5,14),3.51f,Z*1.54f,Rock,.5f);
                        }
                        if(i==0)Crane(Bank(32,s,0,13.21f),14,s);
                        break;
                    case 1:
                    case 7:
                        for(int j=0;j<4;j++)
                        {
                            var p=Bank(start+6+j*12,s,-2.75f,9.73f);
                            float h=(i==1?14:27)+j*2.6f;
                            Shell(p,h*.55f,5.72f,2.71f,Steel);
                            Shell(p+Y*(h*.55f),h*.45f,2.71f,4.19f,Night);
                            Shell(p+Y*h,.67f,4.37f,4.37f,Gold,12,true);
                            Shell(p+Y*(h+.68f),.19f,3.71f,3.71f,Magma,12,true);
                            Shell(p+Y*(h*.47f),.62f,3.29f,3.29f,Ember,12);
                            Bar(p+Y*4-X*(s*4.08f)-Z*6,p+Y*4-X*(s*4.08f)+Z*6,1.47f,Oxide);
                        }
                        break;
                    case 2:
                    case 6:
                        Conveyor(Bank(start+13,s,3.24f,9.11f),5.91f);
                        Conveyor(Bank(start+37,s,9.15f,9.11f),-5.91f);
                        if(i==6)Smelter(Bank(start+28,s,0,16),21,5.3f);
                        break;
                    case 3:
                        Crane(Bank(start+11,s,0,14.61f),15,s);
                        Crane(Bank(start+38,s,0,14.61f),21,s);
                        Conveyor(Bank(start+24,s,1.68f,8.36f),.91f);
                        break;
                    case 4:
                        Smelter(Bank(start+11,s,0,11.62f),19,5.64f);
                        Smelter(Bank(start+36,s,0,13.33f),30,6.66f);
                        break;
                    default:
                        for(int j=0;j<5;j++)
                            Smelter(Bank(start+7+j*13,s,0,8.44f),j==2?16:9,3.81f);
                        break;
                }
            }
            Finish("Foundry district "+(i+1),true);
        }


        void Horizon()
        {
            float end=ColonyPath.End;
            for(int j=0;j<=1;j++)
            {
                var c=Z*(j==0?-18:end);
                var sign=j==0?-1:1;
                float r=Half(c.z);
                Box(c+Y*.23f,2*r,.47f,.71f,Steel);
                Box(c+Y*.59f,2*r,.089f,.16f,Hot?Lamp:Teal);
                Box(c+Z*(sign*41)-Y*2.9f,188,2.4f,82,Hot?Magma:Sea);
                for(int s=-1;s<=1;s+=2)
                for(int k=0;k<4;k++)
                {
                    var p=c+P(s*(23+11*k),-3.74f,sign*(26+k*6));
                    Shard(p,Rand(23,49),Rand(8,15.92f),P(-s*4,0,10),Hot?Rock:Cobalt,.18f);
                }
            }
            if(Hot)
            {
                var core=P(0,0,end+58);
                Smelter(core,47,17);
                Shell(core+Y*47,17,13,7.63f,Steel,16);
                Shell(core+Y*64,.98f,7.97f,8,Ember,16,true);
                for(int s=-1;s<=1;s+=2)
                {
                    var p=core+X*(s*24)-Z*6;
                    Bar(p-Y*3,p+Y*65,4.52f,Night);
                    Bar(p+Y*63,core+Y*84,3.56f,Oxide);
                    Bar(p+Y*60-Z*2,core+Y*81-Z*2,.68f,Lamp);
                    Bar(p+Y*15,core+Y*26,4.46f,Gold);
                    for(int i=0;i<5;i++)
                        Box(p+Y*(11*i+5),5.41f,1.56f,5.31f,Ember);
                }
                var head=core+Y*71;
                Shell(head,19,1.68f,3.11f,Gold,12,true);
                Shell(head-Y*4.45f,4.45f,.34f,1.68f,Magma);
                Ring(head+Y*6.66f,X*9,Z*9,1.2f,Ember,20);
                Finish("Heart of the caldera");
            }
            else
            {
                var center=P(0,-3,end+54);
                for(int s=-1;s<=1;s+=2)
                {
                    for(int k=0;k<5;k++)
                    {
                        var p=center+X*(s*(15+k*10))+Z*(k*2);
                        Shard(p,63-6*k,12.58f,P(-s*(16+k),0,4),k%2==0?Ice:Sea,.14f);
                    }
                    var tripod=center+X*(s*25)-Z*13;
                    Bar(tripod,center+Y*33,3.32f,Frost);
                    Bar(tripod-Z*1.72f,center+Y*33-Z*1.72f,.42f,Teal);
                }
                Observatory(center,12.52f);
                Dish(center,24.6f,12.2f);
                Finish("Polar receiver");
            }
        }

        public void Build()
        {
            for(int i=0;i<ColonyPath.Count;i++)
            {
                int z0=i==0?-18:i*50;
                int z1=i==ColonyPath.Count-1?ColonyPath.End:(i+1)*50;
                Ledge(z0,z1);
                Mountains(z0,z1,i);
                if(Hot)Foundry(i);else Polar(i);
            }
            Horizon();
        }
    }
}
}
