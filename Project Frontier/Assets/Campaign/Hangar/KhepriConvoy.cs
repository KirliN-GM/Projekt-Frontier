namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// An escort is a normal side contract. Only the broken carrier is interactive.
// Other stages complete on proximity, clearing both attackers or arrival.
// The central jammer and the Queen are deliberately independent of this route.
public sealed partial class FieldJobs
{
    KhepriConvoy convoy;
    internal KhepriConvoy Carrier=>convoy;
    bool ConvoyRepair=>convoy && SideStep==1;

    void BeginConvoy()
    {
        var root=new GameObject("ARES / relief carrier");
        root.transform.SetParent(transform,false);
        convoy=root.AddComponent<KhepriConvoy>();
        convoy.Build(grid);
        void Stage(string pl,string en,int circuit=0)
        {
            rescue.Add(new Job{kind=FieldProp.Kind.Beacon,subject=root.transform,pl=pl,en=en,circuit=circuit});
        }
        Stage("Eskortuj transportowiec","Escort the hauler");
        Stage("Napraw napęd","Repair the drive",1);
        Stage("Osłoń zjazd do kanionu","Cover the descent");
        Stage("Odeprzyj zasadzkę","Repel the ambush");
        Stage("Eskortuj do stacji 07","Escort to Station 07");
    }

    internal void AdvanceConvoy()
    {
        if(!convoy || done || Helped || puzzle || MissionTravel.Busy || ShuttleFlight.Active)return;
        var pilot=hero.transform.position;
        if(SideStep==3)optional.subject=convoy.Threat(pilot);
        var signal=convoy.Tick(SideStep,pilot,Time.deltaTime);
        switch(signal)
        {
            case KhepriConvoy.Signal.Advance:
                Finish(optional);
                break;
            case KhepriConvoy.Signal.Fault:
                Finish(optional);
                HangarSignals.Emit(HangarSignals.Cue.Warning);
                Notify(T("Awaria napędu! Podejdź do transportowca","Drive failure! Approach the hauler"));
                break;
            case KhepriConvoy.Signal.Raid:
                Finish(optional);
                HangarSignals.Emit(HangarSignals.Cue.Warning);
                Notify(T("Zasadzka! Pokonaj oba cele","Ambush! Eliminate both targets"));
                break;
            case KhepriConvoy.Signal.Regroup:
                Notify(T("Wróć do transportowca","Return to the hauler"),2);
                break;
            case KhepriConvoy.Signal.Yield:
                Notify(T("Zejdź z drogi transportowca","Clear the hauler’s path"),1.7f);
                break;
        }
    }
}

[DisallowMultipleComponent]
public sealed class KhepriConvoy : MonoBehaviour
{
    internal enum Signal { None, Fault, Raid, Advance, Regroup, Yield }
    const float StartZ=47, Breakdown=58, Canyon=82, FinishZ=107;
    const float TireRadius=.295f;
    Material alloy;
    Transform warning;
    readonly Transform[] axles=new Transform[3];
    EnemyHealth left,right;
    BoxCollider hull;
    HangarRoutes grid;
    Bounds previous;
    float depth=StartZ,lastGridDepth=StartZ,travel,speed,remind;
    bool started,attacking;

    internal void Build(HangarRoutes routes)
    {
        grid=routes;
        alloy=new Material(Resources.Load<Shader>("FrontierShuttle")){name="ARES / rescue convoy"};
        alloy.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        var cab=AresConvoys.Cab(true,-1).Bake(transform,"Carrier",alloy);
        AresConvoys.Pallet(2).Bake(cab,"Relief supplies",alloy).localPosition=Vector3.up*.69f;
        var frame=AresConvoys.Gantry().Bake(cab,"Cargo clamp",alloy);
        frame.localPosition=new Vector3(.625f,1.8f,0);
        frame.localScale=new Vector3(1.25f,1,1);
        axles[0]=AresConvoys.Axle().Bake(cab,"Axle",alloy);
        for(int i=1;i<3;i++)axles[i]=Instantiate(axles[0],cab,false);
        axles[0].localPosition=new Vector3(0,TireRadius,1.44f);
        axles[1].localPosition=new Vector3(0,TireRadius,-.11f);
        axles[2].localPosition=new Vector3(0,TireRadius,-.81f);

        var lamp=new ColonyMesh(180);
        var red=new Color32(255,66,21,24);
        lamp.Box(new Vector3(0,1.608f,1.31f),new Vector3(.85f,.14f,.18f),red);
        lamp.Box(new Vector3(0,.54f,-1.19f),new Vector3(1.06f,.105f,.07f),red);
        lamp.Ring(Vector3.up*1.41f,.34f,.45f,red,16);
        warning=lamp.Bake(cab,"Warning lights",alloy);
        warning.gameObject.SetActive(false);

        gameObject.layer=LayerMask.NameToLayer("ArenaObstacle");
        hull=gameObject.AddComponent<BoxCollider>();
        hull.center=new Vector3(0,.86f,.4f);
        hull.size=new Vector3(1.43f,1.7f,3.15f);
        Pose();
        Physics.SyncTransforms();
        previous=hull.bounds;
    }

