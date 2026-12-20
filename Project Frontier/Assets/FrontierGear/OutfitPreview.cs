using UnityEngine;
using UnityEngine.UI;
using UnityEngine.EventSystems;

public sealed class OutfitPreview:MonoBehaviour,IDragHandler
{
    RectTransform safe;
    GameObject stage;
    Camera lens;
    ScoutMotion model;
    RenderTexture target;
    Quaternion spine,head;
    float turn;
    public void Show(ScoutMotion source,RectTransform frame)
    {
        safe=frame;
        stage=new GameObject("Outfit studio");
        stage.transform.position=new Vector3(1100,600,0);
        model=Instantiate(source,stage.transform,false);
        model.enabled=false;
        var role=source.health.GetComponent<PlayerProgression>().Gear.role;
        var neutral=role==FrontierRole.Scout
            ?Resources.Load<GameObject>("FrontierRig").GetComponent<SkinnedMeshRenderer>().sharedMaterial
            :Resources.Load<Material>(role.ToString());
        model.GetComponent<SkinnedMeshRenderer>().sharedMaterial=neutral;
        model.transform.localPosition=Vector3.zero;
        model.transform.localScale=Vector3.one;
        spine=model.chest.localRotation;head=model.head.localRotation;
        foreach(var t in model.GetComponentsInChildren<Transform>(true))t.gameObject.layer=28;
        foreach(var r in model.GetComponentsInChildren<Renderer>()){
            r.forceRenderingOff=false;
            if(r is LineRenderer || r is SpriteRenderer)r.enabled=false;
        }
        lens=new GameObject("Outfit camera").AddComponent<Camera>();
        lens.transform.SetParent(stage.transform,false);
        lens.transform.localPosition=new Vector3(0,.08f,-4);
        lens.transform.LookAt(stage.transform);
        lens.cullingMask=1<<28;
        lens.fieldOfView=35;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(13,27,39,255);
        target=new RenderTexture(512,768,24);
        lens.targetTexture=target;
        GetComponent<RawImage>().texture=target;
        var light=new GameObject("Key light").AddComponent<Light>();
        light.transform.SetParent(stage.transform,false);
        light.transform.localPosition=new Vector3(-1,1,-1.7f);
        light.range=5;light.intensity=2.2f;light.cullingMask=1<<28;
        LateUpdate();
    }
    public void OnDrag(PointerEventData e){turn-=e.delta.x*.38f;}
    void LateUpdate()
    {
        if(!model || !safe)return;
        var size=((RectTransform)safe.parent).rect.size;
        safe.localScale=Vector3.one*Mathf.Min(size.x/1120,size.y/650);
        float t=Time.unscaledTime;
        model.transform.localRotation=Quaternion.Euler(0,164+turn+8*Mathf.Sin(.53f*t),0);
        model.chest.localRotation=spine*Quaternion.Euler(1.7f*Mathf.Sin(2.4f*t),0,0);
        model.head.localRotation=head*Quaternion.Euler(0,5*Mathf.Sin(t),0);
    }
    void OnDisable()
    {
        if(stage)stage.SetActive(false);
    }
    void OnDestroy()
    {
        if(lens)lens.targetTexture=null;
        if(stage)Destroy(stage);
        if(target){target.Release();Destroy(target);}
    }
}