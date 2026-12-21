using System;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using Orbit = Frontier.Campaign.OrbitGraphic;
using Align = TMPro.TextAlignmentOptions;
using PilotXP = Frontier.Campaign.PlayerProgression;
using PilotRadio = Frontier.Campaign.PilotRadio;
using Storage = Frontier.Campaign.Storage;

// This view only presents an already committed reward. Skipping and closing never
// reroll a chest, add an item, or advance the round a second time.
public sealed class RoundRewardsView : MonoBehaviour
{
    static readonly Color32 Ink = new(7, 19, 32, 255), Panel = new(16, 36, 52, 255),
        Trim = new(57, 91, 112, 255), Text = new(241, 248, 255, 255),
        Muted = new(180, 203, 222, 255), Cyan = new(96, 249, 234, 255),
        Gold = new(255, 201, 95, 255), Violet = new(216, 162, 255, 255);
    static string T(string pl, string en) => LocalGameSettings.Text(pl, en);

    RectTransform layout, crate, portrait, halo, skip, actions;
    ChestPortrait lid;
    CanvasGroup equipment, wallet, supplies;
    // Cue positions in the user's 1.68s open_box clip. Stretch the visual timeline
    // to the actual imported length. Muting effects preserves the same animation.
    const float Duration = 1.68f, Latch = .12f, Opened = .65f, Credits = 1.27f, Materials = 1.53f;
    float previousScale, elapsed, playbackRate;
    bool ownsPause, revealed, closed;
    PilotRadio radio;
    bool pendingDiscovery;

    public static void Show(RoundChest chest, int[] drops, int level, long xp, int kills,
        string title, string continueText, Action onContinue,
        string secondText = null, Action second = null, string thirdText = null, Action third = null,
        PilotXP career = null)
    {
        var root = new GameObject("Round rewards", typeof(RectTransform), typeof(Canvas), typeof(GraphicRaycaster));
        var canvas = root.GetComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = 31000;
        root.AddComponent<Image>().color = new Color32(2, 9, 17, 223);
        if (EventSystem.current) EventSystem.current.SetSelectedGameObject(null);
        var view = root.AddComponent<RoundRewardsView>();
        view.layout = Node(root.transform, "Safe area", 0, 0, 1280, 660);
        view.Build(chest, drops, level, xp, kills, title, career);
        view.Footer(continueText, onContinue, secondText, second, thirdText, third);
        if (career && second == null && third == null)
        {
            int occupied = Storage.Used(career.Gear);
            int capacity = Storage.Capacity(career.Stock);
            int waiting = Storage.Waiting(career.Stock);
            Label(view.actions, T("SLOTY   ", "SLOTS   ") + occupied + " / " + capacity,
                -415, 0, 302, 65, 24, occupied >= capacity ? Gold : Cyan);
            Label(view.actions, T("W DOSTAWIE   ", "IN DELIVERY   ") + waiting,
                415, 0, 302, 65, 24, waiting > 0 ? Gold : Muted);
        }
        // A preview or an empty high-tier chest should never announce rare gear.
        if (career && career.TryGetComponent(out PilotRadio source) && !LocalGameSettings.VoicesMuted)
        {
            bool rare = chest.Awarded && chest.grade >= Grade.Rare &&
                (chest.armorType >= 0 || chest.weapon != null || chest.module != null);
            if (rare || career.BossFragment)
            {
                var subtitle = Label(view.layout, "", 0, -343, 1200, 48, 26, Text);
                subtitle.richText = true;
                if (source.BeginReport(subtitle, career.BossFragment))
                {
                    view.radio = source;
                    view.pendingDiscovery = rare;
                }
            }
        }
        view.Fit();
        view.previousScale = Time.timeScale;
        view.ownsPause = true;
        Time.timeScale = 0f;
        if (!chest.Awarded)
        {
            view.Finish();
            return;
        }
        float duration = RewardSound.Play(root);
        view.playbackRate = duration > 0 ? Duration / duration : 1f;
        view.Animate(0f);
    }

