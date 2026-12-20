#if UNITY_EDITOR
using System;
using System.IO;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using Object=UnityEngine.Object;

// Editor-only studio. It uses the actual generated skin, material, and idle pose,
// with no combat controller, player data, scene edits, or gameplay camera changes.
internal static class FoePortraits
{
    const string Menu="Frontier/Portrety bestiariusza";
    const int W=640, H=540, Layer=30;

    [MenuItem(Menu,true)]
    static bool Available()=>EditorApplication.isPlaying && !EditorApplication.isCompiling;

    [MenuItem(Menu)]
    static void Export()
    {
        if(!Available())return;
        var folder=Path.GetFullPath(Path.Combine(Application.dataPath,"..","Library","FrontierPortraits"));
        Directory.CreateDirectory(folder);
        var original=RenderTexture.active;
        var sun=RenderSettings.sun;
        var state=UnityEngine.Random.state;
        var studio=new GameObject("Frontier / temporary portrait studio"){hideFlags=HideFlags.HideAndDontSave};
        RenderTexture target=null;
        Texture2D raw=null, png=null;
        Camera lens=null;
        Mesh baked=null;
        int id=0;
        try
        {
            studio.transform.position=new Vector3(0,800,0);
            GameObject Part(string name)
            {
                var obj=new GameObject(name){layer=Layer};
                obj.transform.SetParent(studio.transform,false);
                return obj;
            }

            lens=Part("Studio lens").AddComponent<Camera>();
            lens.enabled=false;
            lens.orthographic=true;
            lens.nearClipPlane=.1f;
            lens.farClipPlane=24;
            lens.cullingMask=1<<Layer;
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=new Color(1,0,1,0);
            lens.allowDynamicResolution=lens.useOcclusionCulling=lens.allowHDR=lens.allowMSAA=false;
            var extra=lens.GetUniversalAdditionalCameraData();
            extra.renderPostProcessing=extra.renderShadows=extra.requiresColorTexture=extra.requiresDepthTexture=false;
            var key=Part("Studio key").AddComponent<Light>();
            key.type=LightType.Directional;
            key.cullingMask=1<<Layer;
            key.shadows=LightShadows.None;
            key.transform.rotation=Quaternion.LookRotation(new Vector3(.35f,-.86f,-.62f));
            key.intensity=2.2f;
            RenderSettings.sun=key;
            target=RenderTexture.GetTemporary(W*2,H*2,24,RenderTextureFormat.ARGB32,RenderTextureReadWrite.sRGB,1);
            lens.targetTexture=target;
            lens.aspect=W/(float)H;
            var request=new UniversalRenderPipeline.SingleCameraRequest{destination=target};
            raw=new Texture2D(W*2,H*2,TextureFormat.RGBA32,false);
            png=new Texture2D(W,H,TextureFormat.RGBA32,false);
            var pixels=new Color32[W*H];
            var display=Part("Portrait");
            baked=new Mesh{name="Bestiary / idle pose"};
            display.AddComponent<MeshFilter>().sharedMesh=baked;
            var model=display.AddComponent<MeshRenderer>();
            model.shadowCastingMode=ShadowCastingMode.Off;
            model.receiveShadows=false;
            model.lightProbeUsage=LightProbeUsage.Off;
            model.reflectionProbeUsage=ReflectionProbeUsage.Off;
            for(;id<26;id++)
            {
                var actor=Part("Specimen "+id);
                actor.transform.localPosition=Vector3.up;
                var rig=actor.AddComponent<FoeRig>();
                rig.Build(id,1f);
                rig.Tick(0,0,0,0,0);
                var skin=actor.GetComponentInChildren<SkinnedMeshRenderer>();
                if(!skin || !skin.sharedMaterial || !skin.sharedMaterial.shader.isSupported)
                    throw new InvalidOperationException("Missing model or unsupported shader");
                baked.Clear();
                skin.BakeMesh(baked,false);
                baked.RecalculateBounds();
                model.sharedMaterial=skin.sharedMaterial;
                var pose=new MaterialPropertyBlock();
                skin.GetPropertyBlock(pose);
                model.SetPropertyBlock(pose);
                // Only the baked renderer will be photographed, never the shadow patch.
                actor.SetActive(false);
                Frame(lens,display.transform,baked.vertices,id);
                RenderPipeline.SubmitRenderRequest(lens,request);
                RenderTexture.active=target;
                raw.ReadPixels(new Rect(0,0,W*2,H*2),0,0,false);
                RenderTexture.active=original;
                Resolve(raw,pixels);
                png.SetPixels32(pixels);
                png.Apply(false,false);
                File.WriteAllBytes(Path.Combine(folder,id.ToString("00")+".png"),png.EncodeToPNG());
            }
            Debug.Log("Frontier / Portrety bestiariusza / OK / 26 PNG / 640x540 / Library/FrontierPortraits");
        }
        catch(Exception e)
        {
            Debug.LogError($"Frontier / Portrety bestiariusza / {id:00} / {e}");
        }
        finally
        {
            RenderSettings.sun=sun;
            RenderTexture.active=original;
            UnityEngine.Random.state=state;
            if(lens)lens.targetTexture=null;
            if(target)RenderTexture.ReleaseTemporary(target);
            studio.SetActive(false);
            Object.Destroy(studio);
            if(baked)Object.Destroy(baked);
            if(raw)Object.Destroy(raw);
            if(png)Object.Destroy(png);
        }
    }

