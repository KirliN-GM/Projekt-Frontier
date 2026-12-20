namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;

// Mission controls share the existing canvas. The legacy arena keeps manual fire.
[DisallowMultipleComponent]
public sealed class HangarHudSkin : MonoBehaviour
{
    ControlSettings controls;
    Image leftThumb, rightThumb;
    Sprite pad, move, look, jump, dodge;
    bool swapped, mirrored, fireEnglish;
    RectTransform fireKey;
    TextMeshProUGUI fireLabel;
    RectTransform waveKey, orbKey, jumpKey, dodgeKey, roleKey, swapKey;
    PlayerProgression owner;
    WeaponShooting action;
    TextMeshProUGUI swapLabel;
    GearCopy previousSide;
    bool previousEnglish;
    Rect lastSafe;
    Vector2 lastCanvas;

    void Start()
    {
        var fire = transform.Find("Button_Fire");
        if (fire && fire.gameObject.activeSelf && fire.TryGetComponent(out MobileFireButton input)
            && input.weaponShooting && input.weaponShooting.GetComponentInParent<HangarRoutes>())
        {
            fire.gameObject.SetActive(false);
            waveKey = AbilityButton.Create(transform, input.weaponShooting, false);
            orbKey = AbilityButton.Create(transform, input.weaponShooting, true);
            action=input.weaponShooting;
            ConfigureTrigger((RectTransform)fire);
            owner=action.GetComponentInParent<PlayerProgression>();
            roleKey=AbilityButton.Create(transform,action,false,true);
            var change=new GameObject("Switch weapon",typeof(RectTransform),typeof(Image),typeof(Button));
            change.layer=gameObject.layer;
            swapKey=(RectTransform)change.transform;
            swapKey.SetParent(transform,false);
            swapKey.anchorMin=swapKey.anchorMax=new Vector2(.5f,0);
            swapKey.sizeDelta=new Vector2(291,78);
            var swap=change.GetComponent<Button>();
            swap.targetGraphic=change.GetComponent<Image>();
            swap.targetGraphic.color=new Color32(9,32,49,225);
            swap.onClick.AddListener(SwitchWeapon);
            swapLabel=new GameObject("Reserve",typeof(RectTransform),typeof(TextMeshProUGUI)).GetComponent<TextMeshProUGUI>();
            swapLabel.gameObject.layer=change.layer;
            swapLabel.rectTransform.SetParent(swapKey,false);
            swapLabel.rectTransform.sizeDelta=new Vector2(267,69);
            swapLabel.raycastTarget=false;
            swapLabel.alignment=TextAlignmentOptions.Center;
            swapLabel.fontStyle=FontStyles.Bold;
            swapLabel.enableAutoSizing=true;
            swapLabel.fontSizeMin=16;
            swapLabel.fontSizeMax=28;
            change.SetActive(false);
        }

        jumpKey = transform.Find("Button_Jump") as RectTransform;
        dodgeKey = transform.Find("Button_Dodge") as RectTransform;
        controls = FindAnyObjectByType<ControlSettings>();
        Arrange();

        Texture2D atlas = Resources.Load<Texture2D>("TouchControls");
        if (!atlas) return;

        // Coordinates in the artwork are measured from the top left.
        Sprite Tile(string id, int x, int y, int side)
        {
            var bounds = new Rect(x, atlas.height - y - side, side, side);
            var face = Sprite.Create(atlas, bounds, new Vector2(.5f, .5f), 100f,
                0, SpriteMeshType.FullRect);
            face.name = id;
            return face;
        }

        pad = Tile("Stick", 0, 0, 300);
        move = Tile("Move", 600, 0, 160);
        look = Tile("Look", 600, 172, 160);
        dodge = Tile("Dodge", 0, 310, 200);
        jump = Tile("Jump", 210, 310, 200);

        StyleAction(dodgeKey, dodge, 24f, 58f);
        StyleAction(jumpKey, jump, 24f, 58f);

        if (controls)
        {
            leftThumb = StyleStick(controls.leftJoystick);
            rightThumb = StyleStick(controls.rightJoystick);
            RefreshLayout();
        }
    }