    void Fit()
    {
        Rect safe = Screen.safeArea;
        if (safe.width < 1 || safe.height < 1) safe = new Rect(0, 0, Screen.width, Screen.height);
        float extra = radio ? 52f : 0f;
        float scale = Mathf.Min(safe.width / 1280f, safe.height / (660f + extra));
        layout.anchoredPosition = safe.center - new Vector2(Screen.width, Screen.height) * .5f
            + Vector2.up * (.5f * extra * scale);
        layout.localScale = Vector3.one * scale;
    }

    void ProgressHeader(PilotXP career, int level, long xp, int kills, string title)
    {
        int participants = 0;
        if (career)
        {
            for (int i = 0; i < PilotXP.ClassCount; ++i)
                if (career.Gear.role == (FrontierRole)i || career.EarnedFor((FrontierRole)i) > 0) participants++;
        }
        if (participants <= 1)
        {
            Label(layout, title, -307, career ? 279 : 261, 552, career ? 44 : 68, 43, Text, Align.MidlineLeft);
            if (career)
                Label(layout, Frontier.Campaign.SoloMenu.RoleName(career.Gear.role).ToUpperInvariant(),
                    -307, 235, 552, 35, 25, Gold, Align.MidlineLeft);
            Stat(100, T("POZIOM KLASY", "CLASS LEVEL"), level.ToString(), Text);
            Stat(290, T("POKONANI", "DEFEATED"), kills.ToString(), Text);
            Stat(486, T("EXP KLASY", "CLASS XP"), "+" + xp + " EXP", Cyan);
            return;
        }

        // A mission may span several classes. Never display their combined
        // earnings as if the currently equipped class had received them all.
        Label(layout, title, -430, 279, 310, 45, 28, Text, Align.MidlineLeft);
        Label(layout, T("Pokonani   ", "Defeated   ") + kills, -430, 236, 310, 35, 23, Muted, Align.MidlineLeft);
        float width = 854f / participants;
        int column = 0;
        for (int i = 0; i < PilotXP.ClassCount; ++i)
        {
            var role = (FrontierRole)i;
            bool selected = career.Gear.role == role;
            long gain = career.EarnedFor(role);
            if (!selected && gain == 0) continue;
            float left = -270 + column++ * width;
            float x = left + .5f * width;
            Shape(layout, "Class divider", Orbit.Style.Panel, left, 261, 2, 80, Trim, Trim);
            Label(layout, Frontier.Campaign.SoloMenu.RoleName(role), x, 291, width - 12, 30, 21, selected ? Gold : Text);
            Label(layout, T("Poz. ", "Lv. ") + career.LevelFor(role), x, 261, width - 12, 29, 21, Muted);
            Label(layout, "+" + gain + " EXP", x, 230, width - 12, 30, 24, Cyan);
        }
    }

