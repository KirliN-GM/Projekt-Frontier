namespace Frontier.Campaign
{
using UnityEngine;

// One perspective camera. PlayerMovement and PlayerRotation own the heading in every view.
[DefaultExecutionOrder(30)]
[RequireComponent(typeof(Camera))]
public sealed partial class HangarCamera : MonoBehaviour
{
    public enum View { Overhead, Shoulder, Eyes }

    public Transform player;
    PlayerMovement tracked;
    float Support(Vector3 p)
    {
        if (!tracked || tracked.transform != player) tracked = player.GetComponent<PlayerMovement>();
        return tracked ? tracked.SupportHeight : CommandBridge.Surface(p);
    }
    public View Mode { get; private set; }
    public bool InFirstPerson { get; private set; }
    public bool CanChange => player && player.gameObject.activeInHierarchy &&
        (!health || !health.IsDead) && Time.timeScale > 0;
    public bool ShowReticle => CanChange && action && action.isActiveAndEnabled &&
        !MissionTravel.Busy && !action.playerMovement.IsDodging;
    public Vector3 ReticleViewport { get; private set; }
    public EnemyHealth AimedEnemy { get; private set; }

    static readonly int Marker = Shader.PropertyToID("_FrontierDeckMarker");
    static readonly int CoverRay = Shader.PropertyToID("_FrontierCoverRay");
    const string Preference = "Frontier_HangarView_v1";
    const float ShoulderDistance = 3.05f;
    const float ShoulderOffset = .88f;
    const float EyeHeight = .71f;
    const float CameraRadius = .23f;

    Camera lens;
    HangarScenery scenery;
    ScoutMotion scout;
    PlayerHealth health;
    WeaponShooting action;
    float originalFov, originalNear, elevation, extension;
    float projectileRadius = .075f;
    int solids;
    PlayerRotation look;
    Vector3 emitter;
    AimSweep sweep;
    bool started, closeToWall, pendingSave;
    bool clearMuzzle;

    void Awake()
    {
        lens = GetComponent<Camera>();
        originalFov = lens.fieldOfView;
        originalNear = lens.nearClipPlane;
        solids = LayerMask.GetMask("ArenaObstacle", "Ground");
        sweep = new AimSweep();
        scenery = gameObject.AddComponent<HangarScenery>();
        gameObject.AddComponent<HangarSignals>();
    }

    void Start()
    {
        if (!player) return;
        scout = player.GetComponentInChildren<ScoutMotion>();
        health = player.GetComponent<PlayerHealth>();
        action = player.GetComponentInChildren<WeaponShooting>();
        look = player.GetComponent<PlayerRotation>();
        if (action && action.firePoint) emitter = player.InverseTransformPoint(action.firePoint.position);
        if (action && action.projectilePrefab)
        {
            var prefab = action.projectilePrefab;
            if (prefab.TryGetComponent(out SphereCollider sphere))
                projectileRadius = sphere.radius * Mathf.Abs(prefab.transform.lossyScale.x);
        }

        Mode = (View)Mathf.Clamp(PlayerPrefs.GetInt(Preference, 0), 0, 2);
        started = true;
        ApplyView();
    }

    void OnEnable()
    {
        if (started) ApplyView();
    }

    void OnDisable()
    {
        FlushPreference();
        ResetCover();
        SetFirstPerson(false);
        if (scenery) scenery.SetOverhead(true);
    }

    void OnApplicationPause(bool paused)
    {
        if (paused) FlushPreference();
    }

    void FlushPreference()
    {
        if (!pendingSave) return;
        PlayerPrefs.Save();
        pendingSave = false;
    }

    void Update()
    {
        if (Input.GetKeyDown(KeyCode.C)) CycleView();
    }

    public void CycleView()
    {
        if (!started || !CanChange) return;
        Mode = (View)(((int)Mode + 1) % 3);
        PlayerPrefs.SetInt(Preference, (int)Mode);
        pendingSave = true;
        ApplyView();
    }

    void ApplyView()
    {
        closeToWall = false;
        extension = 1f;
        if (look) look.SetOverhead(Mode == View.Overhead);
        scenery.SetOverhead(Mode == View.Overhead);
        if (player) elevation = Support(player.position);
        Follow();
    }

    void SetFirstPerson(bool enabled)
    {
        if (enabled == InFirstPerson) return;
        InFirstPerson = enabled;
        if (scout) scout.SetFirstPerson(enabled, lens);
    }

    void LateUpdate()
    {
        // Enemy motion runs in Update. Sync once so this frame's contact,
        // reticle and first pulse all use the same positions.
        if (ShowReticle) Physics.SyncTransforms();
        Follow();
        if (action) action.FollowAim(AimedEnemy, ShowReticle && clearMuzzle, look && look.TriggerHeld,
            sweep.Scenery && sweep.Scenery.CanAutoFire(player.position));
        HeavyPilot.CameraImpulse(transform);
    }

    // One segment per camera update. No extra physics casts or materials,
    // even for bridges that have separate collision and rendering meshes.
    internal static void SetCover(Vector3 actor, Vector3 camera, bool overhead, bool visible)
    {
        Shader.SetGlobalVector(Marker, new Vector4(actor.x, actor.z, overhead && visible ? 1f : 0f, actor.y));
        Vector3 offset = camera - actor;
        float distance = offset.magnitude;
        if (!visible || distance < .1f)
        {
            Shader.SetGlobalVector(CoverRay, Vector4.zero);
            return;
        }
        Vector3 axis = offset / distance;
        Shader.SetGlobalVector(CoverRay, new Vector4(axis.x, axis.y, axis.z, overhead ? distance : -distance));
    }

    internal static void ResetCover()
    {
        Shader.SetGlobalVector(CoverRay, Vector4.zero);
        Shader.SetGlobalVector(Marker, Vector4.zero);
    }

    public void Follow()
    {
        if (!player || !started) { ResetCover(); return; }
        Vector3 p = player.position;
        Quaternion yaw = Quaternion.Euler(0, player.eulerAngles.y, 0);
        bool overhead = Mode == View.Overhead;
        float pitch = look ? look.Pitch : 0f;
        Quaternion sight = yaw * Quaternion.Euler(pitch,0,0);
        bool alive = !health || !health.IsDead;
        AimedEnemy = null;
        clearMuzzle = false;
        bool visible = isActiveAndEnabled && player.gameObject.activeInHierarchy;

        if (overhead)
        {
            SetFirstPerson(false);
            lens.fieldOfView = originalFov;
            lens.nearClipPlane = originalNear;
            elevation = Mathf.MoveTowards(elevation, Support(p), 8f * Time.deltaTime);
            // Vertical aim changes the muzzle only. The deck keeps its
            // framing even when arriving from FPS with an extreme pitch.
            PlaceOverhead(transform,p,elevation,yaw);
            SetCover(p, transform.position, true, visible);
            if (ShowReticle) UpdateReticle(yaw,pitch,0);
            return;
        }

        float slide = action && action.playerMovement ? Mathf.SmoothStep(0,1,action.playerMovement.SlideBlend) : 0;
        Vector3 eye = p + Vector3.up * (EyeHeight - .39f*slide);
        Vector3 offset = sight * new Vector3(ShoulderOffset, .53f, -ShoulderDistance);
        if (Mode == View.Shoulder || !alive)
        {
            float allowed = 1f;
            float length = offset.magnitude;
            if (Physics.SphereCast(eye, CameraRadius, offset / length, out RaycastHit hit,
                length + .04f, solids, QueryTriggerInteraction.Ignore))
                allowed = Mathf.Clamp01((hit.distance - .04f) / length);

            // Retract on the same frame. Only smooth the return, with hysteresis at a wall.
            extension = Mathf.Min(allowed, Mathf.MoveTowards(extension, allowed, 3.8f * Time.deltaTime));
            closeToWall = extension < (closeToWall ? .38f : .26f);
        }

        bool eyes = alive && (Mode == View.Eyes || closeToWall);
        lens.nearClipPlane = eyes ? .045f : .085f;
        lens.fieldOfView = (eyes ? 66f : 60f)+4f*slide;
        // Use the rest position, not last frame's corrected emitter. Otherwise
        // a lateral aiming adjustment would feed back into the camera.
        if (eyes && action && action.firePoint)
        {
            Vector3 right = yaw * Vector3.right;
            float shift = Mathf.Clamp(emitter.x,-.42f,.42f);
            if (Mathf.Abs(shift) > .001f)
            {
                Vector3 side = right * Mathf.Sign(shift);
                float step = Mathf.Abs(shift);
                if (Physics.SphereCast(eye, .14f, side, out var limit, step+.02f, solids, QueryTriggerInteraction.Ignore))
                    step = Mathf.Max(0,limit.distance-.02f);
                eye += side * step;
            }
        }
        SetFirstPerson(eyes);
        Vector3 position = eyes ? eye : eye + offset * extension;
        Quaternion view = eyes ? sight :
            Quaternion.LookRotation(eye + sight * Vector3.forward * 10f - position,sight * Vector3.up);
        transform.SetPositionAndRotation(position,view);
        SetCover(p, position, false, visible && !eyes);
        if (ShowReticle) UpdateReticle(yaw,pitch,slide);
    }

    static void PlaceOverhead(Transform rig, Vector3 p, float support, Quaternion yaw)
    {
        rig.SetPositionAndRotation(new Vector3(p.x,1f + support,p.z) + yaw * new Vector3(0,13,-8),
            yaw * Quaternion.Euler(55f,0,0));
    }

    // At the top edge the mission HUD can cover a distant lock. Bring
    // only its marker down the projected shot line, never the shot itself.
    static Vector3 TopMarker(Camera camera, Vector3 socket, Vector3 point)
    {
        const float ceiling = .84f;
        if (point.y <= ceiling) return point;
        Vector3 start = camera.WorldToViewportPoint(socket);
        if (start.y >= ceiling) return new Vector3(point.x,ceiling,point.z);
        return Vector3.Lerp(start, point, (ceiling-start.y)/(point.y-start.y));
    }

    void UpdateReticle(Quaternion yaw, float pitch, float slide)
    {
        Transform origin = action.firePoint;
        if (!origin) { ReticleViewport = Vector3.zero; return; }
        Vector3 socket = player.position + yaw * new Vector3(emitter.x,emitter.y-.39f*slide,0);
        bool overhead = Mode == View.Overhead;
        sweep.Resolve(lens, player, socket, Mathf.Max(0,emitter.z), projectileRadius, action.ShotRange,
            pitch, overhead, LocalGameSettings.AutoAim);
        origin.SetPositionAndRotation(sweep.Origin, Quaternion.LookRotation(sweep.Direction, Vector3.up));
        clearMuzzle = sweep.Clear;
        AimedEnemy = sweep.Target;
        ReticleViewport = lens.WorldToViewportPoint(sweep.Impact);
        if (overhead && clearMuzzle && !AimedEnemy && !sweep.Scenery)
        {
            float distance = Mathf.Min(4.5f,Vector3.Distance(sweep.Impact,socket));
            ReticleViewport = lens.WorldToViewportPoint(socket + sweep.Direction*distance);
        }
        if (overhead) ReticleViewport = TopMarker(lens,socket,ReticleViewport);
    }
}
}
