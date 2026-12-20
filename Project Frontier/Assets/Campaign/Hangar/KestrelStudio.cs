namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.Rendering;
using UnityEngine.UI;

// This stand has no flight controller or audio listener. Its camera renders only
// when a view changes, keeping the hangar idle while the pilot reads the menu.
[RequireComponent(typeof(RawImage))]
public sealed class KestrelStudio : MonoBehaviour, IDragHandler
{
    const int StudioLayer=28;
    Camera lens;
    FrontierShuttle craft;
    RenderTexture film;
    RectTransform panel;
    float yaw,pitch;
    internal int View {get; private set;}
    internal int Colour => craft.PaintIndex;
    internal void StartInspection()
    {
        panel=(RectTransform)transform;
        craft=FrontierShuttle.Create(true);
        var rig=craft.transform;
        rig.position=new Vector3(165f,812f,-618f);
        craft.Pose(0,1,1);
        foreach(var part in craft.GetComponentsInChildren<Transform>())part.gameObject.layer=StudioLayer;
        lens=new GameObject("Kestrel / inspection camera",typeof(Camera)).GetComponent<Camera>();
        lens.transform.SetParent(rig,false);
        lens.cullingMask=1<<StudioLayer;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(9,24,39,255);
        lens.nearClipPlane=.028f;
        lens.farClipPlane=25;
        lens.useOcclusionCulling=false;
        lens.allowHDR=lens.allowMSAA=false;
        int height=LocalGameSettings.Quality==0 ? 300 : 450;
        film=new RenderTexture(height*12/5,height,16,RenderTextureFormat.ARGB32)
        {
            name="Kestrel / inspection",filterMode=FilterMode.Bilinear,wrapMode=TextureWrapMode.Clamp
        };
        lens.targetTexture=film;
        GetComponent<RawImage>().texture=film;
        SetView(0);
    }
    internal void Finish(int index)
    {
        craft.Repaint(index);
        lens.enabled=true;
    }
    internal void SetView(int selected)
    {
        View=selected;
        yaw=View==0?-55:0;
        pitch=View==0?13:View==1?7:13;
        PlaceCamera();
    }
    public void OnDrag(PointerEventData e)
    {
        if(!panel || !RectTransformUtility.ScreenPointToLocalPointInRectangle(panel,e.position,e.pressEventCamera,out var b)
            || !RectTransformUtility.ScreenPointToLocalPointInRectangle(panel,e.position-e.delta,e.pressEventCamera,out var a))return;
        Vector2 diff=b-a;
        if(View==0)
        {
            yaw=Mathf.DeltaAngle(0,yaw-310*diff.x/panel.rect.width);
            pitch=Mathf.Clamp(pitch-68*diff.y/panel.rect.height,4,50);
        }
        else
        {
            yaw=Mathf.Clamp(yaw-99*diff.x/panel.rect.width,-46,46);
            pitch=Mathf.Clamp(pitch+55*diff.y/panel.rect.height,-19,38);
        }
        PlaceCamera();
    }
    void PlaceCamera()
    {
        if(View==0)
        {
            var centre=new Vector3(0,1.719f,-.145f);
            var position=centre+Quaternion.Euler(-pitch,yaw,0)*Vector3.forward*12.33f;
            lens.transform.SetLocalPositionAndRotation(position,Quaternion.LookRotation(centre-position));
            lens.fieldOfView=29+pitch*.285f;
        }
        else
        {
            // Cameras are at eye level in the same open passage used on the pad.
            var p=View==1?new Vector3(0,2.1f,-1.785f):new Vector3(0,2.488f,.494f);
            lens.transform.SetLocalPositionAndRotation(p,Quaternion.Euler(pitch,yaw,0));
            lens.fieldOfView=View==1?66f:49f;
        }
        lens.enabled=true;
    }
    void OnEnable()
    {
        RenderPipelineManager.endCameraRendering+=FinishFrame;
        if(craft)craft.gameObject.SetActive(true);
        if(lens)lens.enabled=true;
    }
    void OnDisable()
    {
        RenderPipelineManager.endCameraRendering-=FinishFrame;
        if(craft)craft.gameObject.SetActive(false);
    }
    void FinishFrame(ScriptableRenderContext context,Camera rendered)
    {
        if(rendered==lens)lens.enabled=false;
    }
    void LateUpdate()
    {
        // A suspended mobile app can lose the contents of a render target.
        if(lens && film && !film.IsCreated())lens.enabled=true;
    }
    void OnDestroy()
    {
        if(lens)lens.targetTexture=null;
        if(craft)Destroy(craft.gameObject);
        if(film){film.Release();Destroy(film);}
    }
}
}
