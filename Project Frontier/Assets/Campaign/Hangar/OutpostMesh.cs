namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// All static structures share one indexed buffer. Vertices are only split at
// real creases or paint boundaries so the silhouette survives small previews.
internal sealed class ColonyMesh
{
    readonly List<Vector3> pos;
    readonly List<Color32> shades;
    readonly List<int> triangles;
    Vector3 origin;
    Quaternion frame=Quaternion.identity;
    internal int Vertices => pos.Count;
    internal ColonyMesh(int capacity=2048)
    {
        pos=new(capacity);shades=new(capacity);triangles=new(capacity*3/2);
    }
    internal void Frame(Vector3 centre,float yaw=0)
    {
        origin=centre;
        frame=Quaternion.Euler(0,yaw,0);
    }
    internal static Vector3 Arc(float degrees,float radius=1f,float y=0)
    {
        float a=degrees*Deg2Rad;
        return new Vector3(Sin(a)*radius,y,Cos(a)*radius);
    }
    internal void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint)
    {
        int start=pos.Count;
        Put(a,paint);Put(b,paint);Put(c,paint);Put(d,paint);
        Face(start,start+1,start+2);
        Face(start,start+2,start+3);
    }
    internal int Put(Vector3 p,Color32 paint)
    {
        pos.Add(origin+frame*p);shades.Add(paint);
        return pos.Count-1;
    }
    internal void Face(int a,int b,int c)
    {
        triangles.Add(a);triangles.Add(b);triangles.Add(c);
    }
    internal void Triangle(Vector3 a,Vector3 b,Vector3 c,Color32 paint)
    {
        int start=pos.Count;
        Put(a,paint);Put(b,paint);Put(c,paint);Face(start,start+1,start+2);
    }
    static Quaternion Valid(Quaternion q)=>q.x==0 && q.y==0 && q.z==0 && q.w==0?Quaternion.identity:q;
    internal void Box(Vector3 center,Vector3 size,Color32 paint,Quaternion rotation=default)
    {
        var q=Valid(rotation);
        var x=q*Vector3.right*(size.x*.5f);
        var y=q*Vector3.up*(size.y*.5f);
        var z=q*Vector3.forward*(size.z*.5f);
        var a=center-x-y-z;var b=center-x-y+z;
        var c=center+x-y+z;var d=center+x-y-z;
        var e=center-x+y-z;var f=center-x+y+z;
        var g=center+x+y+z;var h=center+x+y-z;
        Quad(a,b,f,e,paint);Quad(b,c,g,f,paint);
        Quad(c,d,h,g,paint);Quad(d,a,e,h,paint);
        Quad(e,f,g,h,paint);Quad(a,d,c,b,paint);
    }
    internal void Drum(Vector3 bottom,float rBottom,float rTop,float height,Color32 paint,int count=12,Quaternion rotation=default)
    {
        var q=Valid(rotation);
        var top=bottom+q*Vector3.up*height;
        int n=Max(3,count);
        int start=pos.Count;
        if(rTop>0)
        {
            for(int i=0;i<n;i++)Put(top+q*Arc((i-.5f)*360/n,rTop),paint);
            for(int i=1;i<n-1;i++)Face(start,start+i,start+i+1);
        }
        if(height<=0)return;
        if(rBottom>0)
        {
            start=pos.Count;
            for(int i=0;i<n;i++)Put(bottom+q*Arc((i-.5f)*360/n,rBottom),paint);
            for(int i=1;i<n-1;i++)Face(start,start+i+1,start+i);
        }
        Vector3 u=q*Arc(-180f/n);
        for(int i=0;i<n;i++)
        {
            Vector3 v=q*Arc((i+.5f)*360/n);
            if(rTop<=0)Triangle(bottom+u*rBottom,bottom+v*rBottom,top,paint);
            else if(rBottom<=0)Triangle(bottom,top+v*rTop,top+u*rTop,paint);
            else Quad(bottom+u*rBottom,bottom+v*rBottom,top+v*rTop,top+u*rTop,paint);
            u=v;
        }
    }
    internal void Beam(Vector3 a,Vector3 b,float width,float height,Color32 paint)
    {
        var axis=b-a;
        if(axis.sqrMagnitude<.00001f)return;
        var q=Quaternion.LookRotation(axis,Abs(axis.y)>.999f*axis.magnitude?Vector3.forward:Vector3.up);
        Box((a+b)*.5f,new Vector3(width,height,axis.magnitude),paint,q);
    }
    internal void Pipe(Vector3 a,Vector3 b,float radius,Color32 paint,int count=8)
    {
        var axis=b-a;
        if(axis.sqrMagnitude<.00001f)return;
        Drum(a,radius,radius,axis.magnitude,paint,count,Quaternion.FromToRotation(Vector3.up,axis));
    }
    internal void Ring(Vector3 center,float inner,float outer,Color32 paint,int count=24) =>
        Stripe(center,inner,outer,paint,0,360,count);
    internal void Stripe(Vector3 center,float inner,float outer,Color32 paint,float from,float to,int count)
    {
        int index=pos.Count;
        for(int i=0;i<=count;i++)
        {
            float angle=Lerp(from,to,i/(float)count);
            var radius=Arc(angle);
            Put(center+radius*inner,paint);Put(center+radius*outer,paint);
            if(i==0)continue;
            Face(index,index+1,index+3);Face(index,index+3,index+2);
            index+=2;
        }
    }
    // Shallow slope between two radii without a hidden top/bottom cap.
    internal void Shell(Vector3 centre,float bottom,float top,float height,Color32 color,int count=24)
    {
        int start=pos.Count;
        for(int i=0;i<count;i++)
        {
            var n=Arc(i*360f/count);
            Put(centre+n*bottom,color);
            Put(centre+n*top+Vector3.up*height,color);
        }
        for(int i=0;i<count;i++)
        {
            int k=start+i*2,j=start+((i+1)%count)*2;
            Face(k,j,k+1);Face(j,j+1,k+1);
        }
    }
    internal Mesh Geometry(string name,bool readable=false)
    {
        var mesh=new Mesh{name=name,indexFormat=pos.Count>65534 ? IndexFormat.UInt32 : IndexFormat.UInt16};
        mesh.SetVertices(pos);mesh.SetColors(shades);mesh.SetTriangles(triangles,0);
        mesh.RecalculateNormals();
        mesh.UploadMeshData(!readable);
        return mesh;
    }
    internal Transform Bake(Transform parent,string name,Material material,bool readable=false)
    {
        var mesh=Geometry(name,readable);
        var go=new GameObject(name){layer=parent.gameObject.layer};
        go.transform.SetParent(parent,false);
        go.AddComponent<MeshFilter>().sharedMesh=mesh;
        var renderer=go.AddComponent<MeshRenderer>();
        renderer.sharedMaterial=material;
        renderer.shadowCastingMode=ShadowCastingMode.Off;
        renderer.receiveShadows=false;
        renderer.reflectionProbeUsage=ReflectionProbeUsage.Off;
        renderer.lightProbeUsage=LightProbeUsage.Off;
        renderer.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        return go.transform;
    }
#if UNITY_EDITOR
    internal void Check(string name)
    {
        if(pos.Count==0 || triangles.Count==0 || pos.Count!=shades.Count || triangles.Count%3!=0)
            throw new System.InvalidOperationException(name+" / geometry");
        foreach(var vertex in pos)
            if(!(vertex.sqrMagnitude<10000))throw new System.InvalidOperationException(name+" / vertex extent");
        foreach(int index in triangles)
            if((uint)index>=pos.Count)throw new System.InvalidOperationException(name+" / face");
    }
    internal void ResetGeometry()
    {
        pos.Clear();shades.Clear();triangles.Clear();
        Frame(Vector3.zero);
    }
#endif
}
}
