using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using UnityEngine;
using Frontier.Campaign;
using static UnityEngine.Mathf;

static partial class ColonyBake
{

    // FCO5. Millimetre positions, signed normalized face normals, sRGB paint,
    // chunk-local 16-bit indices. Sectors, cutaways and signal glass can be culled
    // independently, and only the active map has to be decoded in the game.
    readonly record struct Pass(int Sector,int Cut,int Light);
    readonly record struct Vertex(Vector3 P,Vector3 N,Color32 Color);
    sealed class Batch(Pass key)
    {
        public Pass Key=key;
        public List<Vertex> V=new();
        public List<ushort> T=new();
        readonly Dictionary<int,ushort> positions=new();
        public void Add(Vertex v,int id)
        {
            if(!positions.TryGetValue(id,out var index))
            {
                index=checked((ushort)V.Count);
                positions.Add(id,index);
                V.Add(v);
            }
            T.Add(index);
        }
        // The shader originally sampled a detailed floor texture on quads up to
        // 144 m wide. Preserve their footprint, tessellating only the near-ground
        // paint so UE's vertex-colour material can reproduce the projected masks.
        public bool Deck(int[] tri,int j,Vector3[] p,string shader,Color32 paint)
        {
            if(j+5>=tri.Length||tri[j]!=tri[j+3]||tri[j+2]!=tri[j+4])return false;
            Vector3 a=p[tri[j]],b=p[tri[j+1]],c=p[tri[j+2]],d=p[tri[j+5]];
            if(Abs(a.y)>.026f||a.y!=b.y||a.y!=c.y||a.y!=d.y)return false;
            var u=b-a;var v=d-a;
            float cross=Vector3.Cross(u,v).y;
            float minimum=Map==14?5f:12f;
            if(Abs(cross)<minimum||u.sqrMagnitude<.96f||v.sqrMagnitude<.96f)return false;
            if(cross<0)(b,d)=(d,b);
            float step=Map switch {3 or 5=>.45f,4=>.62f,15=>1.15f,_=>.84f};
            int nx=CeilToInt(Max((b-a).magnitude,(d-c).magnitude)/step);
            int ny=CeilToInt(Max((d-a).magnitude,(c-b).magnitude)/step);
            int size=(nx+1)*(ny+1);
            if(size>60000||V.Count+size>65535)return false;
            for(int y=0;y<=ny;y++)
            {
                var from=Vector3.Lerp(a,d,(float)y/ny);
                var to=Vector3.Lerp(b,c,(float)y/ny);
                for(int x=0;x<=nx;x++)
                {
                    var q=Vector3.Lerp(from,to,(float)x/nx);
                    int z=V.Count;
                    V.Add(new(q,Vector3.up,Surface(shader,paint,q,Vector3.up)));
                    if(x==0||y==0)continue;
                    T.Add((ushort)(z-nx-2));T.Add((ushort)z);T.Add((ushort)(z-nx-1));
                    T.Add((ushort)(z-nx-2));T.Add((ushort)(z-1));T.Add((ushort)z);
                }
            }
            return true;
        }
        public void Store(BinaryWriter writer)
        {
            writer.Write((byte)Key.Sector);
            writer.Write((byte)Key.Cut);
            writer.Write((byte)Key.Light);
            writer.Write((byte)0);
            writer.Write(V.Count);writer.Write(T.Count);
            foreach(var v in V)
            {
                writer.Write(RoundToInt(v.P.z*1000));
                writer.Write(RoundToInt(v.P.x*1000));
                writer.Write(RoundToInt(v.P.y*1000));
                writer.Write((sbyte)RoundToInt(v.N.z*127));
                writer.Write((sbyte)RoundToInt(v.N.x*127));
                writer.Write((sbyte)RoundToInt(v.N.y*127));
                writer.Write(v.Color.r);writer.Write(v.Color.g);writer.Write(v.Color.b);
            }
            foreach(var i in T)writer.Write(i);
        }
    }

