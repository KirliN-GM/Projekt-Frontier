namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

// The mission follows the existing safe-area container. Only buttons accept touches.
[DefaultExecutionOrder(110)]
public sealed partial class MissionHud : MonoBehaviour
{
    int Rooms => MissionTravel.Map>=3 ? ColonyPath.Count : 5;
    const float Width = 444;
    static readonly string[] Polish = { "Hangar", "Sortownia", "Laboratorium", "Rdzeń reaktora", "Sterownia" };
    static readonly string[] English = { "Dock", "Cargo bay", "Laboratory", "Reactor core", "Command bridge" };
    static readonly string[] Basin = { "Wrakowisko", "Wąwóz", "Kolonia", "Kopalnia", "Królowa Szczeliny" };
    static readonly string[] Desert = { "Graveyard", "The canyon", "Colony", "Open pit", "Rift Queen" };
    static readonly Color32 Ink = new Color32(11, 23, 35, 235);
    static readonly Color32 Track = new Color32(58, 77, 94, 255);
    static readonly Color32 Mint = new Color32(103, 241, 220, 255);
    static readonly Color32 Ice = new Color32(220, 236, 248, 255);
    static readonly Color32 Coral = new Color32(255, 129, 106, 255);
    readonly Image[] route = new Image[12];

    RectTransform safe, panel, bossTrack, bossFill, victory;
    TextMeshProUGUI stage, title, counter, objective, phaseLabel, percentage;
    TextMeshProUGUI winTitle, winDetail, replayText;
    Button replay;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
    Image testSwitch, testBadge;
    TextMeshProUGUI testState;
#endif
    PlayerHealth player;
    Vector2 layoutSize;
    bool lastEnglish, lastOpen, lastBoss, finished, restarting;
    int lastRoom = -1, lastDefeated, lastRequired;
    float lastLife;
    EnemyAttack duelAttack;
    TextMeshProUGUI duelHint;

    public void Show(int room, int defeated, int required, bool exitOpen, EnemyHealth boss, bool won)
    {
        if (!panel && !Build()) return;
        bool english = LocalGameSettings.English;
        if (won || finished)
        {
            if (!finished || english != lastEnglish) Finish();
            lastEnglish = english;
            return;
        }

        room = Mathf.Clamp(room, 1, Rooms);
        bool duel = boss && !boss.IsDead && !exitOpen;
        float life = duel ? Mathf.Clamp01(boss.Integrity) : 0f;
        bool changed = room != lastRoom || lastOpen != exitOpen || lastBoss != duel || english != lastEnglish;
        if (changed)
        {
            basePrompt=null;
            stage.text = $"{room}/{Rooms}";
            title.text = MissionTravel.Map>=3 ? (duel ? ColonyPath.Boss(room) : ColonyPath.Title(room,english)) : (MissionTravel.Planet ? (english ? Desert : Basin) : (english ? English : Polish))[room - 1];
            for (int i = 0; i < Rooms; i++)
                route[i].color = i < room - 1 || (i == room - 1 && exitOpen) ? Mint :
                    i == room - 1 ? (duel ? Coral : Ice) : Track;

            panel.sizeDelta = new Vector2(Width, duel ? 133 : 92);
            duelAttack = duel ? boss.GetComponent<EnemyAttack>() : null;
            duelHint.gameObject.SetActive(duel);
            bossTrack.gameObject.SetActive(duel);
            phaseLabel.gameObject.SetActive(duel);
            percentage.gameObject.SetActive(duel);
            objective.rectTransform.sizeDelta = new Vector2(duel ? 133 : 412, 32);
            objective.color = duel ? Coral : (exitOpen ? Mint : Ice);
            objective.text = MissionTravel.Map>=3 ? ColonyPath.Goal(room,duel) : MissionTravel.Planet
                ? (duel ? LocalGameSettings.Text("KRÓLOWA","QUEEN") :
                    LocalGameSettings.Text("Idź śladami łazików do szybu","Follow the tracks to the mine"))
                : duel ? "REGENT" : exitOpen
                ? LocalGameSettings.Text("Przejdź do turkusowej bramy", "Go to the cyan gate")
                : LocalGameSettings.Text("Pokonaj wrogów", "Defeat the enemies");
            lastRoom = room;
            lastEnglish = english;
            lastOpen = exitOpen;
            lastBoss = duel;
        }
        if (changed || lastDefeated != defeated || lastRequired != required)
        {
            counter.text = MissionTravel.Planet ? (duel ? "" : $"{required} m") :
                required > 0 ? $"{defeated} / {required}" : "";
            counter.color = exitOpen ? Mint : Ice;
            lastDefeated = defeated;
            lastRequired = required;
        }
        if (duel && duelAttack)
        {
            string instruction = boss.agent ? boss.agent.Hint : duelAttack.DuelHint;
            if (duelHint.text != instruction) duelHint.text = instruction;
            duelHint.color = boss.agent ? (boss.agent.WindingUp ? Coral : boss.agent.Armor>0 ? Ice : Mint)
                : duelAttack.Exposed ? Mint : duelAttack.Charge > 0 ? Coral : Ice;
        }
        if (duel && (changed || lastLife != life))
        {
            lastLife = life;
            int phase = life <= 1f / 3f ? 3 : life <= 2f / 3f ? 2 : 1;
            phaseLabel.text = LocalGameSettings.Text("Faza ", "Phase ") + phase + " / 3";
            percentage.text = Mathf.CeilToInt(life * 100) + "%";
            bossFill.GetComponent<UnityEngine.UI.Image>().color=boss.agent && boss.agent.Armor>0?Ice:Coral;
            bossFill.anchorMax = new Vector2(life, 1);
        }
    }

