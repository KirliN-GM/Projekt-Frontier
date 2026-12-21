namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// The mission clock drives strength. Only the gameplay lens renders the front.
[DefaultExecutionOrder(45)]
[DisallowMultipleComponent]
public sealed class WeatherFront : MonoBehaviour
{
    enum Front { Filters, Rain, Snow, Spores, Sand }
    static readonly int Flow = Shader.PropertyToID("_Flow");
    PlayerHealth pilot;
    HangarCamera rig;
    Camera lens;
    Mesh cloud;
    Material material;
    AudioSource air;
    AudioClip loop;
    float strength, elapsed;

    public void Init(PlayerHealth player,int map)
    {
        pilot=player;
        rig=FindAnyObjectByType<HangarCamera>();
        if(!rig || air)return;
        lens=rig.GetComponent<Camera>();
        var front=CampaignRules.Indoor(map)?Front.Filters:
            map is 4 or 14?Front.Rain:map is 6 or 15?Front.Snow:map==9?Front.Spores:Front.Sand;
        var shader=Resources.Load<Shader>("FrontierWeather");
        if(shader && shader.isSupported)
        {
            material=new Material(shader){name="Weather / "+front};
            // World velocity, turbulence, particle radius and exposure trail.
            void Tint(Color dust,Color haze,Vector4 wind,float radius,float trail)
            {
                material.SetColor("_Dust",dust);
                material.SetColor("_Haze",haze);
                material.SetVector("_Wind",wind);
                material.SetVector("_Shape",new Vector4(radius,trail,0,0));
            }
            switch(front)
            {
                case Front.Filters:
                    Tint(new Color(.67f,.92f,1,.53f),new Color(.31f,.49f,.61f,.13f),
                        new Vector4(1.7f,-.35f,.83f,.65f),.024f,.008f); break;
                case Front.Rain:
                    Tint(new Color(.68f,.84f,1,.52f),new Color(.26f,.39f,.53f,.12f),
                        new Vector4(3,-16,-1.7f,.12f),.013f,.017f); break;
                case Front.Snow:
                    Tint(new Color(.87f,.95f,1,.91f),new Color(.57f,.76f,.91f,.16f),
                        new Vector4(5,-3,1.3f,.93f),.039f,.006f); break;
                case Front.Spores:
                    Tint(new Color(.78f,1,.37f,.91f),new Color(.21f,.45f,.34f,.13f),
                        new Vector4(.6f,.46f,.58f,.91f),.052f,0); break;
                default:
                    Tint(new Color(1,.7f,.31f,.67f),new Color(.72f,.37f,.16f,.16f),
                        new Vector4(7.5f,-.42f,2.4f,1.06f),.022f,.012f); break;
            }
            cloud=Cloud(LocalGameSettings.Quality);
        }
        air=gameObject.AddComponent<AudioSource>();
        air.playOnAwake=false;
        air.loop=true;
        air.spatialBlend=0;
        air.priority=210;
        air.volume=0;
        air.clip=loop=Wind(front);
    }

    public void Set(float intensity) => strength=Mathf.Clamp01(intensity);

    void LateUpdate()
    {
        bool visible=strength>.001f && pilot && !pilot.IsDead && pilot.gameObject.activeInHierarchy &&
            rig && rig.isActiveAndEnabled && lens && lens.isActiveAndEnabled && !ShuttleFlight.Active;
        bool audible=visible && Time.timeScale>0 && !LocalGameSettings.EffectsMuted;
        if(air)
        {
            if(!audible)
            {
                if(air.isPlaying)air.Stop();
            }
            else
            {
                air.volume=strength*(.064f+.008f*Mathf.Sin(elapsed*1.1f));
                if(!air.isPlaying)air.Play();
            }
        }
        if(!visible)return;
        elapsed+=Time.deltaTime;
        if(!material || !cloud)return;
        material.SetVector(Flow,new Vector4(elapsed,strength,
            rig.Mode==HangarCamera.View.Overhead?1:0,Mathf.Sin(.83f*elapsed)));
        var draw=new RenderParams(material){
            camera=lens, shadowCastingMode=ShadowCastingMode.Off, receiveShadows=false,
            lightProbeUsage=LightProbeUsage.Off, reflectionProbeUsage=ReflectionProbeUsage.Off,
            worldBounds=new Bounds(lens.transform.position,Vector3.one*160)
        };
        Graphics.RenderMesh(draw,cloud,0,Matrix4x4.identity);
    }

