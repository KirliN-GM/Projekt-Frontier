using TMPro;
using UnityEngine;
using UnityEngine.UI;

[RequireComponent(typeof(Canvas))]
public sealed class PlayerHealthHud : MonoBehaviour
{
    [SerializeField] private PlayerHealth playerHealth;
    [SerializeField] private PlayerProgression progression;

    private RectTransform safeAreaRoot;
    private RectTransform fill;
    private TextMeshProUGUI label;
    private TextMeshProUGUI experienceLabel;
    private RectTransform experienceFill;
    private int lastExperience = -1;
    private int lastLevel;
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
        panel.anchoredPosition = new Vector2(28f, -28f);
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

        if (progression != null &&
            (progression.Level != lastLevel || progression.Experience != lastExperience || LocalGameSettings.English != lastEnglish))
        {
            lastEnglish = LocalGameSettings.English;
            lastLevel = progression.Level;
            lastExperience = progression.Experience;
            int threshold = progression.ExperienceToNextLevel;
            experienceFill.anchorMax = new Vector2(progression.IsMaxLevel ? 1f : (float)lastExperience / threshold, 1f);
            experienceLabel.text = progression.IsMaxLevel
                ? $"{LocalGameSettings.Text("Poz.", "Lv.")} {lastLevel}   {LocalGameSettings.Text("Maks. poziom", "Max level")}"
                : $"{LocalGameSettings.Text("Poz.", "Lv.")} {lastLevel}   {lastExperience}/{threshold} EXP";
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

    private static RectTransform CreateRect(string name, Transform parent)
    {
        GameObject element = new GameObject(name, typeof(RectTransform));
        element.layer = parent.gameObject.layer;
        RectTransform rect = (RectTransform)element.transform;
        rect.SetParent(parent, false);
        rect.sizeDelta = Vector2.zero;
        return rect;
    }

    private static void AddImage(RectTransform rect, Color color)
    {
        Image image = rect.gameObject.AddComponent<Image>();
        image.color = color;
        image.raycastTarget = false;
    }
}
