namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Pool;

public class WeaponShooting : MonoBehaviour
{
    public GameObject projectilePrefab;
    public Transform firePoint;
    public float fireRate = 5f;

    [Header("Player References")]
    public PlayerMovement playerMovement;

    public const float WaveCooldown = 8f, OrbCooldown = 18f;
    public float WaveRemaining => abilities ? Mathf.Max(0, abilities.WaveReady - Time.time) : 0;
    public float OrbRemaining => abilities ? Mathf.Max(0, abilities.OrbReady - Time.time) : 0;
    public float LastActionTime { get; private set; } = -10f;
    public float LastActionPower { get; private set; } = 1;
    float nextFireTime;
    ReloadGesture reload;
    readonly ReloadAudio reloadSound = new ReloadAudio();
    internal float ReloadProgress => reload.Phase;
    internal bool LaserFeed => reload.Laser;
    internal void ResetReload()
    {
        reload.Reset();
        reloadSound.Stop();
    }
    bool mobileFireHeld, tappedFire, inHangar, tracking, queuedOrb;
    FrontierAbilities abilities;
    CycloneLaser cyclone;
    ObjectPool<ProjectileMovement> pulses;

    float originalRate, originalDamage, originalSpeed=20f;
    internal float ShotRange {get;private set;}=60f;
    internal float ShotSpeed {get;private set;}=20f;
    internal bool HeavyBallistic { get; private set; }
    internal float WeaponDamageScale { get; private set; } = 1f;

    // Scale damage per hit, leaving the rhythm and gear bonuses of each weapon intact.
    // Both Titan weapon types use CycloneLaser.Power. Lasers start below the HMG band.
    internal static float ClassPowerScale(FrontierRole role,GearKind category) => role switch
    {
        FrontierRole.Scout=>1.03f,
        FrontierRole.Assault=>1.275f,
        FrontierRole.Medic=>1.375f,
        FrontierRole.Technician=>.85f,
        FrontierRole.Heavy when category==GearKind.Laser=>1.10f,
        _=>1f
    };

    // The campaign uses continuous fire and two pilot-specific emitters.
    // Normalize magazine weapons to that cadence while preserving the
    // distinction between a rapid weapon and a slow, hard-hitting weapon.
    internal static (float power,float cadence) Profile(GearBag bag,GearCopy item)
    {
        if(item==null || bag?.library==null) return (1f,1f);
        var definition=bag.library.Find(item.id);
        if(definition==null || !definition.IsWeapon) return (1f,1f);
        var basis=definition.stats;
        var stats=bag.Stats(item);
        float baseCadence=Mathf.Clamp(Mathf.Sqrt(Mathf.Max(.01f,basis.rate)/6f),.55f,1.35f);
        float baseDps=Mathf.Clamp(1f+(basis.damage*basis.rate-132f)/760f,.9f,1.14f);
        float bonus=stats.damage/Mathf.Max(1f,basis.damage);
        // Auto aim and continuous fire have no spread or manual reload. Translate
        // optics into better hits, and magazine/handling into sustained fire.
        // The inventory preview uses this exact calculation for both pilots' guns.
        float reach=basis.range>0 ? stats.range/basis.range : 1f;
        bonus*=1f+.35f*(reach-1f)+.005f*(stats.accuracy-basis.accuracy);
        float cadence=baseCadence*(basis.rate>0 ? stats.rate/basis.rate : 1f);
        float interval=bag.Bonuses().reload;
        if(basis.capacity>0 && basis.reload>0 && basis.rate>0)
        {
            float duty=1f+basis.reload*basis.rate/basis.capacity;
            float revised=1f+stats.reload*basis.rate/(interval*Mathf.Max(1,stats.capacity));
            cadence*=duty/revised;
        }
        return (baseDps*bonus/baseCadence*ClassPowerScale(bag.role,definition.category)*PilotTalents.Power(bag.role),
                cadence/interval*PilotTalents.Cadence(bag.role));
    }

