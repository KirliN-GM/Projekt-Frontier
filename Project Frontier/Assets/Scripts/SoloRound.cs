using TMPro;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

[RequireComponent(typeof(Canvas))]
[DefaultExecutionOrder(-50)]
public sealed class SoloRound : MonoBehaviour
{
    [SerializeField] private EnemySpawner spawner;
    [SerializeField] private PlayerProgression progression;
    [SerializeField, Min(1)] private float durationSeconds = 180f;
    [SerializeField, Min(0)] private int materialsPerDefeat = 1;

    private const string ArenaPath = "Assets/Scenes/Mapa_1.unity";
    private TextMeshProUGUI timer;
    private TextMeshProUGUI counters;
    private int displayedDefeats = -1;
    private long displayedExperience = -1;
    private bool displayedEnglish;
    private RectTransform timerPanel;
    private RectTransform pauseButton;
    private RectTransform summaryBackdrop;
    private bool restartRequested;
    private float remaining;
    private float previousTimeScale;
    private bool finished;
    private bool ownsPause;
    private int displayedSeconds = -1;

#if UNITY_EDITOR
    // Starting Play from an already-open scene can use its in-memory copy.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    private static void AttachToOpenArena()
    {
        Scene scene = SceneManager.GetActiveScene();
        if (scene.path != ArenaPath && scene.name != "Mapa_1")
            return;

        PlayerHealthHud hud = FindFirstObjectByType<PlayerHealthHud>();
        EnemySpawner arenaSpawner = FindFirstObjectByType<EnemySpawner>();
        if (hud == null || hud.gameObject.scene != scene || hud.GetComponent<SoloRound>() != null ||
            arenaSpawner == null || arenaSpawner.gameObject.scene != scene || arenaSpawner.player == null ||
            !arenaSpawner.player.TryGetComponent(out PlayerProgression arenaProgression))
            return;

        SoloRound round = hud.gameObject.AddComponent<SoloRound>();
        round.spawner = arenaSpawner;
        round.progression = arenaProgression;
    }
#endif

    private void Start()
    {
        if (spawner == null || progression == null)
        {
            Debug.LogError("SoloRound needs an enemy spawner and player progression.", this);
            enabled = false;
            return;
        }

        remaining = Mathf.Max(1f, durationSeconds);
        timerPanel = Box("Round Timer", transform);
        timerPanel.sizeDelta = new Vector2(258, 82);
        Plate(timerPanel, new Color32(15, 24, 33, 235), false);
        timer = Label(timerPanel, "", 32, 17, 44);
        counters = Label(timerPanel, "", 19, -21, 33);
        RefreshCounters();
        RefreshTimer();

        pauseButton = Box("Pause Round", transform);
        pauseButton.sizeDelta = new Vector2(78, 78);
        pauseButton.pivot = Vector2.one;
        Button pause = pauseButton.gameObject.AddComponent<Button>();
        pause.targetGraphic = Plate(pauseButton, new Color32(15, 24, 33, 235), true);
        pause.onClick.AddListener(PauseRound);
        for (int i = -1; i <= 1; i += 2)
        {
            RectTransform bar = Box("Pause Bar", pauseButton);
            bar.sizeDelta = new Vector2(9, 29);
            bar.anchoredPosition = new Vector2(i * 9, 0);
            Plate(bar, Color.white, false);
        }

    }

    private void Update()
    {
        if (finished || Time.timeScale <= 0f)
            return;

        remaining = Mathf.Max(0f, remaining - Time.deltaTime);
        RefreshTimer();
        if (remaining <= 0f)
            EndRound();
    }

    private void LateUpdate()
    {
        if (timerPanel == null || Screen.height <= 0 || Screen.width <= 0)
            return;

        float safeTop = Screen.safeArea.yMax / Screen.height;
        timerPanel.anchorMin = timerPanel.anchorMax = new Vector2(0.5f, safeTop);
        timerPanel.pivot = new Vector2(0.5f, 1f);
        timerPanel.anchoredPosition = new Vector2(0f, -20f);
        Vector2 topRight = new Vector2(Screen.safeArea.xMax / Screen.width, safeTop);
        pauseButton.anchorMin = pauseButton.anchorMax = topRight;
        pauseButton.anchoredPosition = new Vector2(-102f, -12f);
        RefreshCounters();
    }

