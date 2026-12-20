namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// A continuous viaduct above a storm layer. Collision and the patrol director
// read the same centreline as the deck, route markings and guard rails.
public sealed class StratosWorld : MonoBehaviour
{
    Material alloy, sky, previousSky;
    Camera lens;
    Color previousColor;
    CameraClearFlags previousClear;
    bool previousFog;
    float previousFar, power, start;
    Transform dock;
    readonly List<Mesh> owned = new List<Mesh>();
    readonly List<MeshRenderer> nearby = new List<MeshRenderer>();
    int quality=-1;
    static readonly int Flash=Shader.PropertyToID("_Storm"), Mip=Shader.PropertyToID("_Mip"),
        Power=Shader.PropertyToID("_Power");

    public void Build(Camera cam)
    {
        if(alloy || !cam) return;
        var stars=GameObject.Find("OrbitalSky");
        if(stars) stars.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun)
        {
            sun.transform.rotation=Quaternion.LookRotation(new Vector3(.48f,-.21f,-.9f));
            var light=sun.GetComponent<Light>();
            if(light){light.color=new Color(1,.831f,.656f);light.intensity=1.28f;}
        }
        lens=cam;
        previousSky=RenderSettings.skybox;
        previousClear=lens.clearFlags; previousFar=lens.farClipPlane;
        previousColor=lens.backgroundColor; previousFog=RenderSettings.fog;
        RenderSettings.fog=false;
        lens.farClipPlane=520;
        lens.backgroundColor=new Color(.91f,.58f,.33f);
        var sunset=Resources.Load<Shader>("StratosSky");
        if(sunset && sunset.isSupported)
        {
            sky=new Material(sunset){name="Stratos | Over the thunderhead"};
            sky.SetTexture("_Clouds",Resources.Load<Texture2D>("DuneClouds"));
            RenderSettings.skybox=sky;
            lens.clearFlags=CameraClearFlags.Skybox;
        }
        else lens.clearFlags=CameraClearFlags.SolidColor;
        alloy=new Material(Resources.Load<Shader>("StratosAlloy")){name="Stratos | Stormglass"};
        alloy.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        BakeShadows();
        new Aerostat(this).Build();
        Update();
    }

    // The projected bearing rotates a quarter turn until the pickup pad is
    // aligned. It never slides the player or changes the collision surface.
    public void Restore()
    {
        if(start==0) start=Time.unscaledTime+.001f;
    }

    void Update()
    {
        if(!alloy) return;
        int q=LocalGameSettings.Quality;
        if(quality!=q)
        {
            quality=q;
            if(sky) sky.SetFloat(Mip,q==0?1.42f:q==1?.55f:0);
        }
        float t=Repeat(Time.time+4.6f,11.38f);
        float flash=Max(0,1-Abs(t-8.6f)*8)+Max(0,1-Abs(t-8.88f)*3.1f)*.63f;
        alloy.SetFloat(Flash,flash);
        if(sky) sky.SetFloat(Flash,flash);
        if(start!=0 && power<1)
        {
            power=SmoothStep(0,1,Clamp01((Time.unscaledTime-start)*.42f));
            alloy.SetFloat(Power,power);
            if(dock) dock.localRotation=Quaternion.Euler(0,90*power,0);
        }
        if(!lens) return;
        float z=lens.transform.position.z-transform.position.z;
        float range=q==0?93:q==1?130:165;
        foreach(var r in nearby)
        {
            float distance=Abs(r.localBounds.center.z-z);
            bool show=distance<=range+r.localBounds.extents.z;
            if(r.enabled!=show) r.enabled=show;
        }
    }

    // Bake cabinet and pylon shadows into a 256 KiB single-channel field.
    // The projected foot of each lathed pylon is approximated by a box.
    Texture2D shade;
    void BakeShadows()
    {
        const int W=256,H=1024;
        byte[] field=new byte[W*H];
        void Project(float x,float z,float rx,float rz,float h)
        {
            float dx=h*1.21f,dz=-h*2.28f;
            int x0=Max(0,FloorToInt((x-rx+31)*4)),x1=Min(W-1,CeilToInt((x+rx+dx+33)*4));
            int y0=Max(0,FloorToInt((z-rz+dz+19)*3)),y1=Min(H-1,CeilToInt((z+rz+21)*3));
            float sx=1/dx,sz=1/dz;
            for(int j=y0;j<=y1;j++)
            for(int i=x0;i<=x1;i++)
            {
                float u=(i+.5f)*.25f-32-x,v=(j+.5f)/3-20-z;
                float lo=Max((u-rx)*sx,(v+rz)*sz);
                float hi=Min((u+rx)*sx,(v-rz)*sz);
                float t=Clamp01((lo+hi)*.5f);
                float gap=Max(Abs(u-t*dx)-rx,Abs(v-t*dz)-rz);
                float alpha=Clamp01(.72f-gap/(.42f+.61f*t))*(1-.37f*t);
                int k=j*W+i;
                if(alpha*255>field[k])field[k]=(byte)(alpha*255);
            }
        }
        for(int n=1;n<ColonyPath.Count;n++)
        {
            float z=(n-1)*50;
            int sign=n%2==1?-1:1;
            Project(ColonyPath.Center(z+19)+sign*5,z+19,1.92f,1.2f,2.4f);
            Project(ColonyPath.Center(z+33)-sign*5,z+33,1.92f,1.2f,2.4f);
            if(ColonyPath.Fork(n))Project(ColonyPath.Center(z+25),z+25,5.75f,1.2f,2.9f);
        }
        void Edge(float z,float margin,float rx,float rz,float h) =>
            Project(ColonyPath.Center(z)-ColonyPath.Width(z)-margin,z,rx,rz,h);
        for(int j=0;j<5;j++)
        {
            Edge(53.9f+j*9,5.9f,2.62f,2.64f,6.12f);
            Edge(154+j*9.56f,6.58f,3.54f,3.54f,10);
            Edge(204+j*9.82f,3.42f,.83f,.8f,5+j*3.11f);
            Edge(254+j*11.55f,3.25f,.82f,.86f,7.63f);
        }
        for(int j=0;j<3;j++)Edge(103+j*20,2.84f,1.1f,1.58f,j==1?21:10);
        shade=new Texture2D(W,H,TextureFormat.R8,true,true)
        {name="Stratos | Static shade",wrapMode=TextureWrapMode.Clamp,filterMode=FilterMode.Bilinear};
        shade.SetPixelData(field,0);
        shade.Apply(true,true);
        alloy.SetTexture("_Shade",shade);
    }

    void OnDestroy()
    {
        if(lens)
        {
            lens.clearFlags=previousClear; lens.farClipPlane=previousFar;
            lens.backgroundColor=previousColor; RenderSettings.fog=previousFog;
        }
        if(sky && RenderSettings.skybox==sky) RenderSettings.skybox=previousSky;
        if(sky) Destroy(sky);
        if(shade) Destroy(shade);
        if(alloy) Destroy(alloy);
        foreach(var m in owned) if(m) Destroy(m);
    }

    sealed class Aerostat
    {
        readonly StratosWorld site;
        readonly List<Vector3> pos=new(16384), normal=new(16384);
        readonly List<Vector2> uv=new(16384);
        readonly List<Color32> color=new(16384);
        readonly List<int> index=new(24576);
        readonly System.Random random=new System.Random(68034);
        static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
        static readonly Color32
            Night=new(44,56,87,255), Steel=new(86,106,141,255),
            Bone=new(220,212,190,255), Frost=new(156,181,201,255), Gold=new(236,156,61,255),
            Rust=new(187,79,43,255), Glass=new(29,82,111,85),
            Ice=new(59,243,250,32), Candle=new(255,187,86,32), Beacon=new(243,132,46,19),
            Leaf=new(46,125,124,255), Tip=new(173,218,141,255), Live=new(211,219,255,1),
            Kite=new(251,127,45,46), Wire=new(51,63,82,46);
        public Aerostat(StratosWorld owner) => site=owner;
        float Rand(float min,float max)=>min+(float)random.NextDouble()*(max-min);
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        static Vector3 Radial(float r)=>P(Cos(r),0,Sin(r));
        static float Lane(float z)=>ColonyPath.Center(z);
        static float Half(float z)=>ColonyPath.Width(z);
        static Vector3 Bank(float z,int s,float y=0,float margin=0)=>P(Lane(z)+s*(Half(z)+margin),y,z);

        Transform Finish(string title,bool detail=false)
        {
            var mesh=new Mesh{name="Stratos | "+title};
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

        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool tri=false,float gust=0,float next=0)
        {
            Vector3 n=Vector3.Cross(b-a,c-a).normalized;
            int k=pos.Count;
            void Append(Vector3 p,float w)
            {
                Vector2 st=paint.a==46 ? new Vector2(w,0) :
                    paint.a==150 ? new Vector2(p.x-Lane(p.z),Half(p.z)) :
                    Abs(n.y)>.78f ? new Vector2(p.x,p.z) :
                    new Vector2(p.z*n.x-p.x*n.z,p.y);
                Vertex(p,n,paint,st);
            }
            Append(a,gust);Append(b,gust);Append(c,next);
            index.Add(k);index.Add(k+1);index.Add(k+2);
            if(!tri)
            {
                Append(d,next);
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

        void Decal(Vector3 p,float r,float w,Color32 paint,int n,int skips=0)
        {
            Vector3 a=X;
            for(int k=0;k<n;k++)
            {
                var b=Radial((k+1)*(2*PI/n));
                if(skips==0 || k%skips!=0) Face(p+a*r,p+b*r,p+b*(r+w),p+a*(r+w),paint);
                a=b;
            }
        }

        void Deck(int z0,int z1,int sector)
        {
            Color32 trim=sector==1?Ice:sector==2?Candle:sector==3?Gold:sector==4?Ice:Beacon;
            Color32 plate=sector==0 ? new Color32(133,143,161,150) : sector==1 ? new Color32(118,163,168,150) :
                sector==2 ? new Color32(130,131,153,150) : sector==3 ? new Color32(103,117,146,150) :
                sector==4 ? new Color32(157,157,167,150) : new Color32(116,131,162,150);
            for(int z=z0;z<z1;z+=2)
            {
                const float skirt=.58f;
                Vector3 a=Bank(z,-1,0,skirt),b=Bank(z+2,-1,0,skirt);
                Vector3 c=Bank(z+2,1,0,skirt),d=Bank(z,1,0,skirt);
                Face(a,b,c,d,plate);
                for(int s=-1;s<=1;s+=2)
                {
                    Vector3 p=Bank(z,s),q=Bank(z+2,s);
                    Vector3 outer=p+X*(.48f*s),end=q+X*(.48f*s);
                    if(s>0)Face(outer,end,end-Y*2.35f,outer-Y*2.35f,Steel);
                    else Face(end,outer,outer-Y*2.35f,end-Y*2.35f,Steel);
                    Bar(outer+Y*.1f,end+Y*.1f,.72f,Night,.28f);
                    Bar(outer+Y*1.12f,end+Y*1.12f,.117f,Frost);
                    Bar(outer+Y*.64f,end+Y*.64f,.064f,Gold);
                    if(z%4==0)
                    {
                        Box(outer+Y*.6f,.2f,1.3f,.23f,Steel);
                        Box(outer+Y*1.24f,.22f,.093f,.24f,trim);
                    }
                    var i=p-X*(1.55f*s);
                    var j=q-X*(1.55f*s);
                    Bar(i+Y*.003f,j+Y*.003f,.56f,Night,.005f);
                    Bar(i+Y*.009f,j+Y*.009f,.064f,trim,.004f);
                    if(z%6==0)
                    {
                        var mid=Vector3.Lerp(p,q,.5f)+Y*.009f;
                        for(int k=0;k<4;k++)
                        {
                            var head=mid-Z*(.36f*k)-X*(.34f*s);
                            Bar(head,head-X*(s*.76f)+Z*.25f,.144f,Gold,.005f);
                        }
                    }
                }
            }
            Finish("Flight deck "+(sector+1));
            // Beacons in the lane, longitudinal expansion joints and recessed
            // grilles keep the crossing legible at the overhead camera angle.
            for(int z=z0;z<z1-2;z+=6)
            {
                if(z<4 || z>248)continue;
                for(int s=-1;s<=1;s+=2)
                {
                    var c=P(Lane(z),.009f,z);
                    for(int i=0;i<2;i++)
                    {
                        var tip=c+Z*(i*.52f);
                        Bar(tip,tip+P(s*.61f,0,-.32f),.117f,i==0?Steel:Ice,.005f);
                    }
                    var edge=c+X*(s*8.76f);
                    Box(edge,1.75f,.009f,2.24f,Night);
                    for(int i=0;i<8;i++)
                        Box(edge+P(0,.009f,-.89f+.252f*i),1.52f,.005f,.135f,Steel);
                    Box(edge+X*(.92f*s),.079f,.014f,2.24f,trim);
                }
            }
            Finish("Service plates "+(sector+1),true);
        }

        void Pad(Vector3 center,bool crown)
        {
            Decal(center,6,.22f,Frost,64);
            Decal(center,6.37f,.125f,crown?Beacon:Ice,64,8);
            Decal(center,7.17f,.52f,Night,64);
            for(int i=0;i<24;i++)
            {
                float t=PI*i/12;
                Vector3 v=Radial(t),w=Radial(t+PI*.5f);
                if(crown)
                    Bar(center+v*7.82f,center+v*8.2f,.15f,Gold,.007f);
                else
                    Bar(center+v*7.34f,center+v*7.62f,.14f,Ice,.007f);
                if(i%6!=0) continue;
                Bar(center+v*4.68f-w*.58f,center+v*4.68f+w*.58f,.33f,Bone,.008f);
                Bar(center+v*4.54f,center+v*3.48f,.33f,Bone,.008f);
            }
        }

        void Heliostat()
        {
            Pad(P(0,.014f,-7.55f),false);
            var p=P(Lane(277),.014f,277);
            // Inscribed meridians and large relay contacts form the antenna crown.
            Decal(p,14.21f,.31f,Night,96);
            Decal(p,13.95f,.106f,Ice,96,12);
            Decal(p,14.57f,.44f,Frost,96,8);
            Decal(p,10.48f,.07f,Bone,96);
            Decal(p,5.51f,.21f,Gold,64,8);
            Decal(p,5.82f,.066f,Candle,64);
            for(int i=0;i<24;i++)
            {
                var outwards=Radial(PI*i/12);
                Bar(p+outwards*12.69f,p+outwards*13.85f,.136f,Frost,.007f);
                if(i%3==0)
                {
                    Bar(p+outwards*6.13f,p+outwards*10.36f,.56f,Night,.006f);
                    Bar(p+outwards*6.13f+Y*.007f,p+outwards*10.36f+Y*.007f,.077f,Beacon,.004f);
                }
            }
            Finish("Polar alignment");
            Pad(Y*.015f,true);
            for(int j=0;j<20;j++)
            {
                Vector3 v=Radial(j*PI*.1f);
                Bar(v*7.24f+Y*.026f,v*7.6f+Y*.026f,.32f,j%5==0?Ice:Beacon,.007f);
            }
            site.dock=Finish("Signal lock");
            site.dock.localPosition=Z*305;
        }

        void Cable(Vector3 a,Vector3 b,float depth,bool banner)
        {
            Vector3 old=a;
            float previous=0;
            float thickness=banner?.23f:.034f;
            for(int j=1;j<=14;j++)
            {
                float t=j/14f;
                float bend=banner?t:4*t*(1-t);
                var p=Vector3.Lerp(a,b,t)-Y*(depth*bend);
                Color32 shade=banner ? Kite : Wire;
                Face(old-Y*thickness,old+Y*thickness,p+Y*thickness,p-Y*thickness,shade,false,previous,bend);
                Face(old+Y*thickness,old-Y*thickness,p-Y*thickness,p+Y*thickness,shade,false,previous,bend);
                previous=bend;
                old=p;
            }
        }

        void Gondola(Vector3 p,int side)
        {
            // Bronze docking clamps and a wrap-around glass observation cabin.
            Box(p,5.4f,1.52f,10.1f,Night);
            Box(p+Y*.25f,5.75f,.3f,10.35f,Gold);
            Box(p+Y*1.52f,5.04f,1.74f,9.87f,Glass);
            Box(p+Y*2.55f,5.28f,.47f,10.17f,Bone);
            Box(p+Y*2.87f,4.01f,.26f,8.36f,Steel);
            for(int k=-2;k<=2;k++)
            {
                var rib=p+Z*(2.45f*k);
                Box(rib+Y*1.58f,5.2f,1.72f,.134f,Frost);
                Box(rib+Y*.83f,5.22f,.094f,1.43f,Ice);
            }
            for(int s=-1;s<=1;s+=2)
            {
                var end=p+Z*(5.17f*s);
                Box(end+Y*.034f,5.21f,1.11f,.26f,Rust);
                Box(end+Y*1.35f,4.54f,.195f,.216f,Candle);
                Bar(end+Y*2.61f,p+Y*6.36f+Z*(s*1.36f),.19f,Steel);
                Shell(p+Z*(s*2.8f)-Y*1.61f,.93f,1.26f,1.5f,Steel,8);
                Shell(p+Z*(s*2.8f)-Y*1.74f,.17f,1.26f,1.26f,Ice,8);
            }
            Box(p+Y*6.28f,1.5f,.64f,3.54f,Gold);
            Box(p+Y*6.75f,1.36f,.44f,14.53f,Steel);
            Box(p+Y*3.31f+X*(side*2.2f),.2f,1.25f,.2f,Night);
        }

        void Garden(Vector3 p,int side)
        {
            Shell(p,.88f,2.72f,2.35f,Night,10,true);
            Shell(p+Y*.48f,.09f,2.57f,2.56f,Ice,10);
            for(int j=0;j<7;j++)
            {
                var o=p+Y*.86f+Radial(2*PI*j/7)*1.62f;
                float h=Rand(1.43f,3.42f);
                Bar(o,o+Y*h,.113f,Leaf);
                for(int k=0;k<8;k++)
                {
                    Vector3 v=Radial(k*2.39996f+j),x=Vector3.Cross(v,Y)*Rand(.18f,.48f);
                    var root=o+Y*(h*(.27f+.083f*k));
                    var tip=root+v*Rand(.89f,1.92f)+Y*Rand(.44f,1.36f);
                    var mid=(root+tip)*.5f+Y*.29f;
                    Face(root,mid-x,tip,mid+x,k%3==0?Tip:Leaf);
                    Face(root,mid+x,tip,mid-x,Leaf);
                }
                Shell(o+Y*h,.46f,.175f,.037f,Candle,6);
            }
            var head=p+Y*6.2f+X*(side*1.31f);
            Bar(p+X*(side*1.31f),head,.28f,Steel);
            Shell(head,.24f,.42f,2.66f,Frost);
            Shell(head+Y*.24f,.14f,2.66f,2.68f,Ice);
            Shell(head+Y*.38f,.085f,2.68f,2.52f,Glass,12,true);
        }


        void Span(Vector3 p,int side,float h,bool antenna)
        {
            // Angled tower legs and suspended distribution rails. All members
            // are outboard so even a close camera can run the full bridge.
            var head=p+Y*h;
            var shift=X*(1.55f*side);
            for(int j=-1;j<=1;j+=2)
            {
                var basePoint=p+Z*(j*1.72f)-Y*4;
                Box(basePoint,2.13f,8.68f,1.3f,Night);
                Bar(basePoint,head+shift,.91f,Bone,1.1f);
                Bar(basePoint-X*(side*.53f),head+shift-X*(side*.53f),.117f,Gold);
                Bar(head+shift,head+P(0,-2.36f,j*3.35f),.37f,Steel);
            }
            Box(head+shift,2.05f,.85f,4.6f,Steel);
            Box(head+shift-Y*.23f,2.11f,.135f,4.65f,Candle);
            if(antenna)
            {
                var target=head+shift+Y*2.7f;
                Ring(target,X*2.05f,Y*2.05f,.29f,Bone,20);
                Ring(target-Z*.17f,X*2.03f,Y*2.03f,.074f,Ice,20);
                Bar(target-Y*2.4f,target+Y*3.21f,.134f,Gold);
                Box(target+Y*3.3f,.23f,.25f,.2f,Candle);
            }
            else
                Cable(head+shift,head+shift+Z*5.73f,1.1f,true);
        }

        void Chamber(Vector3 p,int side,int n)
        {
            // Counterweights, ballast drums and graduated inspection ports.
            var paint=n%2==0?Gold:Rust;
            float h=n%2==0?11.2f:8.3f;
            Shell(p-Y*6.43f,h+6.43f,3.54f,3.54f,Steel);
            Shell(p+Y*h,.96f,3.62f,2.35f,Bone,12,true);
            Shell(p+Y*(h+.82f),1.04f,1.91f,1.91f,Night,12,true);
            Shell(p+Y*(h+1.86f),.16f,1.91f,1.91f,Beacon,12,true);
            for(int i=0;i<4;i++)
            {
                var c=p+Y*(h*(.25f*i+.12f));
                Shell(c,.64f,3.72f,3.72f,paint);
                Shell(c+Y*.64f,.12f,3.72f,3.72f,Candle);
            }
            for(int i=-1;i<=1;i++)
            {
                var guide=p-X*(side*3.74f)+Z*(1.09f*i);
                Box(guide+Y*(h*.48f),.54f,h*1.2f,.61f,Night);
                for(int j=0;j<5;j++)
                    Box(guide+Y*(1.25f+j*1.17f)-X*(side*.31f),.088f,.58f,.33f,j+i<3?Ice:Steel);
            }
        }

        void Sector(int i)
        {
            for(int s=-1;s<=1;s+=2)
            {
                switch(i)
                {
                    case 0:
                        for(int k=0;k<2;k++)
                        {
                            float z=13+23*k+4*s;
                            Vector3 p=Bank(z,s,k==1?.18f:-.5f,7.65f);
                            Gondola(p,s);
                            var gantry=p+Z*6.28f;
                            Box(gantry+Y*1.97f,1.04f,10,1.04f,Steel);
                            Bar(gantry+Y*1.09f,gantry+Y*6.35f+Z*4.74f,.43f,Gold);
                            Box(gantry+Y*6.9f,2.61f,1,1.4f,Night);
                            Box(gantry+Y*7.45f,2.72f,.13f,1.5f,Ice);
                            Bar(gantry+Y*6.9f,gantry+Y*6.9f+Z*14,.24f,Night);
                            var pad=Bank(z,s,-.78f,5.3f);
                            Box(pad,11.23f,1.4f,14.2f,Steel);
                        }
                        Span(Bank(47,s,0,2.66f),s,7.82f,false);
                        break;
                    case 1:
                        for(int j=0;j<5;j++)
                        {
                            float z=55+j*9+s*1.1f;
                            var p=Bank(z,s,-.61f,5.9f);
                            Garden(p,s);
                            Box(p-Y,12,1.82f,8.99f,Frost);
                            Box(p+X*(s*4.01f),.62f,1.78f,10.2f,Leaf);
                        }
                        break;
                    case 2:
                        for(int j=0;j<3;j++)
                        {
                            float z=103+j*20;
                            var p=Bank(z,s,0,2.84f);
                            float h=j==1?21:10;
                            Span(p,s,h,false);
                            if(j==2)continue;
                            var next=Bank(z+20,s,j==0?21:10,4.39f);
                            for(int k=0;k<3;k++)
                            {
                                Vector3 a=p+Y*(h-k*.45f)+X*(1.55f*s),b=next-Y*(k*.45f);
                                Cable(a,b,3.36f,false);
                            }
                            for(int k=1;k<5;k++)
                            {
                                float f=.2f*k;
                                var anchor=Vector3.Lerp(p+Y*h+X*(1.55f*s),next,f)-Y*(3.36f*4*f*(1-f));
                                var basePoint=Bank(z+k*4,s,0,1.8f);
                                Bar(basePoint,anchor,.14f,Steel);
                                Box(basePoint,.45f,1.59f,.54f,Gold);
                            }
                        }
                        break;
                    case 3:
                        for(int j=0;j<5;j++)
                        {
                            float z=154+j*9.56f;
                            Vector3 p=Bank(z,s,0,6.58f);
                            Chamber(p,s,j);
                            var outboard=Bank(z,s,0,10.54f);
                            Box(outboard+Y*5.2f,2.54f,22.72f,11.44f,Night);
                            Box(outboard+Y*12.44f-X*(s*1.5f),.48f,1.4f,11.44f,Glass);
                            Box(outboard+Y*11.52f-X*(s*1.5f),.49f,.107f,11.44f,Candle);
                            Bar(outboard+Y*15.25f,p+Y*12.47f-X*(s*5.16f),1,Frost);
                            Bar(p+Y*12.47f-X*(s*5.16f),p+Y*13.8f-X*(s*5.74f),.52f,Gold);
                            Box(p-Y*1.4f,14,2.75f,9.97f,Night);
                        }
                        break;
                    case 4:
                        for(int j=0;j<5;j++)
                        {
                            var p=Bank(204+j*9.82f,s,0,3.42f);
                            Span(p,s,5+j*3.11f,j==4);
                            if(j>2)continue;
                            for(int n=0;n<3;n++)
                            {
                                var step=p+Z*(3.1f*n);
                                Box(step+Y*(j*2+n*.53f),4.9f,.42f,3.2f,Steel);
                                Box(step+Y*(j*2+n*.53f)-X*(s*2.47f),.094f,.12f,3.16f,Ice);
                            }
                        }
                        break;
                    case 5:
                        for(int j=0;j<5;j++)
                        {
                            var p=Bank(254+j*11.55f,s,0,3.25f);
                            Span(p,s,4+Abs(j-2)*1.32f,true);
                            Shell(p-Y*8,9.56f,2,2.31f,Night,10,true);
                            Shell(p+Y*.59f,.22f,2.35f,2.37f,Beacon,10);
                        }
                        break;
                }
            }
            Finish("District "+(i+1),true);
        }

        void Spire(Vector3 p,float h,float r)
        {
            // Recessed windows under each terrace line are visible as blue
            // vertical slits when the sun is behind the buildings.
            int sides=r>3?10:7;
            Shell(p,h,r,r*.79f,Glass,sides,true);
            Shell(p+Y*(h*.73f),h*.075f,r*.96f,r*.96f,Steel,sides);
            Shell(p+Y*(h*.985f),1.08f,r*.96f,r*.76f,Frost,sides,true);
            Shell(p+Y*(h+1),.29f,r*.73f,r*.73f,Candle,sides,true);
            for(int j=0;j<sides;j+=2)
            {
                var v=Radial(j*2*PI/sides);
                Bar(p+v*r,p+v*r*.79f+Y*(h+.5f),.55f,Bone);
            }
            var tip=p+Y*h;
            Bar(tip,tip+Y*7,.23f,Night);
            Box(tip+Y*7,.37f,.55f,.37f,Candle);
        }

        void Island(Vector3 p,float scale,int towers)
        {
            float r=scale;
            Shell(p-Y*r*2.11f,1.8f*r,.074f*r,.83f*r,Night,12);
            Shell(p-Y*r*.32f,r*.24f,r*.91f,r,Steel);
            Shell(p-Y*r*.091f,.1f*r,1.06f*r,1.06f*r,Frost,12,true);
            Shell(p-Y*r*.12f,.041f*r,1.04f*r,1.05f*r,Ice);
            for(int j=0;j<towers;j++)
            {
                var v=Radial(j*2*PI/towers);
                var anchor=p+v*r*.57f;
                Spire(anchor,r*Rand(.49f,1.51f),r*.18f);
                var weight=p+v*r*.74f;
                Bar(weight-Y*(r*.19f),weight-Y*(r*1.51f),r*.078f,Night);
                Box(weight-Y*(r*1.51f),r*.091f,r*.23f,r*.09f,Gold);
            }
            Spire(p,r*Rand(1.81f,2.65f),r*.23f);
        }

        void City()
        {
            for(int side=-1;side<=1;side+=2)
            {
                for(int i=0;i<7;i++)
                {
                    float z=i*75-89;
                    var p=P(side*Rand(68,125),Rand(-37,3),z+Rand(-14,14));
                    Island(p,Rand(10.47f,17.41f),4);
                    var high=P(side*Rand(138,246),Rand(15,57),z+38);
                    if(i%2==0) Island(high,Rand(16.03f,24.45f),5);
                }
                Finish(side<0?"Western district":"Eastern district");
            }
            Island(P(-25,-14,-89),21.31f,6);
            Island(P(38,12,-151),18.11f,4);
            Island(P(-48,-14,369),16.7f,4);
            Island(P(66,4,383),17.37f,6);
            Finish("Far ports");
        }


        void Signal()
        {
            // The inverted transmitter hangs beyond the end of the arrival
            // lane. Its three split rings remain visible between districts.
            Vector3 p=P(0,29,359);
            Ring(p,X*29,Y*29,2.4f,Steel,56);
            Ring(p-Z*1.28f,X*29,Y*29,.49f,Beacon,56);
            Ring(p-Z*1.1f,X*25,Y*25,.74f,Bone,56);
            Ring(p-Z*1.1f,X*23,Y*23,.34f,Ice,56);
            Ring(p,X*40,Z*33,1.21f,Night,48);
            Ring(p-Y*.83f,X*40,Z*33,.35f,Candle,48);
            for(int i=0;i<24;i++)
            {
                var t=i*PI/12;
                var d=X*Cos(t)+Y*Sin(t);
                Bar(p+d*24.8f,p+d*(i%3==0?35:30.6f),1.81f,i%3==0?Gold:Steel);
                if(i%3==0)
                {
                    Bar(p+d*32-Z*1.1f,p+d*34-Z*1.1f,.77f,Ice);
                    Bar(p+d*22.4f,p+d*25,.8f,Night);
                }
            }
            Shell(p-Y*53,43,.62f,4.14f,Night,12);
            Shell(p-Y*10,8,4.14f,7.23f,Bone,12);
            Shell(p-Y*2,4,7.23f,7.23f,Glass,12);
            Shell(p+Y*2,7,7.23f,6.51f,Steel,12);
            Shell(p+Y*9,13,6.51f,11.24f,Night,12);
            Shell(p+Y*22,4.37f,11.24f,13.47f,Gold,12);
            Shell(p+Y*26,2,13.47f,13.47f,Ice,12,true);
            Shell(p+Y*28,39,4.42f,1.52f,Bone,8,true);
            Shell(p+Y*67,8,1.35f,.2f,Candle,8,true);
            for(int j=0;j<6;j++)
            {
                var y=p+Y*(j*3.13f+5);
                float r=j*1.96f+8.41f;
                Shell(y,.62f,r,r+.21f,Steel,16);
                Shell(y+Y*.62f,.35f,r+.21f,r+.21f,Beacon,16);
            }
            for(int s=-1;s<=1;s+=2)
            {
                var tower=p+X*(33*s)+Z*6-Y*63;
                Spire(tower,74,7.3f);
                Bar(tower+Y*38,p+X*(s*26)-Y*4,2.7f,Bone);
                Cable(tower+Y*71,p+Y*47,8,false);
                Cable(tower+Y*69,p+Y*42,8,false);
            }
            Finish("Inverted relay");
            for(int k=0;k<3;k++)
            {
                Vector3 start=P(48+24*k,114+k*12,397-k*22);
                Bolt(start,P(-41+k*11,-137-k*12,-6),.61f,true);
            }
            Finish("Corona discharge");
        }

        void Bolt(Vector3 a,Vector3 path,float width,bool branch)
        {
            Vector3 previous=a;
            int n=branch?18:8;
            for(int i=1;i<=n;i++)
            {
                var b=a+path*(i/(float)n)+P(Rand(-10,10),Rand(-2,2),Rand(-5,5))*(branch?1:.32f);
                Bar(previous,b,width,Live);
                if(branch && i%5==1)Bolt(b,P(Rand(15,27),Rand(-43,-25),6),width*.44f,false);
                previous=b;
            }
        }

        public void Build()
        {
            for(int k=0;k<6;k++)
            {
                Deck(k==0?-18:k*50,k==5?320:(k+1)*50,k);
                Sector(k);
            }
            // The edge collider at both ends has a visible low parapet.
            for(int j=0;j<2;j++)
            {
                int z=j==0?-18:320;
                float r=Half(z);
                Box(P(0,.14f,z),r*2,.27f,.39f,Night);
                Box(P(0,.83f,z),r*2,.086f,.086f,Frost);
                for(int s=-1;s<=1;s+=2)
                for(int i=1;i<=6;i++)
                {
                    Vector3 p=P(s*i*r/6,.56f,z);
                    Box(p,.187f,1.12f,.217f,Steel);
                    Box(p+Y*.59f,.24f,.08f,.23f,Candle);
                }
            }
            Finish("Berth gates");
            Heliostat();
            City();
            Signal();
        }
    }
}
}
