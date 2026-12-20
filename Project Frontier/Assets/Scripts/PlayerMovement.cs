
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

    void Start()
    {
        if (bridge) surface = CommandBridge.Surface;
        var hud = movementJoystick ? movementJoystick.transform.parent : null;
        motion.Bind(hud);
        global::GroundFootsteps.Bind(gameObject, groundHeight);
    }

    void Update()
    {
        if (Time.timeScale <= 0f) return;
        if (Input.GetKeyDown(KeyCode.F)) TryJump();
        if (Input.GetKeyDown(KeyCode.LeftShift)) TryDodge();
        Vector3 input = GetMovementDirection();
        Vector3 velocity = input * moveSpeed;
        transform.position = motion.Tick(transform.position, velocity, groundHeight, jumpDuration,
            mapLimit, surface, Time.timeAsDouble, Time.deltaTime);
    }

    Vector3 GetMovementDirection()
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

        Vector2 input = new Vector2(
            horizontal, vertical
        );

        if (movementJoystick != null &&
            movementJoystick.InputDirection.magnitude > 0.1f)
        {
            input = movementJoystick.InputDirection;
        }

        Transform reference =
            cameraPivot != null ?
            cameraPivot : transform;

        Vector3 forward = reference.forward;
        Vector3 right = reference.right;

        forward.y = 0f;
        right.y = 0f;

        forward.Normalize();
        right.Normalize();

        Vector3 movement =
            right * input.x + forward * input.y;

        if (movement.magnitude > 1f)
            movement.Normalize();

        return movement;
    }

    public void TryJump()
    {
        if (!isActiveAndEnabled || Time.timeScale <= 0f) return;
        motion.Jump(transform.position.y - groundHeight, Time.timeAsDouble);
    }

    public void TryDodge()
    {
        if (!isActiveAndEnabled || Time.timeScale <= 0f || IsDodging || DodgeCooldownRemaining > 0) return;
        var direction = GetMovementDirection();
        if (direction.sqrMagnitude < .01f) direction = transform.forward;
        direction.y = 0;
        motion.Dodge(direction, dodgeDistance, Time.timeAsDouble);
    }

    void OnDisable()
    {
        motion.Stop();
    }
}
