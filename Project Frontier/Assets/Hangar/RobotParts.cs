using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// One shared mesh per articulated part. No primitive colliders or per-spawn materials.
internal sealed class RobotParts
{
    static readonly Dictionary<string,Mesh> cache = new();
    readonly List<Vector3> vertices = new();
    readonly List<Color> colors = new();
    readonly List<int> indices = new();
    static readonly Color olive = new(.22f,.26f,.125f);
    static readonly Color light = new(.4f,.42f,.25f);
    static readonly Color iron = new(.12f,.13f,.14f);
    static readonly Color black = new(.027f,.032f,.037f);
    static readonly Color red = new(1,.018f,.006f,.5f);
    static readonly Color gold = new(.96f,.47f,.04f);
    static readonly Color blue = new(.02f,.65f,1,.5f);

    public static Mesh Get(string id)
    {
        if (cache.TryGetValue(id,out var mesh) && mesh) return mesh;
        var b = new RobotParts();
        b.Build(id);
        mesh = new Mesh { name = id };
        mesh.SetVertices(b.vertices);
        mesh.SetColors(b.colors);
        mesh.SetTriangles(b.indices,0);
        mesh.RecalculateNormals();
        mesh.UploadMeshData(true);
        cache[id] = mesh;
        return mesh;
    }

    // Lathed bevelled links and ellipsoids. End rings close at the poles.
    void Lathe(Vector3 a,Vector3 b,float rx,float rz,Color color,bool dome=false,int n=10)
    {
        Vector3 up=(b-a).normalized;
        Vector3 x=Vector3.Cross(up, Abs(up.z)>.9f ? Vector3.down : Vector3.forward).normalized;
        Vector3 z=Vector3.Cross(x,up);
        int rings=dome?10:5;
        for(int j=0;j<=rings;j++)
        {
            float angle=PI*j/rings;
            float t=dome ? .5f-.5f*Cos(angle) : j switch {0 or 1=>0,2=>.12f,3=>.88f,_=>1};
            float r=dome ? Sin(angle) : j switch {0 or 5=>0,1 or 4=>.8f,_=>1};
            int start=vertices.Count;
            for(int i=0;i<n;i++)
            {
                float u=2*PI*i/n;
                vertices.Add(Vector3.Lerp(a,b,t)+r*(rx*Cos(u)*x+rz*Sin(u)*z));
                colors.Add(color);
                if(j==0) continue;
                int k=start+i,l=start+(i+1)%n;
                if(j>1){indices.Add(k-n);indices.Add(k);indices.Add(l-n);}
                if(j<rings){indices.Add(k);indices.Add(l);indices.Add(l-n);}
            }
        }
    }

    void Ball(float x,float y,float z,float w,float h,float d,Color c) =>
        Lathe(new(x,y-h,z),new(x,y+h,z),w,d,c,true,16);
    void Link(Vector3 a,Vector3 b,float r,Color c) => Lathe(a,b,r,r,c);
    void Build(string id)
    {
        switch(id)
        {
            case "Scanner":
            case "Weaver":
                bool wide=id=="Weaver";
                float size=wide?.41f:.213f;
                Ball(0,0,0,size,size*.84f,size*.93f,olive);
                Lathe(new(0,-size*.52f,0),new(0,-size*.31f,0),size*.94f,size*.9f,black,false,16);
                for(int s=-1;s<=1;s+=2)
                {
                    Link(new(s*size*.8f,0,0),new(s*size*.99f,0,0),size*.33f,black);
                    Link(new(s*size*.99f,0,0),new(s*size*1.04f,0,0),size*.24f,iron);
                    Link(new(s*size*1.04f,0,0),new(s*size*1.06f,0,0),size*.15f,gold);
                    for(int i=0;i<3;i++)
                    {
                        Vector3 p=new(s*(.29f+i*.21f),.31f-i*.17f,.85f-.11f*i);
                        Link(p*size,p*size*1.1f,size*.166f,iron);
                        Ball(p.x*size*1.1f,p.y*size,p.z*size*1.13f,size*.094f,size*.094f,size*.094f,red);
                    }
                    Link(new(s*size*.73f,-size*.24f,-.04f),new(s*size*.92f,-size*.24f,.08f),.029f,blue);
                    Link(new(s*.05f,size*.71f,0),new(s*.05f,size*.81f,.04f),.025f,gold);
                }
                break;
            case "Core":
                Ball(0,.02f,0,.2f,.246f,.146f,olive);
                Link(new(0,-.32f,0),new(0,.31f,0),.091f,black);
                Ball(0,-.26f,0,.144f,.107f,.101f,iron);
                Ball(0,.084f,.09f,.123f,.113f,.058f,light);
                for(int s=-1;s<=1;s+=2)
                {
                    Ball(s*.208f,.124f,0,.079f,.084f,.08f,iron);
                    Link(new(s*.21f,.14f,0),new(s*.266f,-.128f,.044f),.058f,olive);
                    Link(new(s*.266f,-.128f,.044f),new(s*.11f,-.061f,.26f),.052f,iron);
                    Ball(s*.11f,-.061f,.26f,.064f,.067f,.065f,black);
                }
                break;
            case "Emitter":
                Lathe(new(0,0,-.12f),new(0,0,.22f),.083f,.093f,iron,false,8);
                Link(new(0,0,.21f),new(0,0,.44f),.041f,black);
                Link(new(0,0,.4f),new(0,0,.43f),.046f,gold);
                Link(new(0,0,.43f),new(0,0,.45f),.024f,red);
                Link(new(0,.082f,0),new(0,.082f,.16f),.025f,light);
                break;
            case "Grip":
                for(int s=-1;s<=1;s+=2)
                {
                    Link(Vector3.zero,new(.093f*s,-.08f,.126f),.037f,iron);
                    Link(new(.093f*s,-.08f,.126f),new(.048f*s,-.05f,.24f),.024f,light);
                }
                break;
            case "Strut":
            case "Piston":
                float width=id=="Strut"?.055f:.081f;
                Link(Vector3.zero,Vector3.down,width*.66f,black);
                Link(Vector3.down*.86f,Vector3.down*.94f,width*.91f,light);
                Link(Vector3.down*.12f,Vector3.down*.72f,width,olive);
                Link(Vector3.down*.72f,Vector3.down*.79f,width,light);
                Ball(0,0,0,width*1.4f,.15f,width*1.4f,iron);
                Link(new(-width*1.45f,0,0),new(width*1.45f,0,0),width*.77f,id=="Strut"?light:red);
                break;
            case "Pad":
                Ball(0,.049f,.035f,.09f,.062f,.135f,black);
                Ball(0,.086f,.006f,.082f,.052f,.085f,olive);
                break;
            case "Trace":
                Link(Vector3.zero,Vector3.forward,1,red);
                break;
        }
    }
}