    void Build(RoundChest chest, int[] drops, int level, long xp, int kills, string title, PilotXP career)
    {
        var accent = chest.Awarded ? BaseStock.Colors[(int)chest.grade] : Trim;
        Shape(layout, "Manifest", Orbit.Style.Panel, 0, 0, 1240, 630, Ink, Trim);
        Shape(layout, "Top rule", Orbit.Style.Fade, 0, 208, 1170, 3, Cyan, Trim);
        ProgressHeader(career, level, xp, kills, title);

        crate = Node(layout, chest.Awarded ? "Chest" : "Receipt", chest.Awarded ? 0 : -383, 0, 402, 382);
        Shape(crate, "Frame", Orbit.Style.Panel, 0, 0, 402, 382, Panel, accent);
        Label(crate, T("MAPA ", "MAP ") + chest.map + T("   /   ZAGROŻENIE ", "   /   THREAT ") + chest.threat,
            0, 164, 360, 32, 22, Muted);
        if (chest.Awarded)
        {
            halo = Node(crate, "Light", 0, career ? 56 : 32, 392, 214);
            var glow = halo.gameObject.AddComponent<ChestGlow>();
            glow.raycastTarget = false;
            glow.color = accent;
            portrait = Node(crate, "Lid", 0, career ? 36 : -13, career ? 145 : 216, career ? 127 : 190);
            lid = portrait.gameObject.AddComponent<ChestPortrait>();
            lid.Show(chest.grade);
            Label(crate, RoundChest.GradeName(chest.grade).ToUpperInvariant(), 0, career ? -53 : -136, 366, 42, 27, accent);
            for (int i = 0; i < 6; i++)
                Shape(crate, "Rank", Orbit.Style.Panel, (i - 2.5f) * 32, career ? -79 : -168, 27, 6,
                    i <= (int)chest.grade ? accent : Trim, Color.clear);
        }
        else
        {
            Label(crate, T("MISJA UKOŃCZONA", "MISSION COMPLETE"), 0, 76, 362, 52, 31, Cyan);
            Label(crate, T("Tym razem bez skrzyni", "No chest this time"), 0, 13, 362, 42, 26, Text);
            Label(crate, T("Szansa po wygranej  ", "Chance per victory  ") + LootRules.VictoryChestPercent + "%",
                0, -37, 362, 38, 22, Muted);
        }

        if(career)
        {
            // Include the cash already paid during the mission in the summary.
            // These are receipts, not an extra chest draw.
            Shape(crate,"Job rule",Orbit.Style.Panel,0,-94,360,2,Trim,Trim);
            void Receipt(bool side)
            {
                var job=career.Contracts;
                float y=side?-159:-119;
                Color32 tint=job.Claimed(side)?(side?Gold:Cyan):Muted;
                Label(crate,side?T("POBOCZNE","SIDE"):T("GŁÓWNE","MAIN"),-112,y,133,33,19,tint,Align.MidlineLeft);
                Label(crate,job.Receipt(side),64,y,234,33,21,tint,Align.MidlineRight);
            }
            Receipt(false);Receipt(true);
        }

        equipment = Row("Equipment", 132);
        bool armor = chest.armorType >= 0, weapon = chest.weapon != null, module = chest.module != null;
        int cards = (armor ? 1 : 0) + (weapon ? 1 : 0) + (module ? 1 : 0);
        const float gap = 14;
        float width = cards == 0 ? 738 : (738 - gap * (cards - 1)) / cards;
        int column = 0;
        float NextX() => (column++ - (cards - 1) * .5f) * (width + gap);
        if (weapon)
            Item(NextX(), width, LootRules.WeaponName(chest.weaponKind), LootRules.WeaponLabel(chest.weapon.id), chest.weapon.grade, -1);
        if (armor)
            Item(NextX(), width, T("Pancerz  /  ", "Armor  /  ") + LootRules.ArmorName(chest.armorWeight),
                PilotArt.Piece(chest.armorType, (int)chest.grade), chest.grade, chest.armorType);
        if (module)
            Item(NextX(), width, T("Moduł", "Module"), chest.module.id, chest.module.grade, -1);
        if (cards == 0)
        {
            Shape(equipment.transform, "No gear", Orbit.Style.Panel, 0, 0, width, 118, Panel, Trim);
            Label(equipment.transform, chest.Awarded ? T("Brak sprzętu w tej skrzyni", "No equipment in this chest")
                : T("Zapisano postępy i nagrody z misji", "Mission progress and rewards saved"),
                0, 0, 690, 54, 27, Muted);
        }

        wallet = Row("Currencies", 12);
        Currency(-188, career ? T("KR. ŁĄCZNIE","TOTAL CR.") : T("KREDYTY", "CREDITS"),
            chest.credits+(career ? career.Contracts.TotalCredits : 0), Gold,
            career ? (chest.Awarded ? T("Skrzynia ","Chest ")+chest.credits+T("   +   zadania ","   +   tasks ")+career.Contracts.TotalCredits
                : T("Zadania","Tasks")) : null);
        string shard=null;
        if(career && career.BossFragment)
            shard=career.AntimatterForged?T("Antymateria   5/5   +1 szt.","Antimatter   5/5   +1 unit"):
                T("Fragment antymaterii   +1    ","Antimatter shard   +1    ")+career.Stock.antimatterFragments+"/"+BaseStock.FragmentsPerUnit;
        Currency(188, "PREMIUM", chest.premium, Violet,shard);

        supplies = Row("Supplies", -136);
        int total = 0;
        for (int i = 0; i < 6; i++)
        {
            int amount = drops != null && i < drops.Length ? drops[i] : 0;
            total += amount;
            float x = (i - 2.5f) * 124;
            Color32 tint = amount > 0 ? BaseStock.Colors[i] : Muted;
            var tile = Shape(supplies.transform, "Material " + i, Orbit.Style.Panel,
                x, -2, 118, 106, Panel, amount > 0 ? tint : Trim).rectTransform;
            StockIcons.Draw(Node(tile, "Icon", -25, 16, 46, 46), i * 8);
            Label(tile, "+" + amount, 23, 16, 62, 40, 25, tint);
            Label(tile, BaseStock.Name(i), 0, -26, 102, 30, 19, tint);
        }
        Label(supplies.transform, T("MATERIAŁY", "MATERIALS") + "   +" + total,
            -260, 76, 214, 33, 22, Cyan, Align.MidlineLeft);
        if (!chest.Awarded) return;
        string chance = T("W SKRZYNI    /    Broń ", "IN CHEST    /    Weapon ") + chest.weaponChance + "%" +
            T("   /   Pancerz ", "   /   Armor ") + chest.armorChance + "%";
        if (chest.moduleChance > 0) chance += T("   /   Moduł ", "   /   Module ") + chest.moduleChance + "%";
        Label(supplies.transform, chance, 115, 76, 504, 33, 20, Muted, Align.MidlineRight);
    }

