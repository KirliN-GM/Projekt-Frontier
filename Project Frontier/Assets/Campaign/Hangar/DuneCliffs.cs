namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The playable bank is an unbroken folded sheet tied to the same spline as
// the collision fence. Free-standing outcrops and talus break up its outline.
public sealed class DuneCliffs : MonoBehaviour
{
    const float South = -14, North = 264;
    const int Sectors = 11;
    const float Span = (North - South) / Sectors;

    readonly List<Mesh> owned = new List<Mesh>(40);
    readonly List<Vector3> vertices = new List<Vector3>(5300);
    readonly List<Color32> tones = new List<Color32>(5300);
    readonly List<int> indices = new List<int>(19000);
    readonly Vector2[] rim = new Vector2[12];
    readonly float[] lip = new float[12];
    readonly Vector3[] layer = new Vector3[12];
    readonly float[] lightAtRim = new float[12];
    readonly float[] flutes = new float[12];
    readonly System.Random weather = new System.Random(7043);
    bool horizon;
    readonly System.Random rng = new System.Random(184352);
    Material sandstone;

    float Range(float min, float max) => min + (max - min) * (float)rng.NextDouble();
    static float Noise(float t, float seed) => Mathf.Clamp01(Mathf.PerlinNoise(t + 38.32f, seed));
    static float Bank(int side, float z) => DuneWorld.Center(z) + side * DuneWorld.HalfWidth(z);

    public void Build()
    {
        if (sandstone) return;
        sandstone = new Material(Resources.Load<Shader>("DuneCliffSurface")) { name = "Ochre formation" };
        sandstone.SetTexture("_Stone", Resources.Load<Texture2D>("DuneCliffRelief"));

        for (int side = -1; side <= 1; side += 2)
        {
            for (int i = 0; i < Sectors; ++i)
            {
                float start = South + i * Span;
                Wall(side, start, start + Span, false);
                Flush("Gully");
            }
            float stop = side > 0 ? North : South;
            Wall(side, Bank(-1, stop) - 5, Bank(1, stop) + 5, true);
            Flush("Rim");

            // Three planes of silhouettes. The valley stays open above the
            // main route. The far spires are separated so the sky shows through.
            horizon = true;
            for (int k = 0; k < 5; k++)
            {
                float z0 = South - 32 + k * 72;
                for (int j = 0; j < 5; ++j)
                {
                    float z = z0 + 14 * j + Range(-4, 4);
                    float radius = Range(7, 17);
                    // The silhouette mesh has no collision. Keep its broad
                    // basal skirt (up to 1.50 radii) outside the new bank.
                    float x = side * (Range(33, 42) + radius*1.50f);
                    Monument(x, z, radius, Range(9, 17), Range(3, 10), 0);
                }
                for (int j = 0; j < 3; j++)
                {
                    float x = side * Range(59, 96);
                    float z = z0 + j * 24 + Range(-9, 9);
                    Massif(x, z, Range(13, 30));
                }
                for (int j = 0; j < 3; j++)
                    Monument(side * Range(100, 145), z0 + j * 24, Range(19, 40), Range(22, 38), Range(19, 48), 0);
                Flush("High desert");
            }

            // Iconic stacks visible down the canyon from the first and last basins.
            for (int i = -3; i <= 3; i++)
            {
                float x = i * 27 + Range(-6, 6);
                Massif(x, stop + side * Range(49, 88), Range(18, 35));
                Monument(x + Range(-10, 10), stop + side * Range(112, 149),
                    Range(18, 36), Range(15, 30), Range(21, 44), 0);
            }
            Flush("Outer range");
            horizon = false;
        }
    }

    static readonly float[] Elevation = { -.09f, .046f, .18f, .27f, .43f, .52f, .57f, .77f, .83f, .96f, 1, .84f, -.06f };
    static readonly float[] Cut = { .05f, .08f, .32f, .79f, 1.1f, 1.46f, 1.21f, 1.32f, 1.2f, 1.55f, 2.26f, 4.8f, 7 };
    static readonly float[] Occlusion = { .42f, .7f, .91f, .85f, .94f, .58f, .76f, .98f, .87f, 1, 1, .92f, .48f };

