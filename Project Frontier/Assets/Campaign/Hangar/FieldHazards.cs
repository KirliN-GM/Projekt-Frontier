namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

internal enum HazardKind { Fuel, Plasma, Crate, Barricade, Module }

// Mesh and material lifetime follows the current map. All instances, including
// the authored tanks in the original hangar, share these resources.
[DisallowMultipleComponent]
public sealed class FieldHazards : MonoBehaviour
{
    static FieldHazards owner;
    readonly Mesh[] shapes=new Mesh[5];
    readonly Mesh[] shards=new Mesh[5];
    Material alloy;
    HangarRoutes grid;
    readonly System.Collections.Generic.List<HangarBlast> tanks=new();
    readonly System.Collections.Generic.List<HangarBlast> chain=new();
    // Do not set off a nearby tank by auto-firing at a distant member of
    // its chain. Only evaluated when the player aims straight at a tank.
    internal static bool SafeShot(HangarBlast trigger,Vector3 player)
    {
        if(!owner)return false;
        var pending=owner.chain;
        pending.Clear();
        pending.Add(trigger);
        for(int i=0;i<pending.Count;i++)
        {
            var blast=pending[i];
            Vector3 p=blast.transform.position;
            float margin=blast.radius+1;
            if((player-p).sqrMagnitude<=margin*margin)return false;
            foreach(var neighbour in owner.tanks)
            {
                if(!neighbour || !neighbour.isActiveAndEnabled || neighbour.Spent ||
                    (neighbour.transform.position-p).sqrMagnitude>blast.radius*blast.radius ||
                    pending.Contains(neighbour))continue;
                pending.Add(neighbour);
            }
        }
        return true;
    }
    internal static Vector3 Size(HazardKind kind)=>kind switch
    {
        HazardKind.Module=>new Vector3(1.65f,2.45f,1.65f),
        HazardKind.Crate=>new Vector3(1.65f,1.5f,1.65f),
        HazardKind.Barricade=>new Vector3(3.2f,1.35f,.75f),
        _=>new Vector3(1.25f,2.25f,1.25f)
    };
    static FieldHazards Get()
    {
        if(!owner)
        {
            owner=new GameObject("Field / container library").AddComponent<FieldHazards>();
            owner.alloy=new Material(Resources.Load<Shader>("FrontierShuttle")){name="Field / oxidized alloy"};
            owner.alloy.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
            owner.grid=Object.FindFirstObjectByType<HangarRoutes>();
        }
        return owner;
    }
    void OnDestroy()
    {
        foreach(var mesh in shapes)if(mesh)Destroy(mesh);
        foreach(var mesh in shards)if(mesh)Destroy(mesh);
        if(alloy)Destroy(alloy);
        if(owner==this)owner=null;
    }

    internal static HangarBreakable Spawn(Vector3 ground,HazardKind kind,float yaw=0)
    {
        var lib=Get();
        var go=new GameObject("Field / "+kind,typeof(MeshFilter),typeof(MeshRenderer),typeof(BoxCollider));
        go.layer=LayerMask.NameToLayer("ArenaObstacle");
        go.transform.SetParent(lib.transform,false);
        go.transform.SetPositionAndRotation(ground+Vector3.up*(Size(kind).y*.5f),Quaternion.Euler(0,yaw,0));
        var prop=go.AddComponent<HangarBreakable>();
        prop.routes=lib.grid;
        lib.Configure(prop,kind,ground.y);
        return prop;
    }

    internal static void Retrofit(HangarBreakable prop,HazardKind kind)
    {
        var body=prop.GetComponent<BoxCollider>();
        Vector3 bottom=prop.transform.TransformPoint(body.center-Vector3.up*body.size.y*.5f);
        prop.transform.position=bottom+Vector3.up*(Size(kind).y*.5f);
        Get().Configure(prop,kind,bottom.y);
    }

