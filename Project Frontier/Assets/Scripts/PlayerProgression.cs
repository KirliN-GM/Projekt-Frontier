using UnityEngine;

public sealed class PlayerProgression : MonoBehaviour
{
    [SerializeField, Min(1)] private int firstLevelThreshold = 100;
    [SerializeField, Min(0f)] private float thresholdGrowthPercent = 8f;

    [SerializeField, Min(1)] private int maxLevel = 100;

    public event System.Action<int> LevelChanged;
    public bool IsMaxLevel => Level >= maxLevel;
    public int Level { get; private set; } = 1;
    public int Experience { get; private set; }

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

        Experience = IsMaxLevel ? 0 : (int)remaining;
        if (Level != previousLevel)
            LevelChanged?.Invoke(previousLevel);
    }
}