    // The top centre describes the sector, while the two active actions and
    // their progress stay with the health display, including during duels.
    string basePrompt;
    int promptFrame;
    void Redirect(string line)
    {
        if(!objective || lastBoss || finished)return;
        basePrompt??=objective.text;
        promptFrame=Time.frameCount;
        objective.text=line;
    }
    internal void AwaitTerminal()=>Redirect(LocalGameSettings.Text("Zgraj dane z terminala","Download the terminal data"));
    internal void AwaitModule()=>Redirect(LocalGameSettings.Text("Wróć i ostrzelaj moduł","Return and shoot the module"));
    public void Guidance(FieldJobs jobs,bool duel)
    {
        if(!objective || duel || MissionTravel.Map<=3)return;
        objective.text=jobs.Open ? LocalGameSettings.Text("Brama otwarta. Wejdź na arenę","Gate open. Enter the arena")
                                 : MissionContracts.Title(MissionTravel.Map,false);
    }

    bool Build()
    {
        var hud = FindAnyObjectByType<PlayerHealthHud>();
        if (!hud) return false;
        safe = hud.transform.Find("HUD Safe Area") as RectTransform;
        if (!safe) return false; // The canvas can initialize later than the spawner.
        var spawner = GetComponent<EnemySpawner>();
        player = spawner ? spawner.player : null;
        BuildOrders();
        panel = Plate(safe, "Mission", 0, 0, Width, 92, Ink).rectTransform;
        panel.pivot = new Vector2(.5f, 1);
        for (int i = 0; i < Rooms; i++)
            route[i] = Plate(panel, "Sector", 16 + (420f/Rooms) * i, 9, 420f/Rooms-8, 5, Track);

        stage = Label(panel, "Sector number", 16, 20, 66, 32, 23, Mint);
        title = Label(panel, "Sector name", 92, 20, 232, 32, 25, Color.white);
        title.fontStyle = FontStyles.Bold;
        title.enableAutoSizing=true; title.fontSizeMin=18; title.fontSizeMax=25;
        stage.enableAutoSizing=true; stage.fontSizeMin=17; stage.fontSizeMax=23;

        counter = Label(panel, "Defeated", 324, 20, 104, 32, 22, Ice, TextAlignmentOptions.MidlineRight);
        objective = Label(panel, "Objective", 16, 52, 412, 32, 22, Ice);
        objective.enableAutoSizing=true; objective.fontSizeMin=16; objective.fontSizeMax=22;
        phaseLabel = Label(panel, "Phase", 158, 52, 152, 32, 22, Ice, TextAlignmentOptions.Center);
        percentage = Label(panel, "Boss HP", 320, 52, 108, 32, 22, Coral, TextAlignmentOptions.MidlineRight);
        bossTrack = Plate(panel, "Regent", 16, 88, 412, 10, Track).rectTransform;
        bossFill = Plate(bossTrack, "Remaining", 0, 0, 0, 0, Coral).rectTransform;
        bossFill.anchorMin = Vector2.zero;
        bossFill.anchorMax = Vector2.one;
        duelHint = Label(panel,"Counterplay",16,100,412,29,20,Ice,TextAlignmentOptions.Center);
        duelHint.enableAutoSizing=true;duelHint.fontSizeMin=16;duelHint.fontSizeMax=20;
        for (int i = 1; i < 3; i++)
            Plate(bossTrack, "Threshold", 412 * i / 3f - 2, 0, 4, 10, Ink);
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if (player) BuildTestSwitch();
#endif
        return true;
    }

#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
    void BuildTestSwitch()
    {
        testSwitch = Plate(safe, "Test immortality", 16, OrderBottom+8, 364, 78, Ink);
        testSwitch.raycastTarget = true;
        var button = testSwitch.gameObject.AddComponent<Button>();
        button.targetGraphic = testSwitch;
        button.navigation = new Navigation { mode = Navigation.Mode.None };
        button.onClick.AddListener(() =>
        {
            if (player && Available && !finished) SetImmortal(!player.TestImmortal);
        });
        Label(testSwitch.transform, "Label", 16, 0, 230, 78, 25, Ice).text = "Nieśmiertelność";
        testBadge = Plate(testSwitch.transform, "Switch", 252, 12, 100, 54, Track);
        testState = Label(testBadge.transform, "State", 0, 0, 100, 54, 25, Ice, TextAlignmentOptions.Center);
        testState.fontStyle = FontStyles.Bold;
        SetImmortal(MissionTravel.KeepProtection);
    }

