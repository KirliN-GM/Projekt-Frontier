// Minimal geometry capture for the game's authored C# scenery. The source generators
// run against plain numeric types. Updates, rendering, network and saves do not run.
using System;
using System.Collections.Generic;
using System.Linq;
using UnityEngine.Rendering;
namespace UnityEngine.Rendering
{
    public enum IndexFormat { UInt16,UInt32 }
    public enum ShadowCastingMode { Off }
    public enum LightProbeUsage { Off }
    public enum ReflectionProbeUsage { Off }
    public enum MotionVectorGenerationMode { ForceNoMotion }
    public enum VertexAttribute { TexCoord0 }
}

namespace UnityEngine
{
    public class DisallowMultipleComponent:Attribute{}
    public class DefaultExecutionOrder:Attribute{public DefaultExecutionOrder(int i){}}
    public class Object
    {
        public string name;
        public static implicit operator bool(Object x)=>x is not null;
        protected static void Destroy(Object obj){}
        protected static MeshRenderer Instantiate(MeshRenderer r,Transform parent,bool world)
        {
            var g=new GameObject(r.gameObject.name);
            g.transform.SetParent(parent,world);
            g.AddComponent<MeshFilter>().sharedMesh=r.GetComponent<MeshFilter>().sharedMesh;
            var result=g.AddComponent<MeshRenderer>(); result.sharedMaterial=r.sharedMaterial;
            return result;
        }
        protected static T FindAnyObjectByType<T>() where T:Component=>GameObject.Components.OfType<T>().FirstOrDefault();
    }
    public class GameObject:Object
    {
        public static readonly List<Component> Components=new();
        public int layer;
        public bool activeSelf=true;
        public Transform transform;
        public (bool isLoaded,int id) scene=>(true,1);
        readonly Dictionary<Type,Component> local=new();
        public GameObject(string name,params Type[] types)
        {
            this.name=name;
            transform=AddComponent<Transform>();
            foreach(var kind in types) Add(kind);
        }
        public void SetActive(bool on)=>activeSelf=on;
        public static GameObject Find(string name)=>null;
        Component Add(Type t)
        {
            var c=(Component)Activator.CreateInstance(t);
            c.gameObject=this;
            Components.Add(c);
            if(!local.TryAdd(t,c))local[t]=c;
            return c;
        }
        public T AddComponent<T>() where T:Component=>(T)Add(typeof(T));
        public T GetComponent<T>() where T:Component=>(T)local.GetValueOrDefault(typeof(T));
        public bool TryGetComponent<T>(out T c) where T:Component {c=GetComponent<T>();return c!=null;}
    }
    public class Component:Object
    {
        public bool enabled=true;
        public GameObject gameObject;
        public Transform transform=>gameObject.transform;
        public T GetComponent<T>() where T:Component=>gameObject.GetComponent<T>();
        public bool TryGetComponent<T>(out T c) where T:Component=>gameObject.TryGetComponent(out c);
    }
    public class Transform:Component
    {
        public Vector3 localPosition,localScale=Vector3.one;
        public Quaternion localRotation=Quaternion.identity;
        public Transform parent;
        public Vector3 position
        {
            get=>parent?parent.TransformPoint(localPosition):localPosition;
            set=>localPosition=parent?parent.InverseTransformPoint(value):value;
        }
        public Quaternion rotation
        {
            get=>parent?parent.rotation*localRotation:localRotation;
            set=>localRotation=parent?Quaternion.Inverse(parent.rotation)*value:value;
        }
        public Vector3 TransformPoint(Vector3 p)
        {
            var v=localPosition+localRotation*Vector3.From(p.N*localScale.N);
            return parent?parent.TransformPoint(v):v;
        }
        public Vector3 InverseTransformPoint(Vector3 p)
        {
            if(parent) p=parent.InverseTransformPoint(p);
            return Vector3.From((Quaternion.Inverse(localRotation)*(p-localPosition)).N/localScale.N);
        }
        public void SetParent(Transform root,bool preserveWorld)
        {
            var p=position;var q=rotation;
            parent=root;
            if(preserveWorld){position=p;rotation=q;}
        }
        public void SetPositionAndRotation(Vector3 p,Quaternion q){position=p;rotation=q;}
        public Vector3 forward=>rotation*Vector3.forward;
    }
    public class MonoBehaviour:Component{}
    public struct Bounds(Vector3 center,Vector3 size)
    {
        public Vector3 center=center,extents=size*.5f;
        public Vector3 min=>center-extents;
        public void Expand(float by)=>extents+=Vector3.one*(by*.5f);
        public void Expand(Vector3 by)=>extents+=by*.5f;
        public Vector3 max=>center+extents;
        public float SqrDistance(Vector3 p)=>(center-p).sqrMagnitude;
    }
    public class Mesh:Object
    {
        public IndexFormat indexFormat;
        public Vector3[] vertices=Array.Empty<Vector3>(),normals;
        public int[] triangles=Array.Empty<int>();
        public Color32[] colors32;
        public Vector2[] uv,uv2;
        public int vertexCount=>vertices.Length;
        public Bounds bounds;
        public void SetVertices(List<Vector3> v)=>vertices=v.ToArray();
        public void SetNormals(List<Vector3> v)=>normals=v.ToArray();
        public void SetColors(List<Color32> v)=>colors32=v.ToArray();
        public void SetTriangles(List<int> v,int submesh,bool recalc=true)=>triangles=v.ToArray();
        public void SetUVs<T>(int channel,List<T> v){if(channel==0&&v is List<Vector2> tex)uv=tex.ToArray();}
        public void UploadMeshData(bool drop){}
        public void RecalculateNormals(){}
    }
    public class MeshFilter:Component {public Mesh sharedMesh;}
    public class MeshRenderer:Component
    {
        public Material sharedMaterial;
        public ShadowCastingMode shadowCastingMode;
        public MotionVectorGenerationMode motionVectorGenerationMode;
        public LightProbeUsage lightProbeUsage;
        public ReflectionProbeUsage reflectionProbeUsage;
        public bool receiveShadows;
        public Bounds bounds=>new(transform.position,Vector3.one);
        public Bounds localBounds=>GetComponent<MeshFilter>().sharedMesh.bounds;
    }
    public class Light:Component {public Color color; public float intensity;}
    public enum CameraClearFlags {Skybox,SolidColor}
    public class Camera:Component
    {
        public CameraClearFlags clearFlags;
        public float farClipPlane;
        public Color backgroundColor;
    }
    public static class RenderSettings{public static bool fog;public static Material skybox;}
    public static class Resources{ public static T Load<T>(string id) where T:Object,new()=>new T{name=id};}
    public class Material: Object
    {
        public Shader shader;
        public Material(Shader sh){shader=sh;}
        public void SetTexture(string k,Texture2D t){}
        public void SetColor(string k,Color c){}
        public void SetFloat(string k,float v){}
        public void SetFloat(int k,float v){}
        public void SetVector(string k,Vector4 v){}
        public void SetVector(int k,Vector4 v){}
    }
    public class Shader:Object
    {
        public bool isSupported=>true;
        public static int PropertyToID(string id)=>0;
        public static void SetGlobalTexture(int id,Texture2D tex){}
        public static void SetGlobalVector(int id,Vector4 v){}
        public static Vector4 GetGlobalVector(int id)=>default;
    }
    public enum TextureFormat { R8 }
    public enum TextureWrapMode {Clamp,Repeat}
    public enum FilterMode {Bilinear}
    public class Texture2D:Object
    {
        public static Texture2D blackTexture;
        public TextureWrapMode wrapMode;
        public FilterMode filterMode;
        public Texture2D(){}
        public static Texture2D Projection;
        public int Width,Height;
        byte[] Pixels;
        public Texture2D(int w,int h,TextureFormat f,bool mip,bool linear){Width=w;Height=h;}
        public void SetPixelData(byte[] data,int mip)=>LoadRawTextureData(data);
        public void LoadRawTextureData(byte[] data)
        {
            if(data.Length!=Width*Height)throw new InvalidOperationException("Bad R8 mask");
            Pixels=data;
            if(wrapMode==TextureWrapMode.Clamp)Projection=this;
        }
        public float Sample(float x,float y)
        {
            // Sample texel-centred coordinates using the original bilinear filter.
            x=Math.Clamp(x-.5f,0,Width-1);
            y=Math.Clamp(y-.5f,0,Height-1);
            int x0=(int)x,x1=Math.Min(x0+1,Width-1);
            float Row(int v)=>Mathf.Lerp(Pixels[v*Width+x0],Pixels[v*Width+x1],x-x0);
            return Mathf.Lerp(Row((int)y),Row(Math.Min((int)y+1,Height-1)),y-(int)y)/255f;
        }
        public void Apply(bool mip,bool drop){}
    }
    public class BoxCollider:Component
    {
        public Vector3 center,size=Vector3.one;
        public Bounds bounds=>new(transform.TransformPoint(center),size);
    }
    public class MeshCollider:Component{public Mesh sharedMesh;}
    public enum QueryTriggerInteraction {Ignore}
    public static class LayerMask
    {
        public static int NameToLayer(string s)=>s=="Ground"?2:1;
        public static int GetMask(string s)=>1<<NameToLayer(s);
    }
    public static class Physics
    {
        static BoxCollider[] blockers=Array.Empty<BoxCollider>();
        public static void SyncTransforms()=>blockers=GameObject.Components.OfType<BoxCollider>().Where(c=>c.gameObject.layer==1).ToArray();
        static bool Overlap(Vector3 p,Vector3 e,int mask)
        {
            foreach(var c in blockers)
            {
                if((mask&(1<<c.gameObject.layer))==0)continue;
                var d=c.transform.InverseTransformPoint(p)-c.center;
                var extent=c.size*.5f+e;
                if(MathF.Abs(d.x)<extent.x&&MathF.Abs(d.y)<extent.y&&MathF.Abs(d.z)<extent.z)return true;
            }
            return false;
        }
        public static bool CheckSphere(Vector3 p,float r,int mask,QueryTriggerInteraction q)=>Overlap(p,Vector3.one*r,mask);
        public static bool CheckBox(Vector3 p,Vector3 e,Quaternion angle,int mask,QueryTriggerInteraction q)=>Overlap(p,e,mask);
        public static bool CheckCapsule(Vector3 a,Vector3 b,float r,int mask,QueryTriggerInteraction q)=>Overlap((a+b)*.5f,Vector3.one*r+(b-a)*.5f,mask);
    }
    public static class Time{public static float time,deltaTime,timeScale,unscaledTime,unscaledDeltaTime;}
    public static class QualitySettings {public static int GetQualityLevel()=>3;}
}

