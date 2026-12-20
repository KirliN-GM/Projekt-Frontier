namespace Frontier.Campaign
{
using UnityEngine;

// Consume this frame's pointer events after the EventSystem and before
// HeavyPilot and the camera commit the pose, line of fire and reticle.
[DefaultExecutionOrder(5)]
public class PlayerRotation : MonoBehaviour
{
    public Transform cameraPivot;
    public VirtualJoystick rotationJoystick;
    public float rotationSpeed = 120f;

    // Yaw follows the feet. Pitch belongs to the view and the muzzle only,
    // keeping the collision capsule and movement plane upright.
    internal float Pitch { get; private set; }
    internal bool TriggerHeld => rotationJoystick && rotationJoystick.Held;
    PlayerMovement movement;
    bool overhead;

    internal void SetOverhead(bool active)
    {
        if (overhead == active) return;
        overhead = active;
        Pitch = 0f;
    }

    // TOP uses a position, not a velocity. Auto elevation is solved against
    // the enemy collider in AimSweep. A released thumb levels manual fire.
    internal const float TopLimit = 40f;
    internal void ReadPitch(float tilt, float dt, bool automatic)
    {
        Pitch = overhead
            ? (automatic ? 0f : -Mathf.Clamp(tilt,-1f,1f)*TopLimit)
            : AdjustPitch(Pitch,tilt,dt);
    }

    internal static float ReadTurn(VirtualJoystick stick)
    {
        float turn = stick ? stick.GroundTurn : 0f;
        if (turn == 0f) turn = Axis(KeyCode.E, KeyCode.Q);
        return turn != 0f ? turn : Axis(KeyCode.RightArrow, KeyCode.LeftArrow);
    }

    // Limit a single jump after a dropped frame or an app resume.
    internal static float TurnStep(float turn, float speed, float dt) =>
        turn * speed * Mathf.Min(.05f, dt);

    void Awake() => movement = GetComponent<PlayerMovement>();
    void OnDisable() => Pitch = 0f;

    static float Axis(KeyCode positive, KeyCode negative) =>
        (Input.GetKey(positive) ? 1f : 0f) - (Input.GetKey(negative) ? 1f : 0f);

    internal static float AdjustPitch(float current, float stick, float dt) =>
        Mathf.Clamp(current - stick * 90f * dt, -84f, 84f);

    void Update()
    {
        if (Time.timeScale <= 0f || (movement && movement.IsDodging)) return;
        float turn = ReadTurn(rotationJoystick);
        float tilt = rotationJoystick ? rotationJoystick.PitchInput : 0f;
        if (tilt == 0f) tilt = Axis(KeyCode.UpArrow, KeyCode.DownArrow);
        if (Input.GetKeyDown(KeyCode.Home)) Pitch = 0f;
        else ReadPitch(tilt, Time.deltaTime, LocalGameSettings.AutoAim);
        if (turn == 0f) return;
        float degrees = TurnStep(turn, rotationSpeed, Time.deltaTime);
        transform.Rotate(0, degrees, 0);
        if (cameraPivot && cameraPivot != transform && !cameraPivot.IsChildOf(transform))
            cameraPivot.Rotate(0, degrees, 0);
    }
}
}