    static int Signal(string shader,Color32 paint)
    {
        int tag=paint.a;
        bool lit=shader switch
        {
            "DuneSand" or "DuneCliffSurface" or "RusthavenGround" or "DuneScrubSurface"=>false,
            "EdenSurface"=>tag>10&&tag<87,
            "CorePolarity"=>tag>22&&tag<51,
            "HelixHull"=>tag<25,
            "StratosAlloy"=>tag>11&&tag<44,
            "NereidaSurface"=>tag<38,
            "NeonStreet"=>tag<51,
            "RiftMaterial"=>tag<35,
            _=>tag>10&&tag<64
        };
        if(!lit || Max(paint.r,paint.g,paint.b)<95)return 0;
        int r=paint.r,g=paint.g,b=paint.b;
        if(r>g*1.3f && r>b*1.2f)return 1;      // warning
        if(g>b*1.15f&&g>r*1.25f)return 2;      // medical / plant
        if(b>r*1.16f&&g>r*1.11f)return 3;      // ice
        if(b>g*1.24f||r>g*1.32f)return 4;      // magenta neon
        if(r>b*1.21f)return 5;                 // sodium
        return 6;                              // pearl
    }

    static float Occlusion(Vector3 p)
    {
        var mask=Texture2D.Projection;
        if(mask==null)return 0;
        return Map switch
        {
            2=>mask.Sample((p.x+40)*mask.Width/80,(p.z+24)*mask.Width/80),
            4=>mask.Sample((p.x+32)*4,(p.z+20)*3),
            5=>mask.Sample((p.x+40)*3.2f,(p.z+30)*3.2f),
            11 or 15=>mask.Sample((p.x+32)*4,(p.z+20)*4),
            _=>0
        };
    }

    static Color32 Surface(string shader,Color32 c,Vector3 p,Vector3 n)
    {
        // Original control masks for sand, pools and basalt are not RGB paint.
        float grain=Repeat(Sin(p.x*71.62f+p.z*31.44f+p.y*14.75f)*3312.678f,1);
        if(shader=="DuneSand")
        {
            float traffic=c.g/255f;
            c=Color32.Lerp(new(210,160,103,255),new(187,108,66,255),c.r/255f);
            float road=Abs(p.x-Lane(p.z));
            c=Color32.Lerp(c,new(156,109,77,255),.58f*traffic*(1-SmoothStep(0,1,(road-1)/5)));
        }
        else if(shader=="CorePolarity"&&c.a<22)
            c=Color32.Lerp(new(23,66,134,255),new(62,175,199,255),grain);
        else if(shader=="NereidaSurface"&&c.a==127)
        {
            float edge=Abs(p.x-Lane(p.z))/Width(p.z);
            float waves=Sin(p.z*4.6f+p.x*.72f+Sin(p.x*3.1f))*Sin(p.x*3.1f+p.z*.55f);
            float foam=SmoothStep(0,1,(edge-.62f)*2.5f);
            c=Color32.Lerp(new(22,77,114,255),new(80,204,196,255),.36f+waves*.19f+foam*.43f);
        }
        else if(shader=="EdenSurface"&&c.a==0)
        {
            // Eden uses white as a shader tag for damp paving, moss and shade.
            float edge=Abs(p.x-Lane(p.z))/Width(p.z);
            float damp=.6f*PerlinNoise(p.x*.31f,p.z*.33f)+.4f*PerlinNoise(p.x*.94f,p.z*1.1f);
            float moss=SmoothStep(0,1,(damp+edge*.38f-.56f)*3.8f);
            c=Color32.Lerp(new(139,150,137,255),new(61,99,47,255),moss);
            c=Color32.Lerp(c,new(52,106,108,255),.54f*SmoothStep(0,1,(.47f-damp)*4));
        }
        else if(shader=="RiftMaterial"&&Map==7&&c.a>=127&&c.a<156)
            c=Color32.Lerp(new(113,44,31,255),new(245,115,41,255),grain*.64f);
        float brightness=shader is "DuneSand" or "DuneCliffSurface"?.91f+.155f*grain:.94f+.095f*grain;
        if(shader=="DuneCliffSurface")brightness*=.65f+.35f*c.a/255f;
        if(n.y<.62f)brightness*=.8f+.2f*Clamp01((p.y-FloorAt(p.z))*.77f);
        if(n.y>.9f && p.y<.032f)
        {
            brightness*=1-.31f*Occlusion(p);
            if(Map>=12 && Abs(p.y)<.026f)
            {
                float streak=PerlinNoise(.88f*p.x,.14f*p.z)-.5f;
                float patina=PerlinNoise(.32f*p.x,.51f*p.z)-.5f;
                brightness*=1+.17f*streak+.16f*patina;
                if(Map==14)
                {
                    // Soft opposing shop lights reflected from the wet asphalt.
                    float near=1-SmoothStep(0,1,Abs(Abs(p.x)-5.9f)*.17f);
                    float lamps=near*SmoothStep(0,1,.54f+.5f*Sin(.66f*p.z+p.x*.18f));
                    c=Color32.Lerp(c,p.x>0?new(28,185,225,255):new(203,44,154,255),lamps*(.39f+streak*.24f));
                }
                if(Map==15)
                {
                    float sastrugi=.036f*Sin(p.z*2.7f+p.x*1.18f+streak*6f);
                    float track=1-SmoothStep(0,1,Abs(Abs(p.x-1.42f*Sin(p.z*.07f))-1.4f));
                    brightness*=1+sastrugi-.127f*track;
                }
            }
        }
        if(Map==14)brightness*=.91f;
        byte B(float value)=>(byte)Clamp(RoundToInt(value*brightness),0,255);
        return new(B(c.r),B(c.g),B(c.b),255);
    }

