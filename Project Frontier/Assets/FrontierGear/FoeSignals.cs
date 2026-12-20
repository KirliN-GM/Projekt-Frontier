using UnityEngine;
using UnityEngine.Rendering;
using System.Collections.Generic;
using static UnityEngine.Mathf;

// One dynamic batch per pilot. No collider, particle system or GameObject per shot.
[DefaultExecutionOrder(145)]
public sealed class FoeSignals : MonoBehaviour
{
    readonly List<Vector3> pos=new(2048);
    readonly List<Color> tint=new(2048);
    readonly List<int> tris=new(3072);
    Mesh mesh;
    MeshRenderer batch;
    Material material;
    bool uploaded;
    internal float NextCue;
    internal static FoeSignals For(Transform hero) =>
        hero.TryGetComponent(out FoeSignals v)?v:hero.gameObject.AddComponent<FoeSignals>();

    void Awake()
    {
        Shader shader=Resources.Load<Shader>("ColonyAttackSignal");
        if(!shader || !shader.isSupported)return;
        material=new Material(shader){name="Frontier / hostile indicators"};
        var obj=new GameObject("Attack paths",typeof(MeshFilter),typeof(MeshRenderer));
        if(obj.scene!=gameObject.scene)UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(obj,gameObject.scene);
        mesh=new Mesh{name="Attack paths"};
        mesh.MarkDynamic();
        obj.GetComponent<MeshFilter>().sharedMesh=mesh;
        batch=obj.GetComponent<MeshRenderer>();
        batch.sharedMaterial=material;
        batch.shadowCastingMode=ShadowCastingMode.Off;
        batch.receiveShadows=false;
        batch.enabled=false;
    }

    void OnDisable(){if(batch)batch.enabled=false; Clear();}
    void OnDestroy()
    {
        if(batch)Destroy(batch.gameObject);
        if(material)Destroy(material);
        if(mesh)Destroy(mesh);
    }
    void Clear(){pos.Clear();tint.Clear();tris.Clear();uploaded=false;}

    void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color color)
    {
        if(uploaded)Clear();
        int i=pos.Count;
        if(i>64000)return;
        pos.Add(a);pos.Add(b);pos.Add(c);pos.Add(d);
        for(int j=0;j<4;j++)tint.Add(color);
        tris.Add(i);tris.Add(i+1);tris.Add(i+2);tris.Add(i);tris.Add(i+2);tris.Add(i+3);
    }
    void LateUpdate()
    {
        if(!batch || Time.deltaTime<=0)return;
        if(uploaded || pos.Count==0){batch.enabled=false;return;}
        mesh.Clear();
        mesh.SetVertices(pos);
        mesh.SetColors(tint);
        mesh.SetTriangles(tris,0);
        batch.enabled=true;
        uploaded=true;
    }
    public void Stroke(Vector3 from,Vector3 to,float half,Color color)
    {
        Vector3 l=Vector3.Cross(Vector3.up,to-from).normalized*half;
        Quad(from-l,from+l,to+l,to-l,color);
    }

    public void Bolt(Vector3 a,Vector3 b,float width,Color color)
    {
        Stroke(a,b,width*1.35f,color*.8f);
        Stroke(a,b,width*.37f,Color.white);
        Vector3 up=Vector3.up*width;
        Quad(a-up,a+up,b+up,b-up,color);
        Vector3 r=Vector3.right*width;
        Quad(b-up-r,b+up-r,b+up+r,b-up+r,Color.white);
    }

    static Vector3 Floor(FoeAgent unit,Vector3 vec)
    {
        vec.y=.104f+unit.Ground(vec);return vec;
    }
    public void Lane(FoeAgent unit,Vector3 at,Vector3 axis,float length,float width,Color color)
    {
        Vector3 side=Vector3.Cross(Vector3.up,axis)*width;
        int n=CeilToInt(length/1.35f);
        var left=Floor(unit,at-side);var right=Floor(unit,at+side);
        for(int i=1;i<=n;i++)
        {
            var point=at+axis*(length*i/n);
            var x=Floor(unit,point-side);var y=Floor(unit,point+side);
            Quad(left,right,y,x,color*.18f);
            Stroke(left,x,.038f,color);Stroke(right,y,.038f,color);
            if(i%2==0){
                Vector3 tip=Floor(unit,point);
                Stroke(tip,tip-.47f*axis-side*.45f,.045f,color);
                Stroke(tip,tip-.47f*axis+side*.45f,.045f,color);
            }
            left=x;right=y;
        }
    }

    // Angle, inner radius and origin are shared with the damage check.
    public void Ring(FoeAgent unit,Vector3 center,Vector3 axis,float outer,float inner,float half,Color color)
    {
        int n=half>=179?30:14;
        Vector3 side=Vector3.Cross(Vector3.up,axis);
        Vector3 last=default,start=default;
        for(int i=0;i<=n;i++)
        {
            float angle=(2f*i/n-1)*half*Deg2Rad;
            Vector3 radial=axis*Cos(angle)+side*Sin(angle);
            Vector3 rim=Floor(unit,center+radial*outer),core=Floor(unit,center+radial*inner);
            if(i!=0){
                Quad(start,last,rim,core,color*.22f);
                Stroke(last,rim,.056f,color);
                if(inner>.01f)Stroke(start,core,.052f,color);
                if(i%3==0)Stroke(rim,Vector3.Lerp(rim,core,.18f),.038f,color);
            }
            if(half<179 && (i==0 || i==n))Stroke(core,rim,.048f,color);
            last=rim;start=core;
        }
    }
}

