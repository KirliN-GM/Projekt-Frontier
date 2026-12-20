namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.UI;

// The field guide shares the real visual rig, never a prefab with an AI,
// collider, sound source or reward. Render once, then only upon a drag.
[RequireComponent(typeof(RawImage))]
public sealed class BestiaryPortrait : MonoBehaviour, IDragHandler
{
    const int StudioLayer=30;
    GameObject studio;
    RenderTexture portrait;
    Camera lens;
    Vector3 focus;
    float angle, elevation;
    bool dirty;
    UniversalRenderPipeline.SingleCameraRequest capture;

    internal void Show(int id,int map)
    {
        studio=new GameObject("Guide / studio"){layer=StudioLayer};
        studio.transform.position=new Vector3(0,860,0);
        var rig=studio.AddComponent<FoeRig>();
        rig.Build(id,1,map:map);
        var skin=studio.GetComponentInChildren<SkinnedMeshRenderer>();
        if(!skin)return;
        // The soft contact patch is intended for a lit ground plane only.
        foreach(var floor in studio.GetComponentsInChildren<MeshRenderer>())floor.enabled=false;
        var body=new Mesh();
        Bounds bounds;
        try
        {
            skin.BakeMesh(body,false);
            body.RecalculateBounds();
            bounds=body.bounds;
        }
        finally { Destroy(body); }

        var cameraRoot=new GameObject("Guide / lens");
        cameraRoot.transform.SetParent(studio.transform,false);
        lens=cameraRoot.AddComponent<Camera>();
        lens.enabled=false;
        lens.orthographic=true;
        lens.nearClipPlane=.1f;
        lens.farClipPlane=35;
        lens.cullingMask=1<<StudioLayer;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(11,31,45,255);
        lens.allowDynamicResolution=lens.useOcclusionCulling=lens.allowHDR=lens.allowMSAA=false;
        var extra=lens.GetUniversalAdditionalCameraData();
        extra.renderPostProcessing=extra.renderShadows=extra.requiresColorTexture=extra.requiresDepthTexture=false;
        int height=LocalGameSettings.Quality switch { 0=>240, 1=>320, _=>400 };
        portrait=RenderTexture.GetTemporary(height*5/3,height,16,RenderTextureFormat.ARGB32);
        lens.targetTexture=portrait;
        lens.aspect=portrait.width/(float)portrait.height;
        capture=new UniversalRenderPipeline.SingleCameraRequest {destination=portrait};
        GetComponent<RawImage>().texture=portrait;
        focus=skin.transform.TransformPoint(bounds.center);
        angle=id==20 ? 30 : -31;
        // The rotation-invariant enclosing circle avoids clipping on turns.
        var ext=bounds.extents;
        float radius=Mathf.Sqrt(ext.x*ext.x+ext.z*ext.z);
        elevation=ext.y<radius*.42f ? 31 : 17;
        float tilt=elevation*Mathf.Deg2Rad;
        float halfHeight=ext.y*Mathf.Cos(tilt)+radius*Mathf.Sin(tilt);
        lens.orthographicSize=1.04f*Mathf.Max(.12f,Mathf.Max(halfHeight,radius/lens.aspect));
        dirty=true;
    }

    public void OnDrag(PointerEventData e)
    {
        angle+=e.delta.x*530f/Mathf.Max(1,Screen.height);
        dirty=true;
    }

    void LateUpdate()
    {
        if(!dirty || !lens)return;
        dirty=false;
        var aim=Quaternion.Euler(elevation,angle,0);
        lens.transform.SetPositionAndRotation(focus-aim*Vector3.forward*15,aim);
        RenderPipeline.SubmitRenderRequest(lens,capture);
    }

    void OnDisable()
    {
        // Draw() deactivates the old page immediately, before the next page
        // uses the same layer. Return the temporary buffer in the same frame.
        if(studio){studio.SetActive(false);Destroy(studio);}
        if(lens)lens.targetTexture=null;
        if(portrait)
        {
            GetComponent<RawImage>().texture=null;
            RenderTexture.ReleaseTemporary(portrait);
            portrait=null;
        }
    }
}
}