    // Disabled movement components stay registered in the same list that
    // MissionBalance samples. Neither the aim sweep nor wave attacks can hit
    // a concealed post while its entire game object is inactive.
    internal void Reserve(EnemyHealth a,EnemyHealth b)
    {
        void Hold(EnemyHealth hp)
        {
            hp.gameObject.SetActive(false);
            hp.GetComponent<EnemyMovement>().SetAlert(false);
        }
        Hold(left=a);
        Hold(right=b);
    }

    static bool Alive(EnemyHealth foe)=>foe && !foe.IsDead;
    internal bool Ambusher(EnemyHealth hp)=>attacking && (hp==left || hp==right);
    internal Transform Threat(Vector3 pilot)
    {
        if(!Alive(left))return Alive(right)?right.transform:transform;
        if(!Alive(right))return left.transform;
        return (left.transform.position-pilot).sqrMagnitude<(right.transform.position-pilot).sqrMagnitude
            ?left.transform:right.transform;
    }

    // Stay on the inside of the western runner and curve back through the
    // viaduct. The front and rear axles span the changes of gradient.
    static Vector3 Road(float z)
    {
        float x=SmoothStep(-5.3f,4.2f,InverseLerp(StartZ,64,z))-
                SmoothStep(0,8.2f,InverseLerp(79,95,z));
        return new Vector3(x,KhepriRoute.Floor(z)+.048f,DuneWorld.Origin+z);
    }

    static Quaternion Slope(float z)=>Quaternion.LookRotation(Road(z+1.44f)-Road(z-.81f));
    void Pose()
    {
        transform.SetPositionAndRotation(Road(depth),Slope(depth));
        var spin=Quaternion.AngleAxis(travel*Rad2Deg/TireRadius,Vector3.right);
        foreach(var axle in axles)axle.localRotation=spin;
    }

    static float End(int stage)=>stage==0?Breakdown:stage==2?Canyon:FinishZ;
    static bool MovingStage(int stage)=>stage==0 || stage==2 || stage==4;
    static bool InPath(Vector3 local)=>local.z>-.85f && local.z<3 && Abs(local.x)<1.45f;
    static float Reach(float z)=>z>=61 && z<82?15:9;
    static float Next(float z,float dt,float velocity,float end)
    {
        // Use path distance for the wheel speed, including the lateral bends.
        float slope=(Road(z+.25f)-Road(z-.25f)).magnitude*2;
        return Min(end,z+dt*velocity/Max(1,slope));
    }

    internal Signal Tick(int stage,Vector3 pilot,float elapsed)
    {
        if(elapsed<=0)return Signal.None;
        bool blink=(stage==1 || stage==3) && Repeat(Time.time,.72f)<.36f;
        if(warning.gameObject.activeSelf!=blink)warning.gameObject.SetActive(blink);
        if(stage==3)
        {
            if(Alive(left) || Alive(right))return Signal.None;
            attacking=false;
            return Signal.Advance;
        }
        if(!MovingStage(stage))return Signal.None;
        var local=transform.InverseTransformPoint(pilot);
        bool far=local.sqrMagnitude>Reach(depth)*Reach(depth);
        if(far || InPath(local))
        {
            speed=0;
            if((far && !started) || Time.time<remind)return Signal.None;
            remind=Time.time+5;
            return far?Signal.Regroup:Signal.Yield;
        }

        started=true;
        float dt=Min(elapsed,.08f),end=End(stage);
        float cruise=depth>=62 && depth<80?6.75f:3.85f;
        float limit=Min(cruise,Sqrt((end-depth)*14)+.35f);
        speed=MoveTowards(speed,limit,7*dt);
        float next=Next(depth,dt,speed,end);
        travel+=Vector3.Distance(Road(depth),Road(next));
        depth=next;
        Pose();
        // Keep the navigation footprint current as the vehicle leaves a bay.
        // Refresh a short swept area, never rebuild the entire 280 m route.
        if(depth>=end || depth-lastGridDepth>=.6f)
        {
            lastGridDepth=depth;
            Physics.SyncTransforms();
            var dirty=previous;
            previous=hull.bounds;
            dirty.Encapsulate(previous);
            grid.RefreshArea(dirty);
        }
        if(depth<end)return Signal.None;
        speed=0;
        if(stage==0)return Signal.Fault;
        if(stage==2)
        {
            attacking=true;
            left.gameObject.SetActive(true);
            right.gameObject.SetActive(true);
            return Signal.Raid;
        }
        return Signal.Advance;
    }