    void Stat(float x, string caption, string value, Color tint)
    {
        Label(layout, caption, x, 280, 190, 30, 18, Muted);
        Label(layout, value, x, 244, 186, 42, 30, tint);
    }

    CanvasGroup Row(string name, float y) =>
        Node(layout, name, 215, y, 738, 118).gameObject.AddComponent<CanvasGroup>();

    void Currency(float x, string name, int amount, Color32 tint, string sources=null)
    {
        var cell = Shape(wallet.transform, name, Orbit.Style.Panel, x, 0, 362, 90, Panel, Trim).rectTransform;
        float offset=sources==null?0:14;
        if(sources!=null)Label(cell,sources,0,-23,330,31,20,Text);
        Label(cell, name, -73, offset, 170, 44, 23, Muted, Align.MidlineLeft);
        Label(cell, amount == 0 ? "0" : "+" + amount, 84, offset, 146, 46, 35,
            amount == 0 ? Muted : tint, Align.MidlineRight);
    }

    void Item(float x, float width, string type, string name, Grade grade, int armorSlot)
    {
        var tint = BaseStock.Colors[(int)grade];
        var card = Shape(equipment.transform, type, Orbit.Style.Panel, x, 0, width, 118, Panel, tint).rectTransform;
        bool compact = width < 300;
        float iconX = (compact ? 42 : 61) - width / 2;
        float iconSize = compact ? 59 : 86;
        if (armorSlot >= 0)
            PilotArt.Draw(Node(card, "Armor", iconX, 0, iconSize, iconSize), 24 + 6 * armorSlot + (int)grade);
        else
        {
            var library = Resources.Load<GearLibrary>("GearLibrary");
            var item = library ? library.Find(name) : null;
            bool module = item?.category == GearKind.Module;
            if (!GearThumbnail.Draw(Node(card, module ? "Module" : "Weapon", iconX, 0, compact ? 62 : 100, iconSize), item))
                Shape(card, "Equipment symbol", module ? Orbit.Style.Gear : Orbit.Style.Spark, iconX, 0, iconSize, iconSize, tint, tint);
        }
        float xLabel = compact ? 34 : 47;
        float textWidth = width - (compact ? 88 : 134);
        Label(card, type, xLabel, 33, textWidth, 28, 19, Muted, Align.MidlineLeft);
        Label(card, name, xLabel, 0, textWidth, 38, compact ? 23 : 28, Text, Align.MidlineLeft);
        Label(card, RoundChest.GradeName(grade), xLabel, -33, textWidth, 28, 19, tint, Align.MidlineLeft);
    }

