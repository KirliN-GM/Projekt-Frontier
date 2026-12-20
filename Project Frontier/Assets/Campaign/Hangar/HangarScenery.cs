namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The original bulkheads are open above the service deck for the 55-degree view.
// The close cameras share one extra batch, with no physics or real-time lights.
[DisallowMultipleComponent, DefaultExecutionOrder(95)]
public sealed class HangarScenery : MonoBehaviour
{
    Mesh roof;
    MeshRenderer interior;
    bool overhead = true;

    public void SetOverhead(bool value)
    {
        overhead = value;
        if (interior) interior.enabled = isActiveAndEnabled && !overhead;
    }

    void OnEnable() => SetOverhead(overhead);
    void OnDisable() { if (interior) interior.enabled = false; }

    // Let EnemySpawner.Start cut the passage before building the canopy once.
    void Start()
    {
        GameObject hall = GameObject.Find("Bulkheads");
        if (!hall || !hall.TryGetComponent(out MeshRenderer walls) || !walls.sharedMaterial)
            return;

        Mesh wallsMesh = hall.GetComponent<MeshFilter>().sharedMesh;
        roof = new Structure().Build(wallsMesh && wallsMesh.name == DockDoor.CutName);
        GameObject shell = new GameObject("Hangar | Overhead services", typeof(MeshFilter), typeof(MeshRenderer));
        shell.transform.SetParent(hall.transform, false);
        shell.GetComponent<MeshFilter>().sharedMesh = roof;
        interior = shell.GetComponent<MeshRenderer>();
        interior.sharedMaterial = walls.sharedMaterial;
        interior.shadowCastingMode = ShadowCastingMode.Off;
        interior.receiveShadows = false;
        interior.lightProbeUsage = LightProbeUsage.Off;
        interior.reflectionProbeUsage = ReflectionProbeUsage.Off;
        SetOverhead(overhead);
    }

    internal void OpenEast()
    {
        if (!interior) return;
        var old = roof;
        roof = new Structure().Build(true);
        interior.GetComponent<MeshFilter>().sharedMesh = roof;
        if (old) Destroy(old);
    }

    void OnDestroy()
    {
        if (interior) Destroy(interior.gameObject);
        if (roof) Destroy(roof);
    }

    sealed class Structure
    {
        // Fittings.png: lower left = brushed metal, upper left = hatch, lower right = vent.
        enum Finish { Steel, Hatch, Vent }
        readonly List<Vector3> positions = new List<Vector3>(24576);
        readonly List<Vector3> normals = new List<Vector3>(24576);
        readonly List<Vector2> uv = new List<Vector2>(24576);
        readonly List<Color32> colors = new List<Color32>(24576);
        readonly List<int> triangles = new List<int>(36864);

        static readonly Color32 Steel = new Color32(143, 165, 195, 255);
        static readonly Color32 Iron = new Color32(74, 91, 124, 255);
        static readonly Color32 Dark = new Color32(39, 49, 69, 255);
        static readonly Color32 Brass = new Color32(219, 108, 25, 255);
        // Hardware.shader interprets alpha 0.3–0.8 as self-lit trim.
        static readonly Color32 Warm = new Color32(255, 105, 21, 160);
        static readonly Color32 White = new Color32(173, 220, 255, 160);