    void OnDestroy()
    {
        // Axles share a single mesh. Destroy each generated buffer only once.
        var owned=new System.Collections.Generic.HashSet<Mesh>();
        foreach(var part in GetComponentsInChildren<MeshFilter>(true))
            if(part.sharedMesh && owned.Add(part.sharedMesh))Destroy(part.sharedMesh);
        if(alloy)Destroy(alloy);
    }

#if UNITY_EDITOR
    // Exercise the same motion and signal transitions on the populated map
    // while the clock is frozen. No player progression or quest callbacks.
    internal void Verify()
    {
        static void Check(bool ok,string part)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / Escort / "+part);
        }
        Check(grid && left && right && !left.Aimable && !right.Aimable &&
            !left.gameObject.activeSelf && !right.gameObject.activeSelf,"concealed ambush");
        Check(Alive(left) && Alive(right) && left.agent.Id<19 && right.agent.Id>=19,"mixed patrol");
        Check(Time.timeScale==0 && depth==StartZ && !started,"fresh scene");
        int mask=LayerMask.GetMask("ArenaObstacle");
        var hit=new Collider[8];
        for(float z=StartZ;z<=FinishZ;z+=.25f)
        {
            var rot=Slope(z);
            int count=Physics.OverlapBoxNonAlloc(Road(z)+rot*hull.center,hull.size*.51f,hit,rot,mask,QueryTriggerInteraction.Ignore);
            for(int i=0;i<count;i++)Check(hit[i]==hull,$"blocked at {z:F1} m by {hit[i].name}");
        }
        var visitor=Road(Breakdown)+Slope(Breakdown)*new Vector3(-2,1,0);
        Check(!Physics.CheckSphere(visitor,.5f,mask,QueryTriggerInteraction.Ignore),"repair approach");
        var savedLeft=left;
        var savedRight=right;
        try
        {
            Signal Drive(int stage)
            {
                for(int i=0;i<500;i++)
                {
                    var pilot=transform.TransformPoint(new Vector3(-2,1,-1));
                    var signal=Tick(stage,pilot,1f/30);
                    if(signal!=Signal.None)return signal;
                }
                return Signal.None;
            }
            Check(Tick(0,Vector3.zero,.1f)==Signal.None && depth==StartZ,"wait for escort");
            Check(Drive(0)==Signal.Fault && depth==Breakdown,"breakdown");
            Check(Tick(1,visitor,.1f)==Signal.None && depth==Breakdown,"wait for repair");
            Check(Drive(2)==Signal.Raid && depth==Canyon && left.Aimable && right.Aimable,"ambush");
            Check(Tick(3,visitor,.1f)==Signal.None,"wait for both guards");
            left=null;
            Check(Tick(3,visitor,.1f)==Signal.None && Threat(visitor)==right.transform,"track final guard");
            right=null;
            Check(Tick(3,visitor,.1f)==Signal.Advance,"all clear");
            Check(Tick(4,Vector3.zero,.1f)==Signal.Regroup && depth==Canyon,"regroup");
            Check(Drive(4)==Signal.Advance && depth==FinishZ && travel>60,"delivery");
            Debug.Log("Frontier / Escort / OK / 5 stages, clearance, repair stop, ambush, regroup and delivery");
        }
        finally
        {
            Reserve(savedLeft,savedRight);
            speed=travel=remind=0;
            depth=lastGridDepth=StartZ;
            started=attacking=false;
            warning.gameObject.SetActive(false);
            Pose();
            Physics.SyncTransforms();
            grid.RefreshArea(previous);
            previous=hull.bounds;
            grid.RefreshArea(previous);
        }
    }
#endif
}
}