    // Unboosted campaign output, using the same projectile and emitter as FollowAim.
    internal (float hit,float rate) BaseFire(GearBag bag,GearCopy item)
    {
        var p=Profile(bag,item);
        bool titan=bag.role==FrontierRole.Heavy;
        return (originalDamage*p.power*(titan?CycloneLaser.Power:1f),
                originalRate*p.cadence*2f*(titan?CycloneLaser.SpeedMultiplier:1f));
    }

    internal void ApplyGear()
    {
        var owner=GetComponentInParent<PlayerProgression>();
        if(!owner || owner.Gear==null || owner.Gear.items.Count==0)return;
        var profile=Profile(owner.Gear,owner.Gear.Current);
        // Use the same reach from the muzzle for both manual and assisted fire.
        // Set these only when swapping equipment, never for every rendered frame.
        var stats=owner.Gear.Stats(owner.Gear.Current);
        reload.Configure(stats.capacity, stats.reload, owner.Gear.Definition.category == GearKind.Laser);
        reloadSound.Equip(gameObject, owner.Gear.Definition.category, owner.Gear.role);
        ShotRange=Mathf.Max(1f,stats.range);
        ShotSpeed=originalSpeed*(owner.Gear.Definition.category==GearKind.Sniper?2f:1f);
        HeavyBallistic=owner.Gear.Definition.category==GearKind.Heavy;
        WeaponDamageScale=profile.power;
        fireRate=originalRate*profile.cadence;
    }

    void Awake()
    {
        if (!playerMovement) playerMovement = GetComponentInParent<PlayerMovement>();
        if (!playerMovement)
        {
            Debug.LogError("WeaponShooting: PlayerMovement not found!",this);
            enabled = false;
            return;
        }
        originalRate=fireRate;
        if(projectilePrefab && projectilePrefab.TryGetComponent(out ProjectileMovement reference))
        {
            originalDamage=reference.damage;
            originalSpeed=ShotSpeed=Mathf.Max(1f,reference.speed);
            ShotRange=ShotSpeed*reference.lifeTime;
        }
        ApplyGear();
        inHangar = GetComponentInParent<HangarRoutes>() != null;
        if (!inHangar) return;
        abilities = gameObject.AddComponent<FrontierAbilities>();
        abilities.Bind(this);
        pulses = new ObjectPool<ProjectileMovement>(
            () => Instantiate(projectilePrefab, firePoint.position, firePoint.rotation).GetComponent<ProjectileMovement>(),
            null, p => p.gameObject.SetActive(false), p => Destroy(p.gameObject), false, 12, 32);
    }

    // Pool members can be reused by a different class. Always reset all three.
    void Configure(ProjectileMovement pulse)
    {
        pulse.damage=originalDamage*WeaponDamageScale;
        pulse.speed=ShotSpeed;
        pulse.lifeTime=ShotRange/ShotSpeed;
    }

    void LateUpdate() => reloadSound.Tick(reload.Phase);

    void Update()
    {
        if (Time.timeScale <= 0) return;
        bool ready = CanShoot();
        reload.Tick(Time.time, ready && playerMovement.IsGrounded && !playerMovement.IsSliding &&
            !playerMovement.IsJumping && !HeavyPilot.Charging, Input.GetKeyDown(KeyCode.Y));
        if (!ready) return;
        if (inHangar)
        {
            if (Input.GetKeyDown(KeyCode.Alpha1)) TryWave();
            if (Input.GetKeyDown(KeyCode.Alpha2)) TryOrb();
            if (Input.GetKeyDown(KeyCode.Alpha3)) HeavyPilot.ActivatePower();
            return;
        }
        if ((mobileFireHeld || Input.GetKey(KeyCode.Space)) && Time.time >= nextFireTime)
        {
            var projectile=Instantiate(projectilePrefab,firePoint.position,firePoint.rotation);
            if(projectile.TryGetComponent(out ProjectileMovement movement))
                Configure(movement);
            RecordShot();
            nextFireTime = Time.time + 1f/fireRate;
        }
    }

    bool CanShoot() => isActiveAndEnabled && playerMovement && playerMovement.isActiveAndEnabled &&
        !playerMovement.IsDodging && projectilePrefab && firePoint && fireRate > 0 &&
        Time.timeScale > 0 && (!inHangar || !MissionTravel.Busy);

