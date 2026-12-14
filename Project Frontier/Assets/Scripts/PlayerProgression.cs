using UnityEngine;

[DefaultExecutionOrder(-100)]
public sealed class PlayerProgression : MonoBehaviour
{
    [SerializeField, Min(1)] private int firstLevelThreshold = 100;
    [SerializeField, Min(0f)] private float thresholdGrowthPercent = 8f;

    [SerializeField, Min(1)] private int maxLevel = 100;

    public event System.Action<int> LevelChanged;
    public bool IsMaxLevel => Level >= maxLevel;
    public int Level { get; private set; } = 1;
    public int Experience { get; private set; }

    public long ExperienceEarned { get; private set; }
    public int Materials { get; private set; }

    private const string SavedProgressKey = "Frontier_CompletedCharacter_v1";

    [System.Serializable]
    private sealed class CompletedCharacter
    {
        public int level;
        public int experience;
        public int materials;
    }

    private void Awake()
    {
        string json = PlayerPrefs.GetString(SavedProgressKey, "");
        if (string.IsNullOrEmpty(json))
            return;

        try
        {
            CompletedCharacter saved = JsonUtility.FromJson<CompletedCharacter>(json);
            if (saved == null)
                return;

            Level = Mathf.Clamp(saved.level, 1, maxLevel);
            Experience = IsMaxLevel ? 0 : Mathf.Clamp(saved.experience, 0, ExperienceToNextLevel - 1);
            Materials = Mathf.Max(0, saved.materials);
        }
        catch (System.ArgumentException)
        {
            Debug.LogWarning("Saved character data could not be read.", this);
        }
    }

    private bool completed;

    public void CompleteRound(int materialsReward)
    {
        if (completed) return;
        completed = true;
        Materials += materialsReward;
        var saved = new CompletedCharacter { level = Level, experience = Experience, materials = Materials };
        PlayerPrefs.SetString(SavedProgressKey, JsonUtility.ToJson(saved));
        PlayerPrefs.Save();
    }


    public int ExperienceToNextLevel
    {
        get
        {
            double threshold = firstLevelThreshold *
                System.Math.Pow(1d + thresholdGrowthPercent / 100d, Level - 1);
            return (int)System.Math.Clamp(System.Math.Round(threshold), 1d, int.MaxValue);
        }
    }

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
