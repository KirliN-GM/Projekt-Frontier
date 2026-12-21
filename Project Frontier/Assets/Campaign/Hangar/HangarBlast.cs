namespace Frontier.Campaign
{
using UnityEngine;

[DisallowMultipleComponent]
public sealed class HangarBlast : MonoBehaviour
{
    [Range(3f, 5f)] public float radius = 3.85f;
    public const float Damage = 250f;
    internal bool Plasma;
    bool detonated;
    internal bool Spent=>detonated;

    public void Detonate(Vector3 center)
    {
        if (detonated) return;
        detonated = true;
        if(Time.timeScale>0)
        {
            HangarSignals.Emit(Plasma?HangarSignals.Cue.OrbBurst:HangarSignals.Cue.Wave,center);
            FrontierAbilityFX.Tank(center,radius,Plasma);
        }
        // Deduplicate actors with multiple hurtboxes. Each target receives the
        // full base hit once. Armor, dodge and spawn immunity stay authoritative.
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
                        scenery.DamageBy(Damage);
                    continue;
                }
                PlayerHealth player = hit.GetComponentInParent<PlayerHealth>();
                EnemyHealth enemy = player ? null : hit.GetComponentInParent<EnemyHealth>();
                Component target = player ? (Component)player : enemy;
                if (!target || !seen.Add(target)) continue;
                if ((target.transform.position - center).sqrMagnitude > radius * radius) continue;
                if (player) player.TakeDamageFrom(Damage,center);
                else enemy.TakeDamage(Damage);
            }
        }
        finally { UnityEngine.Pool.HashSetPool<Component>.Release(seen); }
    }
}
}