    static void Frame(Camera lens,Transform subject,Vector3[] points,int id)
    {
        if(points.Length==0)throw new InvalidOperationException("Empty skin");
        // Look down more steeply on low arachnids so their feet read separately.
        bool low=id==0 || id==3 || id==4 || id==5 || id==6 || id==12 || id==18 || id==23;
        var forward=new Vector3(id==20?.57f:-.61f,low?-.73f:-.424f,-1).normalized;
        var rotation=Quaternion.LookRotation(forward,Vector3.up);
        var inverse=Quaternion.Inverse(rotation);
        var frame=new Bounds(inverse*points[0],Vector3.zero);
        foreach(var p in points)frame.Encapsulate(inverse*p);
        var center=subject.position+rotation*frame.center;
        lens.transform.SetPositionAndRotation(center-forward*10,rotation);
        lens.orthographicSize=1.135f*Mathf.Max(frame.extents.y,frame.extents.x/lens.aspect);
    }

    // Two-by-two coverage sampling. Retain straight alpha at silhouette edges.
    // Some URP renderers discard target alpha. Compare against the actual clear
    // pixel as a fallback, instead of assuming they all preserve RGBA clears.
    static void Resolve(Texture2D input,Color32[] output)
    {
        var src=input.GetRawTextureData<Color32>();
        Color32 clear=src[0];
        int used=0,lit=0;
        for(int y=0;y<H;y++)
        for(int x=0;x<W;x++)
        {
            int k=4*y*W+2*x;
            int r=0,g=0,b=0,count=0;
            for(int j=0;j<4;j++)
            {
                Color32 p=src[k+(j&1)+(j>>1)*W*2];
                if(clear.a<8 ? p.a<128 :
                    Math.Abs(p.r-clear.r)+Math.Abs(p.g-clear.g)+Math.Abs(p.b-clear.b)<9)continue;
                r+=p.r;g+=p.g;b+=p.b;count++;
            }
            if(count>0)
            {
                used++;
                if(r+g+b>count*100)lit++;
                output[y*W+x]=new Color32((byte)(r/count),(byte)(g/count),(byte)(b/count),(byte)((255*count+2)/4));
            }
            else output[y*W+x]=default;
        }
        if(used<W*H/100 || used>W*H*9/10 || lit<used/20)
            throw new InvalidOperationException($"Unexpected silhouette ({used} pixels, {lit} lit)");
    }
}
#endif