    void SetImmortal(bool active)
    {
        player.TestImmortal = active;
        testBadge.color = active ? Mint : Track;
        testState.color = active ? Ink : Ice;
        testState.text = active ? "WŁ" : "WYŁ";
    }
#endif

    void Finish()
    {
        if (!victory)
        {
            finished = true;
            panel.gameObject.SetActive(false);
            victory = Plate(safe, "Mission complete", 0, 0, 580, 280, new Color32(8, 21, 33, 248)).rectTransform;
            victory.pivot = new Vector2(.5f, .5f);
            for (int i = 0; i < Rooms; i++)
                Plate(victory, "Cleared", 32 + 104 * i, 23, 100, 5, Mint);
            winTitle = Label(victory, "Success", 24, 58, 532, 58, 42, Color.white, TextAlignmentOptions.Center);
            winTitle.fontStyle = FontStyles.Bold;
            winDetail = Label(victory, "Outcome", 24, 118, 532, 40, 24, Ice, TextAlignmentOptions.Center);
            var button = Plate(victory, "Replay", 106, 182, 368, 74, Mint);
            button.raycastTarget = true;
            replay = button.gameObject.AddComponent<Button>();
            replay.targetGraphic = button;
            replay.navigation = new Navigation { mode = Navigation.Mode.None };
            replay.onClick.AddListener(Restart);
            replayText = Label(button.transform, "Label", 12, 0, 344, 74, 26, Ink, TextAlignmentOptions.Center);
            replayText.fontStyle = FontStyles.Bold;
            layoutSize = Vector2.zero;
        }
        winTitle.text = LocalGameSettings.Text("Misja ukończona", "Mission complete");
        winDetail.text = LocalGameSettings.Text("Regent pokonany. Sterownia odzyskana.", "Regent defeated. Bridge secured.");
        if (MissionTravel.Planet)
            winDetail.text = LocalGameSettings.Text("Królowa pokonana. Szyb zabezpieczony.", "Rift Queen defeated. Mine secured.");
        replayText.text = LocalGameSettings.Text("Zagraj ponownie", "Play again");
    }

    public bool Cinematic { get; set; }
    bool Available => !Cinematic && Time.timeScale > 0 && (!player || !player.IsDead);

    void Restart()
    {
        if (!finished || !Available || restarting) return;
        restarting = true;
        replay.interactable = false;
        var scene = SceneManager.GetActiveScene();
        if (scene.buildIndex >= 0) SceneManager.LoadScene(scene.buildIndex);
        else SceneManager.LoadScene(scene.name);
    }

#if FRONTIER_FPS
    // Opt-in via the Android test build only. Use real frame intervals and
    // refresh once per second so the meter doesn't allocate text every frame.
    RectTransform perf;
    TextMeshProUGUI perfText;
    readonly float[] intervals=new float[240];
    int frames;
    float seconds;
    void Meter(bool visible)
    {
        if(!perf)
        {
            perf=Plate(orders,"Frame time",0,OrderBottom-OrderTop+8,OrderWidth,43,Ink).rectTransform;
            perfText=Label(perf,"FPS and frame time",10,0,OrderWidth-20,43,22,Mint);
            perfText.text="FPS  …";
        }
        if(!visible){frames=0;seconds=0;return;}
        float dt=Time.unscaledDeltaTime;
        if(dt<=0)return;
        seconds+=dt;
        intervals[frames++]=dt;
        if(seconds<1f && frames<intervals.Length)return;
        System.Array.Sort(intervals,0,frames);
        int tail=Mathf.CeilToInt(.95f*frames)-1;
        float fps=frames/seconds;
        perfText.color=fps<25?Coral:fps<45?Amber:Mint;
        perfText.SetText("{0:0} FPS     P95  {1:1} ms",fps,intervals[tail]*1000f);
        frames=0;seconds=0;
    }
#endif

