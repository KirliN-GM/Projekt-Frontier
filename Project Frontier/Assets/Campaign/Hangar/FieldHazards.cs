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

    // Apply the same clearance to hand-authored and procedural tanks, even on
    // different decks. No combination of fuel/plasma can daisy-chain.
    internal const float MinimumSeparation=8f;
    internal static bool Explosive(HazardKind kind)=>kind is HazardKind.Fuel or HazardKind.Plasma;

    static float DistanceSquared(Vector3 a,Vector3 b)
    {
        float dx=a.x-b.x,dz=a.z-b.z;
        return dx*dx+dz*dz;
    }
    bool FreeSocket(Vector3 p)
    {
        foreach(var tank in tanks)
            if(tank && tank.isActiveAndEnabled && !tank.Spent &&
                DistanceSquared(p,tank.transform.position)<MinimumSeparation*MinimumSeparation)
                return false;
        return true;
    }

    internal static bool SafeShot(HangarBlast trigger,Vector3 player)
    {
        if(!trigger || trigger.Spent || !trigger.isActiveAndEnabled)return false;
        float margin=trigger.radius+1;
        return (player-trigger.transform.position).sqrMagnitude>margin*margin;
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
        if(Explosive(kind) && !lib.FreeSocket(ground))return null;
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
        // Move the original hangar's east plasma socket away from the adjacent
        // fuel drum before registering either one, independent of Awake order.
        if(MissionTravel.Map==1 && kind==HazardKind.Plasma &&
            DistanceSquared(bottom,new Vector3(15,0,19))<.01f)
            bottom+=new Vector3(4.5f,0,-.5f);
        var lib=Get();
        if(Explosive(kind) && !lib.FreeSocket(bottom))
        {
            // New authored layouts must never leave a hazardous duplicate.
            prop.gameObject.SetActive(false);
            Debug.LogWarning("Frontier / Occupied explosive socket at "+bottom,prop);
            return;
        }
        prop.transform.position=bottom+Vector3.up*(Size(kind).y*.5f);
        lib.Configure(prop,kind,bottom.y);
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
        if(Explosive(kind))
        {
            if(!prop.TryGetComponent(out HangarBlast blast))blast=prop.gameObject.AddComponent<HangarBlast>();
            tanks.Add(blast);
            blast.Plasma=plasma;
            blast.radius=plasma?4.6f:3.85f;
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
    internal static void VerifyLive()
    {
        int count=0,map=MissionTravel.Map;
        float closest=float.PositiveInfinity;
        if(!owner)throw new System.InvalidOperationException("Frontier / No container registry / map "+map);
        var all=owner.tanks;
        for(int i=0;i<all.Count;i++)
        {
            var a=all[i];
            if(!a || !a.isActiveAndEnabled || a.Spent)continue;
            count++;
            if(a.radius>=MinimumSeparation)throw new System.InvalidOperationException("Frontier / Blast reach / map "+map);
            for(int j=0;j<i;j++)
            {
                var other=all[j];
                if(!other || !other.isActiveAndEnabled || other.Spent)continue;
                closest=Mathf.Min(closest,DistanceSquared(a.transform.position,other.transform.position));
            }
        }
        if(count<2 || map==1 && count!=12 || closest<MinimumSeparation*MinimumSeparation || HangarBlast.Damage!=250f)
            throw new System.InvalidOperationException($"Frontier / Tank layout / map {map} / {count} containers, nearest {Mathf.Sqrt(closest)} m");
        Debug.Log($"Frontier / Tanks / OK / map {map} / {count} containers, nearest {Mathf.Sqrt(closest):F2} m, {HangarBlast.Damage} base damage");
    }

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
            Check(!Spawn(root.transform.position+new Vector3(2.7f,0,9),HazardKind.Plasma),"reject adjacent pair");
            Check(!Spawn(root.transform.position+new Vector3(7.99f,5,9),HazardKind.Fuel),"reject stacked barrels");
            var plasma=Add(HazardKind.Plasma,8);
            var crate=Add(HazardKind.Crate,2.7f);
            var barricade=Add(HazardKind.Barricade,13.3f);
            var module=Add(HazardKind.Module,16);
            var victim=new GameObject("Test hit",typeof(BoxCollider),typeof(EnemyHealth));
            victim.transform.SetParent(root.transform,false);
            victim.transform.localPosition=new Vector3(-2,1,9);
            victim.AddComponent<SphereCollider>();
            var enemy=victim.GetComponent<EnemyHealth>();
            enemy.ConfigureLife(500);
            var dummy=new GameObject("Test pilot");
            dummy.SetActive(false);
            dummy.transform.SetParent(root.transform,false);
            dummy.transform.localPosition=new Vector3(8,1,11);
            dummy.AddComponent<BoxCollider>();
            dummy.AddComponent<SphereCollider>();
            var pilot=dummy.AddComponent<PlayerHealth>();
            pilot.maxHealth=500;
            dummy.SetActive(true);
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
            Check(fuel.CanAutoFire(plasma.transform.position),"isolated shot");
            fuel.DamageBy(10);
            Check(!fuel.Broken,"early rupture");
            fuel.DamageBy(40);
            Check(fuel.Broken && !plasma.Broken && crate.Broken && !barricade.Broken && !module.Broken,"isolated detonation");
            Check(!fuel.GetComponent<BoxCollider>().enabled && Mathf.Abs(enemy.CurrentHealth-250)<.01f,"one fuel hit per actor");
            Check(pilot.CurrentHealth==500,"fuel radius");
            victim.transform.localPosition=new Vector3(4,1,9);
            enemy.ConfigureLife(500);
            Physics.SyncTransforms();
            plasma.DamageBy(50);
            plasma.DamageBy(50);
            Check(plasma.Broken && !barricade.Broken && enemy.CurrentHealth==250,"one plasma hit at 4 m");
            Check(pilot.CurrentHealth==250,"one plasma hit per pilot");
            camera.fieldOfView=140;
            Aim(16,module);
            module.DamageBy(160);module.DamageBy(999);
            Check(broken==1 && module.Broken,"single objective completion");
            barricade.DamageBy(180);
            Check(barricade.Broken,"cover");
            Debug.Log("Frontier / Hazards / OK / 5 models, automatic & manual, separation, radius, 250 damage once per target and objective");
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
