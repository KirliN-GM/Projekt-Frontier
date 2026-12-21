namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

// A visual-only instance. Its caller owns both the timeline and the trajectory.
public sealed class BoardingScout : MonoBehaviour
{
    Transform hips, chest, head;
    Transform[] thighs, calves, feet, arms, elbows, hands, skirts, hems;
    readonly ScoutStride.Pose[] gait = new ScoutStride.Pose[2];
    readonly Vector3[] ankles = new Vector3[2];
    readonly Quaternion[] boots = new Quaternion[2];
    readonly Vector3[] shadowPoints = new Vector3[12];
    readonly Vector4[] shadowUV = new Vector4[12];
    Mesh imprint;
    Material shadow;
    Mesh worn,primary,reserve;
    Material equipment;
    bool heavy;

    public static BoardingScout Create(ScoutMotion source)
    {
        if (!source || !source.hips || !source.TryGetComponent(out SkinnedMeshRenderer body) || !body.sharedMesh)
            return null;

        source.ApplyPilot();
        var actor = new GameObject("Boarding scout").AddComponent<BoardingScout>();
        actor.heavy = HeavyPilot.Selected;
        var bones = new Dictionary<Transform, Transform> { [source.transform] = actor.transform };
        Transform Copy(Transform original)
        {
            if (!original) return null;
            if (bones.TryGetValue(original, out Transform existing)) return existing;
            var node = new GameObject(original.name).transform;
            node.SetParent(Copy(original.parent), false);
            node.SetLocalPositionAndRotation(original.localPosition, original.localRotation);
            node.localScale = original.localScale;
            bones.Add(original, node);
            return node;
        }

        // Copy the bone hierarchy only. No gameplay behaviours or FPS rig.
        var skin = actor.gameObject.AddComponent<SkinnedMeshRenderer>();
        skin.sharedMesh = body.sharedMesh;
        skin.sharedMaterials = body.sharedMaterials;
        skin.bones = System.Array.ConvertAll(body.bones, Copy);
        skin.rootBone = Copy(body.rootBone);
        skin.localBounds = body.localBounds;
        skin.updateWhenOffscreen = true;
        actor.hips = Copy(source.hips);
        actor.chest = Copy(source.chest);
        actor.head = Copy(source.head);
        actor.thighs = System.Array.ConvertAll(source.thighs, Copy);
        actor.calves = System.Array.ConvertAll(source.calves, Copy);
        actor.feet = System.Array.ConvertAll(source.feet, Copy);
        actor.arms = System.Array.ConvertAll(source.arms, Copy);
        actor.elbows = System.Array.ConvertAll(source.elbows, Copy);
        actor.hands = System.Array.ConvertAll(source.hands, Copy);
        actor.skirts = System.Array.ConvertAll(source.skirts, Copy);
        actor.hems = System.Array.ConvertAll(source.hems, Copy);
        var progression=source.GetComponentInParent<PlayerProgression>();
        var bag=progression?progression.Gear:null;
        if(bag!=null && (uint)bag.active<bag.items.Count)
        {
            actor.equipment=new Material(Resources.Load<Shader>("FrontierScout"));
            ScoutGear.SetCatalog(actor.equipment,bag);
            actor.worn=HeavySculpt.Armor(source,bag);
            if(actor.worn)HeavySculpt.Wear(skin,actor.worn,actor.equipment);
            void Sling(Mesh mesh,bool main)
            {
                if(!mesh)return;
                var mount=new GameObject(mesh.name,typeof(MeshFilter),typeof(MeshRenderer));
                mount.transform.SetParent(actor.chest,false);
                mount.GetComponent<MeshFilter>().sharedMesh=mesh;
                mount.GetComponent<MeshRenderer>().sharedMaterial=actor.equipment;
                ScoutGear.Holster(mount.transform,bag.role,main);
            }
            Sling(actor.primary=ScoutGear.Reserve(bag,true),true);
            Sling(actor.reserve=ScoutGear.Reserve(bag),false);
        }
        foreach (var piece in source.GetComponentsInChildren<MeshRenderer>(true))
        {
            if (actor.heavy) break;
            if (piece.name=="Life support" && bag?.Worn(5)!=null)continue;
            if (piece.name != "Life support" && piece.name != "Expedition insignia" && piece.name != "Survey guard")
                continue;
            var part = Copy(piece.transform).gameObject;
            part.AddComponent<MeshFilter>().sharedMesh = piece.GetComponent<MeshFilter>().sharedMesh;
            part.AddComponent<MeshRenderer>().sharedMaterials = piece.sharedMaterials;
        }
        actor.CreateShadow();
        actor.Pose(source.transform.position - Vector3.up * (source.movement ? source.movement.groundHeight : 1f),
            source.transform.rotation, 0, 0);
        return actor;
    }

