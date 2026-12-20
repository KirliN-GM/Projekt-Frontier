namespace Frontier.Campaign
{

using UnityEngine;

[RequireComponent(typeof(Rigidbody))]
public class ProjectileMovement : MonoBehaviour
{
    public float speed = 20f;
    public float lifeTime = 3f;
    public float damage = 25f;

    private Rigidbody rb;
    internal PulseEffects pulseEffects;
    UnityEngine.Pool.ObjectPool<ProjectileMovement> pool;
    float expires;

    void Awake()
    {
        rb = GetComponent<Rigidbody>();
    }

    void Start()
    {
        if (pool != null) return;
        rb.linearVelocity = transform.forward * speed;

        Destroy(gameObject, lifeTime);
    }

    internal void Launch(UnityEngine.Pool.ObjectPool<ProjectileMovement> owner, Transform source)
    {
        pool = owner;
        expires = Time.time + lifeTime;
        transform.SetPositionAndRotation(source.position,source.rotation);
        gameObject.SetActive(true);
        rb.position = source.position;
        rb.rotation = source.rotation;
        rb.linearVelocity = source.forward * speed;
        rb.angularVelocity = Vector3.zero;
    }

    void FixedUpdate()
    {
        if (pool != null && Time.time >= expires) Recycle();
    }

    void Recycle()
    {
        if (pulseEffects) pulseEffects.Detach(this);
        pulseEffects = null;
        if (pool != null) pool.Release(this);
        else Destroy(gameObject);
    }

    void OnCollisionEnter(Collision collision)
    {
        if (!gameObject.activeSelf) return;
        EnemyHealth enemy = collision.gameObject.GetComponent<EnemyHealth>();
        bool hit = enemy && enemy.Aimable && damage > 0;

        if (enemy != null)
        {
            enemy.TakeDamage(damage);
        }

        else if(collision.gameObject.TryGetComponent(out HangarBreakable prop))
        {
            prop.DamageBy(damage);
        }

        if (pulseEffects) pulseEffects.Impact(this,collision,hit,hit && enemy.IsDead);
        Recycle();
    }
}
}
