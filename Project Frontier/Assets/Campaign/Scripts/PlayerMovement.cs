namespace Frontier.Campaign
{

using UnityEngine;

public class PlayerMovement : MonoBehaviour
{
    public CommandBridge bridge;
    public float moveSpeed = 5f;
    public float mapLimit = 9f;

    public Transform cameraPivot;
    public VirtualJoystick movementJoystick;

    [Header("Locomotion")]
    public float jumpDuration = .7f;
    public float groundHeight = 1f;
    public float dodgeDistance = 5f;

    // Read-only rules cannot be overwritten by the old values in serialized scenes.
    public float jumpHeight => FrontierMotion.JumpHeight;
    public float jumpCooldown => 0f;
    public float dodgeDuration => FrontierMotion.DodgeSeconds;
    public float dodgeCooldown => FrontierMotion.RecoverySeconds;
    public float dodgeInvulnerabilityDuration => dodgeDuration;

    internal readonly FrontierMotion motion = new();
    System.Func<Vector3, float> surface;
    public bool IsGrounded => motion.Grounded;
    public bool IsJumping => !IsGrounded;
    public bool IsDodging => motion.Dodging(Time.timeAsDouble);
    public bool IsDodgeInvulnerable => IsDodging;
    public float DodgeProgress => motion.Progress(Time.timeAsDouble);
    public Vector3 DodgeDirection => motion.Heading;
    public float DodgeCooldownRemaining => motion.Remaining(Time.timeAsDouble);
    public float SupportHeight => IsGrounded ? transform.position.y - groundHeight : motion.Support;
    private PlayerRotation rotationControl;
    public bool IsSliding {get; private set;}
    public Vector3 SlideDirection {get; private set;} = Vector3.forward;
    public float SlideSlope {get; private set;}
    public float SlideBlend {get; private set;}
    float chuteSpeed;

    public Vector3 DodgePoseDirection => DodgeDirection;

    void Start()
    {
        if (bridge) surface = CommandBridge.Surface;
        var hud = movementJoystick ? movementJoystick.transform.parent : null;
        motion.Bind(hud);
        rotationControl = GetComponent<PlayerRotation>();
        DodgePress.Bind(this, hud);
        global::GroundFootsteps.Bind(gameObject, groundHeight);
    }

    void Update()
    {
        if (Time.timeScale <= 0f) return;
        if (HeavyPilot.Charging) { EndSlide(); return; }
        if (Input.GetKeyDown(KeyCode.F)) TryJump();
        if (Input.GetKeyDown(KeyCode.LeftShift)) TryDodge();
        Vector3 input = GetMovementDirection();
        UpdateSlide(transform.position, input);
        Vector3 velocity = IsSliding ? SlideDirection * chuteSpeed :
            input * (moveSpeed * HeavyPilot.SpeedFactor);
        transform.position = motion.Tick(transform.position, velocity, groundHeight, jumpDuration,
            mapLimit, surface, Time.timeAsDouble, Time.deltaTime);
    }

    // Both edges of the chute stay walkable in either direction. A push
    // uphill brakes the powered strip, so side missions can always be revisited.
    void UpdateSlide(Vector3 p,Vector3 input)
    {
        bool on = bridge && !IsDodging && IsGrounded && Mathf.Abs(p.y-groundHeight-CommandBridge.Surface(p))<.12f && !ShuttleFlight.Active &&
            (IsSliding ? input.z > -.4f : input.z > .1f) &&
            (MissionTravel.Map>=3 ? ColonyTraversal.Slide(p) : MissionTravel.Map==2 && EarlyRoute.Slide(p));
        if (on)
        {
            if (!IsSliding) {
                chuteSpeed = Mathf.Max(4f, moveSpeed);
                HangarSignals.Emit(HangarSignals.Cue.Roll);
            }
            float guide = MissionTravel.Map>=3 ? ColonyTraversal.Drift(p) : 0;
            SlideDirection = new Vector3(guide+input.x*.77f,0,1).normalized;
            SlideSlope = Mathf.Atan(Mathf.Max(0,CommandBridge.Surface(p-SlideDirection*.35f) -
                CommandBridge.Surface(p+SlideDirection*.35f))/.7f)*Mathf.Rad2Deg;
            chuteSpeed = Mathf.MoveTowards(chuteSpeed, 12.8f, 15*Time.deltaTime);
        }
        IsSliding = on;
        SlideBlend = Mathf.MoveTowards(SlideBlend, on?1:0, (on?6f:4.7f)*Time.deltaTime);
    }

    void EndSlide() { IsSliding=false; SlideBlend=0; chuteSpeed=0; }

    static Vector2 KeyboardInput()
    {
        float horizontal = 0f;
        float vertical = 0f;

        if (Input.GetKey(KeyCode.W))
            vertical = 1f;

        if (Input.GetKey(KeyCode.S))
            vertical = -1f;

        if (Input.GetKey(KeyCode.A))
            horizontal = -1f;

        if (Input.GetKey(KeyCode.D))
            horizontal = 1f;

        return new Vector2(horizontal, vertical);
    }

    internal Vector3 GetMovementDirection()
    {
        Vector2 input = KeyboardInput();
        if (movementJoystick != null)
        {
            Vector2 stick = movementJoystick.InputDirection;
            if (stick.sqrMagnitude > 0f) input = stick;
        }

        return GroundDirection(Vector2.ClampMagnitude(input, 1));
    }

    Vector3 GroundDirection(Vector2 input)
    {
        Transform reference = cameraPivot ? cameraPivot : transform;
        Vector3 right = reference.right;
        right.y = 0;
        right.Normalize();
        return right * input.x + Vector3.Cross(right, Vector3.up) * input.y;
    }

    Vector3 GetDodgeDirection()
    {
        float moveAge = float.PositiveInfinity;
        Vector2 input = movementJoystick ? movementJoystick.DodgeInput(out moveAge) : Vector2.zero;
        if (input == Vector2.zero) moveAge = float.PositiveInfinity;
        if (moveAge >= 0f)
        {
            // A live movement stick wins. After release, let a newer turn
            // override the last movement, including a quick change of side.
            Vector2 keys = KeyboardInput();
            var look = rotationControl ? rotationControl.rotationJoystick : null;
            if (keys != Vector2.zero) input = keys;
            else if (look)
            {
                float turn = look.DodgeInput(out float turnAge).x;
                if (Mathf.Abs(turn) > .08f && turnAge < moveAge)
                    input = new Vector2(Mathf.Sign(turn), 0);
            }
        }
        if (input == Vector2.zero) input = Vector2.up;
        // A little vertical drift must not flip the shoulder animation into
        // reverse. Keep intentional diagonals and backward rolls available.
        if (Mathf.Abs(input.y) <= .08f * Mathf.Abs(input.x)) input.y = 0;
        return GroundDirection(input.normalized);
    }

    public void TryJump()
    {
        if (!isActiveAndEnabled || Time.timeScale <= 0f || HeavyPilot.Charging) return;
        if (!motion.Jump(transform.position.y - groundHeight, Time.timeAsDouble)) return;
        EndSlide();
        if (TryGetComponent(out PilotRadio radio)) radio.React(PilotRadio.Cue.Jump);
    }

    public void TryDodge()
    {
        if (!isActiveAndEnabled || Time.timeScale <= 0f || HeavyPilot.Charging || IsDodging || DodgeCooldownRemaining > 0) return;
        if (!motion.Dodge(GetDodgeDirection(), dodgeDistance, Time.timeAsDouble)) return;
        EndSlide();
        if (TryGetComponent(out PilotRadio radio)) radio.React(PilotRadio.Cue.Dodge);
        HangarSignals.Emit(HangarSignals.Cue.Roll);
    }

    internal Vector3 ChargeStep(Vector3 from, Vector3 delta, float dt)
    {
        return motion.Tick(from, delta / dt, groundHeight, jumpDuration, mapLimit, surface, Time.timeAsDouble, dt);
    }

    void OnDisable()
    {
        EndSlide();
        motion.Stop();
    }
}
}