    static void SetFace(Image image, Sprite face)
    {
        if (!image) return;
        image.sprite = face;
        image.color = Color.white;
    }

    void StyleAction(RectTransform key, Sprite face, float size, float topMargin)
    {
        if (!key || !key.TryGetComponent(out Image image)) return;
        SetFace(image, face);
        image.raycastPadding = new Vector4(6, 6, 6, 6);
        TextMeshProUGUI label = key.GetComponentInChildren<TextMeshProUGUI>(true);
        if (!label) return;
        label.raycastTarget = false;
        label.color = new Color32(246, 254, 255, 255);
        label.alignment = TextAlignmentOptions.Center;
        label.fontStyle = FontStyles.Bold;
        label.fontSize = size;
        // Margins move only the glyphs. The text's original hit rectangle stays put.
        label.margin = new Vector4(0, topMargin, 0, 0);
    }

    Image StyleStick(VirtualJoystick stick)
    {
        if (!stick || !stick.handle || !stick.background) return null;
        SetFace(stick.background.GetComponent<Image>(), pad);
        return stick.handle.GetComponent<Image>();
    }

    // Keep the original MobileFireButton for multi-touch ownership and
    // release on pointer exit. The old Button callback is not used in combat.
    void ConfigureTrigger(RectTransform key)
    {
        fireKey=key;
        key.sizeDelta=Vector2.one*192;
        var image=key.GetComponent<Image>();
        image.color=new Color32(130,53,24,239);
        image.raycastPadding=new Vector4(6,6,6,6);
        var button=key.GetComponent<Button>();
        button.onClick=new Button.ButtonClickedEvent();
        button.navigation=new Navigation { mode=Navigation.Mode.None };
        var colors=button.colors;
        colors.pressedColor=new Color(.58f,.64f,.75f,1f);
        colors.fadeDuration=.045f;
        button.colors=colors;
        fireLabel=key.GetComponentInChildren<TextMeshProUGUI>(true);
        fireEnglish=LocalGameSettings.English;
        fireLabel.text=fireEnglish?"FIRE":"OGIEŃ";
        fireLabel.raycastTarget=false;
        fireLabel.fontStyle=FontStyles.Bold;
        fireLabel.fontSize=31;
        fireLabel.alignment=TextAlignmentOptions.Center;
        fireLabel.margin=new Vector4(0,72,0,0);
        fireLabel.color=Color.white;
        var icon=new GameObject("Barrel",typeof(RectTransform),typeof(OrbitGraphic)).GetComponent<OrbitGraphic>();
        icon.gameObject.layer=key.gameObject.layer;
        icon.rectTransform.SetParent(key,false);
        icon.rectTransform.sizeDelta=new Vector2(102,74);
        icon.rectTransform.anchoredPosition=new Vector2(0,25);
        icon.shape=OrbitGraphic.Style.Spark;
        icon.color=new Color32(255,215,132,255);
        icon.raycastTarget=false;
    }

    void RefreshTrigger()
    {
        if(!fireKey)return;
        bool active=action && action.isActiveAndEnabled && Time.timeScale>0 &&
            !MissionTravel.Busy && !ShuttleFlight.Active && !LocalGameSettings.AutoAim && LocalGameSettings.SeparateFire;
        if(active!=fireKey.gameObject.activeSelf)fireKey.gameObject.SetActive(active);
        if(active && fireEnglish!=LocalGameSettings.English)
        {
            fireEnglish=LocalGameSettings.English;
            fireLabel.text=fireEnglish?"FIRE":"OGIEŃ";
        }
    }

    void SwitchWeapon()
    {
        if(!owner || !action || !action.isActiveAndEnabled || Time.timeScale<=0 || MissionTravel.Busy ||
           ShuttleFlight.Active || HeavyPilot.Charging || action.playerMovement.IsDodging)return;
        var bag=owner.Gear;
        if(bag?.Side==null)return;
        bag.Assign(bag.Side,false,owner.Level);
        action.ApplyGear();
    }

