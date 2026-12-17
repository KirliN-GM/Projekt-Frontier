using TMPro;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

[RequireComponent(typeof(Canvas))]
[DefaultExecutionOrder(-50)]
public sealed partial class SoloRound : MonoBehaviour
{
    [SerializeField] private EnemySpawner spawner;
    [SerializeField] private PlayerProgression progression;
    [SerializeField, Min(1)] private float durationSeconds = 180f;
    private PlayerHealth health;
    private TextMeshProUGUI lives, drop;
    private int shownLives = -1;
    private bool exhausted;
    private void LimitReached()
    {
        if (finished || InBase) return;
        exhausted = true;
        EndRound();
    }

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
    private static int pendingRound = 1;
    private static bool returnToBase;
    public int RoundNumber { get; private set; }
    public bool InBase { get; private set; }
    private RectTransform basePanel;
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

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    private static void ClearDestination()
    {
        pendingRound = 1;
        returnToBase = true;
    }

    private void Start()
    {
        if (spawner == null || progression == null)
        {
            Debug.LogError("SoloRound needs an enemy spawner and player progression.", this);
            enabled = false;
            return;
        }

        if(returnToBase && gameObject.scene.name!=Hangar)
        {
            SceneManager.LoadScene(Hangar);
            return;
        }
        RoundNumber = pendingRound;
        InBase = returnToBase;
        pendingRound=1;
        returnToBase=false;
        PrepareOperator();
        if (InBase)
        {
            EnterBase();
            return;
        }
        health = spawner.player;
        health.OutOfLives += LimitReached;
        var power=health.gameObject.AddComponent<ClassPower>();
        power.Init(progression.Gear.role);
        var skill=Box("Class skill",transform);
        skill.anchorMin=skill.anchorMax=new Vector2(.5f,0);
        skill.anchoredPosition=new Vector2(0,104);
        skill.sizeDelta=new Vector2(288,94);
        var trigger=skill.gameObject.AddComponent<Button>();
        trigger.targetGraphic=Plate(skill,new Color32(14,86,99,245),true);
        trigger.onClick.AddListener(power.Activate);
        power.Bind(trigger,Label(skill,"",23,14,34),Label(skill,"",20,-19,30));
        spawner.maxEnemies += Mathf.Min(RoundNumber - 1, 7);
        remaining = Mathf.Max(1f, durationSeconds);
        timerPanel = Box("Round Timer", transform);
        timerPanel.sizeDelta = new Vector2(298, 114);
        Plate(timerPanel, new Color32(15, 24, 33, 235), false);
        timer = Label(timerPanel, "", 30, 34, 36);
        counters = Label(timerPanel, "", 18, 5, 25);
        lives = Label(timerPanel, "", 17, -19, 23);
        drop = Label(timerPanel, "", 16, -41, 22);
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
        if (InBase || finished || Time.timeScale <= 0f)
            return;

        remaining = Mathf.Max(0f, remaining - Time.deltaTime);
        RefreshTimer();
        if (remaining <= 0f)
            EndRound();
    }

    private void LateUpdate()
    {
        if (InBase) { UpdateLobby(); return; }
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
        if (defeated == displayedDefeats && experience == displayedExperience && english == displayedEnglish && shownLives == health.RespawnsLeft)
            return;

        shownLives = health.RespawnsLeft;
        lives.text = T("Odrodzenia", "Respawns") + $"  {shownLives}/3";
        int last = progression.LastDrop;
        if (last >= 0)
        {
            drop.text = $"+1 {BaseStock.Name(last)}  ·  {(Grade)last}";
            drop.color = BaseStock.Colors[last];
        }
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
        timer.text = $"R{RoundNumber}   {seconds / 60:00}:{seconds % 60:00}";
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

    private int RoundReward => progression.DropCount;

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
            AddAction(left, T("Ponów", "Retry"), -135, -120, 250, RestartRound);
            AddAction(left, T("Wróć do bazy", "Exit to Base"), 135, -120, 250, ExitToBase);
            return;
        }

