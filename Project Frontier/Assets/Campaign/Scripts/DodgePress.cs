namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Events;
using UnityEngine.EventSystems;
using UnityEngine.UI;

// The scene button normally fires on release, after a thumb can leave the
// joystick. Move only its dodge binding to press, retaining UI submit.
[DisallowMultipleComponent, RequireComponent(typeof(Button))]
public sealed class DodgePress : MonoBehaviour, IPointerDownHandler, ISubmitHandler
{
    PlayerMovement player;
    Button button;

    internal static void Bind(PlayerMovement player, Transform hud)
    {
        if (!hud) return;
        Transform key = hud.Find("Button_Dodge");
        if (!key || !key.TryGetComponent(out Button button)) return;
        var click = button.onClick;
        for (int i = 0; i < click.GetPersistentEventCount(); i++)
        {
            if (click.GetPersistentTarget(i) != player ||
                click.GetPersistentMethodName(i) != nameof(PlayerMovement.TryDodge)) continue;
            if (!key.TryGetComponent(out DodgePress press))
                press = key.gameObject.AddComponent<DodgePress>();
            press.player = player;
            press.button = button;
            click.SetPersistentListenerState(i, UnityEventCallState.Off);
        }
    }

    void Press()
    {
        if (player && button.isActiveAndEnabled && button.IsInteractable())
            player.TryDodge();
    }

    public void OnPointerDown(PointerEventData data)
    {
        if (data.button == PointerEventData.InputButton.Left) Press();
    }

    public void OnSubmit(BaseEventData data) => Press();
}
}
