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
        if (timerPanel == null || Screen.height <= 0)
            return;

        float safeTop = Screen.safeArea.yMax / Screen.height;
        timerPanel.anchorMin = timerPanel.anchorMax = new Vector2(0.5f, safeTop);
        timerPanel.pivot = new Vector2(0.5f, 1f);
        timerPanel.anchoredPosition = new Vector2(0f, -20f);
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

    private void EndRound()
    {
        finished = true;
        previousTimeScale = Time.timeScale;
        Time.timeScale = 0f;
        ownsPause = true;

        int defeated = spawner.DefeatedEnemies;
        int reward = defeated * materialsPerDefeat;
        progression.AddMaterials(reward);

        RefreshCounters();
        RectTransform backdrop = Box("Round Results", transform);
        backdrop.anchorMin = Vector2.zero;
        backdrop.anchorMax = Vector2.one;
        backdrop.offsetMin = backdrop.offsetMax = Vector2.zero;
        Plate(backdrop, new Color32(0, 0, 0, 190), true);

        RectTransform safe = Box("Safe Area", backdrop);
        Rect safeArea = Screen.safeArea;
        safe.anchorMin = new Vector2(safeArea.xMin / Screen.width, safeArea.yMin / Screen.height);
        safe.anchorMax = new Vector2(safeArea.xMax / Screen.width, safeArea.yMax / Screen.height);
        safe.offsetMin = safe.offsetMax = Vector2.zero;

        RectTransform panel = Box("Results Panel", safe);
        panel.anchorMin = new Vector2(0.12f, 0.15f);
        panel.anchorMax = new Vector2(0.88f, 0.85f);
        panel.offsetMin = panel.offsetMax = Vector2.zero;
        Plate(panel, new Color32(16, 29, 43, 255), false);

        RectTransform content = Box("Results Content", panel);
        content.sizeDelta = new Vector2(600, 350);
        float fit = Mathf.Min(panel.rect.width / 600f, panel.rect.height / 350f);
        content.localScale = Vector3.one * fit;
        Label(content, T("Czas minął", "Time is up"), 37, 117, 56);
        Label(content, T($"Pokonani: {defeated}", $"Defeated: {defeated}"), 25, 50, 42);
        Label(content, T($"Zdobyte EXP: {progression.ExperienceEarned}", $"EXP earned: {progression.ExperienceEarned}"), 25, 5, 42);
        Label(content, T($"Nagroda: {reward} · Materiały łącznie: {progression.Materials}",
            $"Reward: {reward} · Total materials: {progression.Materials}"), 25, -40, 42);

        RectTransform action = Box("Play Again", content);
        action.sizeDelta = new Vector2(260, 55);
        action.anchoredPosition = new Vector2(0, -117);
        Button button = action.gameObject.AddComponent<Button>();
        button.targetGraphic = Plate(action, new Color32(44, 71, 94, 255), true);
        button.onClick.AddListener(() =>
        {
            button.interactable = false;
            progression.KeepForRoundRestart();
            ReleasePause();
            SceneManager.LoadScene(SceneUtility.GetBuildIndexByScenePath(ArenaPath));
        });
        Label(action, T("Zagraj ponownie", "Play again"), 25, 0, 48);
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
