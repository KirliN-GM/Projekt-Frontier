
using UnityEngine;

[DefaultExecutionOrder(60)]
public class WeaponShooting : MonoBehaviour
{
    public GameObject projectilePrefab;
    public Transform firePoint;
    public float fireRate = 5f;

    [Header("Player References")]
    public PlayerMovement playerMovement;

    public float LastActionTime { get; private set; } = -10f;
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

    GearBag bag;
    GearStats stats;
    int charge;
    LineRenderer beam;
    float beamUntil;
    GearCopy equipped;
    float readyAt;
    GameObject view;
    ScoutMotion scout;
    Transform tip;
    SpriteRenderer flash;
    static Sprite glow;
    float pose;
    float lastPulse = -10;
    public Transform Origin => tip ? tip : firePoint;
    public float ReadyPose => pose;
    public int Charge => charge;
    public bool Reloading => Time.time < readyAt;

    void Start()
    {
        var progression = GetComponentInParent<PlayerProgression>();
        if (!progression || progression.Gear == null) return;
        bag = progression.Gear;
        scout = progression.GetComponentInChildren<ScoutMotion>();
        ApplyGear();
    }

    readonly System.Collections.Generic.Dictionary<GearCopy,(int ammo,float ready,float next)> magazines=new();
    public void SwitchWeapon()
    {
        if(bag?.Side==null || Time.timeScale<=0 || !isActiveAndEnabled || !playerMovement.enabled)return;
        bag.Assign(bag.Side,false,GetComponentInParent<PlayerProgression>().Level);
        ApplyGear();
    }

    public void ApplyGear()
    {
        if (bag == null) return;
        bool changed = equipped != bag.Current;
        if(changed && equipped!=null)magazines[equipped]=(charge,readyAt,nextFireTime);
        equipped = bag.Current;
        stats = bag.Stats(equipped);
        fireRate = stats.rate;
        if(changed){
            if(magazines.TryGetValue(equipped,out var saved)){
                charge=Mathf.Min(saved.ammo,stats.capacity);
                readyAt=saved.ready;nextFireTime=saved.next;
            }else{charge=stats.capacity;readyAt=nextFireTime=0;}
        }else charge=Mathf.Min(charge,stats.capacity);
        if (beam) beam.enabled = false;
        beamUntil = 0;
        if (!scout) return;
        if (view) { view.SetActive(false); Destroy(view); }
        view = Instantiate(bag.Definition.model, scout.chest, false);
        view.transform.localPosition = new Vector3(.13f,.028f,.49f);
        view.transform.localRotation = Quaternion.Euler(-4,-10,0);
        Transform front = view.transform;
        foreach (var item in bag.items)
        {
            if (!item.mounted) continue;
            var mod = bag.library.Find(item.id);
            var part = Instantiate(mod.model, view.transform, false).transform;
            if (mod.slot == GearSlot.Silencer || (mod.slot == GearSlot.Barrel && front == view.transform)) front = part;
            var bounds = view.GetComponent<MeshFilter>().sharedMesh.bounds;
            float z = bounds.extents.z, y = bounds.extents.y;
            part.localPosition = mod.slot switch
            {
                GearSlot.Sight => new Vector3(0,y,.02f),
                GearSlot.Barrel => new Vector3(0,.05f,z),
                GearSlot.Silencer => new Vector3(0,.05f,z+.14f),
                GearSlot.Magazine => new Vector3(0,-y,-z*.24f),
                GearSlot.Support => new Vector3(0,-y,z*.55f),
                GearSlot.Stock => new Vector3(0,0,-z),
                GearSlot.Grip => new Vector3(0,-y,-z*.55f),
                GearSlot.Light => new Vector3(.08f,.02f,z*.48f),
                GearSlot.LaserSight => new Vector3(-.08f,.03f,z*.48f),
                _ => new Vector3(0,y,z*.45f)
            };
        }
        var mesh = front.GetComponent<MeshFilter>().sharedMesh;
        float zMax = mesh.bounds.max.z;
        float ySum=0;
        int n=0;
        foreach(var vertex in mesh.vertices)
            if(vertex.z >= zMax-.0001f) { ySum+=vertex.y; n++; }
        tip=new GameObject("Shot origin").transform;
        tip.SetParent(front,false);
        tip.localPosition=new Vector3(0,n>0?ySum/n:0,zMax);
        flash=new GameObject("Pulse").AddComponent<SpriteRenderer>();
        flash.transform.SetParent(tip,false);
        flash.sprite=Glow();
        flash.enabled=false;
        lastPulse=-10;
    }

