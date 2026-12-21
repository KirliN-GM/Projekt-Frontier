namespace Frontier.Campaign
{
using System.Collections;
using UnityEngine;

// The two reserves operate independently of the primary stream. Only the
// visual effect has glow, trails and recoil. Collision uses world coordinates.
[DisallowMultipleComponent]
public sealed class FrontierAbilities : MonoBehaviour
{
    internal const float WaveDamage=60f, OrbDamage=350f;
    const float WaveRadius=22f, WaveTime=.36f, OrbRadius=.32f, OrbSpeed=28f, BurstRadius=6.6f;
    internal float WaveReady { get; private set; }
    internal float OrbReady { get; private set; }
    WeaponShooting action;
    Transform hero;
    HangarCamera view;
    int solids, targets;
    bool chargingWave, chargingOrb;
    HeavyPilot heavy;
    readonly Collider[] overlap = new Collider[8];

    internal void Bind(WeaponShooting source)
    {
        action = source;
        heavy = gameObject.AddComponent<HeavyPilot>();
        heavy.Bind(source);
        hero = source.playerMovement.transform;
        view = FindAnyObjectByType<HangarCamera>();
        solids = LayerMask.GetMask("ArenaObstacle","Ground");
        targets = Physics.DefaultRaycastLayers & ~LayerMask.GetMask("Player","Projectile","UI");
    }

    void Update()
    {
        if (Time.timeScale<=0) return;
        bool done = false;
        if (chargingWave && Time.time>=WaveReady) { chargingWave=false; done=true; }
        if (chargingOrb && Time.time>=OrbReady) { chargingOrb=false; done=true; }
        if (done && action && action.isActiveAndEnabled) HangarSignals.Emit(HangarSignals.Cue.Charged);
    }

    internal bool Dash()
    {
        if (!heavy.BeginRush()) return false;
        ScoutMotion.PlayGesture(hero, ScoutMotion.Gesture.Wave);
        chargingWave=true;
        WaveReady=Time.time+WeaponShooting.WaveCooldown;
        return true;
    }
    internal void Wave()
    {
        WaveReady = Time.time+WeaponShooting.WaveCooldown;
        chargingWave = true;
        ScoutMotion.PlayGesture(hero, ScoutMotion.Gesture.Wave);
        Vector3 origin = hero.position;
        origin.y = CommandBridge.Surface(origin)+.10f;
        FrontierAbilityFX.Wave(origin,WaveRadius);
        HangarSignals.Emit(HangarSignals.Cue.Wave);
        origin.y += .9f;
        // The circular front expands around a fixed point even if the scout
        // immediately rolls. Register each body once, including idle sentries.
        var units = EnemyMovement.Units;
        for (int i=units.Count-1;i>=0;i--)
        {
            var motor = units[i];
            if (!motor || motor.target!=hero || !motor.TryGetComponent(out EnemyHealth hp) || !hp.Aimable) continue;
            float distance = Vector3.Distance(motor.transform.position,origin);
            if (distance<=WaveRadius+2) StartCoroutine(Reach(motor,hp,origin));
        }
    }

    IEnumerator Reach(EnemyMovement motor, EnemyHealth hp, Vector3 origin)
    {
        float start = Time.time;
        while (hp && hp.Aimable && motor)
        {
            float t = Mathf.Clamp01((Time.time-start)/WaveTime);
            var offset = motor.transform.position-origin;
            offset.y = 0;
            float distance = offset.magnitude;
            if (distance <= WaveRadius*(.045f+.955f*t))
            {
                if (Physics.Linecast(origin,motor.transform.position,solids,QueryTriggerInteraction.Ignore)) yield break;
                hp.TakeDamage(WaveDamage);
                if (hp && !hp.IsDead)
                {
                    if (distance<.001f) offset=hero.forward;
                    float impulse = Mathf.Lerp(17f,11f,distance/WaveRadius);
                    yield return motor.PushAway(hp,offset,impulse);
                }
                yield break;
            }
            if (t>=1) yield break;
            yield return null;
        }
    }

    internal void Cast()
    {
        OrbReady = Time.time+WeaponShooting.OrbCooldown;
        chargingOrb = true;
        ScoutMotion.PlayGesture(hero, ScoutMotion.Gesture.Orb);
        if (HeavyPilot.Selected) {heavy.Boost();return;}
        HangarSignals.Emit(HangarSignals.Cue.OrbCast);
        var source = action.firePoint;
        var origin = hero.position;
        // A pitched muzzle can be almost a metre above/below the shoulder.
        // Sweep from the suit instead of beginning at the muzzle's height.
        origin.y += .15f - .39f*Mathf.SmoothStep(0,1,action.playerMovement.SlideBlend);
        Vector3 lead = source.position-origin;
        Physics.SyncTransforms();
        // Sweep out from the suit first, so even a thin obstruction between
        // the player and the emitter is hit on the correct side.
        if (Physics.SphereCast(origin,OrbRadius,lead,out var edge,lead.magnitude,targets,QueryTriggerInteraction.Ignore))
        {
            Detonate(origin+lead.normalized*edge.distance,edge.collider);
            return;
        }
        float range = view && view.Mode==HangarCamera.View.Overhead ? 10f : 38f;
        if (view && view.AimedEnemy)
        {
            // Burst at the last aimed depth even if a fast enemy sidesteps.
            range=Mathf.Clamp(Vector3.Distance(source.position,view.AimedEnemy.transform.position),.5f,60f);
        }
        StartCoroutine(Travel(source.position,source.forward,range));
    }

    IEnumerator Travel(Vector3 position,Vector3 direction,float remaining)
    {
        var orb = FrontierAbilityFX.Orb(position);
        Collider contact=null;
        while (remaining>.0001f)
        {
            yield return null;
            if (Time.deltaTime<=0) continue;
            float step = Mathf.Min(remaining,OrbSpeed*Time.deltaTime);
            if (Physics.OverlapSphereNonAlloc(position,OrbRadius,overlap,targets,QueryTriggerInteraction.Ignore)>0)
            {
                contact = overlap[0];
                break;
            }
            if (Physics.SphereCast(position,OrbRadius,direction,out var hit,step,targets,QueryTriggerInteraction.Ignore))
            {
                step = hit.distance;
                contact = hit.collider;
            }
            position += direction*step;
            if (orb) orb.transform.position=position;
            remaining -= step;
            if (contact) break;
        }
        if (orb) orb.Dissolve();
        Detonate(position,contact);
    }

    void Detonate(Vector3 point, Collider contact)
    {
        FrontierAbilityFX.Burst(point,BurstRadius);
        HangarSignals.Emit(HangarSignals.Cue.OrbBurst);
        // Iterate backwards: a lethal hit synchronously removes the unit.
        // Direct contact is counted just once, including on large bosses.
        var units=EnemyMovement.Units;
        bool killed=false, hit=false;
        for(int i=units.Count-1;i>=0;i--)
        {
            var motor=units[i];
            if (!motor || motor.target!=hero || !motor.TryGetComponent(out EnemyHealth hp) || !hp.Aimable) continue;
            Vector3 center=motor.transform.position;
            bool direct=contact && contact.gameObject==hp.gameObject;
            float distance=direct ? 0 : Vector3.Distance(center,point);
            if (distance>BurstRadius || (!direct && Physics.Linecast(point,center,solids,QueryTriggerInteraction.Ignore))) continue;
            float falloff=Mathf.SmoothStep(0,1,Mathf.InverseLerp(1.6f,BurstRadius,distance));
            hp.TakeDamage(Mathf.Lerp(OrbDamage,85,falloff));
            hit=true;
            killed |= hp.IsDead;
        }
        if (hit) HangarSignals.Emit(killed ? HangarSignals.Cue.Cleared : HangarSignals.Cue.Hit);
        if (contact && contact.TryGetComponent(out HangarBreakable scenery)) scenery.DamageBy(OrbDamage);
    }
}
}
