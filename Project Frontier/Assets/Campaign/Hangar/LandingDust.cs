namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// All four exhaust plumes share a static carrier mesh. The cutscene supplies
// its own clock, including while gameplay and scaled particle time are paused.
[DisallowMultipleComponent]
public sealed class LandingDust : MonoBehaviour
{
    static readonly int Flight = Shader.PropertyToID("_Flight");
    Mesh geometry;
    Material sand;
    MeshRenderer batch;

    public static LandingDust Create(Vector3 groundCenter)
    {
        var go = new GameObject("Khepri | Downwash");
        go.transform.position = groundCenter;
        var dust = go.AddComponent<LandingDust>();
        var shader = Resources.Load<Shader>("LandingDust");
        var field = Resources.Load<Texture2D>("DuneSandField");
        if (!shader || !shader.isSupported || !field) return dust;
        dust.geometry = MakeParticles(LocalGameSettings.Quality == 0);
        dust.sand = new Material(shader) {name="Dust and dislodged gravel"};
        dust.sand.SetTexture("_Field",field);
        go.AddComponent<MeshFilter>().sharedMesh = dust.geometry;
        dust.batch = go.AddComponent<MeshRenderer>();
        dust.batch.enabled = false;
        dust.batch.sharedMaterial = dust.sand;
        dust.batch.shadowCastingMode = ShadowCastingMode.Off;
        dust.batch.receiveShadows = false;
        dust.batch.lightProbeUsage = LightProbeUsage.Off;
        dust.batch.reflectionProbeUsage = ReflectionProbeUsage.Off;
        dust.batch.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        return dust;
    }

    public void Pose(float seconds, float height, float power)
    {
        if (!batch) return;
        float h = Mathf.Max(0,height);
        float pressure = Mathf.Clamp01(power)/(1+.085f*h*h);
        batch.enabled = pressure>.004f;
        if (batch.enabled)
            sand.SetVector(Flight,new Vector4(seconds,pressure,Mathf.Min(1,h*.24f),Mathf.Sqrt(pressure)));
    }

    static Mesh MakeParticles(bool low)
    {
        // Ground scours, pebble shadows, suspended dust, fine grains, stones.
        int[] counts = low ? new[]{20,12,32,52,12} : new[]{36,24,64,100,24};
        int total = 0;
        foreach (int count in counts) total += count;
        var positions = new Vector3[total*4];
        var corners = new Vector4[total*4];
        var seeds = new Vector4[total*4];
        var indices = new int[total*6];
        int n=0;
        for (int kind=0;kind<counts.Length;kind++)
        {
            // Identical seeds for a stone and its moving ground shadow.
            var rng = new System.Random(8125 + (kind==4 ? 1 : kind)*151);
            float Sample() => (float)rng.NextDouble();
            for(int j=0;j<counts[kind];j++,n++)
            {
                float side = (j&1)==0 ? -1 : 1;
                float end = (j&2)==0 ? -1 : 1;
                var nozzle = new Vector3(side*2.19f,0,end<0 ? -1.92f : .64f);
                float angle = (Sample()-.5f)*3.95f+.5f;
                Vector4 key = new Vector4(side*Mathf.Cos(angle),end*Mathf.Sin(angle),Sample(),Sample());
                int v = n*4, i = n*6;
                float phase = Sample();
                for(int k=0;k<4;k++)
                {
                    positions[v+k]=nozzle;
                    corners[v+k]=new Vector4(k==0||k==3 ? -1:1, k<2 ? -1:1,kind,phase);
                    seeds[v+k]=key;
                }
                indices[i]=indices[i+3]=v;
                indices[i+1]=v+1;
                indices[i+2]=indices[i+4]=v+2;
                indices[i+5]=v+3;
            }
        }
        var mesh = new Mesh {name="Shuttle dust jets"};
        mesh.vertices=positions;
        mesh.SetUVs(0,corners);
        mesh.SetUVs(1,seeds);
        mesh.triangles=indices;
        mesh.bounds=new Bounds(Vector3.up*1.5f,new Vector3(30,8,30));
        mesh.UploadMeshData(true);
        return mesh;
    }

    void OnDestroy()
    {
        if(geometry)Destroy(geometry);
        if(sand)Destroy(sand);
    }
}
}