    static Sprite Glow()
    {
        if(glow)return glow;
        const int size=64;
        var texture=new Texture2D(size,size,TextureFormat.RGBA32,false);
        for(int y=0;y<size;y++)
        for(int x=0;x<size;x++)
        {
            float u=(x-31.5f)/32, v=(y-31.5f)/32;
            float radius=u*u+v*v;
            float star=Mathf.Exp(-80*Mathf.Abs(u*v)-3*radius);
            texture.SetPixel(x,y,new Color(1,1,1,Mathf.Clamp01(Mathf.Exp(-7*radius)+star*.5f)*(1-Mathf.Clamp01(radius))));
        }
        texture.Apply(false,true);
        glow=Sprite.Create(texture,new Rect(0,0,size,size),new Vector2(.5f,.5f),size,0,SpriteMeshType.FullRect);
        return glow;
    }

    static Color Tint(GearKind kind) => kind switch
    {
        GearKind.SMG => new Color(1,.82f,.24f),
        GearKind.Rifle => new Color(1,.61f,.13f),
        GearKind.Sniper => new Color(.67f,.9f,1),
        GearKind.Shotgun => new Color(1,.37f,.09f),
        GearKind.Pistol => new Color(1,.93f,.57f),
        GearKind.Heavy => new Color(1,.25f,.07f),
        GearKind.Launcher => new Color(1,.12f,.09f),
        GearKind.Laser => new Color(.06f,1,.87f),
        _ => new Color(.78f,.24f,1)
    };

    // Called after the chest bones have moved and before the hand IK is solved.
    public void Pose(float stride, float swing)
    {
        if(!view) return;
        bool pressed=mobileFireHeld || Input.GetKey(KeyCode.Space);
        bool aiming=CanShoot() && pressed;
        float target=aiming || (isActiveAndEnabled && Time.time-LastActionTime<.18f) ? 1:0;
        if(playerMovement.IsDodging || !isActiveAndEnabled) target=0;
        pose=aiming && Time.time>=nextFireTime ? 1 : Mathf.MoveTowards(pose,target,Time.deltaTime*8);
        var t=view.transform;
        Vector3 carry=scout.chest.TransformPoint(new Vector3(.13f,-.062f-.04f*stride,.46f));
        Quaternion loose=scout.chest.rotation*Quaternion.Euler(12+stride*(12+swing*4),-22,0);
        Quaternion facing=playerMovement.transform.rotation;
        Vector3 ready=playerMovement.transform.TransformPoint(new Vector3(.13f,.43f-tip.localPosition.y,.49f));
        t.SetPositionAndRotation(Vector3.Lerp(carry,ready,pose),Quaternion.Slerp(loose,facing,pose));
    }

    public Vector3 Hand(int index,Vector3 fallback)
    {
        if(!view)return fallback;
        float length=view.GetComponent<MeshFilter>().sharedMesh.bounds.extents.z;
        return view.transform.TransformPoint(index==0 ? new Vector3(-.045f,-.04f,0)
            : new Vector3(.04f,-.055f,-Mathf.Min(.25f,length*.65f)));
    }

