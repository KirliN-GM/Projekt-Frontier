
using UnityEngine;

public class PlayerMovement : MonoBehaviour
{
    public CommandBridge bridge;
    public float moveSpeed = 5f;
    public float mapLimit = 9f;

    public Transform cameraPivot;
    public VirtualJoystick movementJoystick;

    [Header("Jump Settings")]
    public float jumpHeight = 1.5f;
    public float jumpDuration = 0.7f;
    public float jumpCooldown = 0.5f;
    public float groundHeight = 1f;

    [Header("Dodge Settings")]
    public float dodgeDistance = 5f;
    public float dodgeDuration = 0.5f;
    public float dodgeCooldown = 3f;
    public float dodgeInvulnerabilityDuration = 0.5f;

    private bool isJumping = false;
    private float takeoff, fallSpeed;
    public float DodgeProgress => isDodging ? Mathf.Clamp01(dodgeTimer / Mathf.Max(.01f, dodgeDuration)) : 0;
    public Vector3 DodgeDirection => dodgeDirection;
    private float jumpTimer = 0f;
    private float nextJumpTime = 0f;

    private bool isDodging = false;
    private float dodgeTimer = 0f;
    private float nextDodgeTime = 0f;
    private float dodgeProtectionEndTime = 0f;

    private Vector3 dodgeDirection;

    public bool IsJumping => isJumping;
    public bool IsDodging => isDodging;

    public bool IsDodgeInvulnerable =>
        isDodging &&
        Time.time < dodgeProtectionEndTime;

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        Vector3 movement = GetMovementDirection();

        if (Input.GetKeyDown(KeyCode.F))
            TryJump();

        if (Input.GetKeyDown(KeyCode.LeftShift))
            TryDodge();

        Vector3 position = transform.position;
        Vector3 delta = movement * moveSpeed * Time.deltaTime;
        if (isDodging)
        {
            float duration = Mathf.Max(dodgeDuration, .01f);
            float step = Mathf.Min(Time.deltaTime, duration - dodgeTimer);
            delta = dodgeDirection * (dodgeDistance * step / duration);
            dodgeTimer += step;
            if (dodgeTimer >= duration)
            {
                isDodging = false;
                nextDodgeTime = Time.time + dodgeCooldown;
            }
        }

        float feet = position.y - groundHeight;
        float desired = 0;
        bool descending = false;
        if (isJumping)
        {
            jumpTimer += Time.deltaTime;
            float t = Mathf.Clamp01(jumpTimer / Mathf.Max(.01f, jumpDuration));
            desired = takeoff + jumpHeight * Mathf.Sin(Mathf.PI * t);
            descending = t >= .5f;
        }

        float floor = 0;
        if (bridge)
        {
            float clearance = isJumping ? Mathf.Max(feet, desired) : feet;
            position = bridge.Resolve(position, delta, clearance, out floor);
        }
        else
        {
            position.y = groundHeight;
            position = ArenaObstacleMotion.Move(position, delta, .43f);
        }
        position.x = Mathf.Clamp(position.x, -mapLimit, mapLimit);
        position.z = Mathf.Clamp(position.z, -mapLimit, mapLimit);

        if (isJumping && descending && (desired <= floor || jumpTimer >= jumpDuration))
        {
            isJumping = false;
            nextJumpTime = Time.time + jumpCooldown;
            fallSpeed = Mathf.PI * jumpHeight / Mathf.Max(.01f, jumpDuration);
            feet = Mathf.Max(floor, desired);
        }
        if (isJumping) feet = Mathf.Max(floor, desired);
        else if (feet > floor + .08f)
        {
            fallSpeed += 32 * Time.deltaTime;
            feet = Mathf.Max(floor, feet - fallSpeed * Time.deltaTime);
        }
        else
        {
            feet = floor;
            fallSpeed = 0;
        }
        position.y = groundHeight + feet;
        transform.position = position;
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
        if (!isActiveAndEnabled)
            return;

        if (isJumping || isDodging ||
            Time.time < nextJumpTime)
        {
            return;
        }

        if (fallSpeed > 0) return;
        takeoff = transform.position.y - groundHeight;
        isJumping = true;
        jumpTimer = 0f;
    }

    public void TryDodge()
    {
        if (!isActiveAndEnabled)
            return;

        if (isDodging || isJumping ||
            Time.time < nextDodgeTime)
        {
            return;
        }

        Vector3 direction =
            GetMovementDirection();

        if (direction.sqrMagnitude < 0.01f)
        {
            direction = transform.forward;
        }

        direction.y = 0f;

        dodgeDirection = direction.normalized;

        isDodging = true;
        dodgeTimer = 0f;

        dodgeProtectionEndTime = Time.time +
            Mathf.Clamp(
                dodgeInvulnerabilityDuration,
                0f,
                dodgeDuration
            );

        Debug.Log("Dodge started!");
    }

    void OnDisable()
    {
        fallSpeed = 0;
        isJumping = false;
        jumpTimer = 0f;
        nextJumpTime = 0f;

        isDodging = false;
        dodgeTimer = 0f;
        nextDodgeTime = 0f;
        dodgeProtectionEndTime = 0f;
    }
}
