namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.Rendering;
using UnityEngine.UI;

// This studio owns only a skeleton, a renderer and its lights. Never instantiate
// a gameplay controller, change the selected class or move the active player.
public sealed partial class PilotPreview : MonoBehaviour, IDragHandler
{
    const int StudioLayer=28;
    const int Mask=1<<StudioLayer;
    Transform studio, actor, spine, head;
    readonly Transform[] shoulders=new Transform[2];
    Camera lens;
    RenderTexture portrait;
    Mesh suit, platform;
    Material fabric, glow;
    FrontierRole pilotRole;
    float turn, targetTurn, clock;
    RectTransform frame;

    internal static void Show(RectTransform host, FrontierRole role,GearBag bag) => Mount(host,role,false,bag);
    internal static void ShowAbility(RectTransform host, FrontierRole role,GearBag bag=null) => Mount(host,role,true,bag);

    static void Mount(RectTransform host, FrontierRole role, bool ability,GearBag bag)
    {
        if(!host)return;
        var panel=new GameObject("Class portrait",typeof(RectTransform),typeof(CanvasRenderer),typeof(RawImage));
        panel.layer=host.gameObject.layer;
        var rect=(RectTransform)panel.transform;
        rect.SetParent(host,false);
        rect.anchorMin=Vector2.zero;
        rect.anchorMax=Vector2.one;
        rect.offsetMin=rect.offsetMax=Vector2.zero;
        var preview=panel.AddComponent<PilotPreview>();
        preview.frame=rect;
        preview.Build(role);
        preview.Dress(bag,ability);
    }

    static Transform Child(Transform parent,string label)
    {
        var node=new GameObject(label){layer=StudioLayer,hideFlags=HideFlags.DontSave};
        node.transform.SetParent(parent,false);
        return node.transform;
    }