    void LateUpdate()
    {
        if (!safe || !panel) return;
        var visible = finished ? victory : panel;
        bool show = Available;
#if UNITY_EDITOR
        show |= photo;
#endif
        RefreshOrders(show && !finished);
#if FRONTIER_FPS
        Meter(show && !finished);
#endif
        if(basePrompt!=null && promptFrame!=Time.frameCount)
        {
            objective.text=basePrompt;
            basePrompt=null;
        }
        if (visible.gameObject.activeSelf != show) visible.gameObject.SetActive(show);
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if (testSwitch && testSwitch.gameObject.activeSelf != (show && !finished))
            testSwitch.gameObject.SetActive(show && !finished);
#endif

        Vector2 size = safe.rect.size;
        if (layoutSize == size || size.x <= 0 || size.y <= 0) return;
        layoutSize = size;
        // Reserve the player panel and camera at left, pause and settings at right.
        float gap = size.x - 396 - 196;
        bool below = gap < 320;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if (testSwitch) testSwitch.rectTransform.anchoredPosition = new Vector2(16,-(below ? OrderBottom+157 : OrderBottom+8));
#endif
        float scale = Mathf.Clamp((below ? size.x - 32 : gap) / Width, .1f, 1f);
        float x = below ? size.x / 2 : Mathf.Clamp(size.x / 2, 396 + Width * scale / 2, size.x - 196 - Width * scale / 2);
        panel.localScale = Vector3.one * scale;
        panel.anchoredPosition = new Vector2(x, below ? -(OrderBottom+8) : -16);
        if (!victory) return;
        // The lower right action cluster starts 455 design units from the edge.
        float left = Mathf.Min(300, size.x * .25f);
        float right = Mathf.Min(472, size.x * .36f);
        float k = Mathf.Clamp(Mathf.Min((size.x - left - right) / 580, (size.y - 164) / 280), .1f, 1);
        victory.localScale = Vector3.one * k;
        victory.anchoredPosition = new Vector2(
            Mathf.Clamp(size.x / 2, left + 290 * k, size.x - right - 290 * k),
            -Mathf.Max(size.y / 2, 144 + 140 * k));
    }

    void OnDestroy()
    {
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if (player) player.TestImmortal = false;
        if (testSwitch) Destroy(testSwitch.gameObject);
#endif
        if (orders) Destroy(orders.gameObject);
        if (panel) Destroy(panel.gameObject);
        if (victory) Destroy(victory.gameObject);
    }

    static RectTransform Box(Transform parent, string name, float x, float y, float width, float height)
    {
        var rect = new GameObject(name, typeof(RectTransform)).GetComponent<RectTransform>();
        rect.gameObject.layer = parent.gameObject.layer;
        rect.SetParent(parent, false);
        rect.anchorMin = rect.anchorMax = rect.pivot = Vector2.up;
        rect.sizeDelta = new Vector2(width, height);
        rect.anchoredPosition = new Vector2(x, -y);
        return rect;
    }

    static Image Plate(Transform parent, string name, float x, float y, float width, float height, Color32 color)
    {
        var img = Box(parent, name, x, y, width, height).gameObject.AddComponent<Image>();
        img.color = color;
        img.raycastTarget = false;
        return img;
    }

    static TextMeshProUGUI Label(Transform parent, string name, float x, float y, float width, float height,
        float size, Color32 color, TextAlignmentOptions align = TextAlignmentOptions.MidlineLeft)
    {
        var label = Box(parent, name, x, y, width, height).gameObject.AddComponent<TextMeshProUGUI>();
        label.raycastTarget = false;
        label.color = color;
        label.alignment = align;
        label.fontSize = size;
        label.enableAutoSizing = true;
        label.fontSizeMin = size * .72f;
        label.fontSizeMax = size;
        label.textWrappingMode = TextWrappingModes.NoWrap;
        return label;
    }
}
}
