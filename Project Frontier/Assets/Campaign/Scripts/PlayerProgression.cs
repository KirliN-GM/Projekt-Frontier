namespace Frontier.Campaign
{
using UnityEngine;
using Archive = global::PlayerProgression.CompletedCharacter;

[DefaultExecutionOrder(-100)]
public sealed class PlayerProgression : MonoBehaviour
{
    [SerializeField, Min(1)] private int firstLevelThreshold = 100;
    [SerializeField, Min(0f)] private float thresholdGrowthPercent = 8f;
    [SerializeField, Min(1)] private int maxLevel = 100;

    public event System.Action<int> LevelChanged;

    // Role numbers are persisted in weapon/armor masks. Never reorder the tracks.
    internal const int ClassCount = (int)FrontierRole.Heavy + 1;
    const string SavedProgressKey = "Frontier_ClassCareers_v2";
    const string LegacyCampaign = "Frontier_CampaignCharacter_v1";
    const string LegacyHeavy = "Frontier_Heavy_v1";
    const string LegacyProgress = global::PlayerProgression.SavedProgressKey;
    const string BeforeMerge = "_beforeUnified";

    [System.Serializable]
    private sealed class OldCampaign
    {
        public int level = 1;
        public int experience = 0;
        public int materials = 0;
        public bool unified = false;
    }

    [System.Serializable]
    private struct Track
    {
        public int level, experience;

        // Only XP that fits before the cap appears on the rewards screen.
        public int Credit(int amount, int limit, int initial, float growth)
        {
            if (amount <= 0 || level >= limit) return 0;
            long total = (long)experience + amount;
            while (level < limit)
            {
                int cost = Threshold(level, initial, growth);
                if (total < cost) break;
                total -= cost;
                level++;
            }
            experience = level == limit ? 0 : (int)total;
            return level == limit ? amount - (int)total : amount;
        }
    }

    [System.Serializable]
    private sealed class ClassSave
    {
        public Track[] classes = new Track[ClassCount];
        public BaseStock stock;
    }

    ClassSave committed;
    // The mission only changes a value-copy of the five tracks. Equipping gear or
    // changing pilots keeps kill XP pending until victory. Completed tasks are banked separately.
    Track[] live;
    readonly long[] earned = new long[ClassCount];
    FrontierRole Active => Gear?.role ?? FrontierRole.Scout;
    public int LevelFor(FrontierRole role) => live == null ? 1 : live[(int)role].level;
    public int ExperienceFor(FrontierRole role) => live == null ? 0 : live[(int)role].experience;
    public int ThresholdFor(FrontierRole role) => Threshold(LevelFor(role), firstLevelThreshold, thresholdGrowthPercent);
    public bool IsMaxFor(FrontierRole role) => LevelFor(role) >= maxLevel;
    public long EarnedFor(FrontierRole role) => earned[(int)role];

    public int Level => LevelFor(Active);
    public int Experience => ExperienceFor(Active);
    public int ExperienceToNextLevel => ThresholdFor(Active);
    public bool IsMaxLevel => IsMaxFor(Active);
    public long ExperienceEarned => EarnedFor(Active);
    public int Materials => Stock?.TotalMaterials ?? 0;
    public GearBag Gear { get; private set; }
    public BaseStock Stock => committed?.stock;
    public RoundChest Chest { get; private set; }
    public int[] Drops { get; } = new int[6];
    public int DropCount { get; private set; }

    static int Threshold(int level, int initial, float growth) =>
        (int)System.Math.Clamp(System.Math.Round(initial * System.Math.Pow(1d + growth / 100d, level - 1)), 1d, int.MaxValue);

    static ClassSave ConvertLegacy(GearBag bag, OldCampaign campaign, Archive old, Archive formerClasses,
        OldCampaign formerCampaign, bool oldHeavy, bool hadCampaign, string[] formerGear,
        int limit, int initial, float growth)
    {
        var result = new ClassSave { stock = global::PlayerProgression.ReadStock(old) };
        bag.stock = result.stock;
        for (int i = 0; i < ClassCount; ++i) result.classes[i].level = 1;
        // An older version kept a different cost curve for each Arena level.
        // Compare progress within the same class and keep the furthest record.
        void Restore(FrontierRole role, int level, int xp, int oldCost = 0)
        {
            if (level < 1 || level > limit) return;
            int cost = Threshold(level, initial, growth);
            if (oldCost > 0)
                xp = (int)System.Math.Round((double)Mathf.Clamp(xp, 0, oldCost - 1) * cost / oldCost);
            xp = level >= limit ? 0 : Mathf.Clamp(xp, 0, cost - 1);
            ref Track current = ref result.classes[(int)role];
            if (level > current.level || level == current.level && xp > current.experience)
                current = new Track { level = level, experience = xp };
        }
        bool RestoreArena(Archive archive)
        {
            if (archive?.levels?.Length != 4 || archive.xp?.Length != 4) return false;
            for (int i = 0; i < 4; i++)
            {
                int level = archive.levels[i];
                Restore((FrontierRole)i, level, archive.xp[i], 1000 + 125 * (level - 1));
            }
            return true;
        }

        bool hasArchive = RestoreArena(formerClasses);
        bool hasRoles = RestoreArena(old);
        if (!campaign.unified)
        {
            // Only saves from before the menu merge can contain loose materials.
            if (campaign.materials > 0)
            {
                bag.stock.EnsureSlots();
                bag.stock.materials[0] += campaign.materials;
                bag.stock.quantities[0] += campaign.materials;
            }
            if (!hasArchive && !hasRoles)
                Restore(bag.role, old.level, old.experience, old.threshold);
            bag.MergeLoadouts(oldHeavy, hadCampaign, formerGear);
        }
        else if (formerCampaign != null && !formerCampaign.unified)
        {
            // Before the merged menu only Scout and Heavy could fly the campaign.
            Restore(oldHeavy ? FrontierRole.Heavy : FrontierRole.Scout, formerCampaign.level, formerCampaign.experience);
        }
        // The shared history has no kill-by-kill role attribution. Give that
        // checkpoint once to the equipped class, never to all five tracks.
        Restore(bag.role, campaign.level, campaign.experience);
        return result;
    }

    static T Read<T>(string text) where T : class
    {
        if (string.IsNullOrEmpty(text)) return null;
        try { return JsonUtility.FromJson<T>(text); }
        catch (System.ArgumentException) { return null; }
    }

    ClassSave LoadLegacy()
    {
        var campaign = Read<OldCampaign>(PlayerPrefs.GetString(LegacyCampaign, "")) ?? new OldCampaign();
        var old = Read<Archive>(PlayerPrefs.GetString(LegacyProgress, "")) ?? global::PlayerProgression.SavedCharacter("");
        var formerClasses = Read<Archive>(PlayerPrefs.GetString(LegacyProgress + BeforeMerge, ""));
        var formerCampaign = Read<OldCampaign>(PlayerPrefs.GetString(LegacyCampaign + BeforeMerge, ""));
        bool heavy = PlayerPrefs.GetInt(LegacyHeavy + BeforeMerge, PlayerPrefs.GetInt(LegacyHeavy, 0)) == 1;
        bool hadCampaign = PlayerPrefs.HasKey(LegacyCampaign) || PlayerPrefs.HasKey(LegacyHeavy);
        string[] formerGear = null;
        if (!campaign.unified)
        {
            formerGear = new string[4];
            for (int i = 0; i < 4; i++) formerGear[i] = PlayerPrefs.GetString("Frontier_Equipped_" + (FrontierRole)i, "");
        }
        return ConvertLegacy(Gear, campaign, old, formerClasses, formerCampaign, heavy, hadCampaign, formerGear,
            maxLevel, firstLevelThreshold, thresholdGrowthPercent);
    }

    private void Awake()
    {
        string gear = PlayerPrefs.GetString(GearBag.Key, "");
        Gear = GearBag.Read(Resources.Load<GearLibrary>("GearLibrary"), gear);
        string raw = PlayerPrefs.GetString(SavedProgressKey, "");
        committed = Read<ClassSave>(raw);
        bool migrate = committed?.classes?.Length != ClassCount || committed.stock?.materials?.Length != 6 ||
                       committed.stock.armor?.Length != 6;
        if (migrate) committed = LoadLegacy();
        for (int i = 0; i < ClassCount; ++i)
        {
            ref Track track = ref committed.classes[i];
            track.level = Mathf.Clamp(track.level, 1, maxLevel);
            int cost = Threshold(track.level, firstLevelThreshold, thresholdGrowthPercent);
            track.experience = track.level >= maxLevel ? 0 : Mathf.Clamp(track.experience, 0, cost - 1);
        }
        live = (Track[])committed.classes.Clone();
        Outpost.Ensure(Stock);
        PilotTalents.Load(this);
        Gear.stock = Stock;
        Stock.PrepareArmor();
        Gear.Restore(Level);
        Storage.Release(Gear);
        if (!GetComponent<PlayerHealth>() || !GetComponent<PlayerMovement>()) return;
        HeavyPilot.InitRole(Active);
        if (migrate)
        {
            // Keep legacy character/wallet keys intact. Only the shared bag changes.
            if (gear.Length > 0 && !PlayerPrefs.HasKey(GearBag.Key + "_beforeClassXP"))
                PlayerPrefs.SetString(GearBag.Key + "_beforeClassXP", gear);
            if (raw.Length > 0)
            {
                if (!PlayerPrefs.HasKey(SavedProgressKey + "_invalid"))
                    PlayerPrefs.SetString(SavedProgressKey + "_invalid", raw);
                Debug.LogWarning("Frontier / Invalid class progress saved for recovery. Restored earlier snapshot.");
            }
            SaveOutfit();
        }
    }

    internal void SelectRole(FrontierRole role)
    {
        if (Gear == null || Gear.role == role || (uint)role >= ClassCount) return;
        Gear.Capture();
        Gear.role = role;
        // Level is always derived from Gear.role. The previous pilot's stats
        // cannot unlock gear for the pilot we are switching to.
        Gear.Restore(Level);
        SaveOutfit();
    }

    public void SaveOutfit()
    {
        Storage.Release(Gear);
#if UNITY_EDITOR
        if(testOnly)return;
#endif
        PlayerPrefs.SetString(SavedProgressKey, JsonUtility.ToJson(committed));
        Gear.Save();
    }

#if UNITY_EDITOR
    // Uses in-memory snapshots only. No PlayerPrefs, RNG or current player changes.
    internal static void VerifyMerge()
    {
        static void Expect(bool ok, string part)
        {
            if (!ok) throw new System.InvalidOperationException("Frontier / Classes / " + part);
        }
        var library = Resources.Load<GearLibrary>("GearLibrary");
        var old = global::PlayerProgression.SavedCharacter("");
        old.levels = new[] {2,7,3,7};
        old.xp = new[] {0,875,0,350};
        old.stockVersion = 1;
        old.stock = new BaseStock { credits = 820, premium = 7 };
        old.stock.materials[0] = 10;
        var bag = GearBag.Read(library, "");
        var previous = bag.Current;
        var main = bag.Add("Aurora", Grade.Common);
        var rifle = bag.Add("Vektor", Grade.Common);
        main.mainMask = 16;
        rifle.mainMask = 2;
        var helmet = new ArmorCopy(0,1,ArmorWeight.Heavy) { roles = 16 };
        old.stock.PrepareArmor();
        old.stock.outfits.Add(helmet);
        var campaign = new OldCampaign { level = 6, experience = 38, materials = 4 };
        var book = ConvertLegacy(bag, campaign, old, null, null, false, true, null, 100, 100, 8);
        var active = (Track[])book.classes.Clone();
        bag.Restore(active[(int)bag.role].level);
        Expect(active[0].level == 6 && active[0].experience == 38 && active[1].level == 7 &&
            active[1].experience == 80 && active[4].level == 1, "old role levels and XP conversion");
        Expect(bag.role == FrontierRole.Scout && bag.Current == previous && bag.Side == null &&
            bag.Worn(0) == null && rifle.mainMask == 2 && bag.items.Contains(main) && main.mainMask == 0,
            "keep incompatible legacy items in shared stock");
        Expect(active[0].Credit(500, 100, 100, 8) == 500 && active[0].level == 9 &&
            active[0].experience == 61, "multilevel XP");
        for (int i = 1; i < ClassCount; i++)
        {
            bag.Capture();
            bag.role = (FrontierRole)i;
            bag.Restore(active[i].level);
            Expect(bag.Current.id == GearLibrary.Starter(bag.role), "starter " + i);
        }
        Expect(bag.Worn(0) == helmet, "heavy armor");
        bag.Assign(rifle, false, active[4].level);
        var blocked = bag.Add("Cyclone", Grade.Rare);
        bag.Assign(blocked, false, active[4].level);
        Expect(bag.Current.id == "Cyclone" && bag.Current.grade==Grade.Common && active[4].Credit(43, 100, 100, 8) == 43 &&
            active[0].experience == 61 && active[1].experience == 80, "gear gates and isolated XP");
        var pending = Read<ClassSave>(JsonUtility.ToJson(book));
        Expect(pending.classes[0].level == 6 && pending.classes[4].experience == 0, "unfinished run");
        active.CopyTo(book.classes, 0);
        var saved = Read<ClassSave>(JsonUtility.ToJson(book));
        var copy = GearBag.Read(library, JsonUtility.ToJson(bag));
        copy.stock = saved.stock;
        copy.Restore(saved.classes[(int)copy.role].level);
        Expect(copy.role == FrontierRole.Heavy && copy.Current.id == "Cyclone" && copy.items.Count == 7 &&
            saved.classes[0].level == 9 && saved.classes[4].experience == 43 &&
            saved.classes[1].experience == 80, "round trip with five classes");
        Expect(copy.stock.credits == 820 && copy.stock.premium == 7 && copy.stock.TotalMaterials == 14 &&
            copy.stock.quantities[0] == 14 && copy.Armor.Count == 1, "shared stock");
        var capped = new Track {level = 99, experience = Threshold(99, 100, 8) - 3};
        Expect(capped.Credit(400, 100, 100, 8) == 3 && capped.level == 100 && capped.experience == 0 &&
            capped.Credit(30, 100, 100, 8) == 0, "XP cap");
        // Merged player: shared XP goes to Heavy only, original progress to the historical roles.
        var unified = new OldCampaign { level = 93, experience = 3, unified = true };
        var migrated = ConvertLegacy(copy, unified, global::PlayerProgression.SavedCharacter(""), old,
            campaign, false, true, null, 100, 100, 8);
        Expect(migrated.classes[4].level == 93 && migrated.classes[4].experience == 3 &&
            migrated.classes[0].level == 6 && migrated.classes[1].experience == 80 &&
            migrated.classes[2].level == 3 && migrated.classes[3].level == 7, "pre-merge recovery");
        var baseline = WeaponShooting.Profile(copy, copy.Current);
        int checkedModules = 0;
        foreach (var entry in library.entries)
        {
            if (entry.category != GearKind.Module) continue;
            var module = copy.Add(entry.id, Grade.Common);
            module.mounted = true;
            var fit = WeaponShooting.Profile(copy, copy.Current);
            Expect(fit.power * fit.cadence > baseline.power * baseline.cadence, "inert module " + entry.id);
            copy.items.Remove(module);
            checkedModules++;
        }
        Expect(checkedModules > 0, "empty module library");
        Debug.Log("Frontier / Classes / OK / 5 XP tracks, legacy recovery, switching, commit, cap, gear, modules " + checkedModules);
    }
#endif

    internal MissionContracts Contracts {get;} = new();

    // Cash in the two tasks separately. Never commit unfinished kill XP,
    // loose drops or a chest when a contract is turned in mid-mission.
    internal bool AwardContract(bool side)
    {
        if(!PayTask(MissionTravel.Map,side))return false;
        SaveOutfit();
        return true;
    }

    bool PayTask(int map,bool side)
    {
        if(completed || live==null || Stock==null || Contracts.Claimed(side) ||
           map<1 || map>MissionTravel.MapCount)return false;
        int slot=(int)Active;
        int offer=MissionContracts.XP(map,side);
        int before=live[slot].level;
        int paid=live[slot].Credit(offer,maxLevel,firstLevelThreshold,thresholdGrowthPercent);
        Contracts.Record(map,side,paid);
        earned[slot]+=paid;
        committed.classes[slot].Credit(paid,maxLevel,firstLevelThreshold,thresholdGrowthPercent);
        Stock.credits+=MissionContracts.Credits(map,side);
        if(before!=live[slot].level)LevelChanged?.Invoke(before);
        return true;
    }

#if UNITY_EDITOR
    bool testOnly;
    internal static PlayerProgression TestCareer(GameObject obj)
    {
        if(obj.activeInHierarchy || obj.GetComponent<PlayerProgression>())
            throw new System.InvalidOperationException("Test pilot must be created on an inactive, empty object");
        var player=obj.AddComponent<PlayerProgression>();
        player.testOnly=true;
        player.Gear=GearBag.Read(Resources.Load<GearLibrary>("GearLibrary"),"");
        player.committed=new ClassSave{stock=new BaseStock{credits=19}};
        for(int i=0;i<ClassCount;i++)player.committed.classes[i].level=1;
        player.live=(Track[])player.committed.classes.Clone();
        player.Gear.role=FrontierRole.Heavy;
        player.Gear.stock=player.Stock;
        Outpost.Ensure(player.Stock);
        player.Stock.PrepareArmor();
        player.Gear.Restore(1);
        return player;
    }

    internal static void VerifySalvage()
    {
        int wins=0;
        for(int roll=0;roll<100;roll++)if(LootRules.WinsChest(roll))wins++;
        if(wins!=80 || !LootRules.WinsChest(79) || LootRules.WinsChest(80))
            throw new System.Exception("Frontier / wrong victory chest probability");
        var expected=new[]{5400,2500,1000,700,290,110};
        for(int i=0;i<10000;i++)expected[(int)BaseStock.Drop(i)]--;
        if(System.Array.Exists(expected,v=>v!=0))throw new System.Exception("Frontier / wrong material distribution");
        var rng=Random.state;
        try
        {
            Random.InitState(16122026);
            int shards=0;
            for(int i=0;i<=6;i++)
            {
                var obj=new GameObject("Boss / settlement test");
                obj.SetActive(false);
                var pilot=TestCareer(obj);
                try
                {
                    pilot.Stock.antimatterFragments=shards;
                    if(pilot.Chest!=null || !pilot.PayTask(1,false))
                        throw new System.Exception("Frontier / premature victory payout");
                    pilot.GrantExperience(7);
                    int gearBefore=pilot.Gear.items.Count,armorBefore=pilot.Gear.Armor.Count;
                    pilot.CollectCache(7);
                    pilot.CollectDrop(i==0?FoeDifficulty.Epic:FoeDifficulty.Boss);
                    int before=pilot.DropCount;
                    // The fifth fragment must still forge antimatter with no chest.
                    bool awarded=i%2==0;
                    pilot.SettleVictory(1,awarded?79:80);
                    var chest=pilot.Chest;
                    pilot.SettleVictory(1,awarded?80:79);
                    var saved=Read<ClassSave>(JsonUtility.ToJson(pilot.committed));
                    if(chest!=pilot.Chest || chest.Awarded!=awarded ||
                        saved.stock.credits!=19+MissionContracts.Credits(1,false)+chest.credits ||
                        saved.stock.premium!=chest.premium ||
                        saved.classes[(int)FrontierRole.Heavy].experience!=MissionContracts.XP(1,false)+7 ||
                        awarded && (chest.credits<100 || chest.credits>1000) ||
                        !awarded && (chest.credits!=0 || chest.premium!=0 || chest.weapon!=null ||
                            chest.module!=null || chest.armorType!=-1 || chest.piece!=null ||
                            pilot.Gear.items.Count+saved.stock.cargo.items.Count!=gearBefore ||
                            pilot.Gear.Armor.Count+saved.stock.cargo.outfits.Count!=armorBefore))
                        throw new System.Exception("Frontier / invalid chest payout "+i);
                    if(i==5)RoundRewardsView.VerifyNoChest(pilot);
                    shards=saved.stock.antimatterFragments;
                    if(shards!=i%5 || pilot.BossFragment!=(i>0) || pilot.AntimatterForged!=(i==5) ||
                        saved.stock.TotalMaterials!=before+(i==5?1:0) ||
                        i==5 && saved.stock.quantities[40]+saved.stock.cargo.pending[40]<1)
                        throw new System.Exception("Frontier / invalid fragment payout "+i);
                }
                finally{ Destroy(obj); }
            }
        }
        finally { Random.state=rng; }
        Debug.Log($"Frontier / Victory chest / OK / {wins} of 100 rolls, 79/80, no duplicate, task, materials, XP and no-chest summary");
        Debug.Log("Frontier / Materials / OK / 10000 rolls, cache, saving, boss fragments, 5 to 1, no duplicate");
    }

    internal static void VerifyTasks()
    {
        void Require(bool good,string id)
        {
            if(!good)throw new System.InvalidOperationException("Frontier / Mission rewards / "+id);
        }
        var names=new System.Collections.Generic.HashSet<string>();
        for(int map=1;map<=MissionTravel.MapCount;map++)
        {
            var obj=new GameObject("Contracts / isolated player");
            obj.SetActive(false);
            try
            {
                var player=TestCareer(obj);
                player.GrantExperience(17);
                int total=0;
                foreach(bool side in new[]{true,false})
                {
                    Require(names.Add(MissionContracts.Title(map,side)) &&
                        !string.IsNullOrEmpty(MissionContracts.Title(map,side)),"title");
                    int award=MissionContracts.XP(map,side);
                    Require(player.PayTask(map,side) && !player.PayTask(map,side),"duplicate");
                    Require(player.ExperienceEarned==award+(side?17:0),"active class");
                    total+=MissionContracts.Credits(map,side);
                    Require(player.Stock.credits==19+total && player.Contracts.TotalCredits==total,"cash");
                    if(side)player.Gear.role=FrontierRole.Scout;
                }
                var saved=Read<ClassSave>(JsonUtility.ToJson(player.committed));
                // The polar side job pays exactly one level. Check the persisted
                // total independently of Credit(), including XP spent on levels.
                long Banked(FrontierRole role)
                {
                    var track=saved.classes[(int)role];
                    int Cost(int level)=>Threshold(level,player.firstLevelThreshold,player.thresholdGrowthPercent);
                    Require(track.level>=1 && track.level<=player.maxLevel &&
                        track.experience>=0 && track.experience<Cost(track.level),"invalid saved track");
                    long xp=track.experience;
                    for(int i=1;i<track.level;i++)xp+=Cost(i);
                    return xp;
                }
                Require(saved.stock.credits==19+total &&
                    Banked(FrontierRole.Heavy)==MissionContracts.XP(map,true) &&
                    Banked(FrontierRole.Scout)==MissionContracts.XP(map,false),
                    "early claim must not bank kills on map "+map);
                player.live.CopyTo(player.committed.classes,0);
                player.completed=true;
                Require(!player.PayTask(map,true) && player.Stock.credits==19+total,"victory");
                var capped=new MissionContracts();
                Require(capped.Record(map,true,0) && !capped.Record(map,true,0) &&
                    capped.TotalCredits==MissionContracts.Credits(map,true),"level cap");
            }
            finally{Destroy(obj);}
        }
        Debug.Log($"Frontier / Mission rewards / OK / {names.Count} unique tasks, credits, duplicates, save, XP by class and cap");
    }
#endif

    private bool completed;

    int ordinaryThreat, bossThreat, defeated;
    public int Threat => bossThreat+(MissionTravel.Map==1?ordinaryThreat:(ordinaryThreat+1)/2);

    public void RecordDefeat(FoeDifficulty difficulty)
    {
        if(completed)return;
        if(difficulty==FoeDifficulty.Boss)bossThreat+=LootRules.Points(difficulty);
        else ordinaryThreat+=LootRules.Points(difficulty);
    }
    public bool BossFragment {get; private set;}
    public bool AntimatterForged {get; private set;}
    internal void CollectCache(int count)
    {
        if(completed)return;
        for(int i=0;i<count;i++)Salvage(true);
    }

    void Salvage(bool field=false)
    {
        var grade=BaseStock.Drop(Random.Range(0,10000));
        Drops[(int)grade]++;
        DropCount++;
        if(field && grade>=Grade.Rare && TryGetComponent(out PilotRadio radio))radio.Discovery();
    }

    public void CollectDrop(FoeDifficulty difficulty=FoeDifficulty.Standard)
    {
        if(completed)return;
        defeated++;
        if(difficulty==FoeDifficulty.Boss)BossFragment=true;
        int chance=MissionBalance.Chance(MissionTravel.Map,difficulty);
        if(chance==100 || Random.Range(0,100)<chance)Salvage(difficulty!=FoeDifficulty.Boss);
        RecordDefeat(difficulty);
    }

    public void CompleteRound(int materialsReward) => SettleVictory(materialsReward,null);

    void SettleVictory(int materialsReward,int? chestRoll)
    {
        if(completed)return;
        // Include optional objective rewards without counting the same kill twice.
        for(int i=defeated;i<materialsReward;i++)Salvage();
        completed=true;
        Chest=RoundChest.ForVictory(Gear,MissionTravel.Map,Level,Threat,chestRoll ?? Random.Range(0,100));
        AntimatterForged=BossFragment && Stock.AddFragment();
        if(AntimatterForged)
        {
            Drops[(int)Grade.Mythic]++;
            DropCount++;
        }
        Stock.Deposit(Drops,Chest,AntimatterForged);
        Storage.Settle(Gear,Chest);
        live.CopyTo(committed.classes, 0);
        SaveOutfit();
    }

    public static void FinishMission(PlayerHealth player,int defeats,int bonus,System.Action depart)
    {
        if(!player.TryGetComponent(out PlayerProgression progress))
        {
            Debug.LogError("Mission player has no progression component.",player);
            depart();
            return;
        }
        if(progress.completed)return;
        progress.CompleteRound(defeats+bonus);
        string name=MissionTravel.Name(MissionTravel.Map);
        RoundRewardsView.Show(progress.Chest,progress.Drops,progress.Level,progress.ExperienceEarned,
            defeats,LocalGameSettings.Text(name+"  /  Zwycięstwo",name+"  /  Victory"),
            LocalGameSettings.Text("Kontynuuj","Continue"),depart,career:progress);
    }

    public void GrantExperience(int amount)
    {
        if (completed || amount <= 0 || IsMaxLevel || live == null) return;
        int role = (int)Active;
        int previousLevel = live[role].level;
        earned[role] += live[role].Credit(amount, maxLevel, firstLevelThreshold, thresholdGrowthPercent);
        if (live[role].level != previousLevel) LevelChanged?.Invoke(previousLevel);
    }
}
}
