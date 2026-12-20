namespace Frontier.Campaign
{

using UnityEngine;
using UnityEngine.EventSystems;

public class MobileFireButton : MonoBehaviour,
    IPointerDownHandler,
    IPointerUpHandler,
    IPointerExitHandler
{
    public WeaponShooting weaponShooting;

    private int activePointerId = int.MinValue;

    public void OnPointerDown(
        PointerEventData eventData)
    {
        if (eventData.button !=
            PointerEventData.InputButton.Left)
            return;

        if (activePointerId != int.MinValue)
            return;

        if (weaponShooting == null)
            return;

        activePointerId = eventData.pointerId;

        weaponShooting.StartFiring();
    }

    public void OnPointerUp(
        PointerEventData eventData)
    {
        if (eventData.pointerId == activePointerId)
        {
            ReleaseFire();
        }
    }

    public void OnPointerExit(
        PointerEventData eventData)
    {
        if (eventData.pointerId == activePointerId)
        {
            ReleaseFire();
        }
    }

    void ReleaseFire()
    {
        activePointerId = int.MinValue;

        if (weaponShooting != null)
        {
            weaponShooting.StopFiring();
        }
    }

    void OnDisable()
    {
        ReleaseFire();
    }

    void OnApplicationFocus(bool hasFocus)
    {
        if (!hasFocus)
            ReleaseFire();
    }

    void OnApplicationPause(bool isPaused)
    {
        if (isPaused)
            ReleaseFire();
    }
}
}
