
using UnityEngine;

public class WeaponShooting : MonoBehaviour
{
    public GameObject projectilePrefab;
    public Transform firePoint;
    public float fireRate = 5f;

    [Header("Player References")]
    public PlayerMovement playerMovement;

    private float nextFireTime = 0f;
    private bool mobileFireHeld = false;

    void Awake()
    {
        if (playerMovement == null)
        {
            playerMovement =
                GetComponentInParent<PlayerMovement>();
        }

        if (playerMovement == null)
        {
            Debug.LogError(
                "WeaponShooting: PlayerMovement not found!",
                this
            );

            enabled = false;
        }
    }

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (!CanShoot())
            return;

        bool keyboardFire =
            Input.GetKey(KeyCode.Space);

        if ((keyboardFire || mobileFireHeld) &&
            Time.time >= nextFireTime)
        {
            Shoot();
        }
    }

    bool CanShoot()
    {
        return isActiveAndEnabled &&
            playerMovement != null &&
            playerMovement.isActiveAndEnabled &&
            !playerMovement.IsDodging &&
            projectilePrefab != null &&
            firePoint != null &&
            fireRate > 0f;
    }

    public void StartFiring()
    {
        if (!isActiveAndEnabled)
            return;

        mobileFireHeld = true;
    }

    public void StopFiring()
    {
        mobileFireHeld = false;
    }

    void Shoot()
    {
        if (!CanShoot())
            return;

        Instantiate(
            projectilePrefab,
            firePoint.position,
            firePoint.rotation
        );

        nextFireTime = Time.time + 1f / fireRate;
    }

    void OnDisable()
    {
        StopFiring();
    }

    void OnApplicationFocus(bool hasFocus)
    {
        if (!hasFocus)
            StopFiring();
    }

    void OnApplicationPause(bool isPaused)
    {
        if (isPaused)
            StopFiring();
    }
}
