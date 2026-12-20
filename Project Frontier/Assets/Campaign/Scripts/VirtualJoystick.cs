namespace Frontier.Campaign
{

using UnityEngine;
using UnityEngine.EventSystems;

public class VirtualJoystick : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler,
    IInitializePotentialDragHandler
{
    public RectTransform background;
    public RectTransform handle;

    public float handleRange = 80f;

    const float DeadZone = .08f;
    const float Walk = .325f;
    const int NoPointer = int.MinValue;
    private int pointer = NoPointer;
    private Vector2 rawDirection;
    const float ReleaseWindow = .12f;
    Vector2 releasedDirection;
    float releasedAt;

    // Sample before the stick springs back. A hand can move from look to
    // dodge without keeping a second finger on the same side of the screen.
    bool HasDodgeInput => rawDirection.sqrMagnitude > DeadZone * DeadZone;

    // A held stick is always newer than a released direction. The same
    // dead zone applies to walking and rolling, including a light tilt.
    internal Vector2 DodgeInput(out float age)
    {
        if (HasDodgeInput) { age = -1; return rawDirection; }
        age = Time.time - releasedAt;
        return pointer == NoPointer && age <= ReleaseWindow ? releasedDirection : Vector2.zero;
    }

    // Sensitivity changes the response between the endpoints. Every setting
    // retains full travel, and the same curve follows either joystick layout.
    static float Adjust(float amount) =>
        amount + (LocalGameSettings.MoveSensitivity - 100) * .01f * amount * (1f - amount);

    public Vector2 InputDirection
    {
        get
        {
            float radius = rawDirection.magnitude;
            if (radius <= DeadZone) return Vector2.zero;
            float amount = Mathf.Min(1f, radius);
            if (amount < Walk)
            {
                // Smoothly join zero speed to the original linear walk/run response.
                float t = Mathf.InverseLerp(DeadZone, Walk, amount);
                amount = t * t * (Walk + (Walk + DeadZone) * (1f - t));
            }
            return rawDirection * (Adjust(amount) / radius);
        }
    }

    // Apply preferences on the logical look axes only. Layout swaps and
    // the cloned sticks used on the shuttle follow this same mapping.
    public bool Held => pointer != NoPointer;
    // Flight keeps its gentler response. A ground turn is linear from the
    // configured dead zone, with no acceleration or stored angular velocity.
    internal float GroundTurn => GroundAxis(rawDirection.x, LocalGameSettings.LookX, LocalGameSettings.LookZone);
    internal static float GroundAxis(float value, int sensitivity, int zone)
    {
        float t = Mathf.InverseLerp(zone * .01f, 1f, Mathf.Abs(value));
        return Mathf.Sign(value) * t * (sensitivity * .0125f);
    }

    public float TurnInput => LookAxis(rawDirection.x, LocalGameSettings.LookX, LocalGameSettings.LookZone);
    public float PitchInput => LookAxis(rawDirection.y, LocalGameSettings.LookY, LocalGameSettings.LookZone,
                                        LocalGameSettings.InvertLook);

    internal static float LookAxis(float value, int sensitivity, int zone, bool invert=false)
    {
        // Remap the remaining travel so the dead zone never eats full speed.
        float t = Mathf.InverseLerp(zone * .01f, 1f, Mathf.Abs(value));
        float rate = t * (.55f + .45f * t) * (sensitivity * .01f);
        return (invert ? -1f : 1f) * Mathf.Sign(value) * rate;
    }

    public void OnInitializePotentialDrag(PointerEventData eventData)
    {
        eventData.useDragThreshold = false;
    }

    public void OnPointerDown(PointerEventData eventData)
    {
        if (pointer != NoPointer || eventData.button != PointerEventData.InputButton.Left) return;
        pointer = eventData.pointerId;
        releasedDirection = Vector2.zero;
        OnDrag(eventData);
    }

    public void OnDrag(PointerEventData eventData)
    {
        if (eventData.pointerId != pointer) return;
        Vector2 position;

        if (RectTransformUtility.ScreenPointToLocalPointInRectangle(
            background,
            eventData.position,
            eventData.pressEventCamera,
            out position))
        {
            rawDirection = position / Mathf.Max(1f, background.rect.width * .5f);
            handle.anchoredPosition = Vector2.ClampMagnitude(rawDirection, 1f) * handleRange;
        }
    }

    public void OnPointerUp(PointerEventData eventData)
    {
        if (eventData.pointerId != pointer) return;
        releasedDirection = HasDodgeInput && Time.timeScale > 0 ? rawDirection : Vector2.zero;
        releasedAt = Time.time;
        ResetStick(true);
    }

    void Update()
    {
        if (Time.timeScale <= 0f) releasedDirection = Vector2.zero;
    }

    void OnDisable() => ResetStick();
    void OnApplicationFocus(bool focused) { if (!focused) ResetStick(); }
    void OnApplicationPause(bool paused) { if (paused) ResetStick(); }

    void ResetStick(bool keepDirection = false)
    {
        pointer = NoPointer;
        rawDirection = Vector2.zero;
        if (!keepDirection) releasedDirection = Vector2.zero;
        if (handle) handle.anchoredPosition = Vector2.zero;
    }
}
}
