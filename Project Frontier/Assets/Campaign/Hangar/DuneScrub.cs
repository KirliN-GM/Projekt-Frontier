namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Widely separated pockets of vegetation. The translucent look comes from
// painted gradients on double-sided blades, with no alpha sorting or overdraw
// from empty texture space. All roots and rock chips stay on the ground.
public sealed class DuneScrub : MonoBehaviour
{
    const int Sections = 14;
    const int SectionBudget = 1770;
    const float GoldenAngle = 2.399963f;
    readonly System.Random random = new System.Random(140292);
    readonly List<Vector3> pos = new List<Vector3>(4100);
    readonly List<Color32> tones = new List<Color32>(4100);
    readonly List<int> indices = new List<int>(5500);
    readonly Mesh[] meshes = new Mesh[Sections];
    Material material;
    int mask;

    float R(float min, float max) => min + (max-min) * (float)random.NextDouble();
    static Vector3 Radial(float a) => new Vector3(Mathf.Cos(a),0,Mathf.Sin(a));
    static Vector3 Across(Vector3 v) => new Vector3(-v.z,0,v.x);
    static Color Tint(int rgb) => new Color32((byte)(rgb>>16),(byte)(rgb>>8),(byte)rgb,255);
    bool Open(Vector3 p, float radius) => !KhepriRoute.InChute(p.x,p.z,radius+.32f) &&
        !Physics.CheckSphere(transform.TransformPoint(p) + Vector3.up * (.32f+KhepriRoute.Floor(p.z)),
            radius, mask, QueryTriggerInteraction.Ignore);

    public void Build()
    {
        if (material) return;
        material = new Material(Resources.Load<Shader>("DuneScrubSurface")) { name = "Desert flora" };
        mask = LayerMask.GetMask("ArenaObstacle");
        Physics.SyncTransforms();
        for (int section = 0; section < Sections; ++section)
        {
            float start = -14 + section * (278f / Sections);
            // Work both sides in turn so the per-section budget never favours
            // one bank. The open strip around the tyre tracks stays clear.
            for (int n = 0; n < 16; ++n)
            {
                if (indices.Count/3 > SectionBudget-206) break;
                int side = (n & 1) == 0 ? 1 : -1;
                float z = start + R(.88f,18.86f);
                float width = DuneWorld.HalfWidth(z);
                float shoulder = n % 6 < 2 ? R(3.42f,5.48f) :
                    (n % 6 < 4 ? width-R(1.05f,2.4f) : R(4,width-1.6f));
                float x = DuneWorld.Center(z) + side*Mathf.Min(width-.88f, shoulder);
                var p = new Vector3(x,0,z);
                if (!Open(p,.57f)) continue;
                float biome = Mathf.PerlinNoise(1.52f+x*.063f,z*.046f+4.41f);
                float species = R(0,1);
                float scale = R(.68f,1.14f);
                float radius, h;
                if (species < .13f + biome*.18f)
                {
                    if (indices.Count/3 > SectionBudget-244) break;
                    Agave(p,scale);
                    h = .46f;
                    radius = .28f;
                }
                else if (species > .88f-biome*.29f)
                {
                    Sage(p,scale);
                    h = .39f;
                    radius = .34f;
                }
                else
                {
                    Tuft(p,scale);
                    h = .35f;
                    radius = .22f;
                }
                DuneWorld.Shade(x,z,radius*scale,radius*scale*.9f,h*scale);

                int pieces = random.Next(3,8);
                for (int j = 0; j < pieces; j++)
                {
                    var q = p+Radial(R(0,6.283f))*R(.26f,1.25f);
                    if (!Open(q,.13f)) continue;
                    float size = j==0 ? R(.09f,.18f) : R(.029f,.096f);
                    Pebble(q,size);
                    if (j==0) DuneWorld.Shade(q.x,q.z,size,size*.84f,size*.76f);
                }
                if (indices.Count/3 < SectionBudget - 86 && biome>.53f && R(0,1)>.55f)
                {
                    var child = p+Radial(R(0,6.283f))*R(.47f,1.17f);
                    if (!Open(child,.26f)) continue;
                    Tuft(child,scale*.61f);
                    DuneWorld.Shade(child.x,child.z,.125f,.12f,.18f);
                }
            }

            // Chips left by the former ore trucks reach the margins of the track.
            for (int n = 0; n < 8 && indices.Count/3 < SectionBudget-12; ++n)
            {
                float z = start + R(.48f,19.1f), side = (n & 1) == 0 ? 1 : -1;
                var p = new Vector3(DuneWorld.Center(z) + side*R(2.4f,5.4f),0,z);
                if (Open(p,.15f)) Pebble(p,R(.043f,.114f));
            }
            Finish(section);
        }
    }