    void Build(FrontierRole role)
    {
        pilotRole=role;
        var source=Resources.Load<GameObject>("FrontierRig").GetComponent<global::ScoutMotion>();
        var recon=source.GetComponent<SkinnedMeshRenderer>();
        studio=Child(null,"Frontier / class preview");
        studio.position=new Vector3(1100,600,-500);
        actor=Child(studio,role.ToString());
        skin=actor.gameObject.AddComponent<SkinnedMeshRenderer>();
        var bones=new Dictionary<Transform,Transform>{{source.transform,actor}};
        Transform Copy(Transform original)
        {
            if(bones.TryGetValue(original,out var existing))return existing;
            var t=Child(Copy(original.parent),original.name);
            t.SetLocalPositionAndRotation(original.localPosition,original.localRotation);
            t.localScale=original.localScale;
            bones.Add(original,t);
            return t;
        }
        var joints=recon.bones;
        skin.bones=System.Array.ConvertAll(joints,Copy);
        skin.rootBone=Copy(recon.rootBone);
        skin.shadowCastingMode=ShadowCastingMode.Off;
        skin.receiveShadows=false;
        skin.lightProbeUsage=LightProbeUsage.Off;
        skin.reflectionProbeUsage=ReflectionProbeUsage.Off;
        skin.skinnedMotionVectors=false;
        skin.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        spine=Copy(source.chest);
        head=Copy(source.head);
        bool heavy=role==FrontierRole.Heavy;
        if(heavy)
        {
            // The procedural plates use the same bone indices as the field rig.
            var builder=new HeavySculpt(joints);
            builder.Torso(source.hips,source.chest);
            builder.Face(source.head);
            builder.Arms(source.arms,source.elbows,source.hands);
            builder.Legs(source.thighs,source.calves,source.feet,source.skirts[1],source.hems[1]);
            suit=builder.Bake();
            var shader=Resources.Load<Shader>("HeavySuit");
            if(!shader || !shader.isSupported)shader=Resources.Load<Shader>("FrontierScout");
            fabric=new Material(shader){name="Dzianis / portrait"};
            fabric.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
            skin.sharedMesh=suit;
            skin.sharedMaterial=fabric;
            head.localPosition=new Vector3(0,.438f,.024f);
            Copy(source.skirts[1]).localPosition=new Vector3(.238f,.089f,-.036f);
            Copy(source.hems[1]).localPosition=new Vector3(.041f,-.249f,-.036f);
        }
        else
        {
            skin.sharedMesh=role==FrontierRole.Scout?recon.sharedMesh:Resources.Load<Mesh>(role.ToString());
            skin.sharedMaterial=role==FrontierRole.Scout?recon.sharedMaterial:Resources.Load<Material>(role.ToString());
        }
        skin.localBounds=new Bounds(Vector3.zero,Vector3.one*4.8f);
        for(int i=0;i<2;++i)
        {
            float s=i==0?-1:1;
            var leg=Copy(source.thighs[i]);
            var arm=shoulders[i]=Copy(source.arms[i]);
            var elbow=elbows[i]=Copy(source.elbows[i]);
            hands[i]=Copy(source.hands[i]);
            if(heavy)
            {
                leg.localPosition=new Vector3(s*.138f,-.01f,0);
                arm.localPosition=new Vector3(s*.30f,.347f,0);
                elbow.localPosition=new Vector3(s*.056f,-.351f,0);
                hands[i].localPosition=new Vector3(s*.016f,-.312f,0);
            }
            leg.localRotation=Quaternion.Euler(-6+s*5,s*9,s*(heavy?6:4));
            Copy(source.calves[i]).localRotation=Quaternion.Euler(10-s*3,0,0);
            Copy(source.feet[i]).localRotation=Quaternion.Euler(-4-s*2,0,-s*(heavy?6:4));
            elbow.localRotation=Quaternion.Euler(-21+s*5,s*9,-s*12);
            hands[i].localRotation=Quaternion.Euler(7,-s*7,s*3);
            Copy(source.skirts[i]).localRotation=Quaternion.Euler(1,s*2,s*5);
        }
        Pose();
        // Measure the posed geometry, including the heavy suit, whose shared
        // bounds are intentionally oversized for combat animation.
        var measure=new Mesh();
        skin.BakeMesh(measure,false);
        measure.RecalculateBounds();
        var bounds=measure.bounds;
        Destroy(measure);
        float h=height=Mathf.Max(1f,bounds.size.y);
        actor.localPosition=Vector3.up*(-bounds.center.y+.032f*h);
        float floor=-.468f*h;
        BuildFloor(h,floor,role);
        LightAt("Warm key",new Vector3(-1.16f,1.28f,-1.62f),new Color(1,.83f,.68f),3.25f);
        LightAt("Cold rim",new Vector3(.89f,.88f,.76f),new Color(.31f,.78f,1f),4.5f);
        LightAt("Fill",new Vector3(1.34f,.18f,-1.18f),new Color(.48f,.7f,1f),1.25f);

        lens=Child(studio,"Portrait camera").gameObject.AddComponent<Camera>();
        lens.cullingMask=Mask;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(6,17,29,255);
        lens.allowHDR=false;
        lens.allowMSAA=false;
        lens.useOcclusionCulling=false;
        lens.nearClipPlane=.1f;
        lens.farClipPlane=14;
        lens.transform.localPosition=new Vector3(0,.276f*h,-3*h);
        lens.transform.LookAt(studio.position);
        lens.fieldOfView=22.8f;
        portrait=new RenderTexture(640,640,24,RenderTextureFormat.ARGB32){
            name="Frontier / portrait",filterMode=FilterMode.Bilinear,wrapMode=TextureWrapMode.Clamp
        };
        lens.targetTexture=portrait;
        // RawImage stretches the texture to the panel. Keep the rig's real
        // proportions even on the wider ability page.
        if(frame.rect.height>0 && frame.rect.width>0)lens.aspect=frame.rect.width/frame.rect.height;
        GetComponent<RawImage>().texture=portrait;
        studio.gameObject.SetActive(isActiveAndEnabled);
    }

    void LightAt(string label,Vector3 position,Color color,float brightness)
    {
        var lamp=Child(studio,label).gameObject.AddComponent<Light>();
        lamp.type=LightType.Point;
        lamp.cullingMask=Mask;
        lamp.transform.localPosition=position;
        lamp.range=4.5f;
        lamp.intensity=brightness;
        lamp.shadows=LightShadows.None;
        lamp.color=color;
    }

