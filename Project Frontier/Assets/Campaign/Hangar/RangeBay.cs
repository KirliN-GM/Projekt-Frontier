namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The room is one opaque mesh. Three reusable discs, guides and a single
// tracer mesh keep this camera independent of scene lighting and particles.
internal sealed class RangeBay
{
    internal const int Layer=27;
    static readonly Color32 Void=new(10,18,29,255), Wall=new(43,66,87,255),
        Steel=new(86,106,120,255), Silver=new(147,171,187,255),
        Paint=new(242,167,54,255), Glass=new(13,50,59,109),
        Ice=new(75,218,240,41), Light=new(213,232,241,41),
        Amber=new(250,165,51,41), Coral=new(254,96,60,41);
    readonly List<Vector3> v=new();
    readonly List<Color32> c=new();
    readonly List<int> indices=new();
    readonly List<Mesh> owned=new();
    readonly Material metal;
    internal readonly Mesh rail,tracer,impact;
    internal readonly Mesh[] discs=new Mesh[3];

    public RangeBay(Transform room)
    {
        metal=new Material(Resources.Load<Shader>("FrontierShuttle")) {name="Range / brushed alloy"};
        metal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        Room();
        Model(room,Bake("Training bay"));
        Box(0,-.5f,.13f,.106f,1,.12f,Steel);
        Box(0,-.5f,.055f,.036f,1,.035f,Ice);
        rail=Bake("Track piston");
        foreach(var tint in new[]{Amber,Ice,Coral,Light})
        {
            Disc(.91f,.30f,Void);
            Disc(.866f,.26f,Silver);
            Disc(.78f,.21f,Void);
            Disc(.75f,.19f,tint);
            Disc(.68f,.165f,Wall);
            Disc(.54f,.150f,tint);
            Disc(.48f,.128f,Void);
            Disc(.27f,.096f,Light);
            Disc(.20f,.062f,tint);
            // Four physical locking tabs on the outer rim.
            for(int j=0;j<4;j++)
            {
                float a=j*Mathf.PI*.5f;
                Box(Mathf.Cos(a)*.805f,Mathf.Sin(a)*.805f,-.175f,.12f,.12f,.084f,tint);
            }
            Mesh face=Bake("Calibration plate");
            if(tint.Equals(Light))impact=face;
            else discs[tint.Equals(Amber)?0:tint.Equals(Ice)?1:2]=face;
        }
        Box(0,0,-.5f,1,1,1,Ice);
        Box(0,0,-.16f,1.35f,1.35f,.2f,Light);
        tracer=Bake("Training pulse");
    }

    internal MeshFilter Model(Transform parent,Mesh mesh)
    {
        var go=new GameObject(mesh.name){layer=Layer};
        go.transform.SetParent(parent,false);
        var filter=go.AddComponent<MeshFilter>();
        filter.sharedMesh=mesh;
        var view=go.AddComponent<MeshRenderer>();
        view.sharedMaterial=metal;
        view.shadowCastingMode=ShadowCastingMode.Off;
        view.receiveShadows=false;
        view.lightProbeUsage=LightProbeUsage.Off;
        view.reflectionProbeUsage=ReflectionProbeUsage.Off;
        return filter;
    }

    internal void Dispose()
    {
        foreach(var mesh in owned)Object.Destroy(mesh);
        Object.Destroy(metal);
    }

