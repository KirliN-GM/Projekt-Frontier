namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.SceneManagement;

// Scene-owned scenery. There is one frozen mesh per species, even if a room
// contains many of the same creature. No target, physics, rig or update loop.
public sealed class FallenEnemy : MonoBehaviour
{
    public EnemyRole Role { get; private set; }
    public int Variant { get; private set; }

    sealed class Pose
    {
        public Mesh mesh;
        public Material material;
        public int references;
    }
    // Actors can share combat behaviour while having different silhouettes.
    static readonly Dictionary<(EnemyRole,int),Pose> poses = new();
    static Mesh patch;
    static Material shade;

    internal static void Settle(EnemyHealth owner, EnemyRole role, Renderer model, int signal, int variant=0)
    {
        var key = (role,variant);
        if (!poses.TryGetValue(key, out Pose pose))
        {
            pose = new Pose { material = new Material(model.sharedMaterial) };
            if (model is SkinnedMeshRenderer skin)
            {
                var mesh = new Mesh();
                skin.BakeMesh(mesh);
                // Fold only the parts that would penetrate the deck. Preserve
                // the height of the shell and the spread of the limbs.
                Vector3[] points = mesh.vertices;
                for (int i=0; i<points.Length; ++i)
                    points[i].y = Mathf.Max(-.988f, points[i].y);
                mesh.vertices = points;
                mesh.RecalculateBounds();
                mesh.UploadMeshData(true);
                pose.mesh = mesh;
            }
            else
            {
                // Drone and Regent use rigid meshes posed by their shader.
                // The live renderer destroys its own assets on last despawn.
                pose.mesh = Instantiate(model.GetComponent<MeshFilter>().sharedMesh);
            }
            pose.mesh.name = "Fallen " + role + (variant==0 ? "" : " " + variant);
            pose.material.name = pose.mesh.name;
            pose.material.SetVector(signal, new Vector4(0,0,1,0));
            poses.Add(key, pose);
        }
        ++pose.references;
        var body = Part(pose.mesh, pose.material);
        var source = owner.gameObject.scene;
        if (body.scene != source) SceneManager.MoveGameObjectToScene(body, source);
        var fallen=body.AddComponent<FallenEnemy>();
        fallen.Role = role;
        fallen.Variant = variant;
        var pos = owner.transform.position;
        float deck = CommandBridge.Surface(pos);
        Quaternion slope = CommandBridge.Incline(pos);
        pos.y = deck;
        float height = role == EnemyRole.Drone ? .38f : 1f;
        body.transform.SetPositionAndRotation(pos + (slope*Vector3.up)*height, slope*model.transform.rotation);
        body.transform.localScale = model.transform.lossyScale;
        Contact(body.transform, pos, slope, role);

        model.enabled = false;
        // Remove the original actor, including its joints and combat scripts.
        // The scenery is a separate root, so mission cleanup cannot cull it.
        Destroy(body,Mathf.Max(.01f,10f-(Time.time-owner.DiedAt)));
        Destroy(owner.gameObject);
    }

    static GameObject Part(Mesh mesh, Material material)
    {
        var obj = new GameObject(mesh.name, typeof(MeshFilter), typeof(MeshRenderer));
        obj.GetComponent<MeshFilter>().sharedMesh = mesh;
        var renderer = obj.GetComponent<MeshRenderer>();
        renderer.sharedMaterial = material;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
        renderer.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        return obj;
    }

    static void Contact(Transform body, Vector3 pos, Quaternion slope, EnemyRole role)
    {
        if (!shade)
        {
            var shader = Resources.Load<Shader>("FrontierDronePool");
            if (!shader || !shader.isSupported) return;
            shade = new Material(shader) {name="Fallen contact"};
            shade.SetVector("_DroneSignal", new Vector4(0,0,1,0));
            patch = new Mesh {name="Fallen contact"};
            patch.vertices = new[] {new Vector3(-1,0,-1),new Vector3(-1,0,1),
                new Vector3(1,0,1),new Vector3(1,0,-1)};
            patch.triangles = new[] {0,1,2,0,2,3};
            patch.UploadMeshData(true);
        }
        float size = role == EnemyRole.Titan ? 4.4f : role == EnemyRole.Regent ? 3.2f :
            role == EnemyRole.Borer ? 1.65f : role == EnemyRole.Warden ? 1.35f : 1.05f;
        var shadow = Part(patch, shade).transform;
        shadow.SetParent(body, false);
        shadow.SetPositionAndRotation(pos+Vector3.up*.016f, slope);
        shadow.localScale = new Vector3(size,1,size);
    }

    void OnDestroy()
    {
        var key = (Role,Variant);
        if (!poses.TryGetValue(key,out Pose pose) || --pose.references > 0) return;
        poses.Remove(key);
        Destroy(pose.mesh);
        Destroy(pose.material);
        if (poses.Count != 0) return;
        if (patch) Destroy(patch);
        if (shade) Destroy(shade);
        patch = null;
        shade = null;
    }
}
}
