
using UnityEngine;

public class PlayerMovement : MonoBehaviour
{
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
        position.y = groundHeight;

        if (isDodging)
        {
            float duration = Mathf.Max(
                dodgeDuration, 0.01f
            );

            float remainingTime =
                duration - dodgeTimer;

            float stepTime = Mathf.Min(
                Time.deltaTime,
                remainingTime
            );

            float dodgeSpeed =
                dodgeDistance / duration;

            position = ArenaObstacleMotion.Move(position, dodgeDirection * dodgeSpeed * stepTime, 0.43f);

            dodgeTimer += stepTime;

            if (dodgeTimer >= duration)
            {
                isDodging = false;

                nextDodgeTime =
                    Time.time + dodgeCooldown;
            }
        }
        else
        {
            position = ArenaObstacleMotion.Move(position, movement * moveSpeed * Time.deltaTime, 0.43f);
        }

        position.x = Mathf.Clamp(
            position.x, -mapLimit, mapLimit
        );

        position.z = Mathf.Clamp(
            position.z, -mapLimit, mapLimit
        );

        if (isJumping)
        {
            jumpTimer += Time.deltaTime;

            float progress = Mathf.Clamp01(
                jumpTimer /
                Mathf.Max(jumpDuration, 0.01f)
            );

            position.y = groundHeight +
                Mathf.Sin(progress * Mathf.PI) *
                jumpHeight;

            if (progress >= 1f)
            {
                isJumping = false;
                position.y = groundHeight;

                nextJumpTime =
                    Time.time + jumpCooldown;
            }
        }
        else
        {
            position.y = groundHeight;
        }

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
        isJumping = false;
        jumpTimer = 0f;
        nextJumpTime = 0f;

        isDodging = false;
        dodgeTimer = 0f;
        nextDodgeTime = 0f;
        dodgeProtectionEndTime = 0f;
    }
}
