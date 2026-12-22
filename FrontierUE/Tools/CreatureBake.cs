// The generated partials in Saved contain geometry and pose functions only.
// Unity components, scene lifecycle, gameplay and materials are not compiled.
using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using UnityEngine;
using Frontier.Campaign;
using static UnityEngine.Mathf;

namespace UnityEngine
{
    namespace Rendering { public enum IndexFormat { UInt32 } }
    public struct Matrix4x4
    {
        public static Matrix4x4 identity=>default;
        public static Matrix4x4 Translate(Vector3 p)=>default;
    }
    public struct BoneWeight { public int boneIndex0; public float weight0; }
    public struct Bounds { public Bounds(Vector3 p,Vector3 r){} }
    public class Mesh
    {
        public string name;
        public Rendering.IndexFormat indexFormat;
        public BoneWeight[] boneWeights;
        public Matrix4x4[] bindposes;
        public Bounds bounds;
        public List<Vector3> pos,norm;
        public List<Color32> color;
        public List<int> tris;
        public List<Vector2> joint;
        public void SetVertices(List<Vector3> v)=>pos=v;
        public void SetNormals(List<Vector3> v)=>norm=v;
        public void SetColors(List<Color32> c)=>color=c;
        public void SetTriangles(List<int> t,int n)=>tris=t;
        public void SetUVs(int n,List<Vector3> v){}
        public void SetUVs(int n,List<Vector2> v)=>joint=v;
        public void RecalculateBounds(){}
        public void RecalculateNormals()
        {
            var n=new Vector3[pos.Count];
            for(int i=0;i<tris.Count;i+=3)
            {
                int a=tris[i],b=tris[i+1],c=tris[i+2];
                var v=Vector3.Cross(pos[b]-pos[a],pos[c]-pos[a]);
                n[a]+=v;n[b]+=v;n[c]+=v;
            }
            norm=n.Select(v=>v.normalized).ToList();
        }
        public void UploadMeshData(bool drop){}
    }
    public class Transform
    {
        public Vector3 localPosition,localScale=Vector3.one;
        public Quaternion localRotation=Quaternion.identity;
        public void SetLocalPositionAndRotation(Vector3 p,Quaternion q){localPosition=p;localRotation=q;}
        public static Transform[] Create(int count)=>Enumerable.Range(0,count).Select(_=>new Transform()).ToArray();
        public Vector3 Point(Vector3 p)=>localPosition+localRotation*Vector3.Scale(localScale,p);
        public void Parent(Transform t){localPosition=t.Point(localPosition);localRotation=t.localRotation*localRotation;}
    }
}

namespace Frontier.Campaign
{
    // A reference axis chosen at rest avoids a half-turn when a leg becomes
    // nearly vertical in the middle of a stride.
    sealed class PoleAxes
    {
        readonly Dictionary<int,Vector3> axes=new();
        public Vector3 For(int joint,Vector3 direction)
        {
            if(!axes.TryGetValue(joint,out var axis))
            {
                axis=Abs(direction.y)>.77f?Vector3.forward:Vector3.up;
                axes.Add(joint,axis);
            }
            return Abs(Vector3.Dot(axis,direction))>.999f?Vector3.right:axis;
        }
    }

    public sealed partial class DuneBeast
    {
        readonly PoleAxes poles=new();
        public Transform[] Frame(Frame x)
        {
            joints=Transform.Create(30);
            clock=x.Time;gait=x.Cycle;stride=x.Walk;travel=Vector3.forward;load=x.Warn;blow=x.Snap;fold=x.Fall;throat=x.Warn;
            Queen();return joints;
        }
    }
    public sealed partial class ColonyBeast
    {
        readonly PoleAxes poles=new();
        public Transform[] Frame(int site,Frame x)
        {
            map=site;kind=4;anatomy=Anatomy(map,kind);joint=Transform.Create(BoneCount);
            clock=x.Time;step=x.Cycle;stride=x.Walk;walk=Vector3.forward;spin=x.Time*180;
            wind=x.Warn;hit=x.Snap;fall=x.Fall;charge=x.Warn;opening=.55f*x.Warn;after=x.Snap>0?.15f:2;
            if(map==4)StormPose();
            else { if(map>=6)OuterApex();else Apex();ArticulateSilhouette(); }
            return joint;
        }
    }
}

public record struct Frame(float Time,float Cycle,float Walk,float Warn,float Snap,float Fall);

