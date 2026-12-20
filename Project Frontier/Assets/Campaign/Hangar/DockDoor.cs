namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.SceneManagement;

// The deck ends at x = 24. Only the permanent plating is opened here.
// ShipMission owns the moving pressure gate and the connecting floor.
internal static class DockDoor
{
    internal const float HalfWidth = 2.5f, Headroom = 4.2f;
    internal const string CutName = "Bulkheads / east passage";
    const float Centre = 8, South = Centre - HalfWidth, North = Centre + HalfWidth;

    internal static void Open()
    {
        var hall = GameObject.Find("Bulkheads");
        if (!hall || !hall.TryGetComponent(out MeshFilter filter) || !filter.sharedMesh) return;
        if (filter.sharedMesh.name == CutName) return;
        var parent = hall.transform.parent;
        if (!parent || !filter.sharedMesh.isReadable)
            throw new System.InvalidOperationException("The orbital dock requires its readable bulkhead mesh.");
        BoxCollider wall = null;
        foreach (var box in parent.GetComponentsInChildren<BoxCollider>())
        {
            if (box.name == "Side wall" && box.transform.position.x > 22 && box.size.z > 65)
            {
                wall = box;
                break;
            }
        }
        if (!wall) throw new System.InvalidOperationException("East dock wall collider not found.");

        var generated = new List<Mesh>(2);
        foreach (var part in parent.GetComponentsInChildren<MeshFilter>())
        {
            var mesh = part.sharedMesh;
            if (!mesh || (part != filter && mesh.name != "EastPipeRack" && mesh.name != "CargoAndServices"))
                continue;

            // These fixed batches share the hangar's local coordinates. In
            // the standard layout the rack ends at z=4.305, short of the cut.
            float from = mesh.name == "CargoAndServices" ? 16.5f : 21.75f;
            Bounds bounds = mesh.bounds;
            if (bounds.max.x <= from || bounds.max.z <= South || bounds.min.z >= North) continue;
            var opened = new Opening(mesh, from, part == filter).Bake(
                part == filter ? CutName : mesh.name + " / east passage");
            part.sharedMesh = opened;
            generated.Add(opened);
        }
        var ceiling = Object.FindAnyObjectByType<HangarScenery>();
        if (ceiling) ceiling.OpenEast();
        Scene scene = hall.scene;
        void Release(Scene unloaded)
        {
            if (unloaded != scene) return;
            SceneManager.sceneUnloaded -= Release;
            foreach (var mesh in generated)
                if (mesh) Object.Destroy(mesh);
        }
        SceneManager.sceneUnloaded += Release;

        // Both jambs keep the full height of the original wall. The opening
        // is offset to z=8, so the two remaining spans have different lengths.
        Vector3 full = wall.size, origin = wall.center;
        float start = origin.z - full.z * .5f, end = origin.z + full.z * .5f;
        float south = South - wall.transform.position.z;
        float north = North - wall.transform.position.z;
        wall.size = new Vector3(full.x, full.y, south - start);
        wall.center = new Vector3(origin.x, origin.y, (start + south) * .5f);
        var other = wall.gameObject.AddComponent<BoxCollider>();
        other.size = new Vector3(full.x, full.y, end - north);
        other.center = new Vector3(origin.x, origin.y, (end + north) * .5f);
        var lintel = wall.gameObject.AddComponent<BoxCollider>();
        lintel.center = new Vector3(origin.x, origin.y + Headroom * .5f, (north + south) * .5f);
        lintel.size = new Vector3(full.x, full.y - Headroom, 2 * HalfWidth);
        Physics.SyncTransforms();
    }

    sealed class Opening
    {
        readonly List<Vector3> pos = new List<Vector3>();
        readonly List<Vector3> normals = new List<Vector3>();
        readonly List<Vector2> uv = new List<Vector2>();
        readonly List<Color> tint = new List<Color>();
        readonly List<int> indices = new List<int>();
        readonly List<int> pending = new List<int>(8);
        readonly List<int> cut = new List<int>(8);
        readonly List<int> kept = new List<int>(8);

        public Opening(Mesh source, float from, bool bulkheads)
        {
            int n = source.vertexCount;
            pos.Capacity = normals.Capacity = uv.Capacity = tint.Capacity = n + 640;
            indices.Capacity = n * 3 / 2 + 960;
            source.GetVertices(pos);
            source.GetNormals(normals);
            source.GetUVs(0, uv);
            source.GetColors(tint);
            int[] faces = source.triangles;
            for (int i = 0; i < faces.Length; i += 3)
            {
                int a = faces[i], b = faces[i+1], c = faces[i+2];
                Vector3 lo = Vector3.Min(pos[a], Vector3.Min(pos[b], pos[c]));
                Vector3 hi = Vector3.Max(pos[a], Vector3.Max(pos[b], pos[c]));
                if (hi.x <= from || lo.y >= Headroom || hi.z <= South || lo.z >= North)
                {
                    indices.Add(a); indices.Add(b); indices.Add(c);
                    continue;
                }
                pending.Clear();
                pending.Add(a); pending.Add(b); pending.Add(c);
                Split(0, from, 1);
                Split(2, South, 1);
                Split(2, North, -1);
                Split(1, Headroom, -1);
                // Only the polygon inside all four planes is discarded.
            }
            if (!bulkheads) return;

            // Close the exposed edges of the cut metal with recessed jambs.
            for (int s = -1; s <= 1; s += 2)
            {
                float z = Centre + s * (HalfWidth + .16f);
                Box(23.12f, 2.1f, z, 2.22f, 4.2f, .32f, new Color32(104, 119, 142, 255));
                Box(21.98f, 2.1f, z, .08f, 4.2f, .24f, new Color32(49, 64, 82, 255));
                for (int j = 0; j < 5; j++)
                    Box(21.92f, .48f + j * .8f, z, .055f, .46f, .105f, new Color32(241, 134, 43, 155));
            }
            Box(23.12f, Headroom + .12f, Centre, 2.22f, .24f, 5.32f, new Color32(91, 109, 135, 255));
            Box(21.99f, Headroom + .1f, Centre, .05f, .075f, 2.1f, new Color32(64, 240, 218, 155));

            // Keep the feeder lane to the west of the crate at (4,19).
            Chevrons(1, 19, 0, -1);
            Chevrons(1, 15.5f, 0, -1);
            Chevrons(1, 12, 0, -1);
            Chevrons(1, 9.5f, 0, -1);
            for (int i = 0; i <= 6; i++) Chevrons(3 + 3*i, Centre, 1, 0);
        }

