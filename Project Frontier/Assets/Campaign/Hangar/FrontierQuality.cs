namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering.Universal;
using static LocalGameSettings;

public static class FrontierQuality
{
    public const int Count = 4;
    public static int Level { get; private set; } = 2;
    internal static int Detail => Level == 0 ? 0 : Level == 3 ? 2 : 1;
    static readonly string[] Pipelines = { "Frontier Low", "Frontier High", "Frontier Ultra" };
    static readonly int[] Scale = { 65, 72, 80, 94 };
    static readonly int[] Shadows = { 25, 36, 50, 65 };
    static readonly float[] Lod = { .65f, .85f, 1f, 1.3f };
    static UniversalRenderPipelineAsset original, medium;
    static bool Mobile => Application.isMobilePlatform && !Application.isEditor;
    static int Fps(int level) => level == 0 ? 30 : 60;

    internal static string Name(int level) => level switch
    {
        0 => Text("Niska", "Low"),
        1 => Text("Średnia", "Medium"),
        2 => Text("Wysoka", "High"),
        _ => "Ultra"
    };

    internal static string Summary(int level) =>
        Text("Skala 3D ", "3D scale ") + Scale[level] + "%" +
        Text("   •   Cienie ", "   •   Shadows ") + Shadows[level] + " m" +
        (Mobile ? Text("   •   Cel ", "   •   Target ") + Fps(level) + " FPS" : "");

    // Keep existing Low / High / Ultra saves (0 / 1 / 2) valid without migration.
    static int Encode(int level) => level == 1 ? 3 : level == 0 ? 0 : level - 1;
    static int Decode(int id) => id == 3 ? 1 : id == 0 ? 0 : id + 1;
    static int DefaultLevel()
    {
        if (!Mobile) return 2;
        int ram = SystemInfo.systemMemorySize, cores = SystemInfo.processorCount;
        if (ram > 0 && (ram <= 3072 || (ram <= 4096 && cores > 0 && cores <= 4))) return 0;
        return ram >= 6144 && cores >= 6 ? 2 : 1;
    }

    internal static void Select(int level)
    {
        level = Mathf.Clamp(level, 0, Count - 1);
        Apply(level);
        Set("Quality", Encode(level));
    }

    internal static void ApplySaved()
    {
        int saved = SavedQuality;
        Apply(saved >= 0 && saved < Count ? Decode(saved) : DefaultLevel());
    }

    // Never edit the shared URP source asset. Restore the High slot before
    // switching presets, leaving Play Mode or reloading scripts.
    static void ReleaseMedium()
    {
        Application.quitting -= ReleaseMedium;
#if UNITY_EDITOR
        UnityEditor.AssemblyReloadEvents.beforeAssemblyReload -= ReleaseMedium;
#endif
        if (medium && QualitySettings.renderPipeline == medium)
            QualitySettings.renderPipeline = original;
        if (medium) Object.Destroy(medium);
        medium = original = null;
    }

    static void Apply(int level)
    {
        if (medium && level != 1) ReleaseMedium();
        Level = level;
        int index = System.Array.IndexOf(QualitySettings.names, Pipelines[Detail]);
        if (index >= 0 && index != QualitySettings.GetQualityLevel())
            QualitySettings.SetQualityLevel(index, true);

        if (level == 1 && !medium && QualitySettings.renderPipeline is UniversalRenderPipelineAsset source)
        {
            original = source;
            medium = Object.Instantiate(source);
            medium.hideFlags = HideFlags.HideAndDontSave;
            medium.name = "Frontier Medium (runtime)";
            medium.renderScale = Scale[1] / 100f;
            medium.shadowDistance = Shadows[1];
            medium.maxAdditionalLightsCount = 2;
            QualitySettings.renderPipeline = medium;
            Application.quitting += ReleaseMedium;
#if UNITY_EDITOR
            UnityEditor.AssemblyReloadEvents.beforeAssemblyReload += ReleaseMedium;
#endif
        }
        QualitySettings.lodBias = Lod[level];
        int limit = 2 - Detail;
        if (QualitySettings.globalTextureMipmapLimit != limit)
            QualitySettings.globalTextureMipmapLimit = limit;
        QualitySettings.anisotropicFiltering = level == 0 ? AnisotropicFiltering.Disable :
            level == 3 ? AnisotropicFiltering.ForceEnable : AnisotropicFiltering.Enable;
        if (Mobile) Application.targetFrameRate = Fps(level);
    }

#if UNITY_EDITOR
    public static void Check()
    {
        int before = Level, saved = SavedQuality;
        try
        {
            int[] ids = { 0, 3, 1, 2 };
            foreach (int i in new[] { 0, 1, 2, 3, 1, 0 })
            {
                Apply(i);
                var asset = QualitySettings.renderPipeline as UniversalRenderPipelineAsset;
                if (Level != i || Encode(i) != ids[i] || Decode(ids[i]) != i || !asset ||
                    !Mathf.Approximately(asset.renderScale, Scale[i] / 100f) ||
                    !Mathf.Approximately(asset.shadowDistance, Shadows[i]) ||
                    !Mathf.Approximately(QualitySettings.lodBias, Lod[i]) ||
                    QualitySettings.globalTextureMipmapLimit != 2 - Detail || SavedQuality != saved)
                    throw new System.InvalidOperationException("Frontier / Quality / " + Name(i));
            }
        }
        finally { Apply(before); }
        Debug.Log("Frontier / Quality / OK / 4 profiles, URP, LOD, textures, legacy saves");
    }
#endif
}
}