    void Tuft(Vector3 p, float scale)
    {
        float a = R(0,6.28f);
        Color baseColor = Tint(0x714124);
        Color straw = Color.Lerp(Tint(0xcc8d39),Tint(0xdfb960),R(0,1));
        for (int i = 0; i < 17; i++)
        {
            a += GoldenAngle;
            var direction = Radial(a);
            float lift = R(.28f,.55f)*(1f-i*.021f)*scale;
            float reach = (.073f+i*.014f)*R(.74f,1.22f)*scale;
            var mid = p + direction * (reach*.51f) + Vector3.up*(lift*.63f);
            var end = p + direction*reach + Vector3.up*lift;
            end.x += scale*.044f;
            Vector3 across = Across(direction)*R(.012f,.026f)*scale;
            var root = p + direction*(reach*.20f) - Vector3.up*.016f;
            Color line = straw*R(.74f,1.03f);
            int b = pos.Count;
            Add(root-across,baseColor);
            Add(root+across,baseColor);
            Add(mid-across*.62f,line,.29f);
            Add(mid+across*.62f,line*1.1f,.29f);
            Add(end,Color.Lerp(line,Tint(0xffdf8a),.82f),.8f);
            Band(b);
            Tri(b+2,b+3,b+4);
            // Fine foxtail seeds on the upright stalks.
            if (i<4)
            {
                var tip = end + Vector3.up*(.091f*scale) + direction*(.033f*scale);
                Leaf(end,tip,across*.76f,straw,Tint(0xffe6ac),.8f,1);
            }
        }
    }

    void Agave(Vector3 p, float scale)
    {
        float a = R(0,6.28f);
        Color wax = Color.Lerp(Tint(0x82adb1),Tint(0x98a78b),R(0,1));
        Color newGrowth = Tint(0xe4d793);
        for (int j = 0; j < 15; ++j)
        {
            a += GoldenAngle;
            float t = j/14f;
            Vector3 outward = Radial(a);
            float reach = (.44f-.37f*t)*scale*R(.88f,1.11f);
            var across = Across(outward) * (.069f-.034f*t) * scale;
            float rise = (.18f+.41f*t)*R(.92f,1.13f)*scale;
            var b = p + outward*(reach*.45f) + Vector3.up*(rise*(.83f-.35f*t));
            var end = p + outward*reach + Vector3.up*rise;
            Color blade = wax*(.83f+.17f*t);
            if (j<2) blade = Tint(0xb88144);
            int k = pos.Count;
            Add(p-across*.55f,blade*.5f);
            Add(p+across*.55f,blade*.47f);
            Add(b-across,blade,.066f);
            Add(b+across,blade*.77f,.066f);
            Add(b+outward*(.02f*scale)-Vector3.up*(.021f*scale),blade*.84f,.066f);
            Add(end,Color.Lerp(blade,newGrowth,.32f),.15f);
            Tri(k,k+1,k+4);
            Tri(k,k+2,k+4);
            Tri(k+1,k+3,k+4);
            Tri(k+2,k+4,k+5);
            Tri(k+3,k+4,k+5);
            // A narrow sunlit edge tapering into the spine of the leaf.
            Add(b-across*.85f,Color.Lerp(newGrowth,blade,.51f),.066f);
            Tri(k+2,k+6,k+5);
        }
        if (R(0,1) < .24f)
        {
            Vector3 head = p + Vector3.up*(.71f*scale);
            Ribbon(p,head,Vector3.forward*.016f,Tint(0x744f39),Tint(0xbbb474),0,.19f);
            Ribbon(p,head,Vector3.right*.016f,Tint(0x744f39),Tint(0xbbb474),0,.19f);
            for (int i=0;i<8;i++)
            {
                var dir = Radial(i*GoldenAngle);
                Leaf(head,head + (dir*R(.032f,.107f)+Vector3.up*R(.03f,.11f))*scale,
                    Across(dir)*.019f,Tint(0xd7512e),Tint(0xffbb39),.19f,.32f);
            }
        }
    }

