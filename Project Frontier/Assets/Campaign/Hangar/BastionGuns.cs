namespace Frontier.Campaign
{
using UnityEngine;

// One housing, flash and tracer mesh per installation. The authority for
// damage, rate of fire, and ammunition remains with the defence simulation.
[DisallowMultipleComponent]
public sealed class BastionGuns : MonoBehaviour
{
    const float Burst=.135f;
    struct Mount
    {
        public Transform head;
        public MeshRenderer flare, beam;
        public Vector3 seat;
        public Quaternion home;
        public bool second;
        public float heat;
    }
    Mount[] battery;
    bool tracking, moving, twin;
    Vector3 target;
    float length;
    internal bool Moving => moving;
    internal int Count => battery?.Length ?? 0;
    internal static int CountFor(int level) => level<=0 ? 0 : 4+2*Mathf.Min(level/5,4);
    internal Vector3 Pivot(int index) => transform.TransformPoint(battery[index].seat);
    internal Vector3 Muzzle(int index)
    {
        ref var gun=ref battery[index];
        return gun.head.TransformPoint(new Vector3(twin?(gun.second?.216f:-.216f):0,0,length));
    }

    internal static void Install(Transform parent,Vector3[] sockets,int level,Material alloy)
    {
        var deck=new GameObject("Bastion / batteries");
        deck.layer=parent.gameObject.layer;
        deck.transform.SetParent(parent,false);
        var guns=deck.AddComponent<BastionGuns>();
        guns.SetUp(sockets,level,alloy);
    }

    void SetUp(Vector3[] seats,int level,Material alloy)
    {
        twin=level>=7;
        length=1.48f+level*.022f;
        battery=new Mount[seats.Length];
        var shell=BastionWorks.Gun(length,level,twin);
        var streak=new ColonyMesh();
        streak.Box(new Vector3(0,0,.5f),new Vector3(.057f,.057f,1),BastionWorks.Arc);
        var spark=new ColonyMesh();
        spark.Drum(Vector3.zero,.26f,.006f,.58f,BastionWorks.White,6,Quaternion.Euler(90,0,0));
        spark.Drum(new Vector3(0,0,-.18f),.015f,.29f,.19f,BastionWorks.Arc,6,Quaternion.Euler(90,0,0));
        for(int i=0;i<seats.Length;i++)
        {
            ref var mount=ref battery[i];
            mount.seat=seats[i];
            var radial=Vector3.ProjectOnPlane(mount.seat,Vector3.up);
            mount.home=Quaternion.LookRotation(radial)*Quaternion.Euler(-6,0,0);
            if(i==0)
            {
                mount.head=shell.Bake(transform,"Bastion / cannon",alloy);
                mount.beam=streak.Bake(transform,"Bastion / pulse",alloy).GetComponent<MeshRenderer>();
                mount.flare=spark.Bake(transform,"Bastion / flash",alloy).GetComponent<MeshRenderer>();
            }
            else
            {
                mount.head=Instantiate(battery[0].head,transform,false);
                mount.beam=Instantiate(battery[0].beam,transform,false);
                mount.flare=Instantiate(battery[0].flare,transform,false);
            }
            mount.head.SetLocalPositionAndRotation(mount.seat,mount.home);
            mount.flare.enabled=mount.beam.enabled=false;
        }
    }

    // Global coordinates keep aim correct if the player rotates the diorama.
    internal void Aim(Vector3 worldTarget)
    {
        target=worldTarget;
        tracking=moving=true;
    }
    Quaternion Direction(ref Mount gun)
    {
        if(!tracking)return gun.home;
        var delta=transform.InverseTransformPoint(target)-gun.seat;
        if(delta.sqrMagnitude<.0001f)return gun.home;
        var axis=delta.x*delta.x+delta.z*delta.z<.00001f ? Vector3.forward : Vector3.up;
        return Quaternion.LookRotation(delta,axis);
    }
    internal void Fire(int index,Vector3 worldTarget)
    {
        if((uint)index>=Count)return;
        Aim(worldTarget);
        ref var gun=ref battery[index];
        gun.heat=Burst;
        gun.second=!gun.second;
        gun.head.SetLocalPositionAndRotation(gun.seat,Direction(ref gun));
        var origin=Muzzle(index);
        var ray=worldTarget-origin;
        float distance=ray.magnitude;
        var aim=distance>.001f ? Quaternion.LookRotation(ray,Mathf.Abs(ray.y)>.999f*distance?Vector3.right:Vector3.up)
                              : gun.head.rotation;
        var beam=gun.beam.transform;
        beam.SetPositionAndRotation(origin,aim);
        beam.localScale=new Vector3(1,1,distance/Mathf.Max(.001f,transform.lossyScale.x));
        gun.flare.transform.SetPositionAndRotation(origin,aim);
        gun.flare.transform.localScale=Vector3.one;
        gun.flare.enabled=true;
        gun.beam.enabled=distance>.001f;
    }
    internal void StandDown()
    {
        tracking=false;
        moving=true;
        for(int i=0;i<Count;i++)
        {
            ref var gun=ref battery[i];
            gun.heat=0;
            gun.flare.enabled=gun.beam.enabled=false;
            gun.head.localPosition=gun.seat;
        }
    }
    void Update()
    {
        if(!moving)return;
        float dt=Mathf.Min(.08f,Time.unscaledDeltaTime);
        moving=tracking;
        for(int i=0;i<Count;i++)
        {
            ref var gun=ref battery[i];
            var desired=Direction(ref gun);
            var rot=Quaternion.RotateTowards(gun.head.localRotation,desired,dt*240);
            moving|=Quaternion.Angle(rot,desired)>.05f;
            float kick=0;
            if(gun.heat>0)
            {
                gun.heat=Mathf.Max(0,gun.heat-dt);
                float t=gun.heat/Burst;
                gun.flare.enabled=t>.55f;
                gun.beam.enabled=t>0 && gun.beam.transform.localScale.z>.001f;
                gun.flare.transform.localScale=Vector3.one*t;
                var scale=gun.beam.transform.localScale;
                gun.beam.transform.localScale=new Vector3(t,t,scale.z);
                kick=Mathf.Sin(t*Mathf.PI)*.145f;
                moving=true;
            }
            gun.head.SetLocalPositionAndRotation(gun.seat-(rot*Vector3.forward)*kick,rot);
        }
    }

#if UNITY_EDITOR
    internal void Verify()
    {
        if(Count<4 || Count>12 || (Count&1)!=0)throw new System.InvalidOperationException("Bastion / battery layout");
        for(int i=0;i<Count;i++)
        {
            ref var gun=ref battery[i];
            Vector3 point=Pivot(i)+transform.TransformVector(new Vector3(8,3,7));
            Fire(i,point);
            if(!gun.flare.enabled || !gun.beam.enabled || (Muzzle(i)-gun.flare.transform.position).sqrMagnitude>.0001f ||
                (gun.beam.transform.TransformPoint(Vector3.forward)-point).sqrMagnitude>.0001f)
                throw new System.InvalidOperationException("Bastion / discharge "+i);
        }
        StandDown();
        for(int i=0;i<Count;i++)
        {
            ref var gun=ref battery[i];
            gun.second=false;
            gun.head.localRotation=gun.home;
        }
        moving=false;
    }
#endif
}
}
