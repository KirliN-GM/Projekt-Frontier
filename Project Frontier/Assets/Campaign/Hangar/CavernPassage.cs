namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// A passage is grown around the actual route. No additional solids, spawn
// positions, invisible planes or camera blockers. The overhead view removes
// the vault, including hanging growths, but keeps the low banks as landmarks.
public sealed class CavernPassage : MonoBehaviour
{
    Material wall,shadow;
    Mesh gallery,penumbra;
    public static void Build(Transform world,int map)
    {
        if (!world || world.GetComponent<CavernPassage>()) return;
        (int start,int end) = map switch {2=>(53,87),5=>(49,97),6=>(252,302),9=>(103,145),_=>(0,0)};
        if (end<=start) return;
        var shader=Resources.Load<Shader>("CavernRock");
        if (!shader || !shader.isSupported) return;
        var cave=world.gameObject.AddComponent<CavernPassage>();
        var art=new Arch(map,start,end);
        cave.wall=new Material(shader){name="Passage / relief"};
        cave.wall.SetTexture("_Stone",Resources.Load<Texture2D>("DuneCliffRelief"));
        cave.wall.SetVector("_Cave",new Vector4(start,end,map==6?1:0,map==9?1:0));
        cave.wall.SetColor("_Mist",map switch {
            2=>new Color(.72f,.45f,.29f),5=>new Color(.18f,.31f,.23f),
            6=>new Color(.31f,.6f,.76f),_=>new Color(.055f,.06f,.18f)});
        cave.gallery=art.Rock();
        cave.Attach(cave.gallery,cave.wall);
        var shadeShader=Resources.Load<Shader>("CavernShade");
        if (map!=2 && shadeShader && shadeShader.isSupported)
        {
            cave.shadow=new Material(shadeShader){name="Passage / penumbra"};
            cave.penumbra=art.Shade();
            cave.Attach(cave.penumbra,cave.shadow);
        }
    }

    void Attach(Mesh m,Material material)
    {
        var g=new GameObject(m.name,typeof(MeshFilter),typeof(MeshRenderer));
        g.transform.SetParent(transform,false);
        g.GetComponent<MeshFilter>().sharedMesh=m;
        var batch=g.GetComponent<MeshRenderer>();
        batch.sharedMaterial=material;
        batch.receiveShadows=false;
        batch.shadowCastingMode=ShadowCastingMode.Off;
        batch.lightProbeUsage=LightProbeUsage.Off;
        batch.reflectionProbeUsage=ReflectionProbeUsage.Off;
    }
    void OnDestroy()
    {
        if(wall) Destroy(wall);
        if(shadow) Destroy(shadow);
        if(gallery) Destroy(gallery);
        if(penumbra) Destroy(penumbra);
    }

    sealed class Arch
    {
        readonly int map,start,end;
        readonly System.Random random;
        readonly Color32 stone,vein,light;
        readonly List<Vector3> pos=new(17000);
        readonly List<Vector2> uv=new(17000);
        readonly List<int> tri=new(45000);
        readonly List<Color32> col=new(17000);
        readonly bool low;
        static readonly Vector3 Y=Vector3.up;
        static Vector3 P(float x,float y,float z)=>new(x,y,z);
        float R(float a,float b)=>Lerp(a,b,(float)random.NextDouble());
        float Center(float z)=>map==2?DuneWorld.Center(z):ColonyPath.Center(z);
        float Width(float z)=>map==2?DuneWorld.HalfWidth(z):ColonyPath.Width(z);
        float FloorAt(float z)=>map==2?KhepriRoute.Floor(z):ColonyTraversal.Height(z);
        Vector3 At(float z,float u,float y)=>P(Center(z)+u*Width(z),FloorAt(z)+y,z);

        public Arch(int id,int first,int last)
        {
            map=id; start=first; end=last;
            low=LocalGameSettings.Quality==0;
            random=new System.Random(1791+id*563);
            stone=map switch {2=>new(185,124,80,255),5=>new(103,117,69,255),
                6=>new(120,196,230,255),_=>new(95,78,142,255)};
            vein=map switch {2=>new(203,114,50,255),5=>new(103,69,45,255),
                6=>new(167,217,248,255),_=>new(151,95,193,255)};
            light=map switch {2=>new(255,152,47,18),5=>new(180,237,62,18),
                6=>new(110,237,254,18),_=>new(70,253,218,18)};
        }

