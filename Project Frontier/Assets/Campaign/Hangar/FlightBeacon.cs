namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// A floor reticle and a view-facing hologram, submitted together in one draw.
public sealed class FlightBeacon : MonoBehaviour
{
    static readonly int Phase = Shader.PropertyToID("_Phase");
    Material material;
    Mesh mesh;

    public static FlightBeacon Create()
    {
        var root = new GameObject("Frontier | Flight beacon", typeof(MeshFilter), typeof(MeshRenderer));
        var beacon = root.AddComponent<FlightBeacon>();
        var shader = Resources.Load<Shader>("FlightBeacon");
        if (!shader || !shader.isSupported)
        {
            Debug.LogError("Flight beacon shader unavailable");
            return beacon;
        }

        // xy gives the quad corners. z selects the floor or the hologram.
        beacon.mesh = new Mesh
        {
            name = "Flight beacon plates",
            vertices = new Vector3[] {
                new(-1,-1,0), new(-1,1,0), new(1,1,0), new(1,-1,0),
                new(-1,-1,1), new(-1,1,1), new(1,1,1), new(1,-1,1)
            },
            triangles = new[] {0,1,2, 0,2,3, 4,5,6, 4,6,7},
            bounds = new Bounds(Vector3.up*.9f, new Vector3(3.2f,2.4f,3.2f))
        };
        beacon.mesh.UploadMeshData(true);
        root.GetComponent<MeshFilter>().sharedMesh = beacon.mesh;
        beacon.material = new Material(shader) {name="Frontier / guidance hologram"};
        var renderer = root.GetComponent<MeshRenderer>();
        renderer.sharedMaterial = beacon.material;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        return beacon;
    }

    public void Pose(Vector3 worldGround, float seconds, float radius)
    {
        transform.position = worldGround;
        float r = Mathf.Max(.12f,radius);
        transform.localScale = new Vector3(r,1,r);
        if (material) material.SetFloat(Phase, Mathf.Repeat(seconds,1.2f)*(2*Mathf.PI/1.2f));
    }

    void OnDestroy()
    {
        if (mesh) Destroy(mesh);
        if (material) Destroy(material);
    }
}
}