    void CreateShadow()
    {
        var shader = Resources.Load<Shader>("DuneBeastShadow");
        if (!shader || !shader.isSupported) return;
        var ground = new GameObject("Scout contact");
        ground.transform.SetParent(transform, false);
        imprint = new Mesh { name = "Recon / moving contact" };
        imprint.MarkDynamic();
        imprint.SetVertices(shadowPoints);
        imprint.SetUVs(0, shadowUV);
        imprint.triangles = new[] { 0,1,2, 0,2,3, 4,5,6, 4,6,7, 8,9,10, 8,10,11 };
        imprint.bounds = new Bounds(Vector3.zero, new Vector3(1.3f, 1, 2));
        ground.AddComponent<MeshFilter>().sharedMesh = imprint;
        var surface = ground.AddComponent<MeshRenderer>();
        shadow = new Material(shader) { name = "Recon / contact" };
        surface.sharedMaterial = shadow;
        surface.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
        surface.receiveShadows = false;
        surface.lightProbeUsage = UnityEngine.Rendering.LightProbeUsage.Off;
        surface.reflectionProbeUsage = UnityEngine.Rendering.ReflectionProbeUsage.Off;
    }

    void OnDestroy()
    {
        if (worn) Destroy(worn);
        if (primary) Destroy(primary);
        if (reserve) Destroy(reserve);
        if (equipment) Destroy(equipment);
        if (imprint) Destroy(imprint);
        if (shadow) Destroy(shadow);
    }

    // Three feathered contacts, batched into one mesh. Ramp treads project
    // 19.5 mm above the walking plane, including during disembarkation.
    void Contact(int index, Quaternion slope, float x, float z, float radius, float extent, float strength)
    {
        float rise = Mathf.Abs((slope * Vector3.forward).y);
        float y = Mathf.Lerp(-.006f, .024f, Mathf.Clamp01(rise * 3f));
        for (int k = 0; k < 4; k++)
        {
            int p = index * 4 + k;
            float u = k == 0 || k == 3 ? -1 : 1;
            float v = k < 2 ? -1 : 1;
            shadowPoints[p] = slope * new Vector3(x + radius*u, y, z + extent*v);
            shadowUV[p] = new Vector4(u, v, 0, strength);
        }
    }