        void Vertex(Vector3 p,Color32 c,float height)
        {
            pos.Add(p); col.Add(c); uv.Add(new Vector2(height,p.z-start));
        }
        void Quad(int a,int b,int c,int d)
        {
            tri.Add(a);tri.Add(b);tri.Add(c);
            tri.Add(a);tri.Add(c);tri.Add(d);
        }
        Mesh EndMesh(string name)
        {
            var m=new Mesh {name=name};
            if(pos.Count>=65535) m.indexFormat=IndexFormat.UInt32;
            m.SetVertices(pos);m.SetUVs(0,uv);m.SetColors(col);m.SetTriangles(tri,0);
            m.UploadMeshData(true);
            pos.Clear();uv.Clear();tri.Clear();col.Clear();
            return m;
        }
        // A broad vault with thick, irregular mouths and an unbroken outer
        // skin. The profile remains vertical until well above all encounters.
        public Mesh Rock()
        {
            const int arch=16, n=arch+7;
            int stations=(end-start)/2;
            int previousRing=0;
            for(int i=0;i<=stations;i++)
            {
                float z=start+i*2;
                float center=Center(z),width=Width(z),floor=FloorAt(z);
                float y=9.4f+Sin(z*.39f)*.67f;
                int first=pos.Count;
                for(int outer=0;outer<2;outer++)
                for(int k=0;k<n;k++)
                {
                    bool side=k<3 || k>n-4;
                    float a=PI*Clamp01((k-3f)/arch);
                    float u=-Cos(a);
                    int row=Min(k,n-1-k);
                    float h=side? (row==0?-1.5f:row==1?1.57f:4.15f):Lerp(6.6f,y,Sin(a));
                    float thick=outer==0?0:R(2.1f,5.2f);
                    float x=center+u*(width+R(.035f,.46f)+thick);
                    if(!side) x+=R(-.38f,.38f)*Sin(a);
                    h+=R(-.38f,.44f)+thick*Sin(a);
                    float zz=z+(side?0:R(-.57f,.57f)*Sin(a));
                    Color32 tint=Color32.Lerp(stone,vein,R(0,.37f));
                    if(outer==1 && map==5) tint=new Color32(92,144,74,255);
                    if(outer==1 && map==6) tint=new Color32(210,233,247,255);
                    Vertex(P(x,h+floor,zz),tint,h);
                    int j=pos.Count-1;
                    // Decorative meshes live between stations in this same
                    // buffer. Connect to the previous shell, never a hanging
                    // crystal or a growth from the opposite wall.
                    int previous=previousRing+outer*n+k;
                    if(i>0&&k>0)Quad(j-1,j,previous,previous-1);
                    if(outer==1&&k>0&&(i==0||i==stations))
                        Quad(j-1,j,j-n,j-n-1);
                }

                previousRing=first;
                // Warm the desert's existing baked shadow map in the same
                // build pass; no projector, extra texture or dynamic light.
                if(map==2) DuneWorld.Shade(center-.33f,z,width+1,1.96f,.9f);
                if(i==0||i==stations||i%(low?5:3)==0)
                {
                    int rings=map==5?3:1;
                    for(int l=0;l<rings;++l)
                    {
                        Vector3 previous=default;
                        for(int k=3;k<n-3;k++)
                        {
                            float t=k-3;
                            float dz=l*.5f+.31f*Sin(t*1.7f+l*2)+(i==0?-.3f:i==stations?.28f:0);
                            Vector3 p=pos[first+k]+P(0,-.17f-.22f*Cos(t*1.7f+l*2),dz);
                            if(k>3)
                            {
                                float radius=map==5?.31f-l*.061f:map==6?.102f:.17f;
                                Tube(previous,p,radius,radius,map==6?light:vein);
                            }
                            previous=p;
                        }
                    }
                }
                if(i==0||i==stations) continue;
                int groups=low?2:4;
                for(int s=0;s<groups;s++)
                {
                    int k=random.Next(5,n-5);
                    Vector3 roof=pos[first+k];
                    if(map==5 || map==9) Roots(roof);
                    else Crystal(roof);
                }
                for(int sign=-1;sign<=1;sign+=2)
                {
                    // Crystals and bioluminescent shelf fungi at eye level.
                    // Conform to the outer sill and leave both lanes free.
                    float y0=R(1.2f,3.8f);
                    var root=At(z,sign,y0)+Vector3.right*(.39f*sign);
                    if(map==9 || map==5)
                    {
                        for(int j=0;j<(low?2:4);j++)
                        {
                            float radius=R(.28f,.61f);
                            Vector3 p=root+P(-.32f*sign,j*.34f,.13f*Sin(j*2.7f));
                            Tube(p-Y*.11f,p,radius*.18f,radius,light,9,false);
                            Tube(p,p+Y*.14f,radius,radius*.026f,vein,9,false);
                        }
                    }
                    else
                    {
                        for(int j=0;j<3;j++)
                        {
                            Vector3 p=root+P(-.63f*sign,.14f+j*.52f,(j-1)*.49f);
                            var top=Vector3.Lerp(root,p,.86f);
                            Tube(root,top,.16f,.115f,vein,5,false);
                            Tube(top,p,.115f,.01f,light,5,false);
                        }
                    }
                }
            }
            return EndMesh("Passage / vault "+map);
        }