    void Footer(string nextText, Action next, string secondText, Action second, string thirdText, Action third)
    {
        if (lid) skip = ButtonAt(layout, T("Pomiń animację", "Skip animation"), 0, -253, 360, false, Finish);
        actions = Node(layout, "Actions", 0, -253, 1170, 78);
        int count = 1 + (second == null ? 0 : 1) + (third == null ? 0 : 1);
        int index = 0;
        void Add(string caption, Action handler, bool primary)
        {
            float x = (index++ - (count - 1) * .5f) * 392;
            ButtonAt(actions, caption, x, 0, count == 1 ? 500 : 374, primary, () => Dismiss(handler));
        }
        if (second != null) Add(secondText, second, false);
        if (third != null) Add(thirdText, third, false);
        Add(nextText, next, true);
        actions.gameObject.SetActive(false);
    }

    void Update()
    {
        Fit();
        // Wait for the gear to be revealed AND for the boss quip to finish.
        // Skipping the animation only reveals loot. Continue always exits at once.
        if (pendingDiscovery && radio && (revealed || elapsed >= Opened + .52f) && radio.ReportDiscovery())
            pendingDiscovery = false;
        if (revealed) return;
        elapsed += Time.unscaledDeltaTime * playbackRate;
        Animate(elapsed);
        if (elapsed >= Duration) Finish();
    }

    void Animate(float t)
    {
        float lift = Mathf.SmoothStep(0f, 1f, (t - Latch) / (Opened - Latch));
        float after = t - Opened;
        float settle = Mathf.SmoothStep(0f, 1f, after / .34f);
        float impact = Mathf.Sin(lift * Mathf.PI);
        crate.anchoredPosition = new Vector2(-383 * settle, 0);
        portrait.localScale = Vector3.one * (.84f + .16f * Mathf.SmoothStep(0, 1, t / Latch) + .05f * impact);
        portrait.localRotation = Quaternion.Euler(0, 0, Mathf.Sin(t * 60) * impact * 2.1f);
        lid.Open(lift);
        halo.localScale = Vector3.one * lift * (1f + impact * .35f);
        Fade(equipment, after - .26f);
        Fade(wallet, t - Credits + .13f);
        Fade(supplies, t - Materials + .13f);
    }

    static void Fade(CanvasGroup row, float time)
    {
        row.alpha = Mathf.SmoothStep(0, 1, time / .26f);
        row.transform.localScale = Vector3.one * (.91f + .09f * row.alpha);
    }

    void Finish()
    {
        if (revealed) return;
        revealed = true;
        if (lid) Animate(Duration);
        if (skip) skip.gameObject.SetActive(false);
        actions.gameObject.SetActive(true);
    }

#if UNITY_EDITOR
    internal static void VerifyNoChest(PilotXP pilot)
    {
        var root = new GameObject("Reward receipt test", typeof(RectTransform));
        root.SetActive(false);
        try
        {
            var view = root.AddComponent<RoundRewardsView>();
            view.layout = Node(root.transform, "Safe area", 0, 0, 1280, 660);
            view.Build(pilot.Chest, pilot.Drops, pilot.Level, pilot.ExperienceEarned, 1, "Test", pilot);
            view.Footer("OK", null, null, null, null, null);
            view.Finish();
            if (view.skip || view.lid || view.halo || !view.actions.gameObject.activeSelf ||
                !view.revealed || view.wallet.alpha < 1 || view.supplies.alpha < 1)
                throw new InvalidOperationException("Frontier / no-chest summary");
        }
        finally { Destroy(root); }
    }
#endif

