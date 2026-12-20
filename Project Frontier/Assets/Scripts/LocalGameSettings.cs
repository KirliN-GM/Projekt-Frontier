using UnityEngine;

public static class LocalGameSettings
{
    private const string Prefix = "Frontier_Options_";
    // Keep saved indices stable. All mobile presets use a scaled buffer
    // without changing screen MSAA when switching quality during play.
    private static readonly string[] QualityNames = { "Frontier Low", "Frontier High", "Frontier Ultra" };

#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
    public static bool English => Read("English", 0) != 0;
#else
    public static bool English => Read("English", 1) != 0;
#endif
    public static int Quality => Mathf.Clamp(Read("Quality", 1), 0, QualityNames.Length - 1);
    public static int Volume => Mathf.Clamp(Read("Volume", 100), 0, 100);
    public static int Sensitivity => Mathf.Clamp(Read("Sensitivity", 100), 50, 150);
    public static int MoveSensitivity { get; private set; } = 100;
    public static int LookX { get; private set; } = 100;
    public static int LookY { get; private set; } = 100;
    public static int LookZone { get; private set; } = 8;
    public static bool InvertLook { get; private set; }
    public static bool SeparateFire { get; private set; }
    public static bool AutoAim { get; private set; } = true;

    // Avoid querying PlayerPrefs per thumb, camera and trigger on every frame.
    // Older profiles supply the initial value for each independent gain.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    private static void LoadControls()
    {
        int initial = Sensitivity;
        MoveSensitivity = Mathf.Clamp(Read("MoveSensitivity", initial), 50, 150);
        LookX = Mathf.Clamp(Read("LookX", initial), 50, 150);
        LookY = Mathf.Clamp(Read("LookY", initial), 50, 150);
        LookZone = Mathf.Clamp(Read("LookZone", 8), 0, 30);
        InvertLook = Read("InvertLook", 0) != 0;
        SeparateFire = Read("SeparateFire", 0) != 0;
        AutoAim = Read("AutoAim", 1) != 0;
    }

    public static void SetAutoAim(bool automatic) => Set("AutoAim",automatic?1:0);
    public static void SetManualFire(bool separate)
    {
        PlayerPrefs.SetInt(Prefix+"AutoAim", 0);
        Set("SeparateFire", separate?1:0);
    }
    public static void ResetSticks()
    {
        PlayerPrefs.SetInt(Prefix+"LookX", 100);
        PlayerPrefs.SetInt(Prefix+"LookY", 100);
        PlayerPrefs.SetInt(Prefix+"MoveSensitivity", 100);
        PlayerPrefs.SetInt(Prefix+"LookZone", 8);
        Set("InvertLook", 0);
    }
    public static bool MusicMuted => Read("MusicMuted", 0) != 0;
    public static bool EffectsMuted => Read("EffectsMuted", 0) != 0;

    public static string Text(string polish, string english) => English ? english : polish;

    public static void Set(string option, int value)
    {
        PlayerPrefs.SetInt(Prefix + option, value);
        LoadControls();
        PlayerPrefs.Save();
    }

    public static void ApplyQuality()
    {
        bool mobile = Application.isMobilePlatform && !Application.isEditor;
        if (mobile && !PlayerPrefs.HasKey(Prefix + "Quality"))
        {
            int memory = SystemInfo.systemMemorySize;
            int cores = SystemInfo.processorCount;
            bool low = memory > 0 && (memory <= 3072 || (memory <= 4096 && cores > 0 && cores <= 4));
            Set("Quality", low ? 0 : 1);
        }

        int quality = Quality;
        int index = System.Array.IndexOf(QualitySettings.names, QualityNames[quality]);
        if (index >= 0 && index != QualitySettings.GetQualityLevel())
            QualitySettings.SetQualityLevel(index, true);

        // Mipmapped world textures use quarter, half or full linear resolution.
        int limit=2-quality;
        if(QualitySettings.globalTextureMipmapLimit!=limit)
            QualitySettings.globalTextureMipmapLimit=limit;
        QualitySettings.anisotropicFiltering=quality==0 ? AnisotropicFiltering.Disable :
            quality==1 ? AnisotropicFiltering.Enable : AnisotropicFiltering.ForceEnable;

        if (mobile)
            Application.targetFrameRate = quality == 0 ? 30 : 60;
    }

    public static void ApplyVolume()
    {
        AudioListener.volume = Volume / 100f;
    }

    private static int Read(string option, int fallback) => PlayerPrefs.GetInt(Prefix + option, fallback);
}
