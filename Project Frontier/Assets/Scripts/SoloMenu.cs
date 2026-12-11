using TMPro;
using UnityEngine;
using UnityEngine.Events;
using UnityEngine.UI;

[RequireComponent(typeof(Button))]
public sealed class SoloMenu : MonoBehaviour
{
    [SerializeField] private ControlSettings controls;
    [SerializeField] private PlayerProgression progression;

    private const string NickKey = "Frontier_LocalNick";
    private const string AvatarKey = "Frontier_LocalAvatar";
    private static readonly string[] Avatars = { "Zwiadowca", "Pilot", "Strażnik" };
    private static readonly Color32[] AvatarColors =
    {
        new Color32(75, 182, 170, 255),
        new Color32(101, 153, 241, 255),
        new Color32(228, 163, 84, 255)
    };
    private static readonly Color32 PanelColor = new Color32(16, 29, 43, 255);
    private static readonly Color32 ButtonColor = new Color32(44, 71, 94, 255);

    private RectTransform gear;
    private RectTransform overlay;
    private RectTransform safeRoot;
    private RectTransform page;
    private float previousTimeScale;

    private void Awake()
    {
        gear = (RectTransform)transform;
        GetComponent<TextMeshProUGUI>().enabled = false;
        RectTransform plate = Box("Gear Background", gear);
        Stretch(plate);
        Image background = Plate(plate, PanelColor);
        GetComponent<Button>().targetGraphic = background;

        // Draw the icon with UI geometry so it does not depend on font glyphs.
        RectTransform icon = Box("Gear", gear);
        icon.sizeDelta = new Vector2(30, 30);
        for (int i = 0; i < 8; i++)
        {
            float angle = i * Mathf.PI / 4f;
            RectTransform tooth = Box("Tooth", icon);
            tooth.anchoredPosition = new Vector2(Mathf.Sin(angle), Mathf.Cos(angle)) * 18f;
            tooth.sizeDelta = new Vector2(9, 14);
            tooth.localRotation = Quaternion.Euler(0, 0, -angle * Mathf.Rad2Deg);
            Plate(tooth, Color.white, false);
        }
        Plate(icon, Color.white, false);
        RectTransform hub = Box("Hub", icon);
        hub.sizeDelta = new Vector2(12, 12);
        Plate(hub, PanelColor, false);
    }

    private void LateUpdate()
    {
        if (Screen.width <= 0 || Screen.height <= 0)
            return;

        Rect safe = Screen.safeArea;
        Vector2 min = new Vector2(safe.xMin / Screen.width, safe.yMin / Screen.height);
        Vector2 max = new Vector2(safe.xMax / Screen.width, safe.yMax / Screen.height);
        gear.anchorMin = gear.anchorMax = max;
        gear.pivot = Vector2.one;
        gear.anchoredPosition = new Vector2(-12, -12);
        gear.sizeDelta = new Vector2(78, 78);

        if (safeRoot != null)
        {
            safeRoot.anchorMin = min;
            safeRoot.anchorMax = max;
        }
    }

    public void Open()
    {
        if (overlay != null)
            return;

        previousTimeScale = Time.timeScale;
        Time.timeScale = 0f;
        overlay = Box("Solo Menu", transform.parent);
        Stretch(overlay);
        Plate(overlay, new Color32(0, 0, 0, 185));
        safeRoot = Box("Safe Area", overlay);

        RectTransform panel = Box("Panel", safeRoot);
        panel.sizeDelta = new Vector2(690, 540);
        Plate(panel, PanelColor);
        Label(panel, "Menu", 34, 196, 48);

        string[] names = { "Ustawienia", "Profil", "Skrzynka", "Powiadomienia", "Aktualizacje" };
        UnityAction[] actions = { Settings, Profile, Inbox, Notifications, Updates };
        for (int i = 0; i < names.Length; i++)
            AddButton(panel, names[i], (i - 2) * 132, 135, 125, actions[i], 18);

        page = Box("Page", panel);
        page.sizeDelta = new Vector2(650, 310);
        page.anchoredPosition = new Vector2(0, -40);
        AddButton(panel, "Wróć do gry", 0, -239, 230, Close);
        Settings();
    }

    private void Close()
    {
        if (overlay == null)
            return;

        overlay.gameObject.SetActive(false);
        Destroy(overlay.gameObject);
        overlay = null;
        safeRoot = null;
        page = null;
        Time.timeScale = previousTimeScale;
    }

    private void OnDisable()
    {
        Close();
    }

    private void ClearPage()
    {
        foreach (Transform child in page)
        {
            child.gameObject.SetActive(false);
            Destroy(child.gameObject);
        }
    }

    private void Settings()
    {
        ClearPage();
        Label(page, "Sterowanie", 28, 83, 45);
        TextMeshProUGUI state = Label(page, LayoutText(), 24, 27, 45);
        if (controls != null)
            AddButton(page, "Zamień joysticki", 0, -38, 290, () =>
            {
                controls.ToggleJoystickLayout();
                state.text = LayoutText();
            });
    }

    private string LayoutText()
    {
        if (controls == null)
            return "Sterowanie niedostępne";

        return controls.JoysticksSwapped ? "Ruch: prawy • Obrót: lewy" : "Ruch: lewy • Obrót: prawy";
    }

