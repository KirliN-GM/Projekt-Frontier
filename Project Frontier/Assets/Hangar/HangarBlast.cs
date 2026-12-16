using System.Collections.Generic;
using UnityEngine;

[DisallowMultipleComponent]
public sealed class HangarBlast : MonoBehaviour
{
    [Range(3f, 4f)] public float radius = 3.5f;
    [Min(0)] public float damage = 50;
    public Mesh quad;
    public Material effect;
    bool detonated;

    public void Detonate(Vector3 center)
    {
        if (detonated) return;
        detonated = true;
        var seen = new HashSet<Component>();
        foreach (Collider hit in Physics.OverlapSphere(center, radius, Physics.AllLayers, QueryTriggerInteraction.Ignore))
        {
            PlayerHealth player = hit.GetComponentInParent<PlayerHealth>();
            EnemyHealth enemy = player ? null : hit.GetComponentInParent<EnemyHealth>();
            Component target = player ? (Component)player : enemy;
            if (!target || !seen.Add(target)) continue;
            // Distance to the character centre, independent of collider size.
            if ((target.transform.position - center).sqrMagnitude > radius * radius) continue;
            if (player) player.TakeDamage(damage);
            else enemy.TakeDamage(damage);
        }

        if (!quad || !effect) return;
        var view = Camera.main;
        for (int i = 0; i < 2; i++)
        {
            var fx = new GameObject(i == 0 ? "Blast wave" : "Flare");
            fx.transform.SetParent(transform, false);
            fx.transform.position = i == 0 ? new Vector3(center.x, .06f, center.z) : center;
            fx.transform.rotation = i == 0 || !view ? Quaternion.Euler(90,0,0) : view.transform.rotation;
            fx.transform.localScale = Vector3.one * (2 * radius);
            fx.AddComponent<MeshFilter>().sharedMesh = quad;
            var renderer = fx.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = effect;
            renderer.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            var props = new MaterialPropertyBlock();
            props.SetVector("_Burst", new Vector4(Time.time, i, 0, 0));
            renderer.SetPropertyBlock(props);
        }
    }
}