    static bool High(string name)=>
        name.Contains("Passage / vault")||name.Contains("Nereida | trusses")||
        name.Contains("Jellyfish and cave teeth")||name.Contains("Axial band")||
        name.Contains("Binary latches")||name.Contains("Rotating threshold")||
        name.Contains("| Lens");

    static void WriteMap(List<Solid> geometry)
    {
        Landmarks();
        var groups=new Dictionary<Pass,Batch>();
        var all=new List<Batch>();
        int start=0;
        foreach(var f in GameObject.Components.OfType<MeshFilter>())
        {
            var mesh=f.sharedMesh;
            string shader=f.GetComponent<MeshRenderer>().sharedMaterial.shader.name;
            // Hide shader-only animation planes. Their coordinates are particle
            // seed positions or projection parameters rather than visible surfaces.
            if(shader is "RiftFlurry" or "NeonAir" or "LandingDust" or "CoreScatter" or "NereidaLight" or "FerrumSpill" or "CavernShade")continue;
            if(mesh.name is "Quarantine door" or "Pump lock")continue;
            if(mesh.vertexCount==0)continue;
            bool high=High(mesh.name);
            // Unity's Cull Off materials include whole floors with their face
            // winding downwards, as well as props with a mix of face directions.
            // M_Armor and M_Signal are single-sided, so mirror those surfaces.
            bool twoSided=shader is "NereidaSurface" or "EdenSurface" or "HelixHull" or "CorePolarity" or "CavernRock" or "DuneScrubSurface";
            bool gantry=Map>=12&&(mesh.name.Contains("crossing ")||mesh.name.StartsWith("Helios | span")||mesh.name.StartsWith("Ferrum | transfer"));
            Vector3 offset=Vector3.forward*DuneWorld.Origin;
            var p=mesh.vertices;
            for(int j=0;j<p.Length;++j)p[j]=f.transform.TransformPoint(p[j])-offset;
            int[] tri=mesh.triangles;
            if(tri.Length%3!=0 || mesh.colors32?.Length!=p.Length)throw new InvalidDataException(mesh.name+" color/index stream");
            // Average only across shared indices. Hard edges and source creases
            // retain distinct vertices, including bevels and machinery panels.
            var normals=new Vector3[p.Length];
            for(int j=0;j<tri.Length;j+=3)
            {
                int a=tri[j],b=tri[j+1],c=tri[j+2];
                var normal=Vector3.Cross(p[b]-p[a],p[c]-p[a]);
                normals[a]+=normal;normals[b]+=normal;normals[c]+=normal;
            }
            var verts=new Vertex[p.Length];
            for(int j=0;j<p.Length;j++)
            {
                Vector3 n=normals[j].normalized;
                if(n.sqrMagnitude<.9f)n=Vector3.up;
                verts[j]=new(p[j],n,Surface(shader,mesh.colors32[j],p[j],n));
            }
            for(int j=0;j<tri.Length;j+=3)
            {
                int a=tri[j],b=tri[j+1],c=tri[j+2];
                var mid=(p[a]+p[b]+p[c])/3;
                if(!float.IsFinite(mid.sqrMagnitude))throw new InvalidDataException(mesh.name+" non-finite vertex");
                if(Vector3.Cross(p[b]-p[a],p[c]-p[a]).sqrMagnitude<1e-14f)continue;
                int sector=Sector(mid.z);
                float forward=mid.z-50*sector;
                if(shader=="StratosAlloy"&&mesh.colors32[a].a<11)continue;
                int cut=high?1:0;
                if(gantry&&GantryGuard.HasBridge(Map,sector+1)&&mid.y>2.42f&&forward>11&&forward<39)cut=2;
                else if(mid.y>3.32f+FloorAt(mid.z)&&Abs(mid.x-Lane(mid.z))<Width(mid.z)-.7f)cut=1;
                // Trams are authored in local space with a single shared geometry.
                if(mesh.name=="Arcade / blue line")cut=mid.x<0?3:4;
                int glow=Signal(shader,mesh.colors32[a]);
                var key=new Pass(sector,cut,glow);
                if(!groups.TryGetValue(key,out var batch)||batch.V.Count>65528)
                {
                    batch=new(key);groups[key]=batch;all.Add(batch);
                }
                if(glow==0 && (Map is 3 or 4 or 5 or >=12) && batch.Deck(tri,j,p,shader,mesh.colors32[a]))
                {
                    j+=3;
                    continue;
                }
                // X,Y,Z => Y,Z,X is an even permutation. UE faces have their
                // geometric cross facing inward, the source generators outward.
                batch.Add(verts[a],start+a);batch.Add(verts[c],start+c);batch.Add(verts[b],start+b);
                if(twoSided)
                {
                    Vertex Back(int index)
                    {
                        Vector3 n=-verts[index].N;
                        return new(p[index],n,Surface(shader,mesh.colors32[index],p[index],n));
                    }
                    batch.Add(Back(a),~(start+a));batch.Add(Back(b),~(start+b));batch.Add(Back(c),~(start+c));
                }
            }
            start+=p.Length;
        }

        if(all.Sum(b=>b.V.Count)>1500000)throw new InvalidDataException("Map exceeds the UE vertex budget");
        using var raw=new MemoryStream();
        using var w=new BinaryWriter(raw);
        WriteHulls(w,geometry);
        w.Write(all.Count);
        foreach(var batch in all)batch.Store(w);
        using var packed=new MemoryStream();
        using var head=new BinaryWriter(packed);
        head.Write("FCO5"u8);head.Write(Map);head.Write(checked((int)raw.Length));
        using(var compressor=new ZLibStream(packed,CompressionLevel.Optimal,true))
            compressor.Write(raw.GetBuffer(),0,checked((int)raw.Length));
        Commit($"Colony{Map:00}.bin",packed.ToArray());
        Console.WriteLine($"{geometry.Count,4} solids | {all.Count,3} chunks | {all.Sum(b=>b.V.Count),7} vertices | {packed.Length,8} bytes");
    }

    static void WriteHulls(BinaryWriter w,List<Solid> geometry)
    {
        w.Write(geometry.Count);
        foreach(var b in geometry)
        {
            if(b.Size.x<=0||b.Size.y<=0||b.Size.z<=0)throw new InvalidDataException($"Invalid solid {b}");
            w.Write(b.At.z*100);w.Write(b.At.x*100);w.Write(b.At.y*100);
            w.Write(b.Size.z);w.Write(b.Size.x);w.Write(b.Size.y);
            w.Write(b.Yaw);w.Write(b.Pitch);w.Write(b.Ground?1:0);
        }
    }
}