    private void Profile()
    {
        ClearPage();
        int avatar = Mathf.Clamp(PlayerPrefs.GetInt(AvatarKey, 0), 0, Avatars.Length - 1);
        RectTransform tile = Box("Avatar", page);
        tile.sizeDelta = new Vector2(58, 58);
        tile.anchoredPosition = new Vector2(-110, 108);
        Image avatarImage = Plate(tile, AvatarColors[avatar], false);
        TextMeshProUGUI initials = Label(tile, Avatars[avatar].Substring(0, 1), 33, 0, 48);
        TextMeshProUGUI badge = Label(page, Avatars[avatar], 26, 108, 48);
        badge.color = AvatarColors[avatar];
        AddButton(page, "Zmień awatar", 0, 52, 225, () =>
        {
            avatar = (avatar + 1) % Avatars.Length;
            PlayerPrefs.SetInt(AvatarKey, avatar);
            PlayerPrefs.Save();
            avatarImage.color = AvatarColors[avatar];
            initials.text = Avatars[avatar].Substring(0, 1);
            badge.text = Avatars[avatar];
            badge.color = AvatarColors[avatar];
        });

        if (progression != null)
            Label(page, progression.IsMaxLevel
                ? $"Poziom {progression.Level}   Maks. poziom"
                : $"Poziom {progression.Level}   {progression.Experience}/{progression.ExperienceToNextLevel} EXP",
                23, 0, 42);

        if (PlayerPrefs.HasKey(NickKey))
        {
            Label(page, PlayerPrefs.GetString(NickKey), 26, -55, 45);
            return;
        }

        Label(page, "Nick można ustawić raz na tym urządzeniu.", 21, -48, 41);
        RectTransform field = Box("Nick", page);
        field.sizeDelta = new Vector2(300, 48);
        field.anchoredPosition = new Vector2(-95, -103);
        Plate(field, ButtonColor);
        TMP_InputField input = field.gameObject.AddComponent<TMP_InputField>();
        TextMeshProUGUI entry = Label(field, "", 23, 0, 45);
        entry.richText = false;
        input.textViewport = entry.rectTransform;
        input.textComponent = entry;
        input.characterLimit = 20;
        TextMeshProUGUI notice = Label(page, "", 20, -145, 35);
        AddButton(page, "Zapisz nick", 162, -103, 158, () =>
        {
            string nickname = input.text.Trim();
            if (nickname.Length < 3)
            {
                notice.text = "Wpisz co najmniej 3 znaki.";
                return;
            }

            PlayerPrefs.SetString(NickKey, nickname);
            PlayerPrefs.Save();
            Profile();
        });
    }

    private void Inbox()
    {
        ClearPage();
        Label(page, "Brak wiadomości", 26, 35, 54);
    }

    private void Notifications()
    {
        ClearPage();
        Label(page, "Brak powiadomień", 26, 35, 54);
    }

    private void Updates()
    {
        ClearPage();
        Label(page, "Historia prototypu", 28, 90, 48);
        Label(page, "Najnowsze — ustawienia i profil\nPoprzednie — pasek EXP i poziomy\nPierwsze — pasek zdrowia", 24, -5, 135);
    }

    private static RectTransform Box(string name, Transform parent)
    {
        GameObject element = new GameObject(name, typeof(RectTransform));
        element.layer = parent.gameObject.layer;
        RectTransform rect = (RectTransform)element.transform;
        rect.SetParent(parent, false);
        rect.sizeDelta = Vector2.zero;
        return rect;
    }

    private static void Stretch(RectTransform rect)
    {
        rect.anchorMin = Vector2.zero;
        rect.anchorMax = Vector2.one;
        rect.offsetMin = rect.offsetMax = Vector2.zero;
    }

    private static Image Plate(RectTransform rect, Color color, bool raycast = true)
    {
        Image image = rect.gameObject.AddComponent<Image>();
        image.color = color;
        image.raycastTarget = raycast;
        return image;
    }

    private static TextMeshProUGUI Label(RectTransform parent, string text, float size, float y, float height)
    {
        RectTransform rect = Box("Label", parent);
        rect.anchorMin = Vector2.up * 0.5f;
        rect.anchorMax = new Vector2(1f, 0.5f);
        rect.sizeDelta = new Vector2(-12, height);
        rect.anchoredPosition = new Vector2(0, y);
        TextMeshProUGUI label = rect.gameObject.AddComponent<TextMeshProUGUI>();
        label.richText = false;
        label.text = text;
        label.fontSize = size;
        label.alignment = TextAlignmentOptions.Center;
        label.raycastTarget = false;
        return label;
    }

    private static void AddButton(RectTransform parent, string text, float x, float y, float width,
        UnityAction action, float fontSize = 23f)
    {
        RectTransform rect = Box(text, parent);
        rect.sizeDelta = new Vector2(width, 54);
        rect.anchoredPosition = new Vector2(x, y);
        Image image = Plate(rect, ButtonColor);
        Button button = rect.gameObject.AddComponent<Button>();
        button.targetGraphic = image;
        button.onClick.AddListener(action);
        Label(rect, text, fontSize, 0, 48);
    }
}
