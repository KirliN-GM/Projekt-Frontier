namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Flush with the deck, never an obstacle for walking, navigation or aiming.
// A direction indicator at either end points towards a full-width safe lane.
[DisallowMultipleComponent, DefaultExecutionOrder(74)]
public sealed class ColonyHazards : MonoBehaviour
{
    const float Radius=4.46f, Depth=1.03f, Lead=1.25f, Surge=.83f;
    static readonly int Signal=Shader.PropertyToID("_Signal");
    static readonly Vector3 X=Vector3.right,Y=Vector3.up,Z=Vector3.forward;
    enum Phase { Waiting, Charging, Active, Cooldown }

    sealed class Pad
    {
        public MeshRenderer renderer;
        public Phase phase;
        public float elapsed;
        public bool spent;
        public Vector3 center;
    }

    PlayerHealth player;
    PlayerMovement movement;
    Material material;
    Mesh mesh;
    MaterialPropertyBlock state;
    Pad first,second;
    float penalty;

    public void Build(PlayerHealth hero,int map)
    {
        if(material || !hero || map<6 || map>10) return;
        var shader=Resources.Load<Shader>("ColonyHazards");
        // An unavailable telegraph must never leave an invisible trigger.
        if(!shader || !shader.isSupported)return;
        player=hero;
        movement=hero.GetComponent<PlayerMovement>();
        penalty=map<8?7:map<10?8:9;
        material=new Material(shader){name="Transit | Pressure field"};
        material.SetFloat("_Kind",map-6);
        mesh=BuildPad();
        state=new MaterialPropertyBlock();
        int a=map==7?3:map==9?5:4;
        int b=map==6?7:map==7?6:map;
        first=Place(a,map%2==0?-.44f:.44f);
        second=Place(b,map%2==0?.44f:-.44f);
    }

    Pad Place(int sector,float offset)
    {
        if(sector<=1 || sector>=ColonyPath.Count)return null;
        float z=(sector-1)*50+6;
        if(ColonyPath.Width(z)<Radius+5)return null;
        var obj=new GameObject("Transit hazard "+sector,typeof(MeshFilter),typeof(MeshRenderer));
        obj.transform.SetParent(transform,false);
        obj.transform.localPosition=new Vector3(ColonyPath.Center(z)+offset,.054f+ColonyTraversal.Height(z),z);
        obj.GetComponent<MeshFilter>().sharedMesh=mesh;
        var mr=obj.GetComponent<MeshRenderer>();
        mr.sharedMaterial=material;
        mr.shadowCastingMode=ShadowCastingMode.Off;
        mr.receiveShadows=false;mr.lightProbeUsage=LightProbeUsage.Off;
        mr.reflectionProbeUsage=ReflectionProbeUsage.Off;
        var pad=new Pad{renderer=mr,center=obj.transform.position};
        Show(pad,0,0);
        return pad;
    }

    void Show(Pad pad,float load,float fire)
    {
        state.SetVector(Signal,new Vector4(load,fire,pad.phase==Phase.Cooldown?1:0,0));
        pad.renderer.SetPropertyBlock(state);
    }

    void LateUpdate()
    {
        if(!player || !material || Time.timeScale<=0 || MissionTravel.Busy || ShuttleFlight.Active)return;
        bool playing=!player.IsDead && player.isActiveAndEnabled && movement && movement.isActiveAndEnabled;
        Step(first,playing);
        Step(second,playing && !player.IsDead);
    }

    void Step(Pad pad,bool playing)
    {
        if(pad==null || !pad.renderer)return;
        Vector3 d=player.transform.position-pad.center;
        float z=Mathf.Abs(d.z),x=Mathf.Abs(d.x);
        bool show=z<69;
        if(pad.renderer.enabled!=show)pad.renderer.enabled=show;
        if(!playing || !show)
        {
            if(pad.phase!=Phase.Waiting){pad.phase=Phase.Waiting;Show(pad,0,0);}
            pad.spent=false;
            return;
        }
        bool over=z<=Depth && x<=Radius;
        // A stationary scout can be caught only once until leaving the plate.
        if(z>Depth+.25f || x>Radius+.25f)pad.spent=false;
        if(pad.phase==Phase.Waiting)
        {
            if(pad.spent || z>8.3f || x>Radius+1.6f)return;
            pad.phase=Phase.Charging;pad.elapsed=0;
            HangarSignals.Emit(HangarSignals.Cue.Warning);
        }
        // Cap clock steps so one stalled frame never skips the warning.
        pad.elapsed+=Mathf.Min(Time.deltaTime,.075f);
        if(pad.phase==Phase.Charging)
        {
            if(pad.elapsed<Lead){Show(pad,pad.elapsed/Lead,0);return;}
            pad.phase=Phase.Active;pad.elapsed=0;
        }
        if(pad.phase==Phase.Active)
        {
            if(pad.elapsed>=Surge)
            {
                pad.phase=Phase.Cooldown;pad.elapsed=0;
                Show(pad,0,0);
                return;
            }
            Show(pad,1,1);
            // The scout's origin is 1 m above the deck. A well-timed jump,
            // a roll or existing spawn protection all clear this crossing.
            if(over && !pad.spent && d.y<1.73f)
            {
                pad.spent=true;
                if(!player.IsInvulnerable)player.TakeDamageFrom(penalty,pad.center);
            }
            return;
        }
        if(pad.elapsed>=2.96f)
        {
            pad.phase=Phase.Waiting;
            Show(pad,0,0);
        }
    }

    static Mesh BuildPad()
    {
        var p=new List<Vector3>(208);
        var uv=new List<Vector4>(208);
        var ix=new List<int>(312);
        void Panel(Vector3 center,Vector3 u,Vector3 v,float code,float seed=0)
        {
            int k=p.Count;
            p.Add(center-u-v);p.Add(center+u-v);p.Add(center+u+v);p.Add(center-u+v);
            uv.Add(new Vector4(-1,-1,code,seed));uv.Add(new Vector4(1,-1,code,seed));
            uv.Add(new Vector4(1,1,code,seed));uv.Add(new Vector4(-1,1,code,seed));
            ix.Add(k);ix.Add(k+1);ix.Add(k+2);ix.Add(k+2);ix.Add(k+3);ix.Add(k);
        }
        Panel(Vector3.zero,X*Radius,Z*Depth,0);
        for(int s=-1;s<=1;s+=2)
        {
            for(int j=0;j<2;j++)
            for(int k=-1;k<=1;k+=2)
            {
                Vector3 edge=X*(s*(Radius+.28f+.47f*j));
                Vector3 wing=X*(s*.38f)-Z*(k*.62f);
                Panel(edge+wing*.5f,wing*.5f,X*.085f,1);
            }
            Panel(X*(s*Radius)+Y*.42f,X*.067f,Y*.42f,2);
            Panel(X*(s*Radius)+Y*.42f,Z*.067f,Y*.42f,2);
        }
        for(int k=0;k<11;k++)
        {
            Vector3 foot=X*((k-5)*.8f)+Z*(k%2==0?.32f:-.32f);
            Panel(foot+Y*.77f,X*.45f,Y*.77f,3,k);
            Panel(foot+Y*.77f,Z*.45f,Y*.77f,3,k);
        }
        Panel(Y*.39f,X*Radius,Y*.39f,4);
        var m=new Mesh{name="Transit | Vent and escape markers"};
        m.SetVertices(p);m.SetUVs(0,uv);m.SetTriangles(ix,0);m.UploadMeshData(true);
        return m;
    }

    void OnDestroy()
    {
        if(mesh)Destroy(mesh);
        if(material)Destroy(material);
    }
}
}
