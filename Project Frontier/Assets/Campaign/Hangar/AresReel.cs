#if UNITY_EDITOR
namespace Frontier.Campaign
{
using UnityEditor;
using UnityEditor.Media;
using UnityEngine;
using UnityEngine.UI;
using System.IO;
using static UnityEngine.Mathf;

// Editor-only camera reel. The preview has no access to the stock ledger.
// Each frame is sampled once, regardless of editor or encoder frame rate.
public sealed partial class SoloMenu
{
    const string Reel="Frontier/Ruch w bazie (MP4)";
    [MenuItem(Reel,true)]
    static bool CanFilmBase()=>CanExportBase();
    [MenuItem(Reel)]
    static void FilmBase()
    {
        if(!CanFilmBase())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.StartCoroutine(menu.CaptureTraffic());
    }

    static void Cut(AresOrbit shot,Vector3 centre,float size,float yaw,float tilt,float time)
    {
        shot.Place(centre,size,yaw,tilt);
        AresTime.FilmFrame=time;
    }

    static void Shot(AresOrbit shot,float t)
    {
        var port=ColonyMesh.Arc(225,20.6f);
        if(t<5)
        {
            float k=SmoothStep(0,1,t/5);
            Cut(shot,Vector3.Lerp(Vector3.zero,port*.34f,k),28-7*k,33+15*k,40-2*k,1.3f+t);
        }
        else if(t<10.5f)
        {
            float k=(t-5)/5.5f;
            float a=39+22*k;
            Cut(shot,port+ColonyMesh.Arc(a,4.45f-3.1f*SmoothStep(0,1,k)),8.5f-2.9f*k,a,34.5f,6.3f+t-5);
        }
        else if(t<15)
        {
            float k=(t-10.5f)/4.5f;
            Cut(shot,port+ColonyMesh.Arc(-37,.65f)+Vector3.right*.84f,4.65f+.45f*k,-47+19*k,33,11.8f+t-10.5f);
        }
        else if(t<21)
        {
            float k=(t-15)/6;
            Cut(shot,new Vector3(-12.2f,0,-1.7f+3.1f*k),5.24f-.83f*Sin(k*PI),-22-21*k,38,4.98f+t-15);
        }
        else if(t<24)
        {
            float k=(t-21)/3;
            Cut(shot,ColonyMesh.Arc(188+20*k,8.52f),3.7f,25+14*k,33,12+t-21);
        }
        else
        {
            float k=SmoothStep(0,1,(t-24)/7);
            Cut(shot,Vector3.Lerp(port+ColonyMesh.Arc(65,1.8f),Vector3.zero,k),7.4f+21*k,65-31*k,33+8*k,17.74f+t-24);
        }
    }

    System.Collections.IEnumerator CaptureTraffic()
    {
        const int rate=24,width=1280,height=720;
        var dir=Path.Combine(Application.temporaryCachePath,"Ares-film-"+System.DateTime.Now.ToString("yyyyMMdd-HHmmss"));
        Directory.CreateDirectory(dir);
        var wait=new WaitForEndOfFrame();
        var pixels=new Texture2D(width,height,TextureFormat.RGBA32,false);
        exporting=true;
        try
        {
            Draw(7);planning=true;modelRank=20;panoramic=true;
            Shot(panorama,0);
            InspectSite(Facility.Command);
            var expected=stage;
            var map=stage.Find("Base.View").GetComponent<RawImage>();
            var lens=map.GetComponent<ColonyViewport>();
            lens.PreparePhoto(width,height);
            var format=new VideoTrackEncoderAttributes(new H264EncoderAttributes())
            {
                width=width,height=height,frameRate=new MediaRational(rate),includeAlpha=false,
                targetBitRate=8500000
            };
            using(var movie=new MediaEncoder(Path.Combine(dir,"Frontier-ARES.mp4"),format))
            {
                for(int i=0;i<31*rate;i++)
                {
                    if(!expected || stage!=expected || !lens)yield break;
                    Shot(panorama,i/(float)rate);
                    lens.ApplyShot();
                    yield return wait;
                    if(!expected || stage!=expected || !map)yield break;
                    var prior=RenderTexture.active;
                    try
                    {
                        RenderTexture.active=(RenderTexture)map.texture;
                        pixels.ReadPixels(new Rect(0,0,width,height),0,0,false);
                        pixels.Apply(false);
                        if(!movie.AddFrame(pixels))throw new System.InvalidOperationException("Ares frame "+i);
                        if(i==32 || i==213 || i==303 || i==427 || i==548 || i==691)
                            File.WriteAllBytes(Path.Combine(dir,"frame-"+i+".png"),pixels.EncodeToPNG());
                    }
                    finally{RenderTexture.active=prior;}
                }
            }
            Debug.Log("Frontier / Ares / Film / "+dir);
        }
        finally
        {
            AresTime.FilmFrame=null;exporting=false;
            Destroy(pixels);
            if(tab==7 && planning && deckRoot)Draw(0);
        }
    }
}
}
#endif
