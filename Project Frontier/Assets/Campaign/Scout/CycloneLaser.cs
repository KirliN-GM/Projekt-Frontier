namespace Frontier.Campaign
{
using UnityEngine;

// Heavy lasers and HMG tracers share the scout's targeting radius, range and damage
// reference. One world query per active frame avoids a cloud of rigidbodies.
[DefaultExecutionOrder(65), DisallowMultipleComponent]
public sealed class CycloneLaser : MonoBehaviour
{
    internal const float Power=.34f, SpeedMultiplier=2.5f, BurstMultiplier=1.5f;
    const int Capacity=48;
    readonly RaycastHit[] sweep=new RaycastHit[Capacity];
    readonly Collider[] overlap=new Collider[8];
    readonly EnemyHealth[] bodies=new EnemyHealth[Capacity+8];
    readonly Vector3[] points=new Vector3[Capacity+8];
    readonly float[] distances=new float[Capacity+8];
    WeaponShooting driver;
    ProjectileMovement reference;
    CycloneTone tone;
    bool kinetic;
    double next, lastInterval;
    float last=-1, radius=.075f;
    int mask, found;
    float limit;
    Collider obstruction;
    Vector3 end;

    internal int PulseCount {get; private set;}

    void Awake()
    {
        mask=Physics.DefaultRaycastLayers & ~LayerMask.GetMask("Player","Projectile","UI");
    }

    internal bool Tick(WeaponShooting source, bool continuous, bool boosted)
    {
        if (!driver)
        {
            driver=source;
            reference=source.projectilePrefab.GetComponent<ProjectileMovement>();
            if(source.projectilePrefab.TryGetComponent(out SphereCollider sphere))
                radius=sphere.radius*Mathf.Abs(sphere.transform.lossyScale.x);
        }
        if(!reference || source.fireRate<=0) return false;
        // Never skip the additional pulses on a 30 Hz phone. Changing state
        // changes the remaining fraction of this beat, not the previous burst.
        double now=Time.timeAsDouble;
        double interval=.5/(source.fireRate*SpeedMultiplier*(boosted?BurstMultiplier:1));
        if(lastInterval>0 && lastInterval!=interval && next>now)
            next=now+(next-now)*(interval/lastInterval);
        lastInterval=interval;
        if(now+1e-6<next) return false;
        if(!continuous || now-next>.125) next=now;
        int count=Mathf.Clamp(1+(int)((now-next+1e-6)/interval),1,12);
        next+=interval*count;
        if(tone==null || kinetic!=source.HeavyBallistic)
        {
            tone?.Dispose();
            kinetic=source.HeavyBallistic;
            tone=new CycloneTone(gameObject,kinetic);
        }
        last=Time.time;
        PulseCount+=count;
        Trace(source.firePoint.position,source.firePoint.forward,boosted,count,(float)interval);
        return true;
    }

    // Physics returns hits in an unspecified order. Never apply damage until
    // the closest solid, including contacts at the origin, has been resolved.
    void Consider(Collider item, Vector3 point, float distance)
    {
        if(distance>limit) return;
        if (!item.TryGetComponent(out EnemyHealth hp) || !hp.Aimable)
        {
            obstruction=item;
            end=point;
            limit=distance;
            return;
        }
        for(int i=0;i<found;i++)
        {
            if(bodies[i]!=hp) continue;
            if(distances[i]>distance) { distances[i]=distance; points[i]=point; }
            return;
        }
        bodies[found]=hp;
        points[found]=point;
        distances[found++]=distance;
    }

    void Trace(Vector3 start, Vector3 direction, bool boosted, int count, float interval)
    {
        found=0;
        obstruction=null;
        limit=driver.ShotRange;
        end=start+direction*limit;
        int n=Physics.OverlapSphereNonAlloc(start,radius,overlap,mask,QueryTriggerInteraction.Ignore);
        if(n==overlap.Length) return; // A saturated initial contact is treated as solid.
        for(int i=0;i<n;i++) Consider(overlap[i],start,0);
        if(obstruction) return;
        n=Physics.SphereCastNonAlloc(start,radius,direction,sweep,limit,mask,QueryTriggerInteraction.Ignore);
        if(n==sweep.Length)
        {
            // A full buffer can omit the closest wall. Fall back to the first
            // confirmed contact instead of piercing an unknown obstruction.
            if(Physics.SphereCast(start,radius,direction,out var nearest,limit,mask,QueryTriggerInteraction.Ignore))
                Consider(nearest.collider,nearest.point,nearest.distance);
            boosted=false;
        }
        else for(int i=0;i<n;i++) Consider(sweep[i].collider,sweep[i].point,sweep[i].distance);

        int front=-1;
        for(int i=0;i<found;i++)
            if(distances[i]<limit && (front<0 || distances[i]<distances[front])) front=i;
        if(!boosted && front>=0)
        {
            end=points[front];
            obstruction=null;
        }

        // A unit can evade the rest of the stream once the leading pulse is
        // visible. The scout and the heavy share the same AI reaction budget.
        if(front>=0) EnemyMovement.ReactToStream(start,direction,reference.speed);
        float damage=reference.damage*driver.WeaponDamageScale*Power*count;
        PulseEffects.LaserPath(start,front>=0 ? points[front] : end,end,boosted,count,interval,kinetic);
        for(int i=0;i<found;i++)
        {
            var hp=bodies[i];
            bodies[i]=null;
            if((!boosted && i!=front) || distances[i]>=limit || !hp || !hp.Aimable) continue;
            var mark=hp.TakeRound(damage);
            PulseEffects.LaserImpact(points[i],-direction,boosted,mark,hp.IsDead,kinetic);
        }
        if(obstruction)
        {
            if(obstruction.TryGetComponent(out HangarBreakable scenery)) scenery.DamageBy(damage);
            PulseEffects.LaserImpact(end,-direction,boosted,PulseEffects.Scenery(obstruction,end),false,kinetic);
        }
    }

    void LateUpdate()
    {
        if (last<0) return;
        if (!driver || !driver.isActiveAndEnabled || !HeavyPilot.Selected || !driver.playerMovement ||
            !driver.playerMovement.isActiveAndEnabled || Time.timeScale<=0 || MissionTravel.Busy ||
            LocalGameSettings.EffectsMuted)
        {
            tone.Stop();
            last=-1;
            return;
        }
        tone.Mix(Time.time-last<.053f && !HeavyPilot.Charging && !driver.playerMovement.IsDodging,HeavyPilot.Overdrive);
    }
    void OnDisable() { tone?.Stop(); last=-1; }
    void OnDestroy() => tone?.Dispose();
}
}