        public Mesh Build(bool connected)
        {
            // Side walls start on the existing ledge at 4.125. The splayed
            // observation windows at each end reach out to z = +/-37 at y = 10.
            for (int bay = 0; bay < 12; bay++)
            {
                float z = -33 + 6 * bay;
                for (int side = -1; side <= 1; side += 2)
                {
                    // The opening crosses the seam of the z=3 and z=9 panels.
                    // Keep the outside returns down to the original sill.
                    bool door = connected && side > 0 && (z == 3 || z == 9);
                    float bottom = door ? DockDoor.Headroom : 4.02f;
                    Box(side * 23.2f, (10.14f+bottom)*.5f, z, .65f, 10.14f-bottom, 6.02f, Steel, Finish.Hatch);
                    if (door)
                    {
                        float a = z == 3 ? 0 : 10.5f, b = z == 3 ? 5.5f : 12;
                        Box(23.2f, 4.11f, (a+b)*.5f, .65f, .18f, b-a, Iron);
                    }
                    Box(side * 22.68f, 6.83f, z, .38f, 2.45f, 4.5f, Iron, Finish.Vent);
                    Box(side * 22.54f, 5.2f, z, .64f, .34f, 5.4f, Dark);
                    Box(side * 22.2f, 5.2f, z, .06f, .11f, 2.45f, bay % 3 == 0 ? White : Warm);
                }
                for (int j = 0; j < 8; j++)
                    Box(-21 + 6 * j, 10.2f, z, 6.01f, .44f, 6.01f, (bay+j)%3 == 0 ? Iron : Steel, Finish.Hatch);
            }

            for (int side = -1; side <= 1; side += 2)
            {
                // Close the wedge between the ends of the vertical walls and the tilted glass.
                Box(side * 23.2f, 7, 36.68f, .65f, 6.2f, 1.4f, Iron);
                Box(side * 23.2f, 7, -36.68f, .65f, 6.2f, 1.4f, Iron);
                Box(0, 10.2f, side * 36.6f, 47, .44f, 1.25f, Iron);
                Box(0, 9.84f, side * 36.77f, 46, .38f, .62f, Dark);
                // Fascia above the consoles and illuminated inset segments.
                Box(0, 3.24f, side * 34.58f, 46, .32f, .53f, Iron);
                for (int j = -3; j <= 3; j++)
                    Box(j * 6, 3.23f, side * 34.30f, 1.85f, .075f, .045f, Warm);

                // Longitudinal service rails, copper conduits and a central spine.
                Box(17.6f * side, 8.86f, 0, .6f, .74f, 72.65f, Dark);
                Box(16.87f * side, 8.76f, 0, .25f, .26f, 72.6f, Brass);
                Box(7.5f * side, 9.38f, 0, .67f, 1.24f, 72.9f, Iron);
                Box(2.4f * side, 9.65f, 0, .3f, .82f, 73f, Dark);
            }

            for (int bay = -3; bay <= 3; bay++)
            {
                float z = bay * 11.6f;
                Box(0, 9.65f, z, 46, .72f, .9f, Dark);
                Box(0, 9.26f, z, 45, .16f, 1.14f, Steel);
                Box(0, 8.99f, z, 5.8f, .4f, 1.43f, Iron, Finish.Vent);
                Box(0, 8.78f, z, 3.35f, .07f, .24f, White);
                for (int side = -1; side <= 1; side += 2)
                {
                    Box(22.46f * side, 6.62f, z, .82f, 5.25f, .89f, Iron, Finish.Vent);
                    Box(20.1f * side, 7.6f, z, 5.78f, .62f, .78f, Steel, Finish.Steel, -side * 35);
                    Box(20.1f * side, 7.32f, z, 5.78f, .13f, .94f, Brass, Finish.Steel, -side * 35);
                    Box(11.57f * side, 8.82f, z, 7.86f, .62f, .62f, Iron);
                    Box(11.57f * side, 8.49f, z, 4.8f, .06f, .28f, Warm);
                    Box(7.5f * side, 8.92f, z, 1.17f, .85f, 1.31f, Steel, Finish.Hatch);
                    Box(5.77f * side, 9.13f, z, 1.53f, .14f, 1.21f, Warm);
                }
            }

            Mesh mesh = new Mesh { name = "Frontier | Hangar overhead services" };
            mesh.SetVertices(positions);
            mesh.SetNormals(normals);
            mesh.SetUVs(0, uv);
            mesh.SetColors(colors);
            mesh.SetTriangles(triangles, 0);
            mesh.UploadMeshData(true);
            return mesh;
        }

        void Box(float x, float y, float z, float w, float h, float d, Color32 tint,
            Finish finish = Finish.Steel, float roll = 0)
        {
            Vector3 p = new Vector3(x,y,z);
            Quaternion r = Quaternion.AngleAxis(roll, Vector3.forward);
            Vector3 a = r * Vector3.right * (w * .5f);
            Vector3 b = r * Vector3.up * (h * .5f);
            Vector3 c = Vector3.forward * (d * .5f);
            Vector2 start = new Vector2(finish == Finish.Vent ? .515f : .015f,
                finish == Finish.Hatch ? .515f : .015f);
            Face(p+a,b,c); Face(p-a,c,b);
            Face(p+b,c,a); Face(p-b,a,c);
            Face(p+c,a,b); Face(p-c,b,a);

            void Face(Vector3 center, Vector3 u, Vector3 v)
            {
                int idx = positions.Count;
                positions.Add(center-u-v); positions.Add(center+u-v);
                positions.Add(center+u+v); positions.Add(center-u+v);
                uv.Add(start); uv.Add(start + Vector2.right * .47f);
                uv.Add(start + Vector2.one * .47f); uv.Add(start + Vector2.up * .47f);
                Vector3 n = Vector3.Cross(u,v).normalized;
                for (int i = 0; i < 4; i++) { normals.Add(n); colors.Add(tint); }
                triangles.Add(idx); triangles.Add(idx+1); triangles.Add(idx+2);
                triangles.Add(idx); triangles.Add(idx+2); triangles.Add(idx+3);
            }
        }
    }
}
}
