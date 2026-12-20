namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Non-colliding scenery beyond the route. One mesh per bank, sector and LOD,
// so looking down the road never submits the whole settlement on mobile.
[DisallowMultipleComponent, DefaultExecutionOrder(170)]
public sealed class RusthavenWorld : MonoBehaviour
{
    Material plate, dust, sky, previousSky;
    Camera lens;
    CameraClearFlags savedClear;
    Color savedColor, savedLight;
    float savedFar, savedIntensity, elapsed;
    Quaternion savedRotation;
    GameObject stars;
    Light key;

    enum Layer { Ridge, Yard, Sand }
    struct Batch
    {
        public MeshRenderer renderer;
        public Mesh mesh;
        public Layer layer;
        public Bounds bounds;
    }
    readonly List<Batch> batches = new(84);
    static readonly int Flight = Shader.PropertyToID("_Flight");
    static readonly int CloudMip = Shader.PropertyToID("_CloudMip");

    public void Build(Camera cam)
    {
        if(lens || !cam) return;
        lens = cam;
        stars = GameObject.Find("OrbitalSky");
        if(stars) stars.SetActive(false);
        var sun = GameObject.Find("Directional Light");
        if(sun && sun.TryGetComponent(out key))
        {
            savedRotation = key.transform.rotation;
            savedLight = key.color;
            savedIntensity = key.intensity;
            key.transform.rotation = Quaternion.LookRotation(new Vector3(.56f,-.82f,-.4f));
            key.color = new Color(1f,.824f,.66f);
            key.intensity = 1.17f;
        }
        savedFar = lens.farClipPlane;
        savedColor = lens.backgroundColor;
        savedClear = lens.clearFlags;
        previousSky = RenderSettings.skybox;
        plate = new Material(Resources.Load<Shader>("ColonyWorks")) {name="Rusthaven | oxide"};
        plate.SetTexture("_Wear", Resources.Load<Texture2D>("DuneMetalWear"));
        plate.SetColor("_Mist", new Color(.54f,.38f,.272f));
        dust = new Material(Resources.Load<Shader>("LandingDust")) {name="Rusthaven | drift"};
        dust.SetTexture("_Field", Resources.Load<Texture2D>("DuneSandField"));
        sky = new Material(Resources.Load<Shader>("DuneSky")) {name="Rusthaven | dust bowl"};
        sky.SetTexture("_Clouds", Resources.Load<Texture2D>("DuneClouds"));
        lens.farClipPlane = 360f;
        lens.backgroundColor = new Color(.54f,.38f,.272f);
        lens.clearFlags = CameraClearFlags.Skybox;
        RenderSettings.skybox = sky;

        var builder = new YardBuilder(this);
        for(int i=0; i<ColonyPath.Count; ++i)
        {
            float a = i==0 ? -18f : i*50f;
            float b = i==ColonyPath.Count-1 ? ColonyPath.End : (i+1)*50f;
            builder.Bank(i, -1, a, b);
            builder.Bank(i, 1, a, b);
        }
        builder.Endcap(-18f, -1);
        builder.Endcap(ColonyPath.End, 1);
        LateUpdate();
    }

