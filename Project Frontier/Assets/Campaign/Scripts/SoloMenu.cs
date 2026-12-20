namespace Frontier.Campaign
{
using System.Collections;
using TMPro;
using UnityEngine.Networking;
using UnityEngine;
using UnityEngine.Events;
using UnityEngine.UI;

[RequireComponent(typeof(Button))]
public sealed partial class SoloMenu : MonoBehaviour
{
    [SerializeField] private ControlSettings controls;
    [SerializeField] private PlayerProgression progression;

    [SerializeField] private TextMeshProUGUI fireLabel, dodgeLabel, jumpLabel;

    [SerializeField] private string supportEndpoint;

    private const string NickKey = "Frontier_LocalNick";
    private static readonly Color32 PanelColor = new Color32(16, 29, 43, 255);
    private static readonly Color32 ButtonColor = new Color32(44, 71, 94, 255);

    private RectTransform gear;
    private RectTransform overlay;
    private RectTransform safeRoot;
    private RectTransform page;
    private float previousTimeScale;

    private void Awake()
    {
        LocalGameSettings.ApplyQuality();
        LocalGameSettings.ApplyVolume();
        ApplyLanguage();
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

        if(deckRoot)FitDeck();
        if(safeRoot){safeRoot.anchorMin=min;safeRoot.anchorMax=max;}
    }

    public void Open()
    {
        if (overlay != null)
            return;

        previousTimeScale = Time.timeScale;
        Time.timeScale = 0f;
        overlay = Box("Solo Menu", null);
        var canvas=overlay.gameObject.AddComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=25000;
        overlay.gameObject.AddComponent<GraphicRaycaster>();
        var layout=overlay.gameObject.AddComponent<CanvasScaler>();
        layout.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        layout.referenceResolution=new Vector2(1920,920);
        layout.matchWidthOrHeight=1;
        Stretch(overlay);
        Plate(overlay, new Color32(4,11,20,255));
        safeRoot=Box("Safe Area",overlay);
        Canvas.ForceUpdateCanvases();
        StartDeck();
    }

    private static void ExitGame()
    {
#if UNITY_EDITOR
        UnityEditor.EditorApplication.isPlaying = false;
#else
        Application.Quit();
#endif
    }

    private void Close()
    {
        if (overlay == null)
            return;

        overlay.gameObject.SetActive(false);
        Destroy(overlay.gameObject);
        deckRoot=null;stage=null;art=null;back=null;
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

    private void Support()
    {
        ClearPage();
        string[] topics =
        {
            T("Problem techniczny", "Technical issue"),
            T("Zgłoś gracza", "Report a player"),
            T("Pomysł / sugestia", "Idea / suggestion")
        };
        int selectedTopic = -1;

        RectTransform choices = Box("Topic Choices", page);
        Stretch(choices);
        choices.gameObject.SetActive(false);

        RectTransform form = Box("Report Form", page);
        Stretch(form);
        Button topicButton = AddButton(page, "", 0, 124, 440, () => ToggleTopics(), 22, 46);
        TextMeshProUGUI caption = topicButton.GetComponentInChildren<TextMeshProUGUI>();
        caption.text = T("Wybierz temat  ▼", "Choose a topic  ▼");

        TextMeshProUGUI help = Label(form,
            T("Opisz, co się stało. Zgłaszając gracza, podaj jego nick.",
              "Describe what happened. When reporting a player, include their nickname."), 19, 79, 40);
        help.textWrappingMode = TextWrappingModes.Normal;

        RectTransform field = Box("Description", form);
        field.sizeDelta = new Vector2(560, 104);
        field.anchoredPosition = new Vector2(0, 3);
        Image background = Plate(field, ButtonColor);
        RectTransform viewport = Box("Text Viewport", field);
        Stretch(viewport);
        viewport.offsetMin = new Vector2(10, 7);
        viewport.offsetMax = new Vector2(-10, -7);
        viewport.gameObject.AddComponent<RectMask2D>();

        TextMeshProUGUI entry = Label(viewport, "", 21, 0, 90);
        Stretch(entry.rectTransform);
        entry.alignment = TextAlignmentOptions.TopLeft;
        TextMeshProUGUI placeholder = Label(viewport, T("Opis zgłoszenia", "Report description"), 21, 0, 90);
        Stretch(placeholder.rectTransform);
        placeholder.alignment = TextAlignmentOptions.TopLeft;
        placeholder.color = new Color32(181, 196, 209, 255);

        TMP_InputField input = field.gameObject.AddComponent<TMP_InputField>();
        input.targetGraphic = background;
        input.textViewport = viewport;
        input.textComponent = entry;
        input.placeholder = placeholder;
        input.lineType = TMP_InputField.LineType.MultiLineNewline;
        input.characterLimit = 1000;

        TextMeshProUGUI status = Label(form, "", 18, -132, 40);
        Button send = null;
        send = AddButton(form, T("Wyślij zgłoszenie", "Send report"), 0, -75, 235,
            () => StartCoroutine(SendSupportReport(selectedTopic, input, status, send)), 19, 40);

        for (int i = 0; i < topics.Length; i++)
        {
            int index = i;
            AddButton(choices, topics[i], 0, 67 - i * 50, 440, () =>
            {
                selectedTopic = index;
                caption.text = topics[index] + "  ▼";
                status.text = "";
                ToggleTopics();
            }, 22, 44);
        }

        void ToggleTopics()
        {
            bool expand = !choices.gameObject.activeSelf;
            choices.gameObject.SetActive(expand);
            form.gameObject.SetActive(!expand);
        }
    }


    [System.Serializable]
    private sealed class SupportReport
    {
        public string topic;
        public string description;
        public string version;
    }

    private IEnumerator SendSupportReport(int topic, TMP_InputField input, TextMeshProUGUI status, Button button)
    {
        string description = input.text.Trim();
        if (topic < 0)
        {
            status.text = T("Wybierz temat zgłoszenia.", "Choose a report topic.");
            yield break;
        }

        if (description.Length < 10)
        {
            status.text = T("Wpisz co najmniej 10 znaków opisu.", "Enter at least 10 characters.");
            yield break;
        }

        if (!System.Uri.TryCreate(supportEndpoint, System.UriKind.Absolute, out System.Uri endpoint) ||
            (endpoint.Scheme != "https" && !(Application.isEditor && endpoint.IsLoopback && endpoint.Scheme == "http")))
        {
            status.text = T("Wysyłka nie jest jeszcze skonfigurowana.", "Sending is not configured yet.");
            yield break;
        }

        string[] topicIds = { "technical", "player", "idea" };
        string json = JsonUtility.ToJson(new SupportReport
        {
            topic = topicIds[topic],
            description = description,
            version = Application.version
        });

        using var request = new UnityWebRequest(endpoint, "POST");
        request.uploadHandler = new UploadHandlerRaw(System.Text.Encoding.UTF8.GetBytes(json));
        request.downloadHandler = new DownloadHandlerBuffer();
        request.SetRequestHeader("Content-Type", "application/json");
        request.timeout = 20;
        request.redirectLimit = 0;
        button.interactable = false;
        input.interactable = false;
        status.text = T("Wysyłanie…", "Sending…");
        yield return request.SendWebRequest();

        if (status == null || input == null || button == null)
            yield break;

        button.interactable = true;
        input.interactable = true;
        if (request.result == UnityWebRequest.Result.Success && request.responseCode == 204)
        {
            input.text = "";
            status.text = T("Zgłoszenie wysłane.", "Report sent.");
        }
        else
        {
            status.text = T("Wysyłka nie powiodła się. Spróbuj ponownie.", "Sending failed. Try again.");
        }
    }


    private void Privacy()
    {
        ClearPage();
        Label(page, T("Polityka prywatności", "Privacy policy"), 28, 73, 52);
        Label(page, T("Treść polityki zostanie dodana przed publikacją.",
            "The policy will be added before release."), 24, 0, 100);
    }

    private static string T(string polish, string english) => LocalGameSettings.Text(polish, english);

    private void ApplyLanguage()
    {
        if (fireLabel != null) fireLabel.text = T("Ogień", "Fire");
        if (dodgeLabel != null) dodgeLabel.text = T("Unik", "Dodge");
        if (jumpLabel != null) jumpLabel.text = T("Skok", "Jump");
    }


    private void Profile()
    {
        ClearPage();
        var tile=Box("Avatar",page);
        tile.sizeDelta=Vector2.one*73;
        tile.anchoredPosition=new Vector2(-212,96);
        PilotArt.Draw(tile,PilotArt.Selected);
        var name=Label(page,RoleName(HeavyPilot.Role),29,118,46);
        name.color=Aqua;
        AddButton(page,T("Zmień awatar","Change avatar"),-73,59,199,()=>ChooseFace(PilotArt.Selected/12),21,47);
        if (progression != null)
            Label(page, progression.IsMaxLevel
                ? $"{T("Poziom klasy", "Class level")} {progression.Level}   {T("Maks. poziom", "Max level")}"
                : $"{T("Poziom klasy", "Class level")} {progression.Level}   {progression.Experience}/{progression.ExperienceToNextLevel} EXP",
                23, 0, 42);

        AddButton(page, T("Połączenia kont", "Account connections"), 194, 52, 200, AccountConnections, 19);

        if (PlayerPrefs.HasKey(NickKey))
        {
            Label(page, PlayerPrefs.GetString(NickKey), 26, -55, 45);
            return;
        }

        Label(page, T("Nick można ustawić raz na tym urządzeniu.", "You can set your nickname once on this device."), 21, -48, 41);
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
        AddButton(page, T("Zapisz nick", "Save nickname"), 162, -103, 158, () =>
        {
            string nickname = input.text.Trim();
            if (nickname.Length < 3)
            {
                notice.text = T("Wpisz co najmniej 3 znaki.", "Enter at least 3 characters.");
                return;
            }

            PlayerPrefs.SetString(NickKey, nickname);
            PlayerPrefs.Save();
            Profile();
        });
    }

    void ChooseFace(int sheet)
    {
        ClearPage();
        for(int i=0;i<12;i++)
        {
            int id=sheet*12+i;
            Button face=AddButton(page,"",(i%6-2.5f)*105,91-(i/6)*105,99,()=>{
                PlayerPrefs.SetInt(PilotArt.Key,id);
                PlayerPrefs.Save();
                Account(0);
            },12,99);
            face.name="Avatar."+id;
            face.targetGraphic.color=id==PilotArt.Selected?Aqua:ButtonColor;
            var inner=Box("Portrait",face.transform);
            inner.sizeDelta=Vector2.one*91;
            PilotArt.Draw(inner,id);
        }
        AddButton(page,T("Wróć","Back"),-208,-115,167,Profile,19,45);
        Label(page,$"{sheet+1} / 2",20,-115,40);
        AddButton(page,sheet==0?T("Dalej","Next"):T("Poprzednie","Previous"),208,-115,181,()=>ChooseFace(1-sheet),19,45);
    }

    private void AccountConnections()
    {
        ClearPage();
        Label(page, T("Połączenia kont", "Account connections"), 28, 118, 42);
        TextMeshProUGUI message = Label(page, "", 20, -74, 44);
        AddProvider("Google", "G", new Color32(255, 255, 255, 255),
            new Color32(66, 133, 244, 255), 60, message);
        AddProvider("Facebook", "f", new Color32(24, 119, 242, 255), Color.white, -4, message);
        AddButton(page, T("Wróć do profilu", "Back to profile"), 0, -128, 230, Profile, 20, 42);
    }

    private void AddProvider(string provider, string glyph, Color background, Color foreground,
        float y, TextMeshProUGUI message)
    {
        Button button = AddButton(page, provider, 0, y, 480, () =>
        {
            message.text = T("Łączenie kont będzie dostępne w wersji online.",
                "Account linking will be available in the online version.");
        }, 22);
        RectTransform row = (RectTransform)button.transform;
        var providerLabel = row.GetComponentInChildren<TextMeshProUGUI>();
        providerLabel.alignment = TextAlignmentOptions.MidlineLeft;
        providerLabel.margin = new Vector4(64, 0, 0, 0);

        RectTransform icon = Box(provider + " Icon", row);
        icon.sizeDelta = new Vector2(36, 36);
        icon.anchoredPosition = new Vector2(-210, 0);
        Plate(icon, background, false);
        Label(icon, glyph, 25, 0, 36).color = foreground;

        RectTransform status = Box("Connection Status", row);
        status.sizeDelta = new Vector2(165, 42);
        status.anchoredPosition = new Vector2(143, 0);
        Label(status, T("Niepołączone", "Not connected"), 18, 0, 42).color =
            new Color32(191, 208, 225, 255);
    }


    private void Inbox()
    {
        ClearPage();
        Label(page, T("Skrzynka odbiorcza", "Inbox"), 28, 126, 46);
        int visible = 0;
        foreach (InboxMessage message in GetPreviewMessages())
        {
            if (PlayerPrefs.GetInt(InboxDeleteKey(message), 0) != 0)
                continue;

            float y = 62 - visible * 79;
            string metadata = $"{message.Sender}  •  {FormatInboxDate(message)}";
            TextMeshProUGUI metadataLabel = Label(page, metadata, 19, y + 23, 28);
            if (PlayerPrefs.GetInt(InboxReadKey(message), 0) == 0)
            {
                metadataLabel.text = T("NOWA", "NEW") + "  •  " + metadata;
                metadataLabel.color = new Color32(123, 212, 255, 255);
            }
            AddButton(page, InboxSubject(message), 0, y - 10, 530,
                () => OpenMessage(message), 21, 40);
            visible++;
        }

        if (visible == 0)
            Label(page, T("Brak wiadomości", "No messages"), 26, 35, 54);
    }

    private void OpenMessage(InboxMessage message)
    {
        if (PlayerPrefs.GetInt(InboxReadKey(message), 0) == 0)
        {
            PlayerPrefs.SetInt(InboxReadKey(message), 1);
            PlayerPrefs.Save();
        }

        ClearPage();
        Label(page, InboxSubject(message), 25, 121, 42);
        Label(page, $"{message.Sender}  •  {FormatInboxDate(message)}", 19, 83, 34);
        Label(page, message.Body, 22, 6, 116).textWrappingMode = TextWrappingModes.Normal;
        AddButton(page, T("Wróć do skrzynki", "Back to inbox"), -128, -120, 236, Inbox, 20, 42);
        AddButton(page, T("Usuń wiadomość", "Delete message"), 128, -120, 236,
            () => ConfirmDeleteMessage(message), 20, 42);
    }

    private void ConfirmDeleteMessage(InboxMessage message)
    {
        ClearPage();
        Label(page, T("Usunąć wiadomość?", "Delete this message?"), 28, 69, 48);
        Label(page, InboxSubject(message), 22, 13, 46);
        AddButton(page, T("Anuluj", "Cancel"), -100, -61, 175, () => OpenMessage(message), 22, 44);
        AddButton(page, T("Usuń", "Delete"), 100, -61, 175, () =>
        {
            PlayerPrefs.SetInt(InboxDeleteKey(message), 1);
            PlayerPrefs.Save();
            Inbox();
        }, 22, 44);
    }

    private static InboxMessage[] GetPreviewMessages()
    {
        string sender = T("Zespół Project Frontier", "Project Frontier Team");
        return new[]
        {
            new InboxMessage("prototype-welcome", sender, new System.DateTime(2026, 12, 11),
                T("Witaj w Project Frontier", "Welcome to Project Frontier"),
                T("Dziękujemy za testowanie prototypu. To przykładowa wiadomość w lokalnej skrzynce.",
                    "Thanks for testing the prototype. This is a sample message in the local inbox.")),
            new InboxMessage("prototype-tip", sender, new System.DateTime(2026, 12, 10), "",
                T("Układ joysticków możesz zmienić w ustawieniach sterowania.",
                    "You can change your joystick layout in the control settings."))
        };
    }

    private static string InboxSubject(InboxMessage message)
    {
        if (!string.IsNullOrWhiteSpace(message.Subject))
            return message.Subject;

        string[] words = message.Body.Split((char[])null, System.StringSplitOptions.RemoveEmptyEntries);
        const int previewWords = 5;
        int count = Mathf.Min(words.Length, previewWords);
        return string.Join(" ", words, 0, count) + (words.Length > count ? "…" : "");
    }

    private static string FormatInboxDate(InboxMessage message)
    {
        string locale = LocalGameSettings.English ? "en-US" : "pl-PL";
        return message.Date.ToString("d", System.Globalization.CultureInfo.GetCultureInfo(locale));
    }

    private static string InboxDeleteKey(InboxMessage message) => "Frontier_InboxDeleted_" + message.Id;

    private static string InboxReadKey(InboxMessage message) => "Frontier_InboxRead_" + message.Id;

    private sealed class InboxMessage
    {
        public readonly string Id;
        public readonly string Sender;
        public readonly System.DateTime Date;
        public readonly string Subject;
        public readonly string Body;

        public InboxMessage(string id, string sender, System.DateTime date, string subject, string body)
        {
            Id = id;
            Sender = sender;
            Date = date;
            Subject = subject;
            Body = body;
        }
    }


    private void Notifications()
    {
        ClearPage();
        Label(page, T("Powiadomienia", "Notifications"), 28, 132, 38);
        int row = 0;
        foreach (GameNotice notice in PreviewNotices())
        {
            string marker = IsNoticeUnread(notice) ? T("NOWE  •  ", "NEW  •  ") : "";
            string date = notice.Date.ToString("yyyy-MM-dd");
            AddButton(page, $"{marker}{notice.Title}  •  {date}", 0, 83 - row * 49, 555,
                () => OpenNotice(notice), 20, 42);
            row++;
        }

        int mailCount = UnreadMailCount();
        if (mailCount > 0)
        {
            AddButton(page, T($"Skrzynka: nowe wiadomości ({mailCount})", $"Inbox: unread messages ({mailCount})"),
                0, 83 - row * 49, 555, Inbox, 20, 42);
        }
    }

    private void OpenNotice(GameNotice notice)
    {
        if (IsNoticeUnread(notice))
        {
            PlayerPrefs.SetInt("Frontier_NoticeRead_" + notice.Id, 1);
            PlayerPrefs.Save();
        }

        ClearPage();
        Label(page, notice.Title, 27, 105, 48);
        Label(page, notice.Date.ToString("yyyy-MM-dd"), 19, 62, 34);
        Label(page, notice.Description, 22, -9, 108).textWrappingMode = TextWrappingModes.Normal;
        AddButton(page, T("Wróć do powiadomień", "Back to notifications"), 0, -117, 280, Notifications, 20, 43);
    }

    private static int UnreadMailCount()
    {
        int count = 0;
        foreach (InboxMessage message in GetPreviewMessages())
        {
            if (PlayerPrefs.GetInt(InboxReadKey(message), 0) == 0 &&
                PlayerPrefs.GetInt(InboxDeleteKey(message), 0) == 0)
                count++;
        }

        return count;
    }

    private static bool IsNoticeUnread(GameNotice notice) =>
        PlayerPrefs.GetInt("Frontier_NoticeRead_" + notice.Id, 0) == 0;

    private static GameNotice[] PreviewNotices() => new[]
    {
        new GameNotice("preview-event", new System.DateTime(2026, 12, 12),
            T("Wydarzenie • Trening w hangarze", "Event • Hangar training"),
            T("Przykładowe ogłoszenie o wydarzeniu. Wypróbuj walkę, unik i zdobywanie doświadczenia.",
              "Sample event announcement. Try combat, dodging, and earning experience.")),
        new GameNotice("preview-promotion", new System.DateTime(2026, 12, 11),
            T("Promocja • Zestaw zwiadowcy", "Promotion • Scout pack"),
            T("Przykładowa promocja. Zakupy i nagrody nie są dostępne w prototypie.",
              "Sample promotion. Purchases and rewards are unavailable in the prototype.")),
        new GameNotice("preview-update", new System.DateTime(2026, 12, 10),
            T("Aktualizacja • Skrzynka gracza", "Update • Player inbox"),
            T("Przykładowa aktualizacja. Skrzynka obsługuje podgląd i usuwanie wiadomości.",
              "Sample update. The inbox supports previewing and deleting messages."))
    };

    private sealed class GameNotice
    {
        public readonly string Id;
        public readonly System.DateTime Date;
        public readonly string Title;
        public readonly string Description;

        public GameNotice(string id, System.DateTime date, string title, string description)
        {
            Id = id;
            Date = date;
            Title = title;
            Description = description;
        }
    }


    private void Updates()
    {
        ShowUpdates(0);
    }

    private void ShowUpdates(int currentPage)
    {
        ClearPage();
        Label(page, T("Historia aktualizacji", "Update history"), 28, 132, 40);
        var releases = new[]
        {
            (Date: new System.DateTime(2026, 12, 11, 13, 30, 0), Title: T("Powiadomienia i skalowalne menu", "Notifications and responsive menu"), Art: 0),
            (Date: new System.DateTime(2026, 12, 11, 13, 20, 0), Title: T("Skrzynka gracza", "Player inbox"), Art: 1),
            (Date: new System.DateTime(2026, 12, 11, 11, 41, 0), Title: T("Ustawienia i prywatność", "Settings and privacy"), Art: 2),
            (Date: new System.DateTime(2026, 12, 11, 11, 30, 0), Title: T("Progresja postaci i nagrody EXP", "Character progression and EXP rewards"), Art: 3),
            (Date: new System.DateTime(2026, 12, 10, 15, 26, 0), Title: T("Pasek zdrowia gracza", "Player health bar"), Art: 4)
        };
        System.Array.Sort(releases, (left, right) => right.Date.CompareTo(left.Date));

        const int pageSize = 3;
        int lastPage = (releases.Length - 1) / pageSize;
        for (int i = 0; i < pageSize && currentPage * pageSize + i < releases.Length; i++)
        {
            var release = releases[currentPage * pageSize + i];
            RectTransform card = Box("Update Card", page);
            card.sizeDelta = new Vector2(560, 63);
            card.anchoredPosition = new Vector2(0, 77 - i * 70);
            Plate(card, ButtonColor, false);
            DrawUpdateArt(card, release.Art);

            RectTransform copy = Box("Update Text", card);
            copy.sizeDelta = new Vector2(445, 63);
            copy.anchoredPosition = new Vector2(47, 0);
            Label(copy, release.Date.ToString("yyyy-MM-dd"), 15, 14, 23).alignment = TextAlignmentOptions.MidlineLeft;
            Label(copy, release.Title, 20, -12, 29).alignment = TextAlignmentOptions.MidlineLeft;
        }

        Label(page, $"{currentPage + 1} / {lastPage + 1}", 18, -132, 33);
        if (currentPage > 0)
            AddButton(page, T("Nowsze", "Newer"), -120, -132, 145, () => ShowUpdates(currentPage - 1), 18, 37);
        if (currentPage < lastPage)
            AddButton(page, T("Starsze", "Older"), 120, -132, 145, () => ShowUpdates(currentPage + 1), 18, 37);
    }

    private static void DrawUpdateArt(RectTransform card, int art)
    {
        RectTransform tile = Box("Update Illustration", card);
        tile.sizeDelta = new Vector2(86, 51);
        tile.anchoredPosition = new Vector2(-226, 0);
        Plate(tile, PanelColor, false);

        Color accent;
        switch (art)
        {
            case 0:
                accent = new Color32(123, 212, 255, 255);
                ArtShape(tile, -7, 0, 40, 20, 0, accent);
                ArtShape(tile, 15, 9, 12, 12, 0, Color.white);
                break;
            case 1:
                accent = new Color32(115, 228, 187, 255);
                ArtShape(tile, 0, 0, 53, 30, 0, accent);
                ArtShape(tile, -11, 5, 24, 3, -28, PanelColor);
                ArtShape(tile, 11, 5, 24, 3, 28, PanelColor);
                break;
            case 2:
                accent = new Color32(185, 163, 246, 255);
                for (int i = -1; i <= 1; i++)
                {
                    ArtShape(tile, 0, i * 11, 52, 2, 0, accent);
                    ArtShape(tile, i * 14, i * 11, 7, 8, 0, accent);
                }
                break;
            case 3:
                accent = new Color32(255, 198, 104, 255);
                for (int i = 0; i < 3; i++)
                    ArtShape(tile, (i - 1) * 15, i * 4 - 9, 10, 10 + i * 8, 0, accent);
                break;
            default:
                accent = new Color32(110, 231, 153, 255);
                ArtShape(tile, 0, 0, 51, 13, 0, accent);
                ArtShape(tile, 0, 0, 13, 34, 0, accent);
                break;
        }
    }

    private static void ArtShape(RectTransform parent, float x, float y, float width, float height, float angle, Color color)
    {
        RectTransform shape = Box("Shape", parent);
        shape.anchoredPosition = new Vector2(x, y);
        shape.sizeDelta = new Vector2(width, height);
        shape.localRotation = Quaternion.Euler(0, 0, angle);
        Plate(shape, color, false);
    }


    private static RectTransform Box(string name, Transform parent)
    {
        GameObject element = new GameObject(name, typeof(RectTransform));
        element.layer = parent ? parent.gameObject.layer : LayerMask.NameToLayer("UI");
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

    private static Button AddButton(RectTransform parent, string text, float x, float y, float width,
        UnityAction action, float fontSize = 23f, float height = 54f)
    {
        RectTransform rect = Box(text, parent);
        rect.sizeDelta = new Vector2(width, height);
        rect.anchoredPosition = new Vector2(x, y);
        Image image = Plate(rect, ButtonColor);
        Button button = rect.gameObject.AddComponent<Button>();
        button.targetGraphic = image;
        button.onClick.AddListener(action);
        var caption=Label(rect,text,fontSize,0,height);
        caption.enableAutoSizing=true;
        caption.fontSizeMax=fontSize;
        caption.fontSizeMin=fontSize*.66f;
        return button;
    }
}
}