    void LateUpdate()
    {
        if(Time.timeScale==0)return;
        FireInput();
        if(!flash)return;
        float t=(Time.time-lastPulse)/.085f;
        flash.enabled=t<1;
        if(!flash.enabled)return;
        var cam=Camera.main;
        if(cam) flash.transform.rotation=cam.transform.rotation;
        flash.transform.localScale=Vector3.one*Mathf.Lerp(.48f,.16f,t);
        Color color=Color.Lerp(Tint(bag.Definition.category),Color.white,.2f);
        color.a=.91f*(1-t);
        flash.color=color;
    }

    void FireInput()
    {
        if (Time.timeScale == 0f)
            return;

        if (bag != null && charge == 0 && !Reloading) charge = stats.capacity;
        if (!CanShoot())
        {
            if (beam && Reloading && Time.time <= beamUntil)
                UpdateBeam(mobileFireHeld || Input.GetKey(KeyCode.Space));
            else if (beam) beam.enabled = false;
            return;
        }

        bool keyboardFire =
            Input.GetKey(KeyCode.Space);

        if ((keyboardFire || mobileFireHeld) &&
            Time.time >= nextFireTime)
        {
            Shoot();
        }
        if (bag != null && bag.Definition.category == GearKind.Laser)
            UpdateBeam(keyboardFire || mobileFireHeld);
    }

    void UpdateBeam(bool held)
    {
        if (!held || Time.time > beamUntil || playerMovement.IsDodging)
        {
            if (beam) beam.enabled=false;
            return;
        }
        if (!beam)
        {
            beam = new GameObject("Pulse trail").AddComponent<LineRenderer>();
            beam.transform.SetParent(transform,false);
            beam.sharedMaterial = projectilePrefab.GetComponent<MeshRenderer>().sharedMaterial;
            beam.positionCount = 2;
            beam.startWidth = .055f;
            beam.endWidth = .036f;
        }
        beam.enabled = true;
        Vector3 start = Origin.position;
        Vector3 end = start + Origin.forward * stats.range;
        if (Physics.Raycast(start,Origin.forward,out var hit,stats.range,
            ~LayerMask.GetMask("Player","Projectile"), QueryTriggerInteraction.Ignore))
        {
            end=hit.point;
            var target=hit.collider.GetComponentInParent<EnemyHealth>();
            if (target) target.TakeDamage(stats.damage * stats.rate * Time.deltaTime);
        }
        beam.SetPosition(0,start);
        beam.SetPosition(1,end);
    }

    bool CanShoot()
    {
        return isActiveAndEnabled &&
            playerMovement != null &&
            playerMovement.isActiveAndEnabled &&
            !playerMovement.IsDodging &&
            projectilePrefab != null &&
            firePoint != null &&
            fireRate > 0f && !Reloading;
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
        if (bag != null && charge == 0 && !Reloading) charge = stats.capacity;
        if (!CanShoot())
            return;

        var kind = bag != null ? bag.Definition.category : GearKind.Rifle;
        int count = kind == GearKind.Shotgun ? 5 : 1;
        if(kind == GearKind.Laser)
        {
            count = 0;
            beamUntil = Time.time + 1f/fireRate;
        }
        for (int i=0; i<count; i++)
        {
            float spread = bag == null ? 0 : (100-stats.accuracy)*.18f;
            float yaw = count == 1 ? Random.Range(-spread, spread) : (i-2)*spread*.65f;
            var shot = Instantiate(projectilePrefab, Origin.position, Origin.rotation * Quaternion.Euler(0,yaw,0));
            if (bag != null && shot.TryGetComponent(out ProjectileMovement bolt))
            {
                bolt.damage = stats.damage / count;
                bolt.area = kind == GearKind.Launcher;

                bolt.lifeTime = stats.range / bolt.speed;
            }
        }
        if (bag != null && --charge == 0) readyAt = Time.time + stats.reload;

        lastPulse = LastActionTime = Time.time;
        nextFireTime = Time.time + 1f / fireRate;
    }

    void OnDisable()
    {
        StopFiring();
        if (flash) flash.enabled=false;
        if (beam) beam.enabled = false;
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