    // One vertex-coloured mesh draws the soft backlight and segmented plinth.
    void BuildFloor(float h,float floor,FrontierRole role)
    {
        var shader=Resources.Load<Shader>("FrontierPulse");
        if(!shader || !shader.isSupported)return;
        var panel=Child(studio,"Projection");
        var p=new List<Vector3>();
        var uv=new List<Vector3>();
        var color=new List<Color>();
        var triangles=new List<int>();
        var accent=role switch{
            FrontierRole.Assault=>new Color(.94f,.26f,.052f),
            FrontierRole.Heavy=>new Color(.98f,.54f,.08f),
            FrontierRole.Medic=>new Color(.078f,.92f,.51f),
            FrontierRole.Technician=>new Color(.24f,.52f,1),
            _=>new Color(.06f,.83f,.9f)
        };
        void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color tint,bool soft=false)
        {
            int k=p.Count;
            p.Add(a);p.Add(b);p.Add(c);p.Add(d);
            for(int i=0;i<4;i++)
            {
                uv.Add(soft?new Vector3(i==0||i==3?-1:1,i<2?-1:1,0):new Vector3(0,0,3));
                color.Add(new Color(tint.r,tint.g,tint.b,0));
            }
            triangles.Add(k);triangles.Add(k+1);triangles.Add(k+2);
            triangles.Add(k);triangles.Add(k+2);triangles.Add(k+3);
        }
        float top=h*1.14f;
        Quad(new Vector3(-top,-top*.9f,1.1f),new Vector3(top,-top*.9f,1.1f),
            new Vector3(top,top*1.1f,1.1f),new Vector3(-top,top*1.1f,1.1f),
            new Color(.014f,.056f,.092f),true);
        Vector3 Point(float r,float angle)=>new Vector3(h*r*Mathf.Cos(angle),floor,h*r*Mathf.Sin(angle));
        for(int i=0;i<120;i++)
        {
            float step=Mathf.PI/60;
            float a=step*i,b=a+step;
            void Arc(float inner,float outer,Color tint,float end)
                =>Quad(Point(inner,a),Point(outer,a),Point(outer,end),Point(inner,end),tint);
            Arc(.196f,.348f,new Color(.009f,.023f,.038f),b);
            Arc(.311f,.316f,accent*.16f,b);
            if(i%20<17)Arc(.322f,.334f,accent*.58f,b);
            if(i%3==0)Arc(.358f,i%15==0?.402f:.375f,accent*.33f,a+.014f);
        }
        platform=new Mesh{name="Frontier / plinth"};
        platform.SetVertices(p);platform.SetUVs(0,uv);platform.SetColors(color);platform.SetTriangles(triangles,0);
        platform.UploadMeshData(true);
        panel.gameObject.AddComponent<MeshFilter>().sharedMesh=platform;
        var renderer=panel.gameObject.AddComponent<MeshRenderer>();
        renderer.shadowCastingMode=ShadowCastingMode.Off;
        renderer.receiveShadows=false;
        renderer.sharedMaterial=glow=new Material(shader);
    }

    public void OnDrag(PointerEventData e)
    {
        var camera=e.pressEventCamera;
        if(RectTransformUtility.ScreenPointToLocalPointInRectangle(frame,e.position,camera,out var to) &&
           RectTransformUtility.ScreenPointToLocalPointInRectangle(frame,e.position-e.delta,camera,out var from))
            targetTurn-=(to.x-from.x)*260/Mathf.Max(1,frame.rect.width);
    }

    void Pose()
    {
        var idle=PilotIdle.Sample(pilotRole,clock,clock);
        // Keep the boots fixed on the plinth. Dragging only controls the root.
        actor.localRotation=Quaternion.Euler(0,153+turn,0);
        spine.localRotation=Quaternion.Euler(new Vector3(2,5,1.2f)+idle.chest);
        head.localRotation=Quaternion.Euler(new Vector3(-1,12,-1)+idle.head);
        float lift=idle.breath;
        float counter=-.4f*idle.chest.z;
        shoulders[0].localRotation=Quaternion.Euler(4+.8f*lift,-2,-9-.6f*lift+counter);
        shoulders[1].localRotation=Quaternion.Euler(5+.8f*lift,4,10+.6f*lift+counter);
        if(weapon)AnimateShowcase();
    }
    void LateUpdate()
    {
        if(!actor)return;
        float dt=Mathf.Min(.08f,Time.unscaledDeltaTime);
        clock+=dt;
        turn=Mathf.Lerp(turn,targetTurn,1-Mathf.Exp(-22*dt));
        Pose();
    }

    void OnEnable(){if(studio)studio.gameObject.SetActive(true);}
    void OnDisable(){if(studio)studio.gameObject.SetActive(false);}
    void OnDestroy()
    {
        ReleaseShowcase();
        if(lens)lens.targetTexture=null;
        if(studio)Destroy(studio.gameObject);
        if(portrait){portrait.Release();Destroy(portrait);}
        if(suit)Destroy(suit);
        if(fabric)Destroy(fabric);
        if(platform)Destroy(platform);
        if(glow)Destroy(glow);
    }
}
}