    static float Crest(int side, float u, bool cap)
    {
        float s = (side < 0 ? 9.83f : 53.75f) + (cap ? 8.44f : 0);
        float high = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.21f, .81f, Noise(u * .032f, s)));
        float step = Mathf.Floor(Noise(u * .122f, s + 3) * 5) * .19f;
        return (.88f + high * (cap ? 2.95f : 5.3f)) * (.68f + step);
    }

    void Wall(int side, float start, float end, bool cap)
    {
        int count = Mathf.CeilToInt((end - start) / .62f);
        int rows = Elevation.Length;
        float seed = (side < 0 ? 28.7f : 83.1f) + (cap ? 9.31f : 0);
        float back = side < 0 ? South : North;
        for (int i = 0; i <= count; i++)
        {
            float u = Mathf.Lerp(start, end, (float)i / count);
            float edge = cap ? back : Bank(side, u);
            float crest = Crest(side, u, cap);
            float wedge = Noise(u * .183f, seed);
            float grain = Noise(u * .91f, seed + 2.123f);
            float crack = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.62f, .9f, grain));
            float height = crest * (1.05f - crack * .41f);
            float vein = Noise(u * .071f, seed + 3.78f);
            var col = Color.Lerp(new Color(.49f, .259f, .20f), new Color(.86f, .566f, .35f), vein);
            float bench = Noise(u * .106f, seed + 23.67f);
            float tilt = (bench - .5f) * 1.4f;
            for (int j = 0; j < rows; j++)
            {
                float y = Elevation[j];
                float irregular = Noise(u * .563f, seed + j * 2.59f);
                float yoff = (irregular - .5f) * .064f;
                float depth = Cut[j] * (.55f + wedge * .87f) + (grain - .5f) * .58f;
                depth += (crack * .86f + irregular * .42f - .21f) * Mathf.Clamp01(y * 3);
                float v = edge + side * depth;
                float t = u + tilt * y + (irregular - .5f) * .23f;
                var point = cap ? new Vector3(t, 0, v) : new Vector3(v, 0, t);
                point.y = j == 0 || j == rows-1 ? -.46f : height * (y + yoff);
                float light = Occlusion[j] * (.92f + irregular * .13f) * (1 - .39f * crack);
                Add(point, col, light);
                if (i == 0 || j == 0) continue;
                int a = vertices.Count - 1 - rows - 1, b = a + 1, c = a + rows, d = c + 1;
                // Winding flips on the opposite bank and once more on the ends.
                if (side > 0 == cap) { Face(a,b,c); Face(c,b,d); }
                else { Face(a,c,b); Face(c,d,b); }
            }
        }

        for (float u = start + .7f; u < end; u += 2.38f)
        {
            float height = Crest(side, u, cap);
            float edge = cap ? back : Bank(side, u);
            float v = edge + side * 1.46f;
            DuneWorld.Shade(cap ? u : v, cap ? v : u, cap ? 1.5f : 1.72f,
                cap ? 1.72f : 1.5f, height * .8f);
        }

        // Buttresses sit just behind the sheet and occasionally break above
        // it. Smaller, collapsed rock spill runs along the foot of the wall.
        for (float u = start + 1; u < end; u += Range(3.1f, 6.7f))
        {
            float h = Crest(side, u, cap);
            float r = Range(1.7f, 3.6f), w = Range(.72f, 2.1f);
            float edge = cap ? back : Bank(side, u);
            float c = edge + side * (r + Range(.32f, 1.55f));
            float x = cap ? u : c, z = cap ? c : u;
            float peak = h * Range(.85f, 1.7f);
            Monument(x, z, cap ? w : r, cap ? r : w, peak, 1);
            if (peak > h) DuneWorld.Shade(x, z, cap ? w : r, cap ? r : w, peak * .91f);
        }

        for (float u = start; u < end; u += Range(.77f, 1.94f))
        {
            float r = Range(.18f, .84f);
            float edge = cap ? back : Bank(side, u);
            float c = edge + side * (.64f * r - .34f);
            float x = cap ? u : c, z = cap ? c : u;
            float h = r * Range(.54f, 1.84f);
            Stone(x, z, r, h);
            if (r > .39f) DuneWorld.Shade(x, z, r * .93f, r, h);
            int chips = Range(0, 1) > .55f ? 3 : 1;
            for (int i = 0; i < chips; ++i)
            {
                float reach = c - side * (r + Range(.11f, .68f));
                float a = u + Range(-.6f, .6f);
                float size = Range(.076f, .28f);
                Stone(cap ? a : reach, cap ? reach : a, size, size * Range(.43f, 1.19f));
            }
        }
    }

    void Massif(float x, float z, float height)
    {
        float r = Range(7, 16);
        Monument(x, z, r, r * 1.12f, height * .49f, 0);
        float span = r * Range(.3f, .7f);
        Monument(x, z, span * Range(.69f, 1.3f), span, height, 1);
        float a = Range(0, 6.28f);
        float needle = r * Range(.1f, .27f);
        Monument(x + Mathf.Cos(a) * r * .88f, z + Mathf.Sin(a) * r * .88f, needle, needle * 1.32f,
            height * Range(.58f, 1.13f), 1);
    }

    static readonly float[] Level = { 0, .19f, .36f, .44f, .52f, .83f, .94f, 1 };
    static readonly float[] MesaRadius = { 1.14f, .88f, .63f, .54f, .58f, .57f, .59f, .49f };
    static readonly float[] Plate = { .57f, .89f, .97f, .65f, .89f, 1, .92f, 1 };

    void Monument(float x, float z, float rx, float rz, float height, int form)
    {
        bool pillar = form == 1;
        int n = pillar ? 7 : 9;
        float offset = Range(0, 6.28f);
        var col = Color.Lerp(new Color(.49f, .252f, .19f), new Color(.85f, .54f, .32f), Range(.04f, .95f));
        float taper = pillar ? Range(-.12f, .24f) : Range(-.24f, .16f);
        float lx = Range(-.15f, .15f) * rx, lz = Range(-.15f, .15f) * rz;
        for (int i = 0; i < n; ++i)
        {
            float angle = offset + 6.283185f * (i + Range(-.19f, .19f)) / n;
            float mul = Range(.83f, 1.13f);
            rim[i] = new Vector2(Mathf.Cos(angle) * rx, Mathf.Sin(angle) * rz) * mul;
            lip[i] = Range(.92f, 1.052f);
            if (horizon)
            {
                // Large breaks in the skyline and narrower vertical slots.
                // Use a separate sequence so the playable banks never move.
                lip[i] = .8f + .065f * weather.Next(5) + .36f * (lip[i] - .98f);
                flutes[i] = Mathf.Lerp(.64f, 1.10f, (float)weather.NextDouble());
            }
        }
        for (int j = 0; j < Level.Length; ++j)
        {
            float v = Level[j];
            float radius = MesaRadius[j] + v * taper;
            for (int i = 0; i < n; ++i)
            {
                Vector2 a = rim[i] * (radius * Range(.945f, 1.06f));
                float y = j == 0 ? -.48f : (v + Range(-.022f, .022f)) * height * lip[i];
                layer[i] = new Vector3(x + a.x + lx*v, y, z + a.y + lz*v);
                lightAtRim[i] = Plate[j]*Range(.81f, 1);
            }
            Vector3 axis = new Vector3(x + lx*v, 0, z + lz*v);
            if (horizon && j == 5)
            {
                // Two harder beds interrupt the tall, otherwise sheer upper wall.
                Bench(axis, col, n, .715f, .97f, .74f);
                Bench(axis, col, n, .751f, 1.09f, 1.07f);
                Bench(axis, col, n, .788f, .91f, .91f);
                Bench(axis, col, n, .959f, .87f, .61f);
            }
            if (horizon) Bench(axis, col, n, 1, 1, 1, j == 0);
            else
            {
                for (int i = 0; i < n; i++) Add(layer[i], col, lightAtRim[i]);
                if (j != 0) JoinRings(n);
            }
        }
        Lid(new Vector3(x+lx, height*(horizon ? .958f : 1.013f), z+lz), col, horizon ? 2*n : n);
    }

    void Bench(Vector3 axis, Color col, int n, float elevation, float spread, float light, bool first = false)
    {
        for (int i = 0; i < n; ++i)
        {
            int k = (i + 1) % n;
            Vector3 a = layer[i] - axis;
            Vector3 b = Vector3.Lerp(a, layer[k] - axis, .53f);
            float slot = flutes[i];
            float split = slot * spread * (.951f + .097f * (float)weather.NextDouble());
            Add(axis + new Vector3(a.x*spread, a.y*elevation, a.z*spread), col, lightAtRim[i]*light);
            Add(axis + new Vector3(b.x*split, b.y*elevation, b.z*split), col,
                lightAtRim[i]*light*Mathf.Clamp01(1.48f*slot-.48f));
        }
        if (!first) JoinRings(2 * n);
    }

    void JoinRings(int n)
    {
        int first = vertices.Count - n;
        for (int i = 0; i < n; i++)
        {
            int b = first + i, c = first + (i + 1) % n;
            Face(b-n, b, c-n);
            Face(c-n, b, c);
        }
    }

    void Stone(float x, float z, float r, float h)
    {
        const int n = 5;
        float phase = Range(0, 6.28f);
        var col = Color.Lerp(new Color(.36f, .213f, .16f), new Color(.87f, .63f, .46f), Range(0, 1));
        for (int i = 0; i < n; ++i)
        {
            float a = phase + 6.283185f * (i + Range(-.18f, .18f)) / n;
            rim[i] = new Vector2(Mathf.Cos(a), Mathf.Sin(a)) * Range(.71f, 1.15f) * r;
            Add(new Vector3(x + rim[i].x, -h * .16f, z + rim[i].y), col, .46f);
        }
        int first = vertices.Count;
        for (int i = 0; i < n; ++i)
        {
            Vector2 a = rim[i] * Range(.48f, .97f);
            Add(new Vector3(x + a.x, h * Range(.42f, .85f), z + a.y), col, .93f);
            int b = first + i, c = first + (i + 1) % n;
            Face(b-n, b, c-n);
            Face(c-n, b, c);
        }
        Lid(new Vector3(x + Range(-r,r)*.26f, h, z + Range(-r,r)*.26f), col, n);
    }

    void Add(Vector3 position, Color color, float cavity)
    {
        if(!horizon) position.y+=KhepriRoute.Floor(position.z);
        vertices.Add(position);
        color.a = cavity;
        tones.Add(color);
    }

    void Face(int a, int b, int c)
    {
        indices.Add(a); indices.Add(b); indices.Add(c);
    }

    void Lid(Vector3 apex, Color col, int n)
    {
        int center = vertices.Count;
        Add(apex, col, 1);
        for (int i = 0; i < n; ++i)
            Face(center, center - n + (i + 1) % n, center - n + i);
    }

    void Flush(string label)
    {
        var mesh = new Mesh { name = "Sandstone " + label };
        mesh.SetVertices(vertices);
        mesh.SetColors(tones);
        mesh.SetTriangles(indices, 0);
        mesh.UploadMeshData(true);
        owned.Add(mesh);
        var chunk = new GameObject(label);
        chunk.transform.SetParent(transform, false);
        chunk.AddComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = chunk.AddComponent<MeshRenderer>();
        renderer.sharedMaterial = sandstone;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        vertices.Clear(); tones.Clear(); indices.Clear();
    }

    void OnDestroy()
    {
        foreach (var mesh in owned) if (mesh) Destroy(mesh);
        if (sandstone) Destroy(sandstone);
    }
}
}