    void Sage(Vector3 p, float scale)
    {
        float a = R(0,6.28f);
        Color bark = Tint(0x765030);
        Color leaves = Color.Lerp(Tint(0xbcbd77),Tint(0x9ca086),R(0,1));
        for (int j=0;j<7;j++)
        {
            a += GoldenAngle;
            var dir = Radial(a);
            var across = Across(dir);
            var crown = p + (dir*(.12f+.042f*j) + Vector3.up*(.45f-.034f*j))*scale*R(.72f,1.08f);
            var fork = Vector3.Lerp(p,crown,.58f) - Vector3.up*(.05f*scale);
            Ribbon(p,fork,across*.018f,bark*.65f,bark,0,.066f);
            Ribbon(fork,crown,across*.01f,bark,leaves,.066f,.32f);
            for (int i=0;i<6;i++)
            {
                var sprig = Radial(a+i*GoldenAngle);
                var tip = crown+(sprig*R(.08f,.18f) + Vector3.up*R(.01f,.178f))*scale;
                var joint = Vector3.Lerp(fork,crown,i/6f);
                Leaf(joint,tip,Across(sprig)*(.039f*scale),leaves*.63f,
                    Color.Lerp(leaves,Tint(0xf6d28f),R(.06f,.61f)),.1f+.22f*i/6,.56f);
            }
        }
    }

    void Ribbon(Vector3 a, Vector3 b, Vector3 w, Color root, Color tip, float bend, float sway)
    {
        int n=pos.Count;
        Add(a-w,root,bend);
        Add(a+w,root,bend);
        Add(b-w*.61f,tip,sway);
        Add(b+w*.61f,tip,sway);
        Band(n);
    }

    void Leaf(Vector3 a, Vector3 b, Vector3 w, Color bottom, Color upper, float bend, float sway)
    {
        var c = (a+b)*.5f;
        int n = pos.Count;
        Add(a,bottom,bend);
        Add(c-w,upper*.86f,(bend+sway)*.5f);
        Add(c+w,upper,(bend+sway)*.5f);
        Add(b,upper,sway);
        Band(n);
    }

    void Pebble(Vector3 p, float size)
    {
        Color quartz = Color.Lerp(Tint(0x44332f),Tint(0xca8866),R(0,1));
        float a = R(0,6.28f);
        float h = R(.44f,1.16f) * size;
        int n = pos.Count;
        for (int i=0;i<4;i++)
        {
            Vector3 d = Radial(a+i*1.571f);
            Add(p + d*(size*R(.73f,1.14f))-Vector3.up*(size*.07f),quartz*.53f);
            Add(p + d*(size*R(.42f,.84f))+Vector3.up*(h*R(.46f,1)),quartz);
            int j = n+2*i, k=n+(2*i+2)%8;
            Tri(j,j+1,k);
            Tri(j+1,k,k+1);
        }
        Tri(n+1,n+3,n+5);
        Tri(n+1,n+5,n+7);
    }

    // Vertex alpha is bend strength. The base is static even on windy days.
    void Add(Vector3 point, Color tint, float bend=0)
    {
        point.y+=KhepriRoute.Floor(point.z);
        pos.Add(point);
        tint.a=bend;
        tones.Add(tint);
    }
    void Tri(int a,int b,int c)
    {
        indices.Add(a); indices.Add(b); indices.Add(c);
    }
    void Band(int i)
    {
        Tri(i,i+1,i+2);
        Tri(i+1,i+2,i+3);
    }

    void Finish(int section)
    {
        if (indices.Count==0) return;
        var mesh = meshes[section] = new Mesh { name = "Scrub " + section };
        mesh.SetVertices(pos);
        mesh.SetColors(tones);
        mesh.SetTriangles(indices,0);
        mesh.UploadMeshData(true);
        var go = new GameObject(mesh.name);
        go.transform.SetParent(transform,false);
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = go.AddComponent<MeshRenderer>();
        renderer.sharedMaterial = material;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        pos.Clear(); tones.Clear(); indices.Clear();
    }

    void OnDestroy()
    {
        foreach (var mesh in meshes) if (mesh) Destroy(mesh);
        if (material) Destroy(material);
    }
}
}