        void Crystal(Vector3 p)
        {
            float floor=FloorAt(p.z);
            int count=map==6?5:3;
            for(int j=0;j<count;j++)
            {
                Vector3 root=p+P(R(-.62f,.62f),.71f,R(-.58f,.58f));
                float h=Max(floor+6.01f,p.y-R(.55f,map==6?3.5f:2.5f));
                Vector3 tip=P(root.x+R(-.48f,.48f),h,root.z);
                float r=R(.13f,map==6?.52f:.9f);
                Vector3 joint=Vector3.Lerp(root,tip,map==6?.62f:.8f);
                Tube(root,joint,r,r*.49f,j==0?stone:vein);
                Tube(joint,tip,r*.49f,.011f,j==0?light:vein);
            }
        }

        void Roots(Vector3 p)
        {
            float floor=FloorAt(p.z);
            for(int j=0;j<(low?2:4);j++)
            {
                float a=R(0,6.28f);
                float h=Min(Max(.18f,p.y-floor-6.04f),R(.81f,3.8f));
                Vector3 q=p+Y*.62f;
                for(int k=1;k<=5;k++)
                {
                    Vector3 next=p+P(.36f*Sin(a+k*1.4f),-h*k*.2f,.21f*Cos(a+k*1.4f));
                    Tube(q,next,.105f-k*.014f,.093f-k*.014f,map==9 && k==4?light:vein,5);
                    q=next;
                }
                if(j%2==0)
                {
                    float r=map==9?.24f:.12f;
                    Tube(q+Y*.35f,q+Y*.16f,.04f,r,light,8);
                    Tube(q+Y*.16f,q,r,.016f,light,8);
                }
            }
        }

        void Tube(Vector3 p,Vector3 q,float a,float b,Color32 color,int sides=6,bool roof=true)
        {
            int k=pos.Count;
            Quaternion frame=Quaternion.FromToRotation(Y,q-p);
            float h=roof?7:1;
            for(int j=0;j<sides;j++)
            {
                float t=2*PI*j/sides;
                Vector3 dir=frame*P(Cos(t),0,Sin(t));
                Vertex(p+a*dir,color,h);
                Vertex(q+b*dir,color,h);
                int n=k+j*2,m=k+((j+1)%sides)*2;
                Quad(n,n+1,m+1,m);
            }
        }

        // Soft-shadow receiver follows the deck in one-metre intervals.
        // Fade at both mouths so the transition reads while running.
        public Mesh Shade()
        {
            for(int z=start-3;z<=end+3;z++)
            {
                float fade=SmoothStep(0,1,Min(z-start+3,end+3-z)/8f);
                for(int i=0;i<=8;i++)
                {
                    float t=i*.25f-1;
                    float alpha=fade*(.37f+.19f*t*t+.06f*Sin(.41f*z+t*3));
                    var c=new Color32(9,12,25,(byte)(255*alpha));
                    Vertex(At(z,t,.062f),c,0);
                    int n=pos.Count-1;
                    if(z>start-3 && i>0) Quad(n-1,n,n-9,n-10);
                }
            }
            return EndMesh("Passage / indirect shade");
        }
    }
}
}
