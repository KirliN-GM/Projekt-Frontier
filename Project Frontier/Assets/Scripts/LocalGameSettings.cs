using UnityEngine;

public static class LocalGameSettings
{
    private const string Prefix = "Frontier_Options_";
    private static readonly string[] QualityNames = { "Frontier Low", "Frontier Medium", "Frontier High" };

    public static bool English => Read("English", 1) != 0;
    public static int Quality => Mathf.Clamp(Read("Quality", 2), 0, QualityNames.Length - 1);
    public static int Volume => Mathf.Clamp(Read("Volume", 100), 0, 100);
    public static int Sensitivity => Mathf.Clamp(Read("Sensitivity", 100), 50, 150);
    public static bool MusicMuted => Read("MusicMuted", 0) != 0;
    public static bool EffectsMuted => Read("EffectsMuted", 0) != 0;

    public static string Text(string polish, string english) => English ? english : polish;

    public static void Set(string option, int value)
    {
        PlayerPrefs.SetInt(Prefix + option, value);
        PlayerPrefs.Save();
    }

    public static void ApplyQuality()
    {
        int index = System.Array.IndexOf(QualitySettings.names, QualityNames[Quality]);
        if (index >= 0 && index != QualitySettings.GetQualityLevel())
            QualitySettings.SetQualityLevel(index, true);
        // Mipmapped world textures use quarter, half or full linear resolution.
        int limit=2-Quality;
        if(QualitySettings.globalTextureMipmapLimit!=limit)
            QualitySettings.globalTextureMipmapLimit=limit;
        QualitySettings.anisotropicFiltering=Quality==0 ? AnisotropicFiltering.Disable :
            Quality==1 ? AnisotropicFiltering.Enable : AnisotropicFiltering.ForceEnable;
    }

    public static void ApplyVolume()
    {
        AudioListener.volume = Volume / 100f;
    }

    private static int Read(string option, int fallback) => PlayerPrefs.GetInt(Prefix + option, fallback);
}
