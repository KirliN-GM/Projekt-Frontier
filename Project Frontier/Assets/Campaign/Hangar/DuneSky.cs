namespace Frontier.Campaign
{
using UnityEngine;

// The atmosphere belongs to the surface excursion, not to the ship cameras.
public sealed class DuneSky : MonoBehaviour
{
    static readonly int CloudMip = Shader.PropertyToID("_CloudMip");
    Material sky, previousSky;
    Camera lens;
    CameraClearFlags previousClear;
    Color previousBackground;
    float previousFar;
    bool previousFog;
    int qualityLevel = -1;

    public void Build(Camera lens)
    {
        if (!lens || this.lens) return;
        this.lens = lens;
        previousSky = RenderSettings.skybox;
        previousFog = RenderSettings.fog;
        previousClear = lens.clearFlags;
        previousFar = lens.farClipPlane;
        previousBackground = lens.backgroundColor;
        lens.farClipPlane = 520;
        RenderSettings.fog = false;

        var shader = Resources.Load<Shader>("DuneSky");
        var clouds = Resources.Load<Texture2D>("DuneClouds");
        if (!shader || !shader.isSupported || !clouds)
        {
            // Keep a bright horizon if a graphics backend rejects the sky pass.
            lens.clearFlags = CameraClearFlags.SolidColor;
            lens.backgroundColor = new Color(.22f, .52f, .84f);
            return;
        }
        sky = new Material(shader) { name = "Dune daylight" };
        sky.SetTexture("_Clouds", clouds);
        Update();
        RenderSettings.skybox = sky;
        lens.clearFlags = CameraClearFlags.Skybox;
    }

    void Update()
    {
        if (!sky || QualitySettings.GetQualityLevel() == qualityLevel) return;
        qualityLevel = QualitySettings.GetQualityLevel();
        int quality = LocalGameSettings.Quality;
        sky.SetFloat(CloudMip, quality == 0 ? 1.8f : quality == 1 ? .65f : 0f);
    }

    void OnDestroy()
    {
        if (lens)
        {
            lens.clearFlags = previousClear;
            lens.backgroundColor = previousBackground;
            lens.farClipPlane = previousFar;
            RenderSettings.fog = previousFog;
        }
        if (!sky) return;
        if (RenderSettings.skybox == sky) RenderSettings.skybox = previousSky;
        Destroy(sky);
    }
}
}
