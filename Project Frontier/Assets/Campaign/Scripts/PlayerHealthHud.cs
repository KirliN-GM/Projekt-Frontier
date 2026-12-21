namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;

[DefaultExecutionOrder(90)]
[RequireComponent(typeof(Canvas))]
public sealed class PlayerHealthHud : MonoBehaviour
{
    [SerializeField] private PlayerHealth playerHealth;
    [SerializeField] private PlayerProgression progression;

    private RectTransform safeAreaRoot;
    private HangarCamera hangarCamera;
    private Button cameraButton;
    private TextMeshProUGUI viewLabel;
    private RectTransform reticle;
    private readonly Image[] aimMarks = new Image[5];
    private bool locked;
    static readonly Color32 LockedRed = new Color32(255,30,44,255);
    static readonly Color32 ReadyMint = new Color32(107,235,213,255);
    private Image damageCue;
    private RectTransform bearing;
    private CanvasGroup bearingFade;
    private int impactSequence;
    private float receivedAt;
    private Vector3 incoming;
    private HangarCamera.View lastMode = (HangarCamera.View)(-1);
    private RectTransform fill;
    private TextMeshProUGUI label;
    private TextMeshProUGUI experienceLabel;
    private RectTransform experienceFill;
    private int lastExperience = -1;
    private int lastLevel;
    private FrontierRole lastRole;
    private bool lastEnglish;
    private Rect lastSafeArea;
    private Vector2Int lastScreenSize;
    private float lastHealth = float.NaN;
    private float lastMaxHealth = float.NaN;

    private void Awake()
    {
        if (playerHealth == null)
        {
            Debug.LogError("PlayerHealthHud needs a PlayerHealth reference.", this);
            enabled = false;
            return;
        }

        safeAreaRoot = CreateRect("HUD Safe Area", transform);
        RectTransform panel = CreateRect("Player Health", safeAreaRoot);
        panel.anchorMin = panel.anchorMax = panel.pivot = new Vector2(0f, 1f);
        hangarCamera = FindAnyObjectByType<HangarCamera>();
        if (hangarCamera)
        {
            BuildCameraControls();
            gameObject.AddComponent<HangarHudSkin>();
            gameObject.AddComponent<HangarFeedback>().Connect(hangarCamera);
        }
        panel.anchoredPosition = hangarCamera ? new Vector2(120f, -16f) : new Vector2(28f, -28f);
        panel.sizeDelta = new Vector2(260f, progression == null ? 64f : 114f);
        AddImage(panel, new Color32(15, 24, 33, 235));

        RectTransform track = CreateRect("Health Track", panel);
        track.anchorMin = Vector2.zero;
        track.anchorMax = Vector2.right;
        float experienceHeight = progression == null ? 0f : 50f;
        track.offsetMin = new Vector2(10f, 9f + experienceHeight);
        track.offsetMax = new Vector2(-10f, 21f + experienceHeight);
        AddImage(track, new Color32(66, 78, 89, 255));

        fill = CreateRect("Health Fill", track);
        fill.anchorMin = Vector2.zero;
        fill.anchorMax = Vector2.one;
        AddImage(fill, new Color32(95, 220, 159, 255));

        RectTransform text = CreateRect("Health Label", panel);
        text.anchorMin = Vector2.zero;
        text.anchorMax = Vector2.one;
        text.offsetMin = new Vector2(12f, 22f + experienceHeight);
        text.offsetMax = new Vector2(-12f, -4f);
        label = text.gameObject.AddComponent<TextMeshProUGUI>();
        label.fontSize = 25f;
        label.color = Color.white;
        label.alignment = TextAlignmentOptions.MidlineLeft;
        label.raycastTarget = false;

        if (progression != null)
        {
            RectTransform experienceTrack = CreateRect("Experience Track", panel);
            experienceTrack.anchorMin = Vector2.zero;
            experienceTrack.anchorMax = Vector2.right;
            experienceTrack.offsetMin = new Vector2(10f, 9f);
            experienceTrack.offsetMax = new Vector2(-10f, 17f);
            AddImage(experienceTrack, new Color32(66, 78, 89, 255));

            experienceFill = CreateRect("Experience Fill", experienceTrack);
            experienceFill.anchorMin = Vector2.zero;
            experienceFill.anchorMax = Vector2.one;
            AddImage(experienceFill, new Color32(108, 182, 255, 255));

            RectTransform score = CreateRect("Experience Label", panel);
            score.anchorMin = Vector2.zero;
            score.anchorMax = Vector2.right;
            score.offsetMin = new Vector2(12f, 17f);
            score.offsetMax = new Vector2(-12f, 49f);
            experienceLabel = score.gameObject.AddComponent<TextMeshProUGUI>();
            experienceLabel.enableAutoSizing=true;
            experienceLabel.fontSizeMax=23;
            experienceLabel.fontSizeMin=14;
            experienceLabel.textWrappingMode=TextWrappingModes.NoWrap;
            experienceLabel.fontSize = 23f;
            experienceLabel.color = Color.white;
            experienceLabel.alignment = TextAlignmentOptions.MidlineLeft;
            experienceLabel.raycastTarget = false;
        }
    }

