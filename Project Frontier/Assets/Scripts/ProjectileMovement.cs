
using UnityEngine;

[RequireComponent(typeof(Rigidbody))]
public class ProjectileMovement : MonoBehaviour
{
    public float speed = 20f;
    public float lifeTime = 3f;
    public float damage = 25f;

    public bool area;
    private bool spent;
    private Rigidbody rb;

    void Awake()
    {
        rb = GetComponent<Rigidbody>();
    }

    void Start()
    {
        rb.linearVelocity = transform.forward * speed;

        Destroy(gameObject, lifeTime);
    }

    void OnCollisionEnter(Collision collision)
    {
        if (spent) return;
        spent = true;
        if (area)
        {
            var seen = new System.Collections.Generic.HashSet<EnemyHealth>();
            foreach (var nearby in Physics.OverlapSphere(transform.position, 3f))
            {
                var target = nearby.GetComponentInParent<EnemyHealth>();
                if (target && seen.Add(target)) target.TakeDamage(damage);
            }
            Destroy(gameObject);
            return;
        }
        EnemyHealth enemy = collision.gameObject.GetComponent<EnemyHealth>();

        if (enemy != null)
        {
            enemy.TakeDamage(damage);
        }

        Destroy(gameObject);
    }
}