        // Separate the part outside this plane and fan-triangulate it. Keep
        // atlas seams and original winding, including any angled pipe faces.
        void Split(int axis, float plane, int sign)
        {
            if (pending.Count < 3) return;
            kept.Clear();
            cut.Clear();
            int a = pending[pending.Count - 1];
            float da = (pos[a][axis] - plane) * sign;
            foreach (int b in pending)
            {
                float db = (pos[b][axis] - plane) * sign;
                if (da * db < 0)
                {
                    float t = da / (da - db);
                    int v = pos.Count;
                    Vector3 q = Vector3.Lerp(pos[a], pos[b], t);
                    q[axis] = plane;
                    pos.Add(q);
                    normals.Add(Vector3.Lerp(normals[a], normals[b], t).normalized);
                    uv.Add(Vector2.Lerp(uv[a], uv[b], t));
                    tint.Add(Color.Lerp(tint[a], tint[b], t));
                    kept.Add(v);
                    cut.Add(v);
                }
                if (db <= 0) kept.Add(b);
                if (db >= 0) cut.Add(b);
                a = b;
                da = db;
            }

            for (int j = 2; j < kept.Count; j++)
            {
                Vector3 p = pos[kept[0]];
                if (Vector3.Cross(pos[kept[j-1]] - p, pos[kept[j]] - p).sqrMagnitude < 1e-14f)
                    continue;
                indices.Add(kept[0]); indices.Add(kept[j-1]); indices.Add(kept[j]);
            }
            pending.Clear();
            pending.AddRange(cut);
        }

        void Box(float x, float y, float z, float w, float h, float d, Color32 color)
        {
            Vector3 p = new Vector3(x,y,z);
            Vector3 a = Vector3.right*(w*.5f), b = Vector3.up*(h*.5f), c = Vector3.forward*(d*.5f);
            Face(p+a,c,b); Face(p-a,b,c);
            Face(p+b,a,c); Face(p-b,c,a);
            Face(p+c,b,a); Face(p-c,a,b);
            void Face(Vector3 center, Vector3 u, Vector3 v)
            {
                Quad(center-u-v,center+u-v,center+u+v,center-u+v,Vector3.Cross(v,u).normalized,color);
                uv.Add(new Vector2(.015f,.515f)); uv.Add(new Vector2(.485f,.515f));
                uv.Add(new Vector2(.485f,.985f)); uv.Add(new Vector2(.015f,.985f));
            }
        }

        // Quad winding matches the imported panels (0,2,1 and 0,3,2).
        void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Vector3 normal,Color color)
        {
            int n=pos.Count;
            pos.Add(a);pos.Add(b);pos.Add(c);pos.Add(d);
            for (int j=0;j<4;j++) { normals.Add(normal);tint.Add(color); }
            indices.Add(n);indices.Add(n+2);indices.Add(n+1);
            indices.Add(n);indices.Add(n+3);indices.Add(n+2);
        }

        void Chevrons(float x,float z,float dx,float dz)
        {
            Vector3 forward=new Vector3(dx,0,dz), right=Vector3.Cross(Vector3.up,forward);
            Vector3 p=new Vector3(x,.016f,z);
            for(int j=-1;j<=1;j++)
            {
                Vector3 tip=p+forward*(.20f+j*.43f);
                Vector3 back=tip-forward*.118f;
                Vector3 l=tip-right*.39f-forward*.242f;
                Vector3 r=tip+right*.39f-forward*.242f;
                Color light=new Color(.025f,.78f,.69f,.52f)*(j==1?1f:.78f);
                Quad(l-forward*.118f,back,tip,l,Vector3.up,light);
                Quad(back,r-forward*.118f,r,tip,Vector3.up,light);
                for(int q=0;q<8;q++) uv.Add(Vector2.zero);
            }
        }

        public Mesh Bake(string meshName)
        {
            var mesh=new Mesh {name=meshName};
            mesh.SetVertices(pos);
            mesh.SetNormals(normals);
            mesh.SetColors(tint);
            mesh.SetUVs(0,uv);
            mesh.SetTriangles(indices,0);
            mesh.UploadMeshData(true);
            return mesh;
        }
    }
}
}
