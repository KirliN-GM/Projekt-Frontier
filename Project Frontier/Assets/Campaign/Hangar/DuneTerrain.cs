namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// The physical ribbon and each row of sand use the same local terraced floor.
[DisallowMultipleComponent]
public sealed class DuneTerrain : MonoBehaviour
{
    Material sand;
    Mesh ribbon;
    Mesh[] strips;

    // The miner's tyre gauge is 2.4 m. Each spur is tangent to the parked
    // vehicle at its endpoint. The signed offsets are relative to the road.
    static readonly Vector3[] Parking =
    {
        new Vector3(7,25,-20), new Vector3(-7,36,8), new Vector3(6,68,35),
        new Vector3(8,133,6), new Vector3(-8,191,-10)
    };

    static readonly float[] Cross =
    {
        -272,-214,-168,-127,-97,-74,-58,-47,-38,-34,-31,-28,-24,-20,-16,-12,-8,-4,0,
        4,8,12,16,20,24,28,31,34,38,47,58,74,97,127,168,214,272
    };

    public void Build()
    {
        if (sand) return;
        sand = new Material(Resources.Load<Shader>("DuneSand")) { name = "Aeolian sand and ochre" };
        sand.SetTexture("_Field", Resources.Load<Texture2D>("DuneSandField"));
        sand.SetTexture("_Tread", Resources.Load<Texture2D>("DuneSandTread"));

        var ground = new GameObject("Basin | Ground") { layer = LayerMask.NameToLayer("Ground") };
        ground.transform.SetParent(transform, false);
        // Two triangles per metre. No invisible horizontal floor intersecting
        // the passage and no full decorative sand mesh cooked by physics.
        var points = new Vector3[301*2];
        var tris = new int[300*6];
        for(int i=0;i<=300;i++)
        {
            float z=i-25, y=KhepriRoute.Floor(z);
            int n=2*i, t=6*i;
            points[n]=new Vector3(-35,y,z);
            points[n+1]=new Vector3(35,y,z);
            if(i==300) break;
            tris[t]=n; tris[t+1]=n+2; tris[t+2]=n+1;
            tris[t+3]=n+1; tris[t+4]=n+2; tris[t+5]=n+3;
        }
        ribbon=new Mesh {name="Khepri / elevation",vertices=points,triangles=tris};
        ground.AddComponent<MeshCollider>().sharedMesh=ribbon;
        ribbon.UploadMeshData(true);

        // Independent, watertight strips for culling in the overhead view.
        strips = new Mesh[8];
        Strip(0, -25, -12, 16);
        for (int i = 0; i < 6; i++) Strip(i + 1, i * 50 - 25, 1, 50);
        Strip(7, 275, 12, 16);
    }

    static float Road(float z) => DuneWorld.Center(Mathf.Clamp(z, -14, 264))
        + .86f * Mathf.Sin(z * .111f) + .36f * Mathf.Sin(z * .247f);

    static float Dune(float x, float z, float center, float width)
    {
        float edge = Mathf.Max(Mathf.Abs(x - center) - width - 4.5f, Mathf.Max(-16 - z, z - 266));
        if (edge <= 0) return 0;
        float dune = Mathf.PerlinNoise(27 + x * .027f, 53 + z * .024f);
        float wind = Mathf.Sin(.13f * x - .078f * z + dune * 5);
        return (dune * 5.3f + wind * 1.21f - .8f) * Mathf.SmoothStep(0, 1, edge / 18);
    }

    // Auxiliary coordinates are precomputed per row, so the second set of
    // tracks does not need a per-pixel search or repeated trigonometry.
    static Vector3 Spur(float z)
    {
        for (int i = 0; i < Parking.Length; i++)
        {
            Vector3 p = Parking[i];
            float length = i == 1 ? 7 : 17;
            float dz = z - p.y;
            if (dz < -length || dz > 2) continue;
            float finish = DuneWorld.Center(p.y) + p.x;
            float tangent = Mathf.Tan(p.z * Mathf.Deg2Rad);
            float before = Mathf.Max(0, -dz - 1);
            float k = before / (length - 1);
            float bend = k * k * (3 - 2 * k);
            float at = Mathf.Lerp(finish + dz * tangent, Road(z), bend);
            float fade = Mathf.SmoothStep(0, 1, (dz + length) / 3) * Mathf.Clamp01(2 - dz);
            return new Vector3(at, Mathf.Lerp(Mathf.Cos(p.z * Mathf.Deg2Rad), 1, bend), fade);
        }
        return new Vector3(Road(z), 1, 0);
    }

    void Strip(int index, float start, float step, int rows)
    {
        int count = Cross.Length;
        var vertices = new Vector3[count * (rows + 1)];
        var road = new Vector2[vertices.Length];
        var spur = new Vector2[vertices.Length];
        var masks = new Color32[vertices.Length];
        var triangles = new int[rows * (count - 1) * 6];
        int tri = 0;
        for (int row = 0; row <= rows; row++)
        {
            float z = start + step * row;
            float level = KhepriRoute.Floor(z);
            float zc = Mathf.Clamp(z, -14, 264);
            float x0 = DuneWorld.Center(zc);
            float width = DuneWorld.HalfWidth(zc);
            float path = Road(zc);
            float derivative = (Road(zc + 1) - Road(zc - 1)) * .5f;
            float gauge = 1 / Mathf.Sqrt(1 + derivative * derivative);
            float traffic = Mathf.Clamp01((z + 11) * .14f) * Mathf.Clamp01((221 - z) * .070f);
            float rust = Mathf.SmoothStep(0, 1, (z - 37) / 95) - .42f * Mathf.SmoothStep(0, 1, (z - 180) / 48);
            Vector3 turn = Spur(z);
            for (int col = 0; col < count; col++)
            {
                int i = row * count + col;
                float x = Cross[col];
                float shelf=level*(1-Mathf.SmoothStep(0,1,(Mathf.Abs(x)-38)/48));
                vertices[i] = new Vector3(x, shelf+Dune(x,z,x0,width), z);
                road[i] = new Vector2((x - path) * gauge, (x - x0) / width);
                spur[i] = new Vector2((x - turn.x) * turn.y, turn.z);
                masks[i] = new Color(rust, traffic, 0, 1);
                if (row == rows || col + 1 == count) continue;
                int a = i, b = i + count;
                if (step < 0) { a = i + count; b = i; }
                triangles[tri++] = a; triangles[tri++] = b; triangles[tri++] = a + 1;
                triangles[tri++] = a + 1; triangles[tri++] = b; triangles[tri++] = b + 1;
            }
        }

        var mesh = strips[index] = new Mesh { name = "Basin " + index };
        mesh.vertices = vertices;
        mesh.uv = road;
        mesh.uv2 = spur;
        mesh.colors32 = masks;
        mesh.triangles = triangles;
        mesh.RecalculateNormals();
        mesh.UploadMeshData(true);
        var go = new GameObject(mesh.name, typeof(MeshFilter), typeof(MeshRenderer));
        go.transform.SetParent(transform, false);
        go.GetComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = go.GetComponent<MeshRenderer>();
        renderer.sharedMaterial = sand;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
    }

    void OnDestroy()
    {
        if (strips != null)
            foreach (Mesh mesh in strips)
                if (mesh) Destroy(mesh);
        if (sand) Destroy(sand);
        if (ribbon) Destroy(ribbon);
    }
}
}