    public void Pose(Vector3 worldFeet, Quaternion rotation, float walkDistance, float walking)
    {
        Vector3 forward = rotation * Vector3.forward;
        Quaternion upright = Quaternion.LookRotation(Vector3.ProjectOnPlane(forward, Vector3.up));
        transform.SetPositionAndRotation(worldFeet, upright);
        Quaternion slope = Quaternion.Inverse(upright) * rotation;
        float climb = Mathf.Clamp01(forward.y * 2.5f);
        float walk = Mathf.Clamp01(walking);
        float phase = Mathf.Repeat(.145f + walkDistance / ScoutStride.WalkLength, 1);
        gait[0] = ScoutStride.Sample(phase, 0, 0);
        gait[1] = ScoutStride.Sample(phase + .5f, 0, 0);
        float cycle = phase * 2 * Mathf.PI;
        float sway = Mathf.Sin(cycle) * walk;
        float push = Mathf.Clamp((gait[0].depth - gait[1].depth) * 1.15f, -1, 1) * walk;
        float dip = Mathf.Lerp(.019f, (gait[0].dip + gait[1].dip) * .5f, walk);
        // Recon bind height is measured from the deck, independent of the live
        // player's pose, including when a dodge is still in progress.
        var pelvis = new Vector3(-.035f * sway, 1.12621f - dip - (heavy?.029f:0), -.035f * climb);
        var tilt = Quaternion.Euler(0, 7 * push, -2 * sway);
        for (int i = 0; i < 2; i++)
        {
            float side = i == 0 ? -1 : 1;
            var step = gait[i];
            float depth = step.depth * walk;
            // Push off the trailing toe earlier on the ramp. Both feet constrain
            // pelvis height so a planted boot never needs to stretch the leg.
            float toe = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.08f, .43f, -depth));
            float pitch = step.pitch * walk + 30 * climb * toe;
            float lift = Mathf.Max(0, step.lift) * walk * (1 + climb * .35f);
            float height = Mathf.Max(.161f + lift, ScoutStride.Sole(pitch));
            float spread = .154f - .029f * walk + (heavy?.068f-.034f*walk:0);
            ankles[i] = slope * new Vector3(side * spread, height, depth - .014f);
            if (imprint)
            {
                float raised = Mathf.Clamp01((height - ScoutStride.Sole(pitch)) / .14f);
                float toeRoll = Mathf.Sin(pitch * Mathf.Deg2Rad);
                Contact(i, slope, side * spread, depth + .045f - .09f * toeRoll,
                    .205f + raised * .07f, .315f + raised * .05f, Mathf.Lerp(.54f, .10f, raised));
            }
            boots[i] = slope * Quaternion.Euler(pitch, side * (5 - 3 * walk), 0);
            Vector3 pivot = tilt * thighs[i].localPosition;
            Vector3 offset = ankles[i] - pelvis - pivot;
            float reach = -calves[i].localPosition.y - feet[i].localPosition.y - .002f;
            float limit = ankles[i].y - pivot.y +
                Mathf.Sqrt(Mathf.Max(0, reach * reach - offset.x * offset.x - offset.z * offset.z));
            float margin = Mathf.Max(0, .068f - Mathf.Abs(pelvis.y - limit));
            pelvis.y = Mathf.Min(pelvis.y, limit) - margin * margin / (.068f * 4);
        }
        if (imprint)
        {
            Contact(2, slope, pelvis.x, -.035f, .46f, .62f, .24f);
            imprint.SetVertices(shadowPoints, 0, shadowPoints.Length, UnityEngine.Rendering.MeshUpdateFlags.DontRecalculateBounds);
            imprint.SetUVs(0, shadowUV);
        }
        hips.SetLocalPositionAndRotation(pelvis, tilt);
        float lean = (heavy?6:2) + walk * (3 + 8 * climb);
        chest.localRotation = Quaternion.Euler(lean, -12 * push, 3 * sway);
        head.localRotation = Quaternion.Euler(-lean * .76f, 4 * push, -sway);
        for (int i = 0; i < 2; i++)
        {
            float side = i == 0 ? -1 : 1;
            SolveLeg(i, Quaternion.Inverse(tilt), pelvis);
            arms[i].localRotation = Quaternion.Euler(Mathf.Lerp(5, gait[i].shoulder, walk) - lean * .6f,
                side * 3, side * ((heavy?11:5) + 2 * walk));
            elbows[i].localRotation = Quaternion.Euler(-Mathf.Lerp(13, gait[i].flex * .78f, walk), 0, 0);
            hands[i].localRotation = Quaternion.Euler(4, side * -12, side * -3);
            // Each panel follows its own trailing leg. The hem lags the hip.
            skirts[i].localRotation = Quaternion.Euler(4 + 11 * walk + side * 12 * push,
                side * 5 * Mathf.Cos(cycle) * walk, side * (4 + 5 * walk));
            hems[i].localRotation = Quaternion.Euler(3 + 13 * walk + side * 7 * Mathf.Cos(cycle - .75f) * walk,
                0, side * 3);
        }
    }

    void SolveLeg(int i, Quaternion inverse, Vector3 pelvis)
    {
        // Two-link solution with the scout's lateral calf and ankle offsets.
        Vector3 p = inverse * (ankles[i] - pelvis) - thighs[i].localPosition;
        Vector3 upper = calves[i].localPosition;
        Vector3 lower = feet[i].localPosition;
        float x = upper.x + lower.x;
        float height = Mathf.Sqrt(Mathf.Max(0, p.x * p.x + p.y * p.y - x * x));
        float roll = Mathf.Atan2(p.x, -p.y) - Mathf.Atan2(x, height);
        float cosine = (height * height + p.z * p.z - upper.y * upper.y - lower.y * lower.y) / (2 * upper.y * lower.y);
        float knee = Mathf.Acos(Mathf.Clamp(cosine, -1, 1));
        float pitch = Mathf.Atan2(-p.z, height) - Mathf.Atan2(-lower.y * Mathf.Sin(knee), -upper.y - lower.y * Mathf.Cos(knee));
        var thigh = Quaternion.AngleAxis(roll * Mathf.Rad2Deg, Vector3.forward) *
            Quaternion.AngleAxis(pitch * Mathf.Rad2Deg, Vector3.right);
        var shin = Quaternion.AngleAxis(knee * Mathf.Rad2Deg, Vector3.right);
        thighs[i].localRotation = thigh;
        calves[i].localRotation = shin;
        feet[i].localRotation = Quaternion.Inverse(thigh * shin) * inverse * boots[i];
    }
}
}