public sealed partial class FoeRig
{
    // Rigid equivalent of the shader groups in Hangar/Resources/FrontierRegent.shader.
    static Transform[] Regent(Frame x)
    {
        var t=Transform.Create(31);
        float b=Sin(3*x.Time),p=Sin(x.Cycle)*x.Walk,a=x.Warn,k=x.Snap;
        t[0].SetLocalPositionAndRotation(new Vector3(0,.067f*b-.2f*a-.84f*x.Fall,.27f*k),
            Quaternion.Euler(13*k-9*a+28*x.Fall,4*p,2*b+25*x.Fall));
        for(int i=1;i<t.Length;i++)
        {
            int s=i%2==0?1:-1,g=(i+1)/2;
            void Turn(Vector3 pivot,float angle,float yaw,float roll)
            {
                var q=Quaternion.Euler(angle,yaw,roll);
                t[i].SetLocalPositionAndRotation(pivot-q*pivot,q);
            }
            switch(g)
            {
                case 1: Turn(new(s*1.14f,1.43f,-.17f),-69*a+21*k+s*(6*p+3*b),-7*s*k,s*(22*a+5*b));break;
                case 7: Turn(new(s*1.95f,.91f,.41f),-17*a+6*k+3*b,-9*s*a,0);break;
                case 2: Turn(new(.52f*s,1.68f,0),0,0,s*(7+5*b+30*a-6*k));break;
                case 3: Turn(new(s,1,-1),8*b,10*s*Sin(x.Time*3+s*1.4f),0);break;
                case 4: case 12: Turn(new(0,.3f,0),0,0,x.Time*(g==4?180:-180));break;
                case 5: case 6:
                    float d=s*(g==5?1:-1);
                    t[i].localPosition=new(.11f*s*a,.29f*x.Walk*Max(0,Cos(x.Cycle)*d),.38f*p*d);break;
                case 8: case 9: case 10: case 11:
                    Turn(new(.74f*s,1.54f,-.79f),-19+5*(g-8)+17*a,0,s*((30-5*(g-8))*(1-a)-7*a+2*b));break;
                case 15:Turn(new(.69f*s,.925f,0),0,0,s*(55*a+5*b));break;
            }
            t[i].Parent(t[g==7?i-12:0]);
        }
        return t;
    }

    static void Write(BinaryWriter w,int index)
    {
        int site=index<26?0:index-25;
        Mesh mesh;
        Func<Frame,Transform[]> pose;
        if(site==1)
        {
            mesh=new Carapace().Build();
            mesh.boneWeights=mesh.joint.Select(q=>new BoneWeight{boneIndex0=(int)(2*Abs(q.x))-(q.x<0?1:0)}).ToArray();
            pose=Regent;
        }
        else if(site==2){mesh=new DuneBeastModel().Create(3,30);pose=new DuneBeast().Frame;}
        else if(site>=3 && site<=10)
        {
            mesh=new DuneBeastModel().CreateColony(site,4,site==4?26:32);
            var boss=new ColonyBeast();pose=x=>boss.Frame(site,x);
        }
        else
        {
            var id=site==0?index:20;
            var model=new Sculpt().Make(id,site);
            var h=model.hinges;
            mesh=model.mesh;
            for(int i=0;i<mesh.pos.Count;i++)mesh.pos[i]-=h[mesh.boneWeights[i].boneIndex0].pivot;
            var rig=new FoeRig();
            pose=x=>{
                var t=Transform.Create(h.Length);
                rig.Pose(id,model.flying,h,t,x.Time,x.Cycle,x.Walk,x.Snap-x.Warn,x.Fall,0);
                for(int i=1;i<t.Length;i++)t[i].Parent(t[h[i].parent]);
                return t;
            };
        }
        var frames=new List<Transform[]>();
        for(int cycle=0;cycle<2;cycle++)
            for(int i=0;i<24;i++)
            {
                // In the game the gait is periodic, but the breathing, appendages and
                // turbines run on independent clocks. Close only the secondary clocks
                // across the loop, preserving the foot contacts and the phase of gait.
                var key=new Frame(i/12f,i*PI/12f,cycle,0,0,0);
                var sample=pose(key);
                if(i>8)
                {
                    var previous=pose(key with {Time=key.Time-2});
                    float mix=SmoothStep(0,1,(i-8)/14f);
                    for(int j=0;j<sample.Length;j++)
                    {
                        var a=sample[j];var b=previous[j];
                        a.localPosition=Vector3.Lerp(a.localPosition,b.localPosition,mix);
                        a.localScale=Vector3.Lerp(a.localScale,b.localScale,mix);
                        a.localRotation=Quaternion.Slerp(a.localRotation,b.localRotation,mix);
                    }
                }
                frames.Add(sample);
            }
        frames.Add(pose(new(0,0,0,1,0,0)));
        frames.Add(pose(new(0,0,0,0,1,0)));
        frames.Add(pose(new(0,0,0,0,0,1)));
        int bones=frames[0].Length;
        Console.WriteLine($"{index,2} {mesh.name,-45} {bones,2} joints {mesh.pos.Count,6} verts {mesh.tris.Count/3,6} triangles");
        w.Write(mesh.pos.Count);w.Write(mesh.tris.Count);w.Write(bones);
        void Vec(Vector3 v){w.Write(v.z);w.Write(v.x);w.Write(v.y);}
        for(int i=0;i<mesh.pos.Count;i++)
        {
            Vec(mesh.pos[i]*100);
            var n=mesh.norm[i].normalized;
            byte Dir(float f)=>(byte)RoundToInt(127+f*127);
            w.Write(Dir(n.z));w.Write(Dir(n.x));w.Write(Dir(n.y));
            w.Write(checked((byte)mesh.boneWeights[i].boneIndex0));
            var c=mesh.color[i];w.Write(c.r);w.Write(c.g);w.Write(c.b);w.Write(c.a);
        }
        foreach(int i in mesh.tris)w.Write(checked((ushort)i));
        foreach(var frame in frames)foreach(var t in frame)
        {
            var q=t.localRotation;
            Vec(t.localPosition*100);w.Write(q.z);w.Write(q.x);w.Write(q.y);w.Write(q.w);Vec(t.localScale);
        }
    }

    static void Main()
    {
        using var buffer=new MemoryStream();
        using var w=new BinaryWriter(buffer);
        w.Write(0x31465243);w.Write(42);
        for(int i=0;i<42;i++)Write(w,i);
        File.WriteAllBytes("Content/FrontierData/Creatures.bin",buffer.ToArray());
    }
}