        progression.CompleteRound();
        var content = ShowSummary(exhausted ? T("Brak odrodzeń", "Out of respawns") : T($"Runda {RoundNumber} ukończona", $"Round {RoundNumber} complete"),
            T($"Materiały łącznie: {progression.Materials}", $"Total materials: {progression.Materials}"), true);
        AddAction(content, T("Następna runda", "Next Round"), 0, -103, 460, NextRound, true);
        AddAction(content, T("Ponów", "Retry"), -120, -161, 220, RestartRound);
        AddAction(content, T("Wróć do bazy", "Exit to Base"), 120, -161, 220, ExitToBase);
        StartCoroutine(Reveal(content,progression.Chest));
    }

    private System.Collections.IEnumerator Reveal(RectTransform content,RoundChest chest)
    {
        var cover=Box("Chest opening",content);
        RewardSound.Play(cover.gameObject);
        cover.sizeDelta=content.sizeDelta;
        Plate(cover,new Color32(16,29,43,255),true);
        Color accent=BaseStock.Colors[(int)chest.grade];
        Label(cover,T("SKRZYNKA","CHEST")+"   /   "+chest.grade,28,193,44).color=accent;
        var light=Box("Light",cover);
        light.sizeDelta=new Vector2(382,230);
        light.anchoredPosition=new Vector2(-168,49);
        light.gameObject.AddComponent<CanvasRenderer>();
        var glow=light.gameObject.AddComponent<ChestGlow>();
        glow.raycastTarget=false;
        var box=Box("Opening portrait",cover);
        box.sizeDelta=new Vector2(203,182);
        box.anchoredPosition=new Vector2(-168,0);
        var art=box.gameObject.AddComponent<ChestPortrait>();
        art.Show(chest.grade);
        string[] lines={
            chest.weapon.id,chest.module.id,chest.ArmorName+"  +1",
            T("Kredyty","Credits")+"  +"+chest.credits,"Premium  +"+chest.premium
        };
        int count=chest.premium>0?5:4;
        var rows=new CanvasGroup[count];
        for(int i=0;i<count;i++)
        {
            var row=Box("Reward "+i,cover);
            row.sizeDelta=new Vector2(325,45);
            row.anchoredPosition=new Vector2(155,(count-1-2*i)*27);
            Plate(row,new Color32(27,48,67,255),false);
            var label=Label(row,lines[i],21,0,38);
            label.enableAutoSizing=true; label.fontSizeMin=12; label.fontSizeMax=21;
            if(i==2)
            {
                var icon=Box("Armor reward",row);
                icon.sizeDelta=new Vector2(43,43);
                icon.anchoredPosition=new Vector2(-137,0);
                PilotArt.Draw(icon,24+chest.armorType*6+(int)chest.grade);
                label.rectTransform.offsetMin+=new Vector2(48,0);
            }
            label.color=i<3?accent:Color.white;
            rows[i]=row.gameObject.AddComponent<CanvasGroup>();
        }
        AddAction(cover,T("Pomiń","Skip"),0,-180,215,()=>Destroy(cover.gameObject));
        for(float t=0;cover && t<1.46f+count*.31f;t+=Time.unscaledDeltaTime)
        {
            float lift=Mathf.SmoothStep(0,1,(t-.24f)/.5f);
            art.Open(lift);
            box.localScale=Vector3.one*(.77f+.23f*Mathf.SmoothStep(0,1,t/.24f));
            light.localScale=Vector3.one*lift*(1+.18f*Mathf.Sin(3.2f*t));
            glow.color=accent;
            for(int i=0;i<count;i++)
            {
                float f=Mathf.SmoothStep(0,1,(t-.62f-i*.31f)/.24f);
                rows[i].alpha=f;
                rows[i].transform.localScale=Vector3.one*(.87f+.13f*f);
            }
            yield return null;
        }
        if(cover) Destroy(cover.gameObject);
    }

    private void EnterBase()
    {
        spawner.enabled = false;
        var player = spawner.player;
        player.transform.SetPositionAndRotation(new Vector3(0, 1 + CommandBridge.Rise, 27), Quaternion.identity);
        player.enabled = false;
        // Movement is disabled in the lobby, so the carry pose can still initialize.
        var fireButton = GameObject.Find("Button_Fire");
        if (fireButton) fireButton.SetActive(false);

        BuildLobby();
    }

    private void NextRound() => Travel(RoundNumber + 1, false);
    private void ExitToBase() => Travel(RoundNumber + (progression.Chest != null ? 1 : 0), true);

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
        content.sizeDelta = receipt ? new Vector2(740, 530) : new Vector2(600, 400);
        float fit = Mathf.Min(panel.rect.width / content.sizeDelta.x, panel.rect.height / content.sizeDelta.y);
        content.localScale = Vector3.one * fit;
        if (receipt)
        {
            content.anchoredPosition = new Vector2(0,-6*fit);
            var chest = progression.Chest;
            Label(content, title, 30, 179, 38);
            string xp = progression.IsMaxLevel ? "MAX" : $"{progression.Experience}/{progression.ExperienceToNextLevel}";
            Label(content, T($"Poz. {progression.Level}   ·   +{progression.ExperienceEarned} EXP ({xp})   ·   Pokonani {spawner.DefeatedEnemies}",
                $"Lv. {progression.Level}   ·   +{progression.ExperienceEarned} EXP ({xp})   ·   Defeated {spawner.DefeatedEnemies}"),20,143,32);
            for (int i=0;i<6;i++)
            {
                var cell=Box("Material "+i,content);
                cell.sizeDelta=new Vector2(222,28);
                cell.anchoredPosition=new Vector2((i%3-1)*228,108-32*(i/3));
                Plate(cell,new Color32(27,44,61,255),false);
                Label(cell,$"{BaseStock.Name(i)}  +{progression.Drops[i]}",18,0,26).color=BaseStock.Colors[i];
            }
            var rewards=Box("Chest rewards",content);
            rewards.sizeDelta=new Vector2(678,130);
            rewards.anchoredPosition=new Vector2(0,-10);
            Plate(rewards,new Color32(21,38,53,255),false);
            var accent=BaseStock.Colors[(int)chest.grade];
            var stripe=Box("Grade",rewards);
            stripe.sizeDelta=new Vector2(4,130);
            stripe.anchoredPosition=new Vector2(-337,0);
            Plate(stripe,accent,false);
            var crate=Box("Chest",rewards);
            crate.sizeDelta=new Vector2(142,114);
            crate.anchoredPosition=new Vector2(-250,0);
            crate.gameObject.AddComponent<ChestPortrait>().Show(chest.grade);
            var detail=Box("Contents",rewards);
            detail.sizeDelta=new Vector2(500,126);
            detail.anchoredPosition=new Vector2(80,0);
            Label(detail,T("Skrzynka","Chest")+"  •  "+chest.grade,24,44,30).color=accent;
            var items=Label(detail,$"{chest.weapon.id}   +   {chest.module.id}   +   "+chest.ArmorName,20,12,30);
            items.enableAutoSizing=true;
            items.fontSizeMin=14;
            items.fontSizeMax=20;
            Label(detail,T($"Kredyty +{chest.credits}     •     Premium +{chest.premium}",
                $"Credits +{chest.credits}     •     Premium +{chest.premium}"),19,-18,28);
            Label(detail,reward,16,-44,24);
            return content;
        }
        Label(content, title, 36, 147, 50);
        Label(content, timer.text, 24, 96, 38);
        Label(content, T($"Pokonani: {spawner.DefeatedEnemies}  ·  Poziom: {progression.Level}", $"Defeated: {spawner.DefeatedEnemies}  ·  Level: {progression.Level}"), 24, 55, 38);
        Label(content, T($"Zdobyte EXP: {progression.ExperienceEarned}", $"EXP earned: {progression.ExperienceEarned}"),24,14,38);
        Label(content, reward, 21, -45, 50);
        return content;
    }

    private void RestartRound() => Travel(RoundNumber, false);

    private void Travel(int number, bool toBase)
    {
        if (restartRequested)
            return;

        restartRequested = true;
        pendingRound = number;
        returnToBase = toBase;
        ReleasePause();
        SceneManager.LoadScene(toBase ? "Mapa_2_Hangar" : InBase ? mission : gameObject.scene.name);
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


    private void OnDestroy()
    {
        if (health) health.OutOfLives -= LimitReached;
        ReleasePause();
    }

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