    void Configure(HangarBreakable prop,HazardKind kind,float floor)
    {
        int i=(int)kind;
        prop.Kind=kind;
        prop.durability=kind switch
        {
            HazardKind.Crate=>65, HazardKind.Barricade=>115, HazardKind.Module=>135, _=>50
        };
        bool plasma=kind==HazardKind.Plasma;
        if(plasma || kind==HazardKind.Fuel)
        {
            if(!prop.TryGetComponent(out HangarBlast blast))blast=prop.gameObject.AddComponent<HangarBlast>();
            tanks.Add(blast);
            blast.Plasma=plasma;
            blast.radius=plasma?4.6f:3.85f;
            blast.damage=plasma?54:42;
        }
        var body=prop.GetComponent<BoxCollider>();
        Vector3 size=Size(kind);
        // Patrol and route checks run at the reference deck elevation, even on
        // raised walkways. Never use this buried extension as the blast origin.
        float extra=MissionTravel.Planet && floor>0 && floor<32?floor:0;
        body.size=size+Vector3.up*extra;
        body.center=Vector3.down*(extra*.5f);
        if(!shapes[i])
        {
            shapes[i]=FieldHazardModels.Build(kind,size.y);
            var piece=new ColonyMesh(32);
            var tint=kind switch
            {
                HazardKind.Fuel=>new Color32(228,47,37,255),
                HazardKind.Plasma=>new Color32(47,183,255,41),
                HazardKind.Module=>new Color32(251,119,30,255),
                _=>new Color32(114,136,154,255)
            };
            piece.Box(Vector3.zero,new Vector3(.26f,.13f,.073f),tint);
            shards[i]=piece.Geometry("Shards / "+kind);
        }
        prop.fragment=shards[i];
        prop.GetComponent<MeshFilter>().sharedMesh=shapes[i];
        var renderer=prop.GetComponent<MeshRenderer>();
        renderer.sharedMaterial=alloy;
        renderer.shadowCastingMode=ShadowCastingMode.Off;
        renderer.receiveShadows=false;
        renderer.lightProbeUsage=LightProbeUsage.Off;
        renderer.reflectionProbeUsage=ReflectionProbeUsage.Off;
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        static void Check(bool success,string detail)
        {
            if(!success)throw new System.InvalidOperationException("Frontier / Hazards / "+detail);
        }
        var root=new GameObject("Field hazard checks");
        root.transform.position=new Vector3(0,142,-474);
        HangarBreakable Add(HazardKind kind,float x)
        {
            var obj=Spawn(root.transform.position+new Vector3(x,0,9),kind);
            obj.transform.SetParent(root.transform,true);
            obj.routes=null;
            Check(obj.GetComponent<MeshFilter>().sharedMesh.vertexCount>100 && obj.Kind==kind,"model "+kind);
            return obj;
        }
        try
        {
            var fuel=Add(HazardKind.Fuel,0);
            var plasma=Add(HazardKind.Plasma,2.7f);
            var crate=Add(HazardKind.Crate,5.4f);
            var barricade=Add(HazardKind.Barricade,12);
            var module=Add(HazardKind.Module,16);
            var victim=new GameObject("Test hit",typeof(BoxCollider),typeof(EnemyHealth));
            victim.transform.SetParent(root.transform,false);
            victim.transform.localPosition=new Vector3(-2,1,9);
            victim.AddComponent<SphereCollider>();
            var enemy=victim.GetComponent<EnemyHealth>();
            enemy.ConfigureLife(500);
            int broken=0;
            module.Destroyed+=()=>broken++;
            var camera=root.AddComponent<Camera>();
            camera.enabled=false;
            camera.fieldOfView=60;camera.aspect=2;
            var trace=new AimSweep();
            Physics.SyncTransforms();
            void Aim(float x,HangarBreakable target)
            {
                var socket=root.transform.position+new Vector3(x,1.14f,0);
                foreach(bool automatic in new[]{true,false})
                {
                    trace.Resolve(camera,root.transform,socket,.9f,.075f,24,0,true,automatic);
                    Check(trace.Clear && trace.Scenery==target && target.CanAutoFire(socket),"direct shot "+target.Kind);
                }
            }
            Aim(0,fuel);
            Check(!fuel.CanAutoFire(fuel.transform.position+Vector3.forward*3),"unsafe shot");
            Check(!fuel.CanAutoFire(plasma.transform.position+Vector3.right*3),"unsafe chain");
            fuel.DamageBy(10);
            Check(!fuel.Broken,"early rupture");
            fuel.DamageBy(40);
            Check(fuel.Broken && plasma.Broken && crate.Broken && !barricade.Broken && !module.Broken,"chain");
            Check(!fuel.GetComponent<BoxCollider>().enabled && Mathf.Abs(enemy.CurrentHealth-395)<.01f,"one damage per actor");
            camera.fieldOfView=140;
            Aim(16,module);
            module.DamageBy(160);module.DamageBy(999);
            Check(broken==1 && module.Broken,"single objective completion");
            barricade.DamageBy(180);
            Check(barricade.Broken,"cover");
            Debug.Log("Frontier / Hazards / OK / 5 models, automatic & manual, chain, radius, single damage and objective");
        }
        finally
        {
            root.SetActive(false);
            Destroy(root);
            Physics.SyncTransforms();
        }
    }
#endif
}
}