    private void LateUpdate()
    {
        Rect safeArea = Screen.safeArea;
        Vector2Int screenSize = new Vector2Int(Screen.width, Screen.height);
        if (screenSize.x > 0 && screenSize.y > 0 &&
            (safeArea != lastSafeArea || screenSize != lastScreenSize))
        {
            safeAreaRoot.anchorMin = new Vector2(safeArea.xMin / screenSize.x, safeArea.yMin / screenSize.y);
            safeAreaRoot.anchorMax = new Vector2(safeArea.xMax / screenSize.x, safeArea.yMax / screenSize.y);
            lastSafeArea = safeArea;
            lastScreenSize = screenSize;
        }

        if (playerHealth == null)
            return;

        if (hangarCamera) RefreshView();

        if (progression != null &&
            (HeavyPilot.Role!=lastRole || progression.Level != lastLevel || progression.Experience != lastExperience || LocalGameSettings.English != lastEnglish))
        {
            lastEnglish = LocalGameSettings.English;
            lastRole=HeavyPilot.Role;
            lastLevel = progression.Level;
            lastExperience = progression.Experience;
            int threshold = progression.ExperienceToNextLevel;
            experienceFill.anchorMax = new Vector2(progression.IsMaxLevel ? 1f : (float)lastExperience / threshold, 1f);
            string progress = progression.IsMaxLevel ? "MAX" : $"{lastExperience}/{threshold}";
            experienceLabel.text = $"{SoloMenu.RoleName(lastRole)} {lastLevel}   {progress}";
        }

        float health = playerHealth.CurrentHealth;
        float maxHealth = playerHealth.MaxHealth;
        if (health == lastHealth && maxHealth == lastMaxHealth)
            return;

        float fraction = maxHealth > 0f ? Mathf.Clamp01(health / maxHealth) : 0f;
        fill.anchorMax = new Vector2(fraction, 1f);
        label.text = $"HP  {Mathf.RoundToInt(health)} / {Mathf.RoundToInt(maxHealth)}";
        lastHealth = health;
        lastMaxHealth = maxHealth;
    }

    private void BuildCameraControls()
    {
        var rect = CreateRect("Change camera", safeAreaRoot);
        rect.anchorMin = rect.anchorMax = rect.pivot = Vector2.up;
        rect.anchoredPosition = new Vector2(16, -16);
        rect.sizeDelta = new Vector2(92, 96);
        var bg = rect.gameObject.AddComponent<Image>();
        bg.color = new Color32(15, 24, 33, 241);
        cameraButton = rect.gameObject.AddComponent<Button>();
        cameraButton.targetGraphic = bg;
        cameraButton.navigation = new Navigation { mode = Navigation.Mode.None };
        cameraButton.onClick.AddListener(hangarCamera.CycleView);

        Color32 mint = new Color32(107, 235, 213, 255);
        Color32 dark = new Color32(15, 24, 33, 255);
        void Part(float x, float y, float w, float h, Color32 color, float angle = 0)
        {
            var part = CreateRect("Icon", rect);
            part.sizeDelta = new Vector2(w, h);
            part.anchoredPosition = new Vector2(x, y);
            part.localRotation = Quaternion.Euler(0, 0, angle);
            AddImage(part, color);
        }
        Part(0, 29, 21, 10, mint);
        Part(0, 12, 49, 32, mint);
        Part(0, 12, 39, 23, dark);
        Part(0, 12, 16, 16, mint, 45);
        Part(0, 12, 16, 16, mint);
        Part(0, 12, 9, 9, dark, 45);
        var labelRect = CreateRect("View mode", rect);
        labelRect.anchoredPosition = new Vector2(0, -23);
        labelRect.sizeDelta = new Vector2(88, 30);
        viewLabel = labelRect.gameObject.AddComponent<TextMeshProUGUI>();
        viewLabel.fontSize = 21;
        viewLabel.alignment = TextAlignmentOptions.Center;
        viewLabel.raycastTarget = false;

        // The lens fills the complete screen, independent of the safe area of the buttons.
        reticle = CreateRect("Aim marker", transform);
        reticle.sizeDelta = Vector2.zero;
        for (int i = 0; i < 4; i++)
        {
            var axis = CreateRect("Tick", reticle);
            axis.localRotation = Quaternion.Euler(0, 0, 90 * i);
            axis.sizeDelta = Vector2.zero;
            var border = CreateRect("Contrast", axis);
            border.anchoredPosition = new Vector2(0, 13);
            border.sizeDelta = new Vector2(6, 14);
            AddImage(border, new Color32(5, 11, 19, 172));
            var tick = CreateRect("Mark", border);
            tick.sizeDelta = new Vector2(4, 11);
            aimMarks[i] = AddImage(tick, Color.white);
        }
        var dot = CreateRect("Center", reticle);
        dot.sizeDelta = Vector2.one * 5;
        aimMarks[4] = AddImage(dot, mint);
        reticle.gameObject.SetActive(false);
        var feedback = CreateRect("Hit feedback", transform);
        feedback.anchorMin = Vector2.zero;
        feedback.anchorMax = Vector2.one;
        feedback.offsetMin = feedback.offsetMax = Vector2.zero;
        damageCue = feedback.gameObject.AddComponent<Image>();
        damageCue.raycastTarget = false;
        damageCue.enabled = false;
        bearing = CreateRect("Incoming fire", transform);
        bearingFade = bearing.gameObject.AddComponent<CanvasGroup>();
        bearingFade.blocksRaycasts = false;
        bearingFade.interactable = false;
        for (int i = -1; i <= 1; i += 2)
        {
            var wing = CreateRect("Direction", bearing);
            wing.sizeDelta = new Vector2(30, 11);
            wing.anchoredPosition = new Vector2(i*11, 0);
            wing.localRotation = Quaternion.Euler(0,0,-i*29);
            AddImage(wing, new Color32(26, 7, 11, 221));
            var tip = CreateRect("Edge", wing);
            tip.sizeDelta = new Vector2(27, 6);
            AddImage(tip, new Color32(255, 70, 32, 255));
        }
        bearing.gameObject.SetActive(false);
    }