    void LateUpdate()
    {
        if(!lens || !plate) return;
        int q = LocalGameSettings.Quality;
        elapsed += Min(.08f,Time.timeScale>0 ? Time.deltaTime : ShuttleFlight.Active ? Time.unscaledDeltaTime : 0f);
        dust.SetVector(Flight,new Vector4(elapsed*.112f,1,0,.7f));
        sky.SetFloat(CloudMip,q==0 ? 1.8f : q==1 ? .65f : 0f);

        Vector3 eye = transform.InverseTransformPoint(lens.transform.position);
        // Keep a wide horizon during the shuttle approach. In the top view
        // use the actual altitude so zooming out never reveals a cut bank.
        bool top = lens.transform.forward.y<-.63f && eye.y>10 && !ShuttleFlight.Active;
        float range = top ? Max(36,eye.y*3.4f) : 114+q*19f;
        eye.y = 0;
        foreach(var b in batches)
        {
            float reach = b.layer==Layer.Ridge ? range : Min(range,b.layer==Layer.Sand ? 37+q*13 : 64+q*14);
            bool show = b.bounds.SqrDistance(eye)<reach*reach;
            if(b.renderer.enabled!=show) b.renderer.enabled=show;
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
        if(stars) stars.SetActive(true);
        if(sky && RenderSettings.skybox==sky) RenderSettings.skybox=previousSky;
        if(plate) Destroy(plate);
        if(dust) Destroy(dust);
        if(sky) Destroy(sky);
        foreach(var b in batches)
        {
            if(b.mesh) Destroy(b.mesh);
            if(b.renderer) Destroy(b.renderer.gameObject);
        }
        batches.Clear();
    }

    sealed class YardBuilder
    {
        readonly RusthavenWorld owner;
        readonly System.Random rng = new(11809);
        readonly List<Vector3> pos = new(9000), normals = new(9000);
        readonly List<Color32> colors = new(9000);
        readonly List<int> indices = new(15000);
        readonly List<Vector4> corners = new(96), seeds = new(96);
        static readonly Vector3 X=Vector3.right, Y=Vector3.up, Z=Vector3.forward;
        static readonly Color32 iron = new(99,95,89,255), dark = new(61,56,52,255),
            rust = new(148,78,50,255), ochre = new(208,141,54,255), stone = new(137,122,103,255),
            signal = new(245,103,37,35), glass = new(42,64,69,255);
        public YardBuilder(RusthavenWorld world) { owner=world; }
        float R(float min,float max) => Mathf.Lerp(min,max,(float)rng.NextDouble());
        Color32 Salvage() => rng.Next(5) switch {0=>rust,1=>iron,2=>dark,3=>stone,_=>new Color32(104,120,115,255)};

        void Flush(Layer layer)
        {
            if(pos.Count==0) return;
            var obj = new GameObject("Rusthaven | "+layer);
            obj.transform.SetParent(owner.transform,false);
            var mesh = new Mesh {name=obj.name};
            mesh.SetVertices(pos);
            if(layer==Layer.Sand)
            {
                mesh.SetUVs(0,corners);
                mesh.SetUVs(1,seeds);
            }
            else
            {
                mesh.SetNormals(normals);
                mesh.SetColors(colors);
            }
            mesh.SetTriangles(indices,0);
            var bounds = mesh.bounds;
            if(layer==Layer.Sand)
            {
                bounds.Expand(new Vector3(20,10,20));
                mesh.bounds=bounds;
            }
            mesh.UploadMeshData(true);
            obj.AddComponent<MeshFilter>().sharedMesh=mesh;
            var renderer = obj.AddComponent<MeshRenderer>();
            renderer.sharedMaterial=layer==Layer.Sand ? owner.dust : owner.plate;
            renderer.shadowCastingMode=ShadowCastingMode.Off;
            renderer.receiveShadows=false;
            renderer.lightProbeUsage=LightProbeUsage.Off;
            renderer.reflectionProbeUsage=ReflectionProbeUsage.Off;
            owner.batches.Add(new Batch {renderer=renderer,mesh=mesh,bounds=bounds,layer=layer});
            pos.Clear(); normals.Clear(); colors.Clear(); indices.Clear(); corners.Clear(); seeds.Clear();
        }

        void Indices(int k)
        {
            indices.Add(k); indices.Add(k+1); indices.Add(k+2);
            indices.Add(k); indices.Add(k+2); indices.Add(k+3);
        }

        void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint)
        {
            Vector3 n = Vector3.Cross(b-a,d-a).normalized;
            Indices(pos.Count);
            pos.Add(a); pos.Add(b); pos.Add(c); pos.Add(d);
            for(int i=0;i<4;i++) { normals.Add(n); colors.Add(paint); }
        }

        void Face(Vector3 center,Vector3 u,Vector3 v,Color32 paint)
            => Quad(center-u-v,center+u-v,center+u+v,center-u+v,paint);

        void Box(Vector3 p,float w,float h,float l,Color32 paint,Quaternion rotation)
        {
            Vector3 x=rotation*(X*(w*.5f)), y=rotation*(Y*(h*.5f)), z=rotation*(Z*(l*.5f));
            Face(p+x,y,z,paint); Face(p-x,-y,z,paint);
            Face(p+y,z,x,paint); Face(p-y,-z,x,paint);
            Face(p+z,x,y,paint); Face(p-z,-x,y,paint);
        }

        void Box(Vector3 p,float w,float h,float l,Color32 paint)
            => Box(p,w,h,l,paint,Quaternion.identity);

        void Beam(Vector3 a,Vector3 b,float w,float h,Color32 color)
        {
            Vector3 t=b-a;
            Box((a+b)*.5f,w,h,t.magnitude,color,Quaternion.LookRotation(t,Abs(t.normalized.y)>.99f ? X : Y));
        }

        // Two octagonal rings with contrasting end plates, used for tyres, hub
        // covers, pipes and the salvage magnet on the crane.
        void Drum(Vector3 p,Vector3 axis,float radius,float length,Color32 color,Color32 cap)
        {
            var q=Quaternion.FromToRotation(Z,axis.normalized);
            var dz=axis.normalized*(length*.5f);
            Vector3 v=q*X*radius;
            for(int i=1;i<=8;i++)
            {
                float t=i*PI/4;
                Vector3 u=q*new Vector3(Cos(t),Sin(t),0)*radius;
                Quad(p+v-dz,p+u-dz,p+u+dz,p+v+dz,color);
                v=u;
            }
            for(int side=-1;side<=1;side+=2)
            {
                int k=pos.Count;
                for(int i=0;i<8;i++)
                {
                    float t=i*side*PI/4;
                    pos.Add(p+dz*side+q*new Vector3(Cos(t),Sin(t),0)*radius);
                    normals.Add(axis.normalized*side);
                    colors.Add(cap);
                    if(i>=2) { indices.Add(k); indices.Add(k+i-1); indices.Add(k+i); }
                }
            }
        }

        void Dust(Vector3 p,int amount)
        {
            for(int i=0;i<amount;i++)
            {
                Vector4 seed=new(R(.52f,1),R(-.2f,.15f),R(0,1),R(0,1));
                float t=(float)i/amount;
                Indices(pos.Count);
                for(int j=0;j<4;j++)
                {
                    pos.Add(p);
                    seeds.Add(seed);
                    corners.Add(new Vector4(j==0 || j==3 ? -1 : 1, j<2 ? -1 : 1,2,t));
                }
            }
        }

        // Fixed x bands outside the widest part of the road keep the ridge
        // continuous when the route widens, narrows or curves between cells.
        static Vector3 Edge(float z,int side) => new(ColonyPath.Center(z)+side*ColonyPath.Width(z),0,z);
        static Vector3 Slope(float z,int side,int row)
        {
            if(row==0) return Edge(z,side);
            float x=row switch {1=>31,2=>43,3=>54,4=>70,5=>89,_=>155};
            float noise=PerlinNoise(.038f*z+18,5*row+side+2);
            float y=row switch {1=>-.18f,2=>.4f+noise*2.7f,3=>1+noise*14,4=>2+noise*5,5=>10+35*noise,_=>2};
            return new Vector3(x*side,y,z);
        }

        void BankGround(float a,float b,int side)
        {
            for(float z=a;z<b;z+=2)
            {
                float end=Min(z+2,b);
                for(int row=0;row<6;row++)
                {
                    Vector3 u=Slope(z,side,row), v=Slope(end,side,row);
                    Vector3 w=Slope(end,side,row+1), x=Slope(z,side,row+1);
                    Color32 c=row switch {0=>new Color32(138,118,98,255),1=>stone,2=>iron,_=>new Color32(163,121,90,255)};
                    if(side>0) Quad(u,v,w,x,c);
                    else Quad(u,x,w,v,c);
                }
            }
        }

        void Railing(Vector3 a,Vector3 b,int index)
        {
            Box(a+Y*.51f,.18f,1.24f,.18f,index%3==0 ? rust : iron);
            Box(a+Y*.1f,.32f,.3f,.32f,dark);
            Beam(a+Y*.35f,b+Y*.35f,.13f,.12f,iron);
            Beam(a+Y*.91f,b+Y*.91f,.1f,.13f,index%4==0 ? ochre : rust);
            if(index%5==0) Box(a+Y*1.17f,.19f,.095f,.19f,signal);
            if(index%9==3) Beam(a+Y*.16f,b+Y*.88f,.08f,.1f,iron);
        }

        void ScrapHeap(Vector3 center,float scale)
        {
            // Buried slab core with unaligned sheet metal, rails and tyres.
            Box(center,scale*1.72f,scale*1.17f,scale*1.9f,dark,Quaternion.Euler(12,R(0,90),-7));
            for(int i=0;i<16;i++)
            {
                float angle=i*2.4f;
                float r=R(.1f,1);
                var p=center+new Vector3(r*Cos(angle),.94f-.79f*r,r*Sin(angle))*scale;
                Box(p,R(.2f,.7f)*scale,R(.18f,.5f)*scale,R(.42f,1.24f)*scale,Salvage(),
                    Quaternion.Euler(R(-50,50),R(-90,90),R(-30,30)));
            }
            Drum(center+Y*scale,new Vector3(.5f,.8f,-.2f),.61f,.39f,dark,iron);
        }

        void Truck(Vector3 p,int side)
        {
            var rot=Quaternion.Euler(11,R(-29,29),side*R(42,72));
            Vector3 x=rot*X, y=rot*Y, z=rot*Z;
            Box(p,2.38f,.46f,6.8f,dark,rot);
            Box(p+y*.8f+z*2.1f,2.48f,1.3f,2.37f,rust,rot);
            Box(p+y*1.52f+z*2,2.31f,.8f,1.75f,glass,rot);
            Box(p+y*1.99f+z*2,2.49f,.16f,1.94f,stone,rot);
            Box(p+y*.62f+z*3.32f,2.22f,.28f,.23f,iron,rot);
            Box(p+y*.32f-z*1.2f,2.4f,.22f,4.2f,stone,rot);
            for(int s=-1;s<=1;s+=2)
            {
                Box(p+x*(1.15f*s)+y*.82f-z*1.21f,.14f,1.01f,4.28f,iron,rot);
                Box(p+x*(1.18f*s)+y*1.29f-z*1.21f,.18f,.1f,4.28f,ochre,rot);
                for(int i=0;i<3;i++)
                {
                    Vector3 hub=p+x*(1.17f*s)-y*.29f+z*(i==0 ? 2.04f : i==1 ? -1.11f : -2.52f);
                    Drum(hub,x,.65f,.52f,dark,iron);
                    Drum(hub+x*(.29f*s),x,.24f,.09f,rust,dark);
                }
            }
        }

        void Stockpile(Vector3 p)
        {
            for(int i=-1;i<=1;i+=2)
            {
                Box(p+Z*(i*1.9f)+Y*.11f,3.8f,.42f,.3f,iron);
                for(int s=-1;s<=1;s+=2) Box(p+X*(s*1.54f)+Z*(i*1.9f)+Y*.81f,.24f,1.98f,.3f,rust);
            }
            for(int row=0;row<3;row++)
                for(int j=0;j<3-row;j++)
                    Drum(p+X*((j-1+row*.5f)*.9f)+Y*(.76f+row*.79f)+Z*R(-.27f,.27f), Z,.448f,6f,
                        row==1 ? stone : iron,dark);
        }

        void Crane(Vector3 p,int side)
        {
            float h=R(11,17);
            Vector3 top=p+h*Y;
            Box(p,5.8f,1.8f,5.8f,iron);
            for(int s=-1;s<=1;s+=2)
            {
                for(int t=-1;t<=1;t+=2)
                {
                    var offset=X*s+Z*t;
                    Beam(p+offset*2.28f,top+offset*1.1f,.46f,.46f,rust);
                }
                for(int level=0;level<4;level++)
                {
                    float a=level*.25f,b=a+.25f;
                    Vector3 lo=p+Y*(a*h),hi=p+Y*(b*h);
                    float r=2.28f-1.18f*a, r2=2.28f-1.18f*b;
                    Beam(lo+(X*s-Z)*r,hi+(X*s+Z)*r2,.19f,.19f,iron);
                    Beam(lo+(Z*s-X)*r,hi+(Z*s+X)*r2,.19f,.19f,iron);
                }
            }
            Box(top,5.3f,.63f,5.3f,ochre);
            Box(top+Y*1.38f,3.4f,2.2f,3.2f,rust);
            Box(top+Y*1.74f-X*(.28f*side),3.51f,.82f,3.31f,glass);
            Vector3 pivot=top+Y*2.72f, arm=(-X*side+Z*R(-.9f,.9f)).normalized;
            Vector3 tip=pivot+arm*12+Y*3, peak=pivot+Y*6, ballast=pivot-arm*5;
            Box(pivot,4,.48f,4,iron);
            Beam(pivot,tip,1.1f,.74f,ochre);
            Beam(pivot,peak,.54f,.56f,iron);
            Beam(pivot,ballast,1.25f,.76f,rust);
            Box(ballast-Y*.61f,2.6f,2.2f,2.5f,dark);
            Beam(peak,ballast,.085f,.085f,dark);
            Beam(peak,tip,.085f,.085f,dark);
            Box(peak+Y*.26f,.39f,.55f,.39f,signal);
            Vector3 magnet=tip-Y*R(6,10);
            Beam(tip,magnet,.09f,.09f,dark);
            Drum(magnet,Y,1.17f,.58f,ochre,dark);
        }

        // Break up the rail silhouette with short runs of scavenged panels.
        // Follow the same two-metre chords as the collision boundary.
        void Hoarding(Vector3 a,Vector3 b,int side)
        {
            Vector3 p=(a+b)*.5f+X*(side*.33f);
            float h=R(1.14f,1.93f),w=(b-a).magnitude;
            var rot=Quaternion.LookRotation(b-a)*Quaternion.Euler(R(-7,7),0,R(-5,5));
            Color32 metal=Salvage();
            Box(p+Y*(h*.46f),.08f,h,w,metal,rot);
            for(int i=0;i<6;i++)
            {
                var off=new Vector3(-side*.064f,0,w*((i+.5f)/6-.5f));
                Box(p+Y*(h*.46f)+rot*off,.08f,h,.076f,iron,rot);
            }
            Box(p+Y*(h*.46f)+rot*(Y*(h*.5f)),.19f,.095f,w,rust,rot);
        }

        // A battered tyre with a genuine open bore, visible from overhead.
        void Tyre(Vector3 p,float r,Quaternion q)
        {
            Color32 rubber=new(51,47,45,255);
            Vector3 v=q*X*r,half=q*Y*(r*.34f);
            for(int i=1;i<=8;i++)
            {
                float a=i*PI/4;
                Vector3 u=q*new Vector3(Cos(a),0,-Sin(a))*r;
                Quad(p+v-half,p+u-half,p+u+half,p+v+half,rubber);
                Quad(p+v+half,p+u+half,p+u*.56f+half,p+v*.56f+half,dark);
                Quad(p+u*.56f-half,p+v*.56f-half,p+v*.56f+half,p+u*.56f+half,rubber);
                v=u;
            }
        }

        void Boulder(Vector3 p,float r)
        {
            Color32 tone=rng.Next(2)==0 ? new Color32(99,83,70,255) : stone;
            float y=R(.6f,1.31f)*r;
            Vector3 highest=p+new Vector3(R(-.2f,.2f)*r,y,R(-.22f,.22f)*r);
            Vector3 start=p+X*r, low=start, peak=p+X*(r*.56f)+Y*(y*.8f),first=peak;
            for(int i=1;i<=6;i++)
            {
                float a=i*PI/3;
                Vector3 dir=new(Cos(a),0,-Sin(a));
                var bottom=i==6 ? start : p+dir*(r*R(.7f,1.14f));
                var top=i==6 ? first : p+dir*(r*R(.36f,.81f))+Y*(y*R(.54f,.91f));
                Quad(low, bottom, top, peak, tone);
                int k=pos.Count;
                pos.Add(peak); pos.Add(top); pos.Add(highest);
                var n=Vector3.Cross(top-peak,highest-peak).normalized;
                for(int j=0;j<3;j++) { normals.Add(n); colors.Add(tone); indices.Add(k+j); }
                low=bottom; peak=top;
            }
        }

        void Wreck(Vector3 p,Quaternion q)
        {
            Vector3 x=q*X, y=q*Y, z=q*Z;
            var paint=rng.Next(2)==0 ? rust : new Color32(84,105,107,255);
            Box(p+y*.53f,1.81f,.65f,4.35f,paint,q);
            Box(p+y*.96f-z*.27f,1.59f,.69f,2.25f,glass,q);
            Box(p+y*1.35f-z*.32f,1.68f,.13f,2.14f,paint,q);
            Box(p+y*.68f+z*2.15f,1.51f,.28f,.12f,dark,q);
            Box(p+y*.42f+z*2.23f,1.94f,.17f,.21f,iron,q);
            for(int s=-1;s<=1;s+=2)
            {
                Box(p+x*(s*.805f)+y*1.07f-z*.46f,.09f,.58f,.13f,paint,q);
                Box(p+x*(s*.69f)+y*.72f+z*2.23f,.33f,.21f,.09f,stone,q);
                for(int t=-1;t<=1;t+=2)
                    Drum(p+x*(.86f*s)+y*.31f+z*(t*1.39f),x,.424f,.27f,dark,iron);
            }
        }

        void Verge(float a,float b,int side)
        {
            Vector3 outwards=X*side;
            for(float z=a;z<b;z+=2)
            {
                var left=Edge(z,side);
                var right=Edge(Min(z+2,b),side);
                var along=(right-left).normalized;
                int j=RoundToInt((z-a)*.5f);
                Railing(left+outwards*.46f,right+outwards*.46f,RoundToInt(z*.5f));
                if((j+side*2+10)%10<3) Hoarding(left+outwards*.46f,right+outwards*.46f,side);
                // Mixed-size fragments connect the taller heaps and wrecks.
                for(int n=0;n<3;n++)
                {
                    float d=R(1.14f,3.98f);
                    var p=Vector3.Lerp(left,right,R(0,1))+outwards*d-Y*.16f;
                    Boulder(p,R(.26f,Min(d*.5f,.94f)));
                }
                if(j%2!=0) continue;
                var center=(left+right)*.5f+outwards*R(2.62f,3.45f);
                int kind=rng.Next(8);
                if(kind==0 && z>a+2 && z<b-2)
                    Wreck(center,Quaternion.LookRotation(along)*Quaternion.Euler(R(-5,8),R(-9,9),R(-14,14)));
                else if(kind==1 || kind==2)
                {
                    for(int i=0;i<3;i++)
                        Tyre(center+Y*(.15f+i*.41f),.61f,Quaternion.Euler(0,R(-12,12),i==2 ? 8 : 0));
                    Tyre(center+along*1.08f+Y*.24f,.59f,Quaternion.Euler(34,R(0,180),17));
                    Box(center-along*1.1f+Y*.34f,1.1f,.91f,1.22f,rust,Quaternion.LookRotation(along));
                }
                else if(kind==3)
                    Boulder(center-Y*.18f,R(1.28f,1.73f));
                else ScrapHeap(center,R(1.03f,1.44f));
            }
        }

        public void Bank(int sector,int side,float a,float b)
        {
            BankGround(a,b,side);
            float mid=(a+b)*.5f;
            for(int i=0;i<10;i++)
            {
                float r=R(2.4f,6.8f);
                var p=new Vector3(side*R(44,55),R(1,3),R(a,b));
                Box(p,r*1.6f,r*2,r*1.2f,Salvage(),Quaternion.Euler(R(-18,20),R(0,90),R(-20,25)));
            }
            if((sector+(side==1 ? 1 : 0))%3==0)
                Crane(new Vector3(side*39f,.39f,mid+R(-7,7)),side);
            Flush(Layer.Ridge);

            Verge(a,b,side);
            for(int i=0;i<4;i++)
            {
                var p=new Vector3(side*R(30,34),0,Lerp(a,b,(i+.5f)*.25f));
                int kind=(sector*7+i+(side==1 ? 2 : 0))%5;
                if(kind==0) Truck(p+Y*1.05f,side);
                else if(kind==1) Stockpile(p);
                else ScrapHeap(p,R(1.4f,3.18f));
            }
            Flush(Layer.Yard);

            Dust(new Vector3(side*29f,.08f,mid+R(-16,16)),9);
            Dust(new Vector3(side*36f,.59f,mid+R(-16,16)),7);
            Flush(Layer.Sand);
        }

        public void Endcap(float z,int sign)
        {
            var a=Edge(z,-1);
            var b=Edge(z,1);
            int steps=CeilToInt((b.x-a.x)*.5f);
            Vector3 offset=Z*(sign*.5f);
            for(int i=0;i<steps;i++)
                Railing(Vector3.Lerp(a,b,(float)i/steps)+offset,Vector3.Lerp(a,b,(float)(i+1)/steps)+offset,i);
            Flush(Layer.Yard);

            // Match every bank vertex along the seam. The apron remains
            // open above for the scripted approach and extraction flights.
            var rim=new Vector3[14];
            for(int i=0;i<=6;i++)
            {
                rim[6-i]=Slope(z,-1,i);
                rim[7+i]=Slope(z,1,i);
            }
            for(int row=0;row<4;row++)
            {
                float distance=row switch {0=>18,1=>40,2=>71,_=>155};
                var previous=rim[0];
                for(int i=0;i<rim.Length;i++)
                {
                    Vector3 v=rim[i];
                    float h=row switch {0=>.12f,1=>R(1,6),2=>R(9,24),_=>1};
                    Vector3 u=new(v.x,h,z+distance*sign);
                    if(i>0)
                    {
                        if(sign>0) Quad(previous,rim[i-1],u,v,stone);
                        else Quad(previous,v,u,rim[i-1],stone);
                    }
                    previous=v;
                    rim[i]=u;
                }
            }
            for(int i=-3;i<=3;i++)
                ScrapHeap(new Vector3(i*8f,.2f,z+sign*R(12,21)),R(2.1f,4.6f));
            Flush(Layer.Ridge);
        }
    }
}
}