    public bool TryWave()
    {
        if (!abilities || !CanShoot() || WaveRemaining > 0) return false;
        if (HeavyPilot.Selected) return abilities.Dash();
        abilities.Wave();
        Kick(1.55f);
        return true;
    }

    public bool TryOrb()
    {
        if (!abilities || !CanShoot() || queuedOrb || OrbRemaining > 0) return false;
        // A button receives input in Update. Wait for this frame's muzzle
        // sweep before launching a projectile. Overdrive is not directional.
        if (HeavyPilot.Selected) { abilities.Cast(); Kick(2.3f); }
        else queuedOrb = true;
        return true;
    }

    void RecordShot(int count = 1)
    {
        reloadSound.Stop();
        reload.Fired(Time.time, count);
        Kick(1);
    }

    void Kick(float power)
    {
        if (power > 1) ResetReload();
        // A regular pulse on the same frame must not erase the heavier impulse.
        if (LastActionPower > power && Time.time - LastActionTime < .08f) return;
        LastActionPower = power;
        LastActionTime = Time.time;
    }

    internal static bool Trigger(bool automatic, bool contact, bool stick, bool space,
                                 bool separate=false, bool button=false) =>
        space || (automatic ? contact : separate ? button : stick);

    // Called once after movement and the aim sweep, before the scout pose.
    // Hold cadence across uneven frames, never bank shots during a lull.
    internal void FollowAim(EnemyHealth target, bool clear, bool stickHeld, bool scenery=false)
    {
        // Warm both loops during selection/landing, before the first hit.
        if (inHangar && HeavyPilot.Selected && !cyclone) cyclone = gameObject.AddComponent<CycloneLaser>();
        if (queuedOrb)
        {
            queuedOrb = false;
            if (clear && CanShoot() && !HeavyPilot.Selected)
            {
                abilities.Cast();
                Kick(2.3f);
            }
        }
        // A short tap can start and end between two LateUpdates. Consume it
        // once even when blocked, so it cannot fire on leaving cover.
        bool button = mobileFireHeld || tappedFire;
        tappedFire = false;
        if (!inHangar || !CanShoot() || !clear || HeavyPilot.Charging ||
            !Trigger(LocalGameSettings.AutoAim, scenery || (target && target.Aimable), stickHeld, Input.GetKey(KeyCode.Space),
                     LocalGameSettings.SeparateFire, button))
        {
            tracking = false;
            return;
        }
        if (HeavyPilot.Selected)
        {
            int before = cyclone.PulseCount;
            if (cyclone.Tick(this,tracking,HeavyPilot.Overdrive)) RecordShot(cyclone.PulseCount - before);
            tracking = true;
            return;
        }
        float now = Time.time;
        if (now+.00001f >= nextFireTime)
        {
            float period = .5f/fireRate;
            float anchor = tracking && now - nextFireTime < period*.55f ? nextFireTime : now;
            nextFireTime = anchor+period;
            var pulse = pulses.Get();
            Configure(pulse);
            pulse.Launch(pulses, firePoint);
            EnemyMovement.OnPlayerPulse(pulse);
            PulseEffects.Attach(pulse.gameObject);
            HangarSignals.Emit(HangarSignals.Cue.Pulse);
            RecordShot();
        }
        tracking = true;
    }

    public void StartFiring()
    {
        if (!isActiveAndEnabled) return;
        if (inHangar)
        {
            if (LocalGameSettings.AutoAim || !LocalGameSettings.SeparateFire || !CanShoot()) return;
            tappedFire = true;
        }
        mobileFireHeld = true;
    }

    // Releasing one touch should not cancel a separately queued orb.
    public void StopFiring() => mobileFireHeld = false;
    void ClearInput() => mobileFireHeld = tappedFire = tracking = queuedOrb = false;
    void OnDisable()
    {
        ClearInput();
        ResetReload();
    }
    void OnDestroy() => reloadSound.Dispose();
    void OnApplicationFocus(bool focus) { if (!focus) { ClearInput(); ResetReload(); } }
    void OnApplicationPause(bool paused) { if (paused) { ClearInput(); ResetReload(); } }
}
}
