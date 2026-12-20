namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

// Trigger on the leading edge of a touch. A held finger, a release or a
// second pointer on the other ability cannot recast the first ability.
public sealed class AbilityButton : Button, ICanvasRaycastFilter
{
    WeaponShooting weapon;
    PlayerHealth health;
    AbilityDial dial;
    TextMeshProUGUI label, timer;
    bool orb, english, heavy, boosting, rolePower;
    FrontierRole previousRole;
    int seconds = -1;
    float readyAt = -10;
    RectTransform panel;

    internal static RectTransform Create(Transform hud, WeaponShooting weapon, bool orb, bool rolePower=false)
    {
        var go = new GameObject(rolePower?"Button_ClassPower":orb ? "Button_Orb" : "Button_Wave",
            typeof(RectTransform),typeof(CanvasRenderer),typeof(AbilityDial));
        go.layer = hud.gameObject.layer;
        var panel = (RectTransform)go.transform;
        panel.SetParent(hud,false);
        panel.anchorMin = panel.anchorMax = Vector2.right;
        panel.sizeDelta = new Vector2(182,182);

        var button = go.AddComponent<AbilityButton>();
        button.transition = Transition.None;
        button.panel = panel;
        button.weapon = weapon;
        button.health = weapon.GetComponentInParent<PlayerHealth>();
        button.orb = orb;
        button.rolePower=rolePower;
        button.dial = go.GetComponent<AbilityDial>();
        button.targetGraphic = button.dial;
        button.label = Caption(panel,"Action",-36,28);
        button.timer = Caption(panel,"Cooldown",17,49);
        button.onClick.AddListener(button.Cast);
        button.Refresh();
        return panel;
    }

    static TextMeshProUGUI Caption(RectTransform parent,string name,float y,float size)
    {
        var go = new GameObject(name,typeof(RectTransform));
        go.layer = parent.gameObject.layer;
        var text = go.AddComponent<TextMeshProUGUI>();
        text.rectTransform.SetParent(parent,false);
        text.rectTransform.sizeDelta = new Vector2(136,60);
        text.rectTransform.anchoredPosition = new Vector2(0,y);
        text.raycastTarget = false;
        text.alignment = TextAlignmentOptions.Center;
        text.fontStyle = FontStyles.Bold;
        text.fontSize = size;
        return text;
    }

    bool Live => weapon && weapon.isActiveAndEnabled && health && health.isActiveAndEnabled &&
        !health.IsDead && Time.timeScale > 0 && !MissionTravel.Busy;

    void LateUpdate() => Refresh();

    void Refresh()
    {
        bool en = LocalGameSettings.English;
        if(rolePower)
        {
            if(HeavyPilot.Selected)return;
            var role=HeavyPilot.Role;
            var spec=HeavyPilot.Spec(role);
            bool on=HeavyPilot.PowerActive;
            if(seconds<0 || english!=en || previousRole!=role || boosting!=on)
            {
                english=en;previousRole=role;boosting=on;
                label.enableAutoSizing=true;label.fontSizeMin=17;label.fontSizeMax=27;
                label.textWrappingMode=TextWrappingModes.NoWrap;
                label.text=on?(en?"ACTIVE":"AKTYWNA"):spec.Name;
                seconds=-1;
            }
            float remaining=HeavyPilot.PowerRemaining;
            int value=Mathf.CeilToInt(remaining);
            if(value!=seconds)
            {
                if(value==0 && seconds>0)readyAt=Time.time;
                seconds=value;
                timer.enabled=value>0;
                if(value>0)timer.SetText("{0}s",value);
            }
            interactable=Live && HeavyPilot.PowerReady;
            dial.Paint(false,Live,value>0,Mathf.Clamp01(on?remaining/spec.duration:1-remaining/spec.cooldown),Time.time-readyAt,true);
            return;
        }
        bool boost=orb && HeavyPilot.Overdrive;
        if (seconds < 0 || english != en || heavy!=HeavyPilot.Selected || boosting!=boost)
        {
            english = en;
            heavy=HeavyPilot.Selected;boosting=boost;
            label.text = heavy ? (orb ? (boost ? (en?"ACTIVE":"AKTYWNA") : (en?"Boost":"Nocna")) : (en?"Rush":"Walec")) :
                orb ? (en ? "Orb" : "Kula") : (en ? "Wave" : "Fala");
            label.fontSize=boost?23:28;
            seconds=-1;
        }
        float left = weapon ? (orb ? weapon.OrbRemaining : weapon.WaveRemaining) : 0;
        if (boost) left=HeavyPilot.BoostLeft;
        int now = Mathf.Max(0,Mathf.CeilToInt(left));
        if (seconds != now)
        {
            if (now == 0 && seconds > 0) readyAt = Time.time;
            seconds = now;
            timer.enabled = seconds > 0;
            if (seconds > 0) timer.SetText("{0}s",seconds);
        }
        bool live = Live && (orb || !heavy || !weapon.playerMovement.IsJumping);
        interactable = live && seconds == 0;
        float charge = Mathf.Clamp01(1-left/(orb ? WeaponShooting.OrbCooldown : WeaponShooting.WaveCooldown));
        if(boost)charge=left/HeavyPilot.Duration;
        dial.Paint(orb,live,seconds > 0,charge,Time.time-readyAt);
    }

    public override void OnPointerDown(PointerEventData eventData)
    {
        if (eventData.button != PointerEventData.InputButton.Left || !IsActive()) return;
        Refresh();
        if (!IsInteractable()) return;
        base.OnPointerDown(eventData);
        onClick.Invoke();
    }

    // Keyboard/controller submit is still handled by Button.OnSubmit.
    public override void OnPointerClick(PointerEventData eventData) { }

    void Cast()
    {
        if (!IsActive() || !IsInteractable() || !Live) return;
        if(rolePower){HeavyPilot.ActivatePower();Refresh();return;}
        if (orb ? weapon.TryOrb() : weapon.TryWave()) Refresh();
    }

    public bool IsRaycastLocationValid(Vector2 screenPoint, Camera camera)
    {
        return panel && RectTransformUtility.ScreenPointToLocalPointInRectangle(panel,screenPoint,camera,out var p)
            && p.sqrMagnitude <= panel.rect.width*panel.rect.width*.25f;
    }
}
}
