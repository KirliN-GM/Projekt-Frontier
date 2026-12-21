#if UNITY_EDITOR
namespace Frontier.Campaign
{
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

public sealed partial class HangarCamera
{
    const string CoverTest = "Frontier/Test przezroczystości pomostów";

    [MenuItem(CoverTest, true)]
    static bool CanTestCover() => EditorApplication.isPlaying && !EditorApplication.isCompiling;

    // A real URP render on an isolated layer tests the same materials as
    // the bridge grating and industrial walls, including their depth writes.
    [MenuItem(CoverTest)]
    public static void VerifyCoverFade()
    {
        if (!CanTestCover()) return;
        const int size = 96, layer = 30;
        var oldTarget = RenderTexture.active;
        var oldMarker = Shader.GetGlobalVector(Marker);
        var oldRay = Shader.GetGlobalVector(CoverRay);
        var asyncBefore = ShaderUtil.allowAsyncCompilation;
        var root = new GameObject("Cover test") { hideFlags = HideFlags.HideAndDontSave };
        var camera = root.AddComponent<Camera>();
        camera.enabled = false;
        var frame = RenderTexture.GetTemporary(size, size, 24, RenderTextureFormat.ARGB32);
        var pixels = new Texture2D(size, size, TextureFormat.RGBA32, false);
        Material material = null;
        static void Check(bool success, string label)
        {
            if (!success) throw new System.InvalidOperationException("Frontier / Cover / " + label);
        }
        try
        {
            ShaderUtil.allowAsyncCompilation = false;
            camera.clearFlags = CameraClearFlags.SolidColor;
            camera.backgroundColor = Color.green;
            camera.cullingMask = 1 << layer;
            camera.nearClipPlane = .05f;
            camera.farClipPlane = 32;
            camera.targetTexture = frame;
            camera.aspect = 1;
            camera.allowHDR = camera.allowMSAA = camera.useOcclusionCulling = false;
            var data = camera.GetUniversalAdditionalCameraData();
            data.renderPostProcessing = data.renderShadows = false;
            var request = new UniversalRenderPipeline.SingleCameraRequest { destination = frame };
            var actor = new Vector3(0, 900, -450);
            var panel = GameObject.CreatePrimitive(PrimitiveType.Cube);
            panel.transform.SetParent(root.transform, false);
            panel.layer = layer;
            var renderer = panel.GetComponent<MeshRenderer>();
            var solid = panel.GetComponent<BoxCollider>();
            bool Open(int x)
            {
                var c = pixels.GetPixel(x, size / 2);
                return c.g > .85f && c.r < .10f && c.b < .10f;
            }
            void Capture(bool open, string label)
            {
                RenderPipeline.SubmitRenderRequest(camera, request);
                RenderTexture.active = frame;
                pixels.ReadPixels(new Rect(0, 0, size, size), 0, 0, false);
                RenderTexture.active = oldTarget;
                Check(Open(size / 2) == open, label);
            }
            foreach (string key in new[] { "ColonyWorks", "HeliosAlloy" })
            {
                var shader = Resources.Load<Shader>(key);
                Check(shader && shader.isSupported, key);
                renderer.sharedMaterial = material = new Material(shader);
                PlaceOverhead(camera.transform, actor, actor.y - 1, Quaternion.identity);
                camera.transform.LookAt(actor);
                camera.fieldOfView = 52;
                panel.transform.SetPositionAndRotation(actor + Vector3.up * (GantryGuard.Rise - 1), Quaternion.identity);
                panel.transform.localScale = new Vector3(18, .24f, 18);
                Physics.SyncTransforms();
                SetCover(actor, camera.transform.position, true, true);
                Capture(true, key + " TOP");
                Check(!Open(5), key + " outside aperture");
                Check(solid.Raycast(new Ray(actor, Vector3.up), out _, 6), key + " bullet blocking");
                SetCover(actor + Vector3.up * GantryGuard.Rise, camera.transform.position, true, true);
                Capture(false, key + " supporting deck");
                camera.transform.position = actor + new Vector3(.88f, 1.24f, -3.05f);
                camera.transform.LookAt(actor);
                panel.transform.SetPositionAndRotation((actor + camera.transform.position) * .5f, camera.transform.rotation);
                panel.transform.localScale = new Vector3(6, 6, .12f);
                SetCover(actor, camera.transform.position, false, true);
                Capture(true, key + " shoulder");
                SetCover(actor, camera.transform.position, false, false);
                Capture(false, key + " first person");
                SetCover(actor, camera.transform.position, false, true);
                ResetCover();
                Capture(false, key + " mission exit");
                renderer.sharedMaterial = null;
                DestroyImmediate(material);
            }
            Debug.Log("Frontier / Cover / OK / URP, grating and alloy, TOP, shoulder, FPS, solid deck, collision and exit");
        }
        finally
        {
            ShaderUtil.allowAsyncCompilation = asyncBefore;
            Shader.SetGlobalVector(Marker, oldMarker);
            Shader.SetGlobalVector(CoverRay, oldRay);
            camera.targetTexture = null;
            RenderTexture.active = oldTarget;
            RenderTexture.ReleaseTemporary(frame);
            if (material) DestroyImmediate(material);
            DestroyImmediate(pixels);
            DestroyImmediate(root);
            Physics.SyncTransforms();
        }
    }
}
}
#endif
