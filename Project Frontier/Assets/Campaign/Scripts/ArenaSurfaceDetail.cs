namespace Frontier.Campaign
{
using UnityEngine;

[DisallowMultipleComponent]
public sealed class ArenaSurfaceDetail : MonoBehaviour
{
    [SerializeField] private MeshFilter[] panels;
    [SerializeField] private Material antennaMetal;
    [SerializeField] private Material antennaTrim;

    private Mesh panelMesh;
    private Mesh dishMesh;

    private void Awake()
    {
        panelMesh = CreateBeveledPanel();
        foreach (MeshFilter panel in panels)
        {
            if (panel != null)
                panel.sharedMesh = panelMesh;
        }

        if (antennaMetal != null && antennaTrim != null)
            AddRelayDish();
    }

    private void OnDestroy()
    {
        if (panelMesh != null)
            Destroy(panelMesh);
        if (dishMesh != null)
            Destroy(dishMesh);
    }

    private void AddRelayDish()
    {
        var mount = new GameObject("Parabolic Relay Dish").transform;
        mount.SetParent(transform, false);
        mount.localPosition = new Vector3(0.30f, 1.65f, -0.07f);
        mount.localRotation = Quaternion.Euler(30f, -23f, 0f);

        const int sides = 24;
        const int rings = 5;
        const float radius = 0.39f;
        const float depth = 0.15f;
        var vertices = new Vector3[1 + sides * rings];
        var uvs = new Vector2[vertices.Length];
        uvs[0] = new Vector2(0.5f, 0.5f);
        var triangles = new int[sides * (1 + (rings - 1) * 2) * 6];
        int offset = 0;
        for (int ring = 1; ring <= rings; ring++)
        {
            float t = (float)ring / rings;
            int first = 1 + (ring - 1) * sides;
            for (int side = 0; side < sides; side++)
            {
                float angle = side * Mathf.PI * 2f / sides;
                Vector2 direction = new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
                int index = first + side;
                int next = first + (side + 1) % sides;
                vertices[index] = new Vector3(direction.x * radius * t, direction.y * radius * t, depth * t * t);
                uvs[index] = new Vector2(0.5f, 0.5f) + direction * (0.5f * t);
                if (ring == 1)
                    AddDoubleSided(triangles, ref offset, 0, index, next);
                else
                {
                    AddDoubleSided(triangles, ref offset, index - sides, index, next);
                    AddDoubleSided(triangles, ref offset, index - sides, next, next - sides);
                }
            }
        }

        // Separate vertices on the reverse side retain the correct lighting normals.
        var doubledVertices = new Vector3[vertices.Length * 2];
        var doubledUvs = new Vector2[uvs.Length * 2];
        vertices.CopyTo(doubledVertices, 0);
        vertices.CopyTo(doubledVertices, vertices.Length);
        uvs.CopyTo(doubledUvs, 0);
        uvs.CopyTo(doubledUvs, uvs.Length);
        for (int i = 0; i < triangles.Length; i += 6)
        {
            triangles[i + 3] += vertices.Length;
            triangles[i + 4] += vertices.Length;
            triangles[i + 5] += vertices.Length;
        }

        dishMesh = new Mesh { name = "Relay Dish", vertices = doubledVertices, uv = doubledUvs, triangles = triangles };
        dishMesh.RecalculateNormals();
        mount.gameObject.AddComponent<MeshFilter>().sharedMesh = dishMesh;
        mount.gameObject.AddComponent<MeshRenderer>().sharedMaterial = antennaMetal;

        var feed = new GameObject("Dish Feed").transform;
        feed.SetParent(mount, false);
        feed.localPosition = new Vector3(0f, 0f, 0.20f);
        feed.localScale = new Vector3(0.065f, 0.065f, 0.34f);
        feed.gameObject.AddComponent<MeshFilter>().sharedMesh = panelMesh;
        feed.gameObject.AddComponent<MeshRenderer>().sharedMaterial = antennaTrim;
    }

    private static void AddDoubleSided(int[] triangles, ref int offset, int a, int b, int c)
    {
        triangles[offset++] = a;
        triangles[offset++] = b;
        triangles[offset++] = c;
        triangles[offset++] = a;
        triangles[offset++] = c;
        triangles[offset++] = b;
    }

    private static Mesh CreateBeveledPanel()
    {
        const float core = 0.405f;
        const float bevel = 0.095f;
        float[] grid = { -0.5f, -core, core, 0.5f };
        Vector3[] normals = { Vector3.right, Vector3.left, Vector3.up, Vector3.down, Vector3.forward, Vector3.back };
        var vertices = new Vector3[6 * 16];
        var vertexNormals = new Vector3[vertices.Length];
        var uvs = new Vector2[vertices.Length];
        var triangles = new int[6 * 9 * 6];
        int cursor = 0;
        for (int face = 0; face < normals.Length; face++)
        {
            Vector3 normal = normals[face];
            Vector3 up = Mathf.Abs(normal.y) > 0.5f ? Vector3.forward : Vector3.up;
            Vector3 right = Vector3.Cross(up, normal);
            int start = face * 16;
            for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
            {
                Vector3 point = normal * 0.5f + right * grid[x] + up * grid[y];
                Vector3 inner = new Vector3(Mathf.Clamp(point.x, -core, core),
                    Mathf.Clamp(point.y, -core, core), Mathf.Clamp(point.z, -core, core));
                int index = start + y * 4 + x;
                Vector3 rounded = (point - inner).normalized;
                vertices[index] = inner + rounded * bevel;
                vertexNormals[index] = rounded;
                uvs[index] = new Vector2(grid[x] + 0.5f, grid[y] + 0.5f);

                if (x == 3 || y == 3)
                    continue;

                triangles[cursor++] = index;
                triangles[cursor++] = index + 1;
                triangles[cursor++] = index + 4;
                triangles[cursor++] = index + 1;
                triangles[cursor++] = index + 5;
                triangles[cursor++] = index + 4;
            }
        }

        var mesh = new Mesh { name = "Beveled Arena Panel", vertices = vertices, normals = vertexNormals,
            uv = uvs, triangles = triangles };
        mesh.RecalculateBounds();
        return mesh;
    }
}
}
