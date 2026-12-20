namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

[DisallowMultipleComponent]
public sealed class HangarBlast : MonoBehaviour
{
    [Range(3f, 5f)] public float radius = 3.85f;
    [Min(0)] public float damage = 42;
    internal bool Plasma;
    bool detonated;
    internal bool Spent=>detonated;

    public void Detonate(Vector3 center)
    {
        if (detonated) return;
        detonated = true;
        if(Time.timeScale>0)
        {
            HangarSignals.Emit(Plasma?HangarSignals.Cue.OrbBurst:HangarSignals.Cue.Wave);
            FrontierAbilityFX.Tank(center,radius,Plasma);
        }
        // A chain can visit the same container from two neighbours. Mark the
        // source before querying and deduplicate actors with multiple hurtboxes.
        var seen = UnityEngine.Pool.HashSetPool<Component>.Get();
        try
        {
            foreach (Collider hit in Physics.OverlapSphere(center, radius, Physics.AllLayers, QueryTriggerInteraction.Ignore))
            {
                if(!hit || !hit.enabled)continue;
                if(hit.TryGetComponent(out HangarBreakable scenery))
                {
                    if(!scenery.Broken && seen.Add(scenery) &&
                        (scenery.Centre-center).sqrMagnitude<=radius*radius)
                        scenery.DamageBy(Plasma?135:105);
                    continue;
                }
                PlayerHealth player = hit.GetComponentInParent<PlayerHealth>();
                EnemyHealth enemy = player ? null : hit.GetComponentInParent<EnemyHealth>();
                Component target = player ? (Component)player : enemy;
                if (!target || !seen.Add(target)) continue;
                if ((target.transform.position - center).sqrMagnitude > radius * radius) continue;
                if (player) player.TakeDamage(damage);
                else enemy.TakeDamage(Plasma?135:105);
            }
        }
        finally { UnityEngine.Pool.HashSetPool<Component>.Release(seen); }
    }
}
}
