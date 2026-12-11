
using UnityEngine;
using UnityEngine.EventSystems;

public class VirtualJoystick : MonoBehaviour, IPointerDownHandler, IDragHandler, IPointerUpHandler
{
    public RectTransform background;
    public RectTransform handle;

    public float handleRange = 80f;

    private Vector2 rawDirection;
    public Vector2 InputDirection => Vector2.ClampMagnitude(rawDirection * (LocalGameSettings.Sensitivity / 100f), 1f);

    public void OnPointerDown(PointerEventData eventData)
    {
        OnDrag(eventData);
    }

    public void OnDrag(PointerEventData eventData)
    {
        Vector2 position;

        if (RectTransformUtility.ScreenPointToLocalPointInRectangle(
            background,
            eventData.position,
            eventData.pressEventCamera,
            out position))
        {
            Vector2 direction = position / (background.sizeDelta.x * 0.5f);

            rawDirection = Vector2.ClampMagnitude(direction, 1f);

            handle.anchoredPosition = rawDirection * handleRange;
        }
    }

    public void OnPointerUp(PointerEventData eventData)
    {
        rawDirection = Vector2.zero;
        handle.anchoredPosition = Vector2.zero;
    }
}