namespace Frontier.Campaign
{
    using UnityEngine;
    public static class MissionTravel
    {
        public static int Map;
        public static string Name(int id)=>"Map "+id;
        public static Color32 Accent(int i)=>i switch {
            2=>new(255,185,111,255),3=>new(102,235,255,255),4=>new(255,167,194,255),
            5=>new(178,242,135,255),6=>new(144,253,228,255),7=>new(255,143,84,255),
            8=>new(253,220,130,255),9=>new(204,166,255,255),10=>new(255,116,146,255),
            11=>new(250,173,105,255),12=>new(129,212,255,255),13=>new(255,195,55,255),
            14=>new(255,109,204,255),15=>new(104,248,241,255),_=>new(252,90,64,255)};
    }
    static class LocalGameSettings {public static int Quality=>3;public static string Text(string pl,string en)=>pl;}
    static class FrontierQuality {public static int Level=>3;}
    class HangarCamera:MonoBehaviour{ public Transform player;}
    class DuneSky:MonoBehaviour{ public void Build(Camera cam){}}
    public class HangarRoutes:MonoBehaviour{public const int PlanetRadius=34; public void RefreshArea(Bounds b){}}
    class PlayerMovement:MonoBehaviour{}
    class HangarSignals
    {
        public enum Cue{Gate}
        public static void Emit(Cue cue){}
    }
    static class CampaignRules {public static bool Indoor(int map)=>map is 1 or 3 or 7 or 8 or 10 or 12 or 13 or 16;}
    static class ServicePassage
    {
        public const float HalfWidth=1.6f;
        public static void Install(Transform t,Vector3 p){}
    }
    static class IndustrialPower{public static float MotorTime=>0;}
    static class ShuttleFlight{public static bool Active=>false;}
    static class FieldAudio{public static void Tram(Transform a){}}
    enum HazardKind{Fuel,Plasma,Crate,Barricade}
    static class FieldHazards
    {
        public static bool Explosive(HazardKind kind)=>kind is HazardKind.Fuel or HazardKind.Plasma;
        public static Transform Spawn(Vector3 p,HazardKind kind)=>new GameObject(kind.ToString()).transform;
    }
    public sealed partial class ColonyWorks
    {
        public static float NeonAvenue(int sector,float local)=>Avenue(sector,local);
        void ConstructArsenal()=>throw new NotSupportedException();
        void ArsenalBlock(int n,float z)=>throw new NotSupportedException();
        Material arsenalLights=null;
    }
}