    void LateUpdate()
    {
        RefreshTrigger();
        Arrange();
        if(roleKey && roleKey.gameObject.activeSelf==HeavyPilot.Selected)roleKey.gameObject.SetActive(!HeavyPilot.Selected);
        if(swapKey && owner)
        {
            if(Input.GetKeyDown(KeyCode.R))SwitchWeapon();
            var other=owner.Gear?.Side;
            if(previousSide!=other || previousEnglish!=LocalGameSettings.English)
            {
                previousSide=other;
                previousEnglish=LocalGameSettings.English;
                swapKey.gameObject.SetActive(other!=null);
                if(other!=null)swapLabel.text=LocalGameSettings.Text("Zmień","Switch")+"  /  "+other.id;
            }
        }
        if (controls && swapped != controls.JoysticksSwapped)
            RefreshLayout();
    }

    void Arrange()
    {
        Vector2 canvas = ((RectTransform)transform).rect.size;
        if (Screen.width <= 0 || Screen.height <= 0 || canvas.x <= 0 || canvas.y <= 0) return;
        Rect safe = Screen.safeArea;
        if (safe.width <= 0 || safe.height <= 0) safe = new Rect(0,0,Screen.width,Screen.height);
        bool mirror=fireKey && fireKey.gameObject.activeSelf && controls && controls.JoysticksSwapped;
        if (safe == lastSafe && canvas == lastCanvas && mirror==mirrored) return;
        mirrored=mirror;
        lastSafe = safe;
        lastCanvas = canvas;
        float sx = canvas.x/Screen.width, sy = canvas.y/Screen.height;
        float left = safe.xMin*sx, right = (Screen.width-safe.xMax)*sx, bottom = safe.yMin*sy;
        if (controls)
        {
            PlaceStick(controls.leftJoystick,new Vector2(left+184,bottom+184));
            PlaceStick(controls.rightJoystick,new Vector2(-right-184,bottom+184));
        }

        // The actions form two arcs outside the full thumb sweep. On very
        // wide displays lower the upper arc so the energy dial stays visible.
        float orbY = Mathf.Min(730,safe.height*sy-114);
        // Fire with the movement-side thumb while aiming with the other one.
        // On a swapped layout exchange fire and jump so neither covers a stick.
        if (fireKey)
        {
            fireKey.anchorMin=fireKey.anchorMax=mirror?Vector2.right:Vector2.zero;
            fireKey.anchoredPosition=new Vector2(mirror?-right-506:left+466,bottom+193);
        }
        if (jumpKey)
        {
            jumpKey.anchorMin=jumpKey.anchorMax=mirror?Vector2.zero:Vector2.right;
            jumpKey.anchoredPosition=new Vector2(mirror?left+466:-right-506,bottom+171);
        }
        if (dodgeKey) dodgeKey.anchoredPosition = new Vector2(-right-452,bottom+454);
        if (waveKey) waveKey.anchoredPosition = new Vector2(-right-142,bottom+509);
        if (orbKey) orbKey.anchoredPosition = new Vector2(-right-310,bottom+orbY);
        if (roleKey) roleKey.anchoredPosition = new Vector2(-right-554,bottom+orbY);
        if(swapKey)swapKey.anchoredPosition=new Vector2((left-right)/2,bottom+64);
    }

    static void PlaceStick(VirtualJoystick stick,Vector2 position)
    {
        if (!stick || !stick.background || !stick.handle) return;
        // VirtualJoystick normalizes the touch against background.rect.
        // Scale the base, knob and travel equally, without changing gain.
        const float factor = 1.2f;
        stick.background.sizeDelta = Vector2.one*(240*factor);
        stick.background.anchoredPosition = position;
        stick.handle.sizeDelta = Vector2.one*(100*factor);
        stick.handleRange = 80*factor;
    }

    void RefreshLayout()
    {
        swapped = controls.JoysticksSwapped;
        SetFace(leftThumb, swapped ? look : move);
        SetFace(rightThumb, swapped ? move : look);
    }

    void OnDestroy()
    {
        if (pad) Destroy(pad);
        if (move) Destroy(move);
        if (look) Destroy(look);
        if (jump) Destroy(jump);
        if (dodge) Destroy(dodge);
    }
}
}