    private void RefreshView()
    {
        bool available = hangarCamera.CanChange;
        cameraButton.interactable = available;
        if (lastMode != hangarCamera.Mode)
        {
            lastMode = hangarCamera.Mode;
            viewLabel.text = lastMode == HangarCamera.View.Overhead ? "TOP" :
                lastMode == HangarCamera.View.Shoulder ? "TPP" : "FPS";
        }
        Vector3 p = hangarCamera.ReticleViewport;
        bool show = hangarCamera.ShowReticle && p.z > 0 && p.x > 0 && p.x < 1 && p.y > 0 && p.y < 1;
        if (reticle.gameObject.activeSelf != show) reticle.gameObject.SetActive(show);
        if (show)
        {
            reticle.anchorMin = reticle.anchorMax = new Vector2(p.x, p.y);
            bool contact = hangarCamera.AimedEnemy != null;
            if (locked != contact)
            {
                locked = contact;
                for (int i=0;i<aimMarks.Length;i++)
                    aimMarks[i].color = contact ? LockedRed : i==4 ? ReadyMint : (Color32)Color.white;
                reticle.localScale = Vector3.one * (contact ? 1.24f : 1f);
            }
        }
        // A suit change can reduce HP too. Only a confirmed hit may pulse
        // the display, and the same-frame pellet impulses are already summed.
        if (impactSequence != playerHealth.ImpactSequence)
        {
            impactSequence = playerHealth.ImpactSequence;
            incoming = -playerHealth.ImpactImpulse;
            incoming.y = 0;
            receivedAt = Time.time;
            bearing.gameObject.SetActive(incoming.sqrMagnitude > .0001f);
            HangarSignals.Emit(HangarSignals.Cue.Hurt);
            damageCue.color = new Color(1f, .09f, .025f, hangarCamera.InFirstPerson ? .17f : .07f);
            damageCue.enabled = true;
        }
        if (bearing.gameObject.activeSelf)
        {
            float t = (Time.time-receivedAt)/.58f;
            if (!available || t>=1) bearing.gameObject.SetActive(false);
            else
            {
                var axis = hangarCamera.transform.right;
                var direction = new Vector2(Vector3.Dot(axis,incoming),
                    Vector3.Dot(Vector3.Cross(axis,Vector3.up),incoming)).normalized;
                bearing.localRotation = Quaternion.Euler(0,0,Mathf.Atan2(-direction.x,direction.y)*Mathf.Rad2Deg);
                bearing.anchoredPosition = direction*(106f+32f*t);
                bearingFade.alpha = 1-t*t;
            }
        }
        if (damageCue.enabled)
        {
            var tint = damageCue.color;
            tint.a = Mathf.Max(0, tint.a - Time.unscaledDeltaTime);
            damageCue.color = tint;
            if (tint.a <= 0) damageCue.enabled = false;
        }
    }

    private static RectTransform CreateRect(string name, Transform parent)
    {
        GameObject element = new GameObject(name, typeof(RectTransform));
        element.layer = parent.gameObject.layer;
        RectTransform rect = (RectTransform)element.transform;
        rect.SetParent(parent, false);
        rect.sizeDelta = Vector2.zero;
        return rect;
    }

    private static Image AddImage(RectTransform rect, Color color)
    {
        Image image = rect.gameObject.AddComponent<Image>();
        image.color = color;
        image.raycastTarget = false;
        return image;
    }
}
}
