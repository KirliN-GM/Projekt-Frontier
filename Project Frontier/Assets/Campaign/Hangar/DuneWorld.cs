namespace Frontier.Campaign
{
using UnityEngine;

// The terrain, track decals, skyline and encounter director share a single
// centreline and terrace heights in every quality mode.
public sealed class DuneWorld : MonoBehaviour
{
    public const float Origin = 600;
    static readonly Vector3[] Route = {
        new(0,0,17), new(17,0,17), new(26,9.5f,14.4f), new(31,9,14.7f),
        new(46,-6,13), new(49,-6,13), new(71,7,12.5f),
        new(96,-4,16), new(111,-4,16), new(123,8,15.8f), new(130,8,15.8f),
        new(142,-8.5f,15.4f), new(149,-8.5f,15.4f), new(163,6.5f,16.5f), new(177,-3,18),
        new(188,-3,18), new(202,3,14), new(216,0,22), new(234,0,23), new(262,0,21)
    };
    public static float Center(float z) => Track(z).y;
    internal static float LegacyWidth(float z) => Track(z).z;

    // Both banks retreat by 7.5 m, leaving the central ore runners and
    // encounter positions untouched. Blend back before the queen's arena.
    // The cliff, sand, cave arch, steering and collision share this edge.
    public static float HalfWidth(float z)
    {
        float access=Mathf.Min(Mathf.InverseLerp(4,14,z),Mathf.InverseLerp(202,188,z));
        return LegacyWidth(z)+Mathf.SmoothStep(0,7.5f,access);
    }
    static Vector3 Track(float z)
    {
        for(int i=1;i<Route.Length;i++)
        {
            if(z>Route[i].x) continue;
            var a=Route[i-1]; var b=Route[i];
            float t=Mathf.InverseLerp(a.x,b.x,z);
            return Vector3.LerpUnclamped(a,b,t*t*(3-2*t));
        }
        return Route[Route.Length-1];
    }
    static DuneWorld baking;
    Texture2D texture;
    byte[] shade;
    int width, layer;
    static readonly int ShadowID=Shader.PropertyToID("_DuneShadow");

    public void Build()
    {
        transform.position=Vector3.forward*Origin;
        layer=LayerMask.NameToLayer("ArenaObstacle");
        width=LocalGameSettings.Quality==0 ? 256 : 512;
        shade=new byte[width*width*4];
        var sky=GameObject.Find("OrbitalSky");
        if(sky) sky.SetActive(false);
        var sun=GameObject.Find("Directional Light");
        if(sun)
        {
            sun.transform.rotation=Quaternion.LookRotation(new Vector3(.56f,-.82f,-.4f));
            var light=sun.GetComponent<Light>();
            if(light){light.color=new Color(1,.924f,.78f);light.intensity=1.28f;}
        }
        var camera=FindAnyObjectByType<HangarCamera>();
        gameObject.AddComponent<DuneSky>().Build(camera.GetComponent<Camera>());
        baking=this;
        try
        {
            gameObject.AddComponent<DuneTerrain>().Build();
            // The side colliders overlap at their ends, with no gaps on bends.
            for(int s=-1;s<=1;s+=2)
            {
                for(int z=-14;z<264;z+=2)
                {
                    float x0=Center(z)+s*(HalfWidth(z)+.55f);
                    float x1=Center(z+2)+s*(HalfWidth(z+2)+.55f);
                    var d=new Vector2(x1-x0,2);
                    Solid((x0+x1)/2,z+1,.65f,d.magnitude/2+.24f,6,Mathf.Atan2(d.x,2)*Mathf.Rad2Deg);
                }
            }
            Solid(0,-14.5f,26,.6f,6,0);
            Solid(0,264.5f,26,.6f,6,0);
            gameObject.AddComponent<DuneCliffs>().Build();
            gameObject.AddComponent<DuneColony>().Build();
            CavernPassage.Build(transform,2);
            Physics.SyncTransforms();
            gameObject.AddComponent<DuneScrub>().Build();
            // A single-channel projected shadow atlas avoids dynamic shadow maps
            // for the hundreds of static objects lining the trail.
            texture=new Texture2D(width,width*4,TextureFormat.R8,true,true)
            {name="Aster | sunlight",wrapMode=TextureWrapMode.Clamp,filterMode=FilterMode.Bilinear};
            texture.SetPixelData(shade,0);
            texture.Apply(true,true);
            Shader.SetGlobalTexture(ShadowID,texture);
        }
        finally { baking=null; shade=null; }
        FieldBays.Build(transform);
    }

    void Solid(float x, float z, float rx,float rz,float h,float yaw)
    {
        var item=new GameObject("Colony solid"){layer=layer};
        item.transform.SetParent(transform,false);
        item.transform.localPosition=new Vector3(x,0,z);
        item.transform.localRotation=Quaternion.Euler(0,yaw,0);
        var box=item.AddComponent<BoxCollider>();
        // Steering samples the planar footprint at y=1 while the eye and
        // projectile sweeps run at the actual height of the landing.
        float top=KhepriRoute.Floor(z)+h;
        box.center=new Vector3(0,top*.5f,0);
        box.size=new Vector3(rx*2,top,rz*2);
    }
    public static void Block(float x,float z,float radiusX,float radiusZ,float height,float yawDegrees=0)
    {
        baking.Solid(x,z,radiusX,radiusZ,height,yawDegrees);
        Shade(x,z,radiusX,radiusZ,height,yawDegrees);
    }

    // Extrude the footprint away from the sun, intersect the projected ray
    // with an oriented rounded rectangle and add a softer contact fringe.
    public static void Shade(float x,float z,float radiusX,float radiusZ,float height,float yawDegrees=0)
    {
        var map=baking;
        if(!map || radiusX<=0 || radiusZ<=0 || height<=0) return;
        int n=map.width;
        float px=n/80f, step=1/px;
        float a=yawDegrees*Mathf.Deg2Rad, cos=Mathf.Cos(a),sin=Mathf.Sin(a);
        float dx=height*(.56f/.82f),dz=-height*(.40f/.82f);
        float ex=Mathf.Abs(cos)*radiusX+Mathf.Abs(sin)*radiusZ+.7f;
        float ez=Mathf.Abs(sin)*radiusX+Mathf.Abs(cos)*radiusZ+.7f;
        int l=Mathf.Max(0,(int)((x+40-ex)*px)),r=Mathf.Min(n-1,(int)((x+40+ex+dx)*px));
        int b=Mathf.Max(0,(int)((z+24-ez+dz)*px)),t=Mathf.Min(n*4-1,(int)((z+24+ez)*px));
        float u=cos*dx-sin*dz,v=sin*dx+cos*dz;
        float iu=1/Mathf.Max(Mathf.Abs(u),.0001f),iv=1/Mathf.Max(Mathf.Abs(v),.0001f);
        float ru=radiusX*iu,rv=radiusZ*iv;
        if (u<0) iu=-iu;
        if (v<0) iv=-iv;
        for(int j=b;j<=t;j++)
        for(int i=l;i<=r;i++)
        {
            float xx=(i+.5f)*step-40-x,zz=(j+.5f)*step-24-z;
            float ax=cos*xx-sin*zz,az=sin*xx+cos*zz;
            float sx=ax*iu,sz=az*iv;
            float near=Mathf.Max(0,Mathf.Max(sx-ru,sz-rv));
            float far=Mathf.Min(1,Mathf.Min(sx+ru,sz+rv));
            float f=Mathf.Clamp01((near+far)*.5f);
            float corner=Mathf.Min(radiusX,radiusZ)*.34f;
            float k=Mathf.Max(0,Mathf.Abs(ax-u*f)-radiusX+corner);
            float m=Mathf.Max(0,Mathf.Abs(az-v*f)-radiusZ+corner);
            float sdf=Mathf.Sqrt(k*k+m*m)-corner;
            float contact=Mathf.Clamp01(1-2.0f*Mathf.Max(Mathf.Abs(ax)-radiusX,Mathf.Abs(az)-radiusZ));
            float strength=Mathf.Min(1,Mathf.Clamp01(.52f-sdf/(.14f+f*.23f))*.87f + contact*.36f);
            int index=j*n+i;
            if(strength*255>map.shade[index]) map.shade[index]=(byte)(strength*255);
        }
    }

    void OnDestroy()
    {
        if(texture){Shader.SetGlobalTexture(ShadowID,Texture2D.blackTexture); Destroy(texture);}
    }
}
}
