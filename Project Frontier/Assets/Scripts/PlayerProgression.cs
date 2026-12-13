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

    private static (string ScenePath, int Level, int Experience, int Materials)? pendingRestart;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    private static void ClearPendingRestart() => pendingRestart = null;

    private void Awake()
    {
        if (!pendingRestart.HasValue || pendingRestart.Value.ScenePath != gameObject.scene.path)
            return;

        var saved = pendingRestart.Value;
        pendingRestart = null;
        Level = saved.Level;
        Experience = saved.Experience;
        Materials = saved.Materials;
    }

    public void AddMaterials(int amount) => Materials += amount;

    public void KeepForRoundRestart()
    {
        pendingRestart = (gameObject.scene.path, Level, Experience, Materials);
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
        if (amount <= 0 || IsMaxLevel)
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