    private void RefreshCounters()
    {
        int defeated = spawner.DefeatedEnemies;
        long experience = progression.ExperienceEarned;
        bool english = LocalGameSettings.English;
        if (defeated == displayedDefeats && experience == displayedExperience && english == displayedEnglish)
            return;

        displayedDefeats = defeated;
        displayedExperience = experience;
        displayedEnglish = english;
        counters.text = T($"Pokonani: {defeated}  ·  EXP: {experience}", $"Defeated: {defeated}  ·  EXP: {experience}");
    }

    private void RefreshTimer()
    {
        int seconds = Mathf.CeilToInt(remaining);
        if (seconds == displayedSeconds)
            return;

        displayedSeconds = seconds;
        timer.text = $"{seconds / 60:00}:{seconds % 60:00}";
    }

    private void PauseRound()
    {
        if (finished || ownsPause || Time.timeScale <= 0f)
            return;

        AcquirePause();
        RectTransform content = ShowSummary(T("Pauza rundy", "Round paused"),
            T($"Przewidywana nagroda: {RoundReward} materiałów", $"Pending reward: {RoundReward} materials"));
        AddAction(content, T("Wznów", "Resume"), 0, -112, 220, () =>
        {
            summaryBackdrop.gameObject.SetActive(false);
            Destroy(summaryBackdrop.gameObject);
            summaryBackdrop = null;
            ReleasePause();
        });
        AddAction(content, T("Opuść rundę", "Leave round"), -125, -166, 230, () => EndRound(true));
        AddAction(content, T("Zresetuj", "Reset"), 125, -166, 230, RestartRound);
    }

    private int RoundReward => spawner.DefeatedEnemies * materialsPerDefeat;

    private void AcquirePause()
    {
        if (ownsPause)
            return;

        previousTimeScale = Time.timeScale;
        Time.timeScale = 0f;
        ownsPause = true;
    }

    private void EndRound(bool leftEarly = false)
    {
        if (finished)
            return;

        finished = true;
        AcquirePause();
        pauseButton.gameObject.SetActive(false);
        if (leftEarly)
        {
            var left = ShowSummary(T("Runda opuszczona", "Round left"),
                T("Postęp rundy przepada", "Round progress discarded"));
            AddAction(left, T("Zagraj ponownie", "Play again"), 0, -119, 260, RestartRound);
            return;
        }

        // Bank the rewards before presenting either choice, even if the app closes.
        progression.CompleteRound(RoundReward);
        var content = ShowSummary(T("Czas minął", "Time is up"),
            T($"Materiały za rundę: +{RoundReward}", $"Round materials: +{RoundReward}"));
        AddAction(content, T("Zakończ i odbierz", "Finish & collect"), 0, -104, 330, ShowReceipt, true);
        AddAction(content, T("Zagraj ponownie", "Play again"), 0, -162, 330, RestartRound);
    }

    private bool receiptShown;

    private void ShowReceipt()
    {
        if (receiptShown || restartRequested) return;
        receiptShown = true;
        var content = ShowSummary(T("Nagrody odebrane", "Rewards collected"),
            T($"Materiały łącznie: {progression.Materials}", $"Total materials: {progression.Materials}"), true);
        AddAction(content, T("Nowa runda", "New round"), -132, -123, 250, RestartRound);
        AddAction(content, T("Wyjdź z gry", "Exit game"), 132, -123, 250, ExitGame);
    }

    private static void ExitGame()
    {
#if UNITY_EDITOR
        UnityEditor.EditorApplication.isPlaying = false;
#else
        Application.Quit();
#endif
    }