    void Room()
    {
        Box(0,-.4f,11,40,.8f,44,Void);
        Box(0,13,11,40,.35f,44,Wall);
        Box(0,6.35f,-10.5f,40,13,.4f,Steel);
        Box(0,6.35f,32,40,13,.4f,Void);
        for(int s=-1;s<=1;s+=2)
        {
            Box(s*19.7f,6.35f,11,.4f,13,44,Wall);
            Box(s*19.4f,5.5f,11,.2f,5,44,Glass);
            for(int row=0;row<8;row++)
            {
                float z=-9+row*5.7f;
                Box(s*18.9f,6.3f,z,.9f,13,1.2f,Steel);
                Box(s*18.33f,5.8f,z,.32f,9,.53f,Void);
                Box(s*18.14f,6.5f,z,.06f,4.7f,.17f,Ice);
                Box(s*13,12.3f,z,12,.49f,1.3f,Void);
                Box(s*12,12,z,9,.14f,.38f,Light);
            }
        }
        for(int lane=-1;lane<=1;lane++)
        {
            float x=lane*10;
            var tone=lane<0?Amber:lane==0?Ice:Coral;
            Box(x,6.2f,31.7f,9.7f,12,.52f,Wall);
            Box(x,6,31.24f,8.6f,10,.5f,Void);
            for(int i=0;i<13;i++)
                Box(x,1.38f+i*.77f,30.9f,8.33f,.655f,.31f,i==0?Paint:Wall);
            for(int i=0;i<9;i++)
                Box(x-4f+i,6.03f,30.69f,.038f,10,.09f,Steel);
            Box(x,10.43f,30.57f,6,.1f,.12f,tone);
            Box(x,1,30.57f,6,.13f,.1f,tone);
            foreach(int s in new[]{-1,1})
            {
                float edge=x+s*4.68f;
                Box(edge,6,30.63f,.33f,10,.7f,Steel);
                Box(edge,6,30.22f,.13f,7,.21f,tone);
                Box(edge,12.4f,12,.4f,.55f,39,Steel);
                Box(edge,12.03f,12,.1f,.13f,39,Ice);
                Box(edge,.066f,11,.142f,.025f,40,Paint);
            }
            // Tick marks on the floor give lateral strafing a parallax reference.
            for(int i=0;i<10;i++)
            {
                float z=-7.6f+i*4f;
                Box(x,.007f,z,9.86f,.08f,3.91f,i%2==0?Wall:Steel);
                Box(x,.061f,z,.13f,.02f,1.2f,tone);
                Box(x,.061f,z+.75f,1.3f,.02f,.08f,Silver);
            }
        }
        for(int i=0;i<3;i++)
        {
            float z=i==0?10:i==1?18:14;
            Box(0,11.8f,z,38,.68f,.7f,Void);
            Box(0,11.43f,z,38,.13f,.54f,Silver);
            Box(0,11.7f,z-.37f,37,.12f,.1f,Ice);
        }
        Box(0,1.38f,4.6f,38,.18f,.12f,Paint);
        Box(0,1.14f,4.6f,38,.14f,.11f,Void);
        for(int i=-5;i<=5;i++)Box(i*3.6f,.68f,4.6f,.18f,1.34f,.33f,Steel);
    }

    void Box(float x,float y,float z,float w,float h,float d,Color32 tone)
    {
        var o=new Vector3(x,y,z);
        var a=Vector3.right*(w*.5f);var b=Vector3.up*(h*.5f);var f=Vector3.forward*(d*.5f);
        void Face(Vector3 centre,Vector3 r,Vector3 t)
        {
            var p=centre-r-t;var q=centre+r+t;
            Quad(p,centre+r-t,q,centre-r+t,tone);
        }
        Face(o+f,a,b); Face(o-f,b,a);
        Face(o+a,b,f); Face(o-a,f,b);
        Face(o+b,f,a); Face(o-b,a,f);
    }

    void Quad(Vector3 a,Vector3 b,Vector3 d,Vector3 e,Color32 tint)
    {
        int start=v.Count;
        v.Add(a);v.Add(b);v.Add(d);v.Add(e);
        c.Add(tint);c.Add(tint);c.Add(tint);c.Add(tint);
        indices.Add(start);indices.Add(start+1);indices.Add(start+2);
        indices.Add(start);indices.Add(start+2);indices.Add(start+3);
    }

    void Disc(float radius,float z,Color32 tint)
    {
        const int N=36;
        Vector3 Rim(int i)
        {
            float a=2*Mathf.PI*i/N;
            return new Vector3(Mathf.Cos(a)*radius,Mathf.Sin(a)*radius,z);
        }
        for(int i=0;i<N;i++)
        {
            Vector3 a=Rim(i),b=Rim(i+1);
            // The smaller discs are closer to the shooter, who looks along +Z.
            Vector3 f=Vector3.back*.44f;
            Quad(a+f,b+f,b,a,tint);
            int k=v.Count;
            v.Add(a+f);v.Add(Vector3.forward*z+f);v.Add(b+f);
            c.Add(tint);c.Add(tint);c.Add(tint);
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
        }
    }

    Mesh Bake(string name)
    {
        var mesh=new Mesh{name=name};
        mesh.SetVertices(v);mesh.SetColors(c);mesh.SetTriangles(indices,0);
        mesh.RecalculateNormals();
        mesh.UploadMeshData(true);
        owned.Add(mesh);
        v.Clear();c.Clear();indices.Clear();
        return mesh;
    }
}
}
