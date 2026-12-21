namespace Frontier.Campaign
{
using UnityEngine;

[RequireComponent(typeof(BoxCollider), typeof(MeshRenderer))]
public sealed class HangarBreakable : MonoBehaviour
{
    [Min(1)] public float durability = 75;
    public HangarRoutes routes;
    public Mesh fragment;

    static readonly int Damage = Shader.PropertyToID("_Impact");
    MaterialPropertyBlock block;
    float damage;
    bool broken;

    internal bool Broken=>broken;
    internal event System.Action Destroyed;
    internal HazardKind Kind {get;set;}=HazardKind.Crate;
    internal Vector3 Centre=>GetComponent<MeshRenderer>().bounds.center;
    internal bool CanAutoFire(Vector3 player)
    {
        if(broken)return false;
        // Never auto-fire directly at a tank inside its own blast radius.
        if(!TryGetComponent(out HangarBlast blast))return true;
        return FieldHazards.SafeShot(blast,player);
    }

    void Awake()
    {
        if(MissionTravel.Planet)return;
        if(TryGetComponent(out HangarBlast _))
            FieldHazards.Retrofit(this,HazardKind.Fuel);
        else if(name.StartsWith("TankSteel",System.StringComparison.Ordinal))
            FieldHazards.Retrofit(this,HazardKind.Plasma);
    }

    internal void DamageBy(float amount)
    {
        if (broken || amount <= 0) return;
        damage += amount;
        if (damage < durability)
        {
            block ??= new MaterialPropertyBlock();
            block.SetVector(Damage, new Vector4(damage / durability, Time.time, 0, 0));
            GetComponent<MeshRenderer>().SetPropertyBlock(block);
            return;
        }

        broken = true;
        var obstacle = GetComponent<BoxCollider>();
        Bounds collision = obstacle.bounds;
        var model=GetComponent<MeshRenderer>();
        Bounds visible=model.bounds;
        obstacle.enabled=false;
        model.enabled=false;
        if(routes)routes.RefreshArea(collision);
        if(TryGetComponent(out HangarBlast blast)) blast.Detonate(visible.center);
        else if(Time.timeScale>0)HangarSignals.Emit(HangarSignals.Cue.ClawHit,visible.center);
        if(Time.timeScale>0 && fragment)StartCoroutine(BreakApart(visible));
        else Destroy(gameObject);
        Destroyed?.Invoke();
        Destroyed=null;
    }

    System.Collections.IEnumerator BreakApart(Bounds bounds)
    {
        // Cosmetic pieces have no colliders and cannot block the cleared path.
        const int count = 10;
        var parts = new Transform[count];
        var velocity = new Vector3[count];
        var origin = new Vector3[count];
        var material = GetComponent<MeshRenderer>().sharedMaterial;
        for (int i = 0; i < count; i++)
        {
            var piece = new GameObject("Scrap");
            parts[i] = piece.transform;
            parts[i].SetParent(transform, false);
            piece.AddComponent<MeshFilter>().sharedMesh = fragment;
            var renderer = piece.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = material;
            renderer.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            Vector3 direction = Quaternion.Euler(0, i * 137.5f, 0) * Vector3.forward;
            origin[i] = bounds.center + Vector3.Scale(bounds.extents * .6f, direction);
            velocity[i] = direction * (1.3f + i % 4) + Vector3.up * (1.5f + i % 3);
        }

        for (float t = 0; t < 1.15f; t += Time.deltaTime)
        {
            for (int i = 0; i < count; i++)
            {
                Vector3 p = origin[i] + velocity[i] * t - Vector3.up * (9f * t * t);
                float size = (.65f + .2f * (i % 4)) * Mathf.Clamp01((1.15f - t) * 3);
                p.y = Mathf.Max(p.y, bounds.min.y+.09f * size);
                parts[i].position = p;
                parts[i].localScale = size * Vector3.one;
                parts[i].rotation = Quaternion.Euler(p.y * 120, i * 61 + t * 280, p.y * 90);
            }
            yield return null;
        }
        Destroy(gameObject);
    }
}
}