    // One immutable mesh. A few undulating haze sheets use the regular depth
    // test, so even the mobile preset needs no camera depth copy or post pass.
    static Mesh Cloud(int quality)
    {
        const int W=12,H=8;
        int layers=quality==0?2:3;
        int grains=quality==0?640:quality==1?1120:1580;
        int dots=layers*(W+1)*(H+1);
        var p=new Vector3[dots+4*grains];
        var uv=new Vector2[p.Length];
        var triangles=new int[6*(W*H*layers+grains)];
        int index=0,vertex=0;
        void Quad(int a,int b,int c,int d)
        {
            triangles[index++]=a;triangles[index++]=b;triangles[index++]=c;
            triangles[index++]=a;triangles[index++]=c;triangles[index++]=d;
        }
        for(int layer=layers;layer>=1;--layer)
        for(int y=0;y<=H;++y)
        for(int x=0;x<=W;++x)
        {
            // Negative Z denotes a haze vertex. Positive Z stores a particle seed.
            p[vertex]=new Vector3(2f*x/W-1,2f*y/H-1,-layer);
            if(x<W && y<H)Quad(vertex,vertex+1,vertex+W+2,vertex+W+1);
            vertex++;
        }
        var rng=new System.Random(7041);
        float Seed()=>(float)rng.NextDouble();
        for(int i=0;i<grains;++i)
        {
            var seed=new Vector3(Seed(),Seed(),Seed());
            Quad(vertex,vertex+1,vertex+2,vertex+3);
            p[vertex]=p[vertex+1]=p[vertex+2]=p[vertex+3]=seed;
            uv[vertex++]=new Vector2(-1,-1);uv[vertex++]=new Vector2(1,-1);
            uv[vertex++]=new Vector2(1,1);uv[vertex++]=new Vector2(-1,1);
        }
        var mesh=new Mesh{name="Weather / Front",vertices=p,uv=uv,triangles=triangles};
        mesh.UploadMeshData(true);
        return mesh;
    }

    // Filtered noise, occasional raindrops and a narrow resonance for the
    // ventilation fans. Bake once per mission; crossfade over the loop seam.
    static AudioClip Wind(Front front)
    {
        const int rate=16000,count=4*rate,overlap=rate/4;
        var data=new float[count];
        var random=new System.Random(531+(int)front);
        float low=0,body=0,drop=0;
        bool rain=front==Front.Rain,duct=front==Front.Filters;
        float cutoff=rain?.51f:duct?.22f:front==Front.Spores?.09f:.15f;
        for(int i=0;i<count+overlap;i++)
        {
            float n=(float)random.NextDouble()*2-1;
            low+=.032f*(n-low);
            body+=cutoff*(n-body);
            float s=.98f*low+.43f*body;
            if(rain)
            {
                drop=n>.998f?.33f:drop*.984f;
                s+=n*drop;
            }
            if(duct)s+=.066f*Mathf.Sin(i*(2*Mathf.PI*97/rate));
            if(i<count)data[i]=s;
            else data[i-count]=Mathf.Lerp(s,data[i-count],(i-count)/(float)overlap);
        }
        var clip=AudioClip.Create("Weather / "+front,count,1,rate,false);
        clip.SetData(data,0);
        return clip;
    }

    void OnDisable()
    {
        if(air)air.Stop();
    }

    void OnDestroy()
    {
        if(air)Destroy(air);
        if(loop)Destroy(loop);
        if(material)Destroy(material);
        if(cloud)Destroy(cloud);
    }
}
}
