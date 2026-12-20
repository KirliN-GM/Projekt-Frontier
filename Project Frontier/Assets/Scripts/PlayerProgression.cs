using UnityEngine;

[DefaultExecutionOrder(-100)]
public sealed class PlayerProgression : MonoBehaviour
{
    [SerializeField, Min(1)] private int firstLevelThreshold = 1000;
    [SerializeField, Min(1)] private int thresholdStep = 125;

    [SerializeField, Min(1)] private int maxLevel = 100;

    public event System.Action<int> LevelChanged;
    public bool IsMaxLevel => Level >= maxLevel;
    public int Level { get; private set; } = 1;
    public int Experience { get; private set; }

    public long ExperienceEarned { get; private set; }
    public int Materials { get; private set; }

    internal const string SavedProgressKey = "Frontier_CompletedCharacter_v1";

    [System.Serializable]
    internal sealed class CompletedCharacter
    {
        public int level;
        public int experience;
        public int materials;
        public int threshold;
        public int stockVersion;
        public BaseStock stock;
        public int[] levels, xp;
    }

    private int[] levels = {1,1,1,1};
    private int[] xp = new int[4];
    private int CurrentClass => Gear == null || Gear.role==FrontierRole.Heavy ? 0 : (int)Gear.role;

    public void LoadSelectedClass()
    {
        Level=Mathf.Clamp(levels[CurrentClass],1,maxLevel);
        Experience=IsMaxLevel?0:Mathf.Clamp(xp[CurrentClass],0,ExperienceToNextLevel-1);
        ExperienceEarned=0;
    }

    private void SaveProgress()
    {
        levels[CurrentClass]=Level;
        xp[CurrentClass]=Experience;
        var saved=new CompletedCharacter {level=Level,experience=Experience,threshold=ExperienceToNextLevel,
            materials=Materials,stockVersion=1,stock=Stock,levels=levels,xp=xp};
        PlayerPrefs.SetString(SavedProgressKey,JsonUtility.ToJson(saved));
    }

    private void Awake()
    {
        LoadProgress();
        Gear?.Restore(Level);
    }

    private void LoadProgress()
    {
        var library = Resources.Load<GearLibrary>("GearLibrary");
        if (library) { Gear = GearBag.Load(library); Gear.stock=Stock; }
        string json = PlayerPrefs.GetString(SavedProgressKey, "");
        if (string.IsNullOrEmpty(json))
            return;

        try
        {
            CompletedCharacter saved = JsonUtility.FromJson<CompletedCharacter>(json);
            if (saved == null)
                return;

            Level = Mathf.Clamp(saved.level, 1, maxLevel);
            // Old saves used a rounded 8% curve. Preserve the fraction of the current level.
            int previous = saved.threshold > 0 ? saved.threshold :
                (int)System.Math.Round(100 * System.Math.Pow(1.08, Level - 1));
            long scaled = (long)saved.experience * ExperienceToNextLevel / previous;
            Experience = IsMaxLevel ? 0 : (int)System.Math.Clamp(scaled, 0L, ExperienceToNextLevel - 1L);
            Materials = Mathf.Max(0, saved.materials);
            // JsonUtility can create an empty nested object even if the old save lacks this field.
            if (saved.stockVersion >= 1 && saved.stock?.materials?.Length == 6 && saved.stock.armor?.Length == 6)
                Stock = saved.stock;
            else Stock.materials[0] = Materials;
            Stock.PrepareArmor();
            if(Gear!=null) Gear.stock=Stock;
            if(saved.levels?.Length==4 && saved.xp?.Length==4)
            {
                levels=saved.levels;
                xp=saved.xp;
                LoadSelectedClass();
            }
            else
            {
                // Capture the original role before a lobby switch can move the old XP.
                PlayerPrefs.SetString(SavedProgressKey+"_beforeClasses",json);
                SaveProgress();
                PlayerPrefs.Save();
            }
        }
        catch (System.ArgumentException)
        {
            Debug.LogWarning("Saved character data could not be read.", this);
        }
    }

    // Continue using the same stock record to preserve per-piece armor and
    // material variants. Old class XP is only read during the one-time merge.
    internal static CompletedCharacter SavedCharacter(string json)
    {
        if(!string.IsNullOrEmpty(json)) return JsonUtility.FromJson<CompletedCharacter>(json);
        return new CompletedCharacter {level=1,threshold=1000,levels=new[]{1,1,1,1},xp=new int[4]};
    }

    internal static BaseStock ReadStock(CompletedCharacter saved)
    {
        var stock=saved.stock;
        if(saved.stockVersion<1 || stock?.materials?.Length!=6 || stock.armor?.Length!=6)
        {
            stock=new BaseStock();
            stock.materials[0]=Mathf.Max(0,saved.materials);
        }
        stock.PrepareArmor();
        return stock;
    }

    internal static void WriteStock(BaseStock stock)
    {
        var saved=SavedCharacter(PlayerPrefs.GetString(SavedProgressKey,""));
        saved.stockVersion=1;
        saved.stock=stock;
        saved.materials=stock.TotalMaterials;
        PlayerPrefs.SetString(SavedProgressKey,JsonUtility.ToJson(saved));
    }

    public void SaveOutfit()
    {
        WriteStock(Stock);
        PlayerPrefs.Save();
    }

    private bool completed;
    public GearBag Gear { get; private set; }
    public BaseStock Stock { get; private set; } = new BaseStock();
    public RoundChest Chest { get; private set; }
    public int[] Drops { get; } = new int[6];
    public int DropCount { get; private set; }
    public int LastDrop { get; private set; } = -1;
    public int Threat { get; private set; }

    public void RecordDefeat(FoeDifficulty difficulty)
    {
        if(!completed)Threat+=LootRules.Points(difficulty);
    }

    public void CollectDrop(FoeDifficulty difficulty=FoeDifficulty.Standard)
    {
        if (completed) return;
        LastDrop = (int)BaseStock.Drop(Random.Range(0,10000));
        Drops[LastDrop]++;
        DropCount++;
        RecordDefeat(difficulty);
    }

    public void CompleteRound()
    {
        if (completed) return;
        completed = true;
        // Repeating an Arena round must never unlock another campaign destination.
        int map=gameObject.scene.name=="Arena_Posterunek"?2:1;
        Chest = new RoundChest(Gear,map,Level,Threat);
        Stock.Deposit(Drops, Chest);
        Materials = Stock.TotalMaterials;
        SaveProgress();
        Gear.Save();
    }

    public int ExperienceToNextLevel => firstLevelThreshold + thresholdStep * (Level - 1);

    public void GrantExperience(int amount)
    {
        if (completed || amount <= 0 || IsMaxLevel)
            return;

        int previousLevel = Level;
        long remaining = (long)Experience + amount;
        int threshold = ExperienceToNextLevel;

        while (!IsMaxLevel && remaining >= threshold)
        {
            remaining -= threshold;
            Level++;
            threshold = ExperienceToNextLevel;
        }

        ExperienceEarned += IsMaxLevel ? amount - remaining : amount;
        Experience = IsMaxLevel ? 0 : (int)remaining;
        if (Level != previousLevel)
            LevelChanged?.Invoke(previousLevel);
    }
}