    private RectTransform ShowSummary(string title, string reward, bool receipt = false)
    {
        if (summaryBackdrop != null)
        {
            summaryBackdrop.gameObject.SetActive(false);
            Destroy(summaryBackdrop.gameObject);
        }

        RefreshCounters();
        summaryBackdrop = Box("Round Summary", transform);
        summaryBackdrop.anchorMin = Vector2.zero;
        summaryBackdrop.anchorMax = Vector2.one;
        summaryBackdrop.offsetMin = summaryBackdrop.offsetMax = Vector2.zero;
        Plate(summaryBackdrop, new Color32(0, 0, 0, 190), true);

        RectTransform safe = Box("Safe Area", summaryBackdrop);
        Rect safeArea = Screen.safeArea;
        safe.anchorMin = new Vector2(safeArea.xMin / Screen.width, safeArea.yMin / Screen.height);
        safe.anchorMax = new Vector2(safeArea.xMax / Screen.width, safeArea.yMax / Screen.height);
        safe.offsetMin = safe.offsetMax = Vector2.zero;

        RectTransform panel = Box("Summary Panel", safe);
        panel.anchorMin = new Vector2(0.10f, 0.10f);
        panel.anchorMax = new Vector2(0.90f, 0.90f);
        panel.offsetMin = panel.offsetMax = Vector2.zero;
        Plate(panel, new Color32(16, 29, 43, 255), false);

        RectTransform content = Box("Summary Content", panel);
        content.sizeDelta = new Vector2(600, 400);
        float fit = Mathf.Min(panel.rect.width / 600f, panel.rect.height / 400f);
        content.localScale = Vector3.one * fit;
        Label(content, title, 36, 147, 50);
        if (receipt)
        {
            Label(content, $"+{progression.ExperienceEarned} EXP   ·   +{RoundReward} " +
                T("materiałów", "materials"), 25, 92, 40);
            Label(content, T($"Poziom postaci: {progression.Level}", $"Character level: {progression.Level}"), 24, 45, 38);
            Label(content, progression.IsMaxLevel ? T("Maksymalny poziom", "Maximum level") :
                $"EXP: {progression.Experience} / {progression.ExperienceToNextLevel}", 24, 0, 38);
        }
        else
        {
            Label(content, T($"Pozostały czas: {timer.text}", $"Time left: {timer.text}"), 24, 96, 38);
            Label(content, T($"Pokonani: {spawner.DefeatedEnemies}", $"Defeated: {spawner.DefeatedEnemies}"), 24, 55, 38);
            Label(content, T($"Zdobyte EXP: {progression.ExperienceEarned}", $"EXP earned: {progression.ExperienceEarned}"),
                24, 14, 38);
        }
        Label(content, reward, 24, -45, 50);
        return content;
    }

    private void RestartRound()
    {
        if (restartRequested)
            return;

        restartRequested = true;
        SceneManager.LoadScene(gameObject.scene.buildIndex);
    }

    private static void AddAction(RectTransform parent, string text, float x, float y, float width,
        UnityEngine.Events.UnityAction onClick, bool primary = false)
    {
        RectTransform action = Box(text, parent);
        action.sizeDelta = new Vector2(width, 46);
        action.anchoredPosition = new Vector2(x, y);
        Button button = action.gameObject.AddComponent<Button>();
        button.targetGraphic = Plate(action, primary ? new Color32(10, 112, 111, 255) : new Color32(44, 71, 94, 255), true);
        button.onClick.AddListener(onClick);
        Label(action, text, 23, 0, 44);
    }


    private void OnDestroy() => ReleasePause();

    private void ReleasePause()
    {
        if (!ownsPause)
            return;

        Time.timeScale = previousTimeScale;
        ownsPause = false;
    }

    private static string T(string polish, string english) => LocalGameSettings.Text(polish, english);

    private static RectTransform Box(string name, Transform parent)
    {
        var element = new GameObject(name, typeof(RectTransform));
        element.layer = parent.gameObject.layer;
        RectTransform rect = (RectTransform)element.transform;
        rect.SetParent(parent, false);
        rect.sizeDelta = Vector2.zero;
        return rect;
    }

    private static Image Plate(RectTransform rect, Color color, bool raycast)
    {
        Image image = rect.gameObject.AddComponent<Image>();
        image.color = color;
        image.raycastTarget = raycast;
        return image;
    }

    private static TextMeshProUGUI Label(RectTransform parent, string text, float size, float y, float height)
    {
        RectTransform rect = Box("Label", parent);
        rect.anchorMin = new Vector2(0f, 0.5f);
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
}