    void Dismiss(Action handler)
    {
        if (closed) return;
        closed = true;
        gameObject.SetActive(false);
        Destroy(gameObject);
        handler?.Invoke();
    }

    void OnDisable()
    {
        if (radio) radio.EndReport();
        if (!ownsPause) return;
        ownsPause = false;
        if (Time.timeScale == 0f) Time.timeScale = previousScale;
    }

    static RectTransform ButtonAt(Transform parent, string text, float x, float y, float width, bool primary, Action click)
    {
        var face = Shape(parent, text, primary ? Orbit.Style.Play : Orbit.Style.Panel,
            x, y, width, 78, primary ? Gold : Panel, primary ? Gold : Trim);
        face.raycastTarget = true;
        var button = face.gameObject.AddComponent<Button>();
        button.targetGraphic = face;
        button.navigation = new Navigation { mode = Navigation.Mode.None };
        button.onClick.AddListener(() => click());
        Label(face.transform, text, 0, 0, width - 30, 60, 26, primary ? Ink : Text);
        return face.rectTransform;
    }

    static RectTransform Node(Transform parent, string name, float x, float y, float width, float height)
    {
        var obj = new GameObject(name, typeof(RectTransform));
        obj.layer = parent.gameObject.layer;
        var rect = (RectTransform)obj.transform;
        rect.SetParent(parent, false);
        rect.sizeDelta = new Vector2(width, height);
        rect.anchoredPosition = new Vector2(x, y);
        return rect;
    }

    static Orbit Shape(Transform parent, string name, Orbit.Style style, float x, float y, float w, float h,
        Color color, Color edge)
    {
        var shape = Node(parent, name, x, y, w, h).gameObject.AddComponent<Orbit>();
        shape.shape = style;
        shape.color = color;
        shape.edge = edge;
        shape.raycastTarget = false;
        return shape;
    }

    static TMP_Text Label(Transform parent, string text, float x, float y, float w, float h, float size,
        Color color, Align align = Align.Center)
    {
        var label = Node(parent, "Label", x, y, w, h).gameObject.AddComponent<TextMeshProUGUI>();
        label.raycastTarget = false;
        label.richText = false;
        label.textWrappingMode = TextWrappingModes.NoWrap;
        label.enableAutoSizing = true;
        label.fontSizeMin = size * .54f;
        label.fontSizeMax = size;
        label.fontSize = size;
        label.fontStyle = FontStyles.Bold;
        label.alignment = align;
        label.color = color;
        label.text = text;
        return label;
    }
}

// Reuse the original model atlas in both the equipment screen and the reward card.
internal static class GearThumbnail
{
    internal static bool Draw(RectTransform area, GearDefinition definition)
    {
        if (definition == null || !definition.model ||
            !definition.model.TryGetComponent(out MeshFilter filter) ||
            !definition.model.TryGetComponent(out MeshRenderer renderer) || !renderer.sharedMaterial) return false;
        var mesh = filter.sharedMesh;
        var atlas = renderer.sharedMaterial.mainTexture;
        if (!atlas || !mesh || !mesh.isReadable) return false;
        var uv = mesh.uv;
        if (uv.Length == 0) return false;
        Vector2 min = uv[0], max = min;
        foreach (var point in uv)
        {
            min = Vector2.Min(min, point);
            max = Vector2.Max(max, point);
        }
        Vector2 size = max - min;
        if (size.x <= 0 || size.y <= 0) return false;
        float aspect = size.x * atlas.width / (size.y * atlas.height);
        float width = Mathf.Min(area.sizeDelta.x, area.sizeDelta.y * aspect);
        area.sizeDelta = new Vector2(width, width / aspect);
        var image = area.gameObject.AddComponent<RawImage>();
        image.texture = atlas;
        image.uvRect = new Rect(min, size);
        image.raycastTarget = false;
        return true;
    }
}
